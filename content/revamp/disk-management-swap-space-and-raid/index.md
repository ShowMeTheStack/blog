---
title: "Disk Management, Swap Space, Storage Attachment and RAID"
slug: "disk-management-swap-space-and-raid"
date: "2026-12-13"
updated: "2026-12-13"
description: "How an operating system keeps data on drives correct and usable: request scheduling on SSDs, parity, CRC and ECC, partitions and booting, bad blocks, swap space, how storage is attached, and how RAID survives disk failures, with the reliability arithmetic."
tags: [operating-systems, storage, ecc, crc, hamming-code, partitions, gpt, uefi, bad-blocks, swap-space, nas, san, raid, mttdl]
series: "Operating Systems"
series_order: 41
teaches: [error-detection-ecc, formatting-partitions-boot-block, bad-blocks, swap-space, das-nas-san, raid-levels, parity-reconstruction, raid-reliability-math]
mentions: [nvm-scheduling, mq-deadline, bfq, kyber, parity-bit, crc, hamming-code, secded, gpt, mbr, uefi-boot, sector-sparing, sector-slipping, swap-map, swap-extents, iscsi, nfs, object-storage, raid-6-reed-solomon, nested-raid, write-hole, zfs-checksums, small-write-penalty]
prerequisites: [storage, segmentation-and-swapping, demand-paging-and-copy-on-write, processes-creating-processes]
merged_from: []
---

An operating system must trust what it reads from a drive, find where things are on it, and keep going when a sector or a whole disk dies. This chapter covers scheduling on solid-state drives, catching and correcting flipped bits, preparing and booting a device, hiding bad sectors, managing swap space, attaching storage, and RAID.

**Prerequisites:** [Mass storage and disk scheduling](/storage) for [disk geometry](/storage#hdd-geometry), the [flash translation layer](/storage#ftl) and [SCAN](/storage#scan); [Segmentation and swapping](/segmentation-and-swapping#swapping-with-paging) and [Demand paging](/demand-paging-and-copy-on-write#page-fault-steps) for page-out and page faults; [fork](/processes-creating-processes#fork) for how a child copies its parent's page table.

## Scheduling requests on a solid-state drive {#nvm-scheduling}

On a hard disk the order of requests decides how far the arm moves, which is why [disk scheduling](/storage#disk-scheduling) sorts by cylinder. An NVM device such as an SSD has no arm: reading block 900000 after block 10 costs the same as reading block 11, and the [flash translation layer](/storage#ftl) may have placed neighbouring logical blocks anywhere. Sorting by address saves nothing.

What still matters is **merging** adjacent requests into one, and keeping many requests **in flight**, since the drive reads several flash chips in parallel. On one desktop NVMe drive, 4 KiB random reads ran about 15 times faster with 32 in flight than with one; a hard disk manages only 100 to 200 random reads per second.

### Linux's four schedulers {#linux-schedulers}

Linux moves requests from per-CPU software queues into the device's hardware queues, and an optional scheduler sits between the two.

- **none** keeps arrival order and only merges neighbours. It is the usual choice for NVMe drives.
- **mq-deadline** keeps requests sorted by sector and dispatches batches (up to 16) in that order, a sweep like [C-LOOK](/storage#look). Each request also gets a deadline, arrival plus 500 ms for reads and 5000 ms for writes. Between batches, if the oldest request is [past its deadline](/storage-and-io-practice#timing-order), it goes next wherever it is, so a stream of nearby requests cannot starve a far one.
- **BFQ** (budget fair queueing) gives each process a queue with a weight and a budget of sectors, serves one queue at a time, and may idle up to 8 ms after a read waiting for that process's next one. It suits desktops on slow disks.
- **Kyber** keeps separate queues for reads, synchronous writes (ones a process waits for, as with `fsync`) and the rest, and throttles how many enter the device so that reads stay near 2 ms and synchronous writes near 10 ms.

On a fast NVMe drive, mq-deadline and Kyber cost a few percent of throughput and BFQ about 15 percent, because sorting and idling buy nothing without a seek. The kernel's I/O path is covered in [the kernel I/O subsystem](/the-kernel-io-subsystem#io-scheduling).

<Quiz id="q1" />

## Detecting errors: parity and CRC {#error-detection}

Any bit can flip: weak magnetism, a worn flash cell, bus noise, a particle hitting a memory chip. **Error detection** notices a change, so the system can report it or read again; **error correction** also locates and repairs it. Both compute extra bits from the data, store them with it, and recompute and compare on every read.

### Parity {#parity-bit}

With **even parity**, each byte gets one extra bit that makes the total number of 1s even. That bit is the XOR of the eight data bits, since an XOR of many bits is 1 exactly when the count of 1s is odd.

The byte 01101101 has five 1s, so its parity bit is 1. Read back as 01111101 with parity 1, it has seven 1s, an odd count, and the check correctly reports an error. Read back as 01111001, two bits have flipped in opposite directions, the count is six, and a wrong byte passes. Parity catches every odd number of flips and misses every even number, and it cannot say which bit flipped.

### CRC by long division {#crc}

A **cyclic redundancy check** treats the message bits as polynomial coefficients (1011 is $x^3 + x + 1$) with arithmetic modulo 2, where adding and subtracting are both XOR. Sender and receiver agree on a generator $G$ of degree $r$. The sender appends $r$ zeros, divides by $G$, and sends the remainder in place of the zeros; the receiver divides what arrives by $G$ and accepts only a zero remainder.

**Problem.** With $G = 1011$, find the CRC of 1001101. The receiver gets 1001001101. Is the error caught?

> [!SOLUTION] Show solution
>
> 1. Append three zeros, 1001101000, then repeatedly put $G$ under the leftmost 1 and XOR:
>
> | Under bit | Bits | XOR 1011 gives |
> |:--|:--|:--|
> | 0 | 1001 | 0010 |
> | 2 | 1010 | 0001 |
> | 5 | 1100 | 0111 |
> | 6 | 1110 | 0101 |
>
> 2. The last three bits, 101, are the CRC. The sender transmits 1001101101, which $G$ divides exactly.
> 3. The received word has bit 4 flipped (counting from 0 at the left). Dividing it leaves 111, which is not 0, so the error is caught.
> 4. The received word is the sent word XOR the error pattern 0000100000, and the sent word leaves remainder 0, so 111 is the remainder of the error pattern alone.

<ProsesReplay input="verify/proses/crc-bit4.json" label="Replay this division and the flipped bit in Proses" />

A single flipped bit is $x^k$, which no generator with two or more terms divides, so every single-bit error is caught; a good generator also catches every burst of up to $r$ adjacent bits. An error pattern that is a multiple of $G$, such as $G$ shifted, slips through. A degree-$r$ generator gives exactly $r$ check bits. Ethernet, SATA, zip and PNG use 32-bit CRCs. The program below runs the divisions, including an error shaped like $G$.

```c title="crc.c"
#include <stdio.h>
#include <string.h>

/* Divide a bit string by g, modulo 2, and copy the remainder to rem. */
static void crc_rem(const char *bits, const char *g, char *rem)
{
    char w[64];
    size_t n = strlen(bits), k = strlen(g);
    strcpy(w, bits);
    for (size_t i = 0; i + k <= n; i++)
        if (w[i] == '1')                       /* place g under this 1 */
            for (size_t j = 0; j < k; j++)
                w[i + j] = (w[i + j] == g[j]) ? '0' : '1';
    strcpy(rem, w + n - (k - 1));
}

int main(void)
{
    const char *g = "1011";
    char rem[8];
    crc_rem("1001101000", g, rem); printf("CRC of 1001101   %s\n", rem);
    crc_rem("1001101101", g, rem); printf("word as sent      %s\n", rem);
    crc_rem("1001001101", g, rem); printf("bit 4 flipped     %s\n", rem);
    crc_rem("1000110101", g, rem); printf("G-shaped error    %s\n", rem);
    return 0;
}
```

```text output-of="crc.c"
CRC of 1001101   101
word as sent      000
bit 4 flipped     111
G-shaped error    000
```

That last error is $G$ itself under the word, so the remainder stays zero.

<ProsesReplay input="verify/proses/crc-missed.json" label="Replay the error that slips through in Proses" />

The POSIX `cksum` tool uses the same division with a degree-32 generator. A bit-at-a-time version, given in full below, printed the same values as `cksum` for two messages that differ in one bit, and the two CRCs differ completely.

<details><summary>Full program</summary>

```c title="cksum_crc.c"
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* The CRC that the POSIX cksum tool prints: generator 04C11DB7 in hex
   (degree 32), message bits first, then the length in bytes, then all bits
   inverted. */
static uint32_t crc;

static void feed(unsigned byte)
{
    for (int i = 7; i >= 0; i--) {
        unsigned top = (crc >> 31) ^ ((byte >> i) & 1u);
        crc <<= 1;
        if (top)
            crc ^= 0x04C11DB7u;    /* subtract (XOR) the generator */
    }
}

static void cksum(const char *msg)
{
    size_t n = strlen(msg);
    crc = 0;
    for (size_t i = 0; i < n; i++)
        feed((unsigned char)msg[i]);
    for (size_t len = n; len > 0; len >>= 8)
        feed(len & 0xFF);
    printf("%" PRIu32 " %zu\n", (uint32_t)~crc, n);
}

int main(void)
{
    cksum("hello world\n");
    cksum("hello vorld\n");        /* 'w' and 'v' differ in one bit */
    return 0;
}
```

```text output-of="cksum_crc.c"
3733384285 12
2446427212 12
```

</details>

<Quiz id="q2" />

## Correcting errors: ECC and the Hamming code {#ecc}

An **error-correcting code** (ECC) stores enough extra bits to locate the bits that changed. Disks, SSDs and server memory all use one: the controller computes it on every write and checks it on every read. A few bad bits make a **soft error**, which the controller repairs; too many make a **hard error**, which it can only report.

The classic single-error-correcting code is **Hamming (7,4)**. Positions are numbered 1 to 7, parity bits sit at 1, 2 and 4, and data bits at 3, 5, 6 and 7. Parity bit $p_k$ covers, with even parity, every position whose binary number has bit $k$ set:

$$
\begin{aligned}
p_1&: \{1,3,5,7\}, \\
p_2&: \{2,3,6,7\}, \\
p_4&: \{4,5,6,7\}.
\end{aligned}
$$

Each position lies in a different set of groups, so the failing groups, read as a binary number called the **syndrome**, give the position of a single bad bit.

**Problem.** Encode the data 0110. Then decode the received word 1100010.

> [!SOLUTION] Show solution
>
> 1. Positions 3, 5, 6, 7 get 0, 1, 1, 0.
> 2. Group $p_1$ sees data 0, 1, 0 (one 1), so $p_1 = 1$; group $p_2$ sees 0, 1, 0, so $p_2 = 1$; group $p_4$ sees 1, 1, 0, already even, so $p_4 = 0$. The codeword is 1100110.
> 3. In 1100010, group 1 holds 1, 0, 0, 0 (odd, $c_1 = 1$), group 2 holds 1, 0, 1, 0 (even, $c_2 = 0$), group 4 holds 0, 0, 1, 0 (odd, $c_4 = 1$).
> 4. $c_4 c_2 c_1 = 101$, syndrome 5. Flipping position 5 restores 1100110, data 0110.

The syndrome function is the whole decoder, and run with the parity bits still 0 it also gives the parity bits for encoding.

```c id="hamming-syndrome"
/* c[1..7] is a Hamming (7,4) word; parity bits sit at 1, 2 and 4. */
static int syndrome(const int c[8])
{
    int s = 0;
    for (int p = 1; p <= 4; p <<= 1) {
        int ones = 0;
        for (int i = 1; i <= 7; i++)
            if (i & p)
                ones += c[i];
        if (ones % 2)
            s += p;                 /* group p fails its parity check */
    }
    return s;
}
```

<details><summary>Full program</summary>

```c title="hamming.c"
#include <stdio.h>

/* c[1..7] is a Hamming (7,4) word; parity bits sit at 1, 2 and 4. */
static int syndrome(const int c[8])
{
    int s = 0;
    for (int p = 1; p <= 4; p <<= 1) {
        int ones = 0;
        for (int i = 1; i <= 7; i++)
            if (i & p)
                ones += c[i];
        if (ones % 2)
            s += p;                 /* group p fails its parity check */
    }
    return s;
}

static void show(const char *label, const int c[8])
{
    printf("%-10s", label);
    for (int i = 1; i <= 7; i++)
        printf("%d", c[i]);
    printf("  syndrome %d\n", syndrome(c));
}

int main(void)
{
    int c[8] = {0, 0, 0, 0, 0, 1, 1, 0};   /* data 0110 in 3, 5, 6, 7 */
    int s = syndrome(c);                  /* parity bits still 0 */
    for (int p = 1; p <= 4; p <<= 1)
        c[p] = (s & p) != 0;              /* make every group even */
    show("codeword", c);
    c[5] ^= 1;
    show("bit 5", c);
    c[6] ^= 1;
    show("bits 5,6", c);
    return 0;
}
```

</details>

```text output-of="hamming.c"
codeword  1100110  syndrome 0
bit 5     1100010  syndrome 5
bits 5,6  1100000  syndrome 3
```

<ProsesReplay input="verify/proses/hamming-bit5.json" label="Replay the one-bit correction in Proses" />

The last line is the trap. With bits 5 and 6 wrong the syndrome is 3, so the decoder flips the good bit 3 and silently returns 1000. Real ECC adds one parity bit over the whole word, giving **SECDED** (single error correction, double error detection): a single error flips the overall parity and is corrected, while a double error leaves it even with a nonzero syndrome and is reported. A zero syndrome rules out one or two flipped bits, but three can cancel: bits 1, 2 and 3 give 1 XOR 2 XOR 3 = 0.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [Parity and checksums: what each one catches](proses:topic/codes-checksum) damages a block and shows which checks notice.
> - [Hamming(7,4): find and mend a flipped bit](proses:topic/codes-hamming) reads the bad position off the failing checks.
> - [A CRC by long division](proses:exercise/ms-x-crc) asks for the check bits of a message.

## Preparing a device: formatting, partitions and volumes {#formatting}

**Low-level formatting**, done at the factory, writes every sector's layout: a header and trailer, holding the sector number and the ECC, around a data area of 512 bytes or 4 KB. Some drives can switch sector size, but that is a new low-level format and erases everything. The operating system then adds three layers.

1. **Partitioning** divides the device into groups of blocks, each treated as a separate device, recorded in a partition table at the start.
2. **Volume management** (optional) combines or mirrors partitions or devices into one space, as Linux LVM and md RAID do; ZFS does volumes and file system together.
3. **Logical formatting** creates a file system: free-space records, an empty root directory, an identifier. Blocks are grouped into **clusters**, the unit of allocation.

A volume is then **mounted**, and the root partition is mounted at boot. A database may instead use a raw partition and do its own allocation. What a file system writes is the subject of [file-system implementation](/file-system-implementation-and-allocation#on-disk).

> [!DEEPER] Going deeper: logical formatting in xv6
> The teaching kernel xv6 has no partition table: the disk its emulator provides holds one file system. The layout is written in a comment at the top of [fs.h](xv6:kernel/fs.h#L13): a boot block, the super block, the log, the inode blocks, the free-block bitmap and then data. The formatting happens before the kernel runs, in [main](xv6:mkfs/mkfs.c#main) of the `mkfs` program. It zeroes every block, fills in a super block that records where each region starts, creates the root directory with its `.` and `..` entries, and copies the programs in. The boot block stays unused, because the emulator loads the kernel itself. At start-up [readsb](xv6:kernel/fs.c#readsb) reads the second block back, and [fsinit](xv6:kernel/fs.c#fsinit) refuses to go on unless the super block carries the expected magic number, the same job as the identifier a real logical format writes.

### Where the partition table lives: GPT {#gpt}

Modern disks use the **GUID partition table** (GPT). Sector 0 holds a **protective MBR** claiming one partition over the whole disk, so old tools see it as full and write nothing. With 512-byte sectors, sector 1 holds the GPT header, followed by 128 entries of 128 bytes, $128 \times 128 = 16384$ bytes or 32 sectors, in sectors 2 to 33. Each entry gives a partition's type, GUID, and first and last sector. A backup of entries and header fills the last 33 sectors. Partitions start at 1 MiB boundaries (sector 2048) to line up with flash pages and erase blocks. Figure 1 shows a real 1 TB drive with an EFI system partition of about 1 GiB and a root partition on the rest.

![Top: a disk drawn as a strip with schematic segment sizes. Sector 0 holds the protective MBR, sector 1 the GPT header, sectors 2 to 33 the 128 partition entries, then free space up to sector 2048. Partition 1, the EFI system partition, runs from sector 2048 to 2203647; partition 2, the root file system, from 2203648 to 2000406527; the last 33 sectors hold the backup. Bottom: five boxes joined by arrows. The firmware boot entry names partition 1 and a file on it; the firmware runs shim; shim checks and runs GRUB; GRUB loads the kernel with root given by a UUID; the kernel mounts partition 2 as the root file system.](figures/gpt-boot.svg)

*Figure 1. A GPT disk and the chain of programs that boots from it.*

## From power-on to the root file system {#boot}

At power-on the CPU runs firmware from flash on the motherboard. Its tiny bootstrap loader only reads a device's boot blocks and jumps to them; the full bootstrap program, GRUB 2 on Linux, lives on the device and loads the kernel.

On older PCs, sector 0 is the **master boot record** (MBR): boot code, a four-entry partition table and a boot-partition flag. The firmware runs the boot code, which loads the flagged partition's boot sector.

**UEFI** firmware reads a FAT file system itself and keeps boot entries in its flash, each naming a partition and a file. The partition is the **EFI system partition** (ESP), partition 1 in Figure 1.

1. The firmware runs `shimx64.efi` from the ESP. Under **Secure Boot** it runs only loaders signed by a trusted key; shim is signed and checks the next loader in turn.
2. Shim runs GRUB, which reads a short file on the ESP giving the UUID (a random 128-bit identifier written at logical formatting) of the file system that holds its menu.
3. GRUB loads the kernel from `/boot` with a command line containing `root=UUID=...`.
4. The kernel mounts the file system with that UUID as root, so renumbered disks do not break booting.

The signatures behind Secure Boot are explained in [cryptography for operating systems](/cryptography-for-operating-systems#signatures).

> [!DEEPER] Going deeper: booting xv6 without any of this
> None of the chain above exists in xv6. Its emulator loads the kernel image straight into memory and starts every CPU at [_entry](xv6:kernel/entry.S#_entry), which gives each CPU a stack and calls [start](xv6:kernel/start.c#start), which in turn leads to [main](xv6:kernel/main.c#main). There is no firmware menu, no signed loader and no search for a root file system by UUID: the root disk is a device number fixed in the source, and the file system on it is read by the `fsinit` call described in the box above.

## Bad blocks: sparing and slipping {#bad-blocks}

Some sectors are bad from the factory and others fail later. On old IDE disks, a format or `chkdsk` run marked bad blocks in the file system. Today the controller keeps the bad-block list, and low-level formatting reserves **spare sectors** the operating system never sees, placed in every cylinder so a remap adds no seek. The controller remaps in one of two ways.

- **Sector sparing** (forwarding) points the bad sector's number at a spare.
- **Sector slipping** shifts every sector between the bad one and the spare one place along, keeping logical order physically sequential.

**Problem.** A track has 12 slots: logical sectors 0 to 10 in slots 0 to 10, slot 11 spare. Slot 4 goes bad. The head starts at slot 0, one slot passes per sector time, and the operating system reads logical 0 to 10 in order. How long does the read take under sparing? How many copies and how much time does slipping need?

> [!SOLUTION] Show solution
>
> 1. **Sparing** maps logical 4 to slot 11. Sectors 0 to 3 are read by time 4. The head waits 7 while slots 4 to 10 pass and reads logical 4 by time 12. It is back at slot 0, waits 5 for slot 5 (time 17), and reads 5 to 10 by time 23, against 11 without the fault. The operating system cannot see why its sequential read got slow.
> 2. **Slipping** copies logical 10 to slot 11, 9 to slot 10, and so on down to 5 into slot 6: 6 copies, starting at the spare end so that no copy overwrites a sector still to be moved. Logical 4 takes slot 5; its data comes from ECC if the error was soft and is lost if it was hard, and it is never copied from the bad slot.
> 3. The read then skips slot 4 once and ends at time 12.

Sparing costs on every later sequential read; slipping pays once. Figure 2 shows both.

![Three rows of 12 slots, numbered 0 to 11. Before: logical sectors 0 to 10 in slots 0 to 10, slot 11 spare, slot 4 bad. Sparing: slot 4 crossed out and logical 4 placed in slot 11, with an arrow from slot 4 to slot 11; reading 0 to 10 reaches time 4 after sectors 0 to 3, 12 after logical 4 and 23 after sector 10. Slipping: slot 4 crossed out, logical 4 to 10 in slots 5 to 11, made by 6 copies starting from the spare end; reading 0 to 10 takes 12 sector times.](figures/sparing-slipping.svg)

*Figure 2. Sparing and slipping for one bad sector on a 12-slot track.*

An SSD remaps a failed flash page to a spare at no cost to later reads. Its health log reports the spare capacity left and the **media errors**, reads that ECC could not repair; the many entries of its error log usually record rejected commands.

<Quiz id="q4" />

## Swap space {#swap-space}

This section covers the disk space [swapping](/segmentation-and-swapping#swapping-with-paging) uses. Old UNIX swapped whole processes; most systems now page. Linux swaps only **anonymous memory** (heap, stack, shared memory): code and [file mappings](/memory-mapped-files-and-kernel-memory#mmap) are backed by their file, so clean pages are dropped and dirty shared ones written back, then reread from the file when needed. A page gets swap space only when pushed out of RAM, as in Solaris.

### Swap file or swap partition {#swap-location}

A **swap file** is an ordinary file: easy to create and grow, but reaching it through the file system costs directory and allocation lookups, and each fragment costs a seek. A **raw swap partition** has no file system; a swap-space manager allocates it with algorithms tuned for speed. Its internal fragmentation is acceptable because swapped data is short-lived and the area is reset at boot, but its size is fixed. Linux supports both. Several swap areas may exist: higher priority fills first, equal priorities are used round-robin, and areas on different devices spread the load.

### From swap slot to disk block: extents {#swap-extents}

Swap sees a swap file as a line of page-sized **slots**, slot $n$ being page $n$ of the file, but on disk those pages may be scattered. An **extent** is a run of file pages that is also one unbroken run of disk blocks, described by one row: first page, first block, length.

Suppose pages 0 to 3 of a 12-page swap file lie in blocks 1 to 4, pages 4 to 8 in blocks 8 to 12, and pages 9 to 11 in blocks 5 to 7. Three rows replace twelve. Page 6 lies in the second extent, at offset $6 - 4 = 2$, so in block $8 + 2 = 10$.

Linux fetches this list from the [file system](/file-system-implementation-and-allocation#extents) once, when swap is enabled, and keeps it in a balanced search tree in RAM. Every later swap read and write goes straight to the device without the file system. A swap file must therefore have no **holes** (ranges with no disk block behind them), since swap cannot allocate blocks itself.

Slot 0 is the **swap header** written by `mkswap`: after 1024 bytes left for boot code come the version, the last usable page, the bad-page count, a UUID, a label and the bad-page list, and the page ends with the signature `SWAPSPACE2`. Slot 0 never holds a page.

### The swap map {#swap-map}

When a page goes out to slot 3 of swap area 0, the kernel writes a **swap entry** (area 0, slot 3) into its page-table entry in place of the useless frame number and clears the [valid bit](/paging-and-the-tlb#valid-invalid). A later access faults; the kernel reads the slot into a free frame and restores the frame number and valid bit.

After a [fork](/demand-paging-and-copy-on-write#copy-on-write), the child's page table copies the parent's swap entries, so two entries point at slot 3. Each swap area therefore keeps a **swap map**, one counter per slot giving the number of page-table entries that hold its swap entry; 0 means free. Linux stores one byte per slot: counts up to 62, the value 63 for a bad slot, and an extra page for larger counts.

![Three processes P, Q and R at the top, with lines to the swap slots their page-table entries use: P to slots 1 and 7, Q to slots 3 and 7, R to slots 3, 5 and 7. Below is a row of 8 page slots: slot 0 holds the header, slots 1, 3, 5 and 7 hold pages, and slots 2, 4 and 6 are empty. Under each slot is its counter: bad, 1, 0, 2, 0, 1, 0, 3.](figures/swap-map.svg)

*Figure 3. A swap area of 8 slots and its swap map. Each counter is the number of lines that reach its slot.*

**Problem.** In Figure 3, Q and R are children of P and share its page in slot 7. In order: P pages out a page into the lowest free slot; P forks C; R exits; C exits. Give the final counters and the free slots.

> [!SOLUTION] Show solution
>
> 1. The lowest free slot is 2; its counter becomes 1, and P maps slots 1, 2 and 7.
> 2. The fork adds 1 to each of P's slots: slots 1 and 2 become 2, slot 7 becomes 4.
> 3. R's exit subtracts 1 from slots 3, 5 and 7: they become 1, 0 (free) and 3.
> 4. C's exit subtracts 1 from slots 1, 2 and 7: they become 1, 1 and 2.
> 5. Final map: bad, 1, 1, 1, 0, 0, 0, 2; slots 4, 5 and 6 are free. Common slips: freeing slot 7 when R exits, forgetting slot 7 at the fork, counting slot 0 as free.

> [!REALRUN] On a real machine
>
> Linux reports per process `Swap`, its swapped-out memory, and `SwapPss`, in which each swapped page is divided by its swap-map count. The program below fills 64 MiB of private memory, asks the kernel to page it all out, and forks two children that only wait. On an x86-64 desktop it printed:
>
> ```text
> paged out        Swap:              65536 kB
> paged out        SwapPss:           65536 kB
> 1 child          Swap:              65536 kB
> 1 child          SwapPss:           32768 kB
> 2 children       Swap:              65536 kB
> 2 children       SwapPss:           21845 kB
> children gone    Swap:              65536 kB
> children gone    SwapPss:           65536 kB
> ```
>
> Each fork raises every slot's count by one, so the share falls to 65536 / 2 and 65536 / 3, and the pages stay shared in swap.

<details><summary>Full program</summary>

```c title="swappss.c"
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

/* Print the Swap and SwapPss lines of this process's memory summary. */
static void report(const char *when)
{
    char line[256];
    FILE *f = fopen("/proc/self/smaps_rollup", "r");
    if (!f) { perror("smaps_rollup"); return; }
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, "Swap:", 5) || !strncmp(line, "SwapPss:", 8))
            printf("%-16s %s", when, line);
    fclose(f);
}

int main(void)
{
    size_t len = (size_t)64 << 20;                 /* 64 MiB */
    unsigned char *p = mmap(NULL, len, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); return 1; }
    for (size_t i = 0; i < len; i++)
        p[i] = (unsigned char)(i * 2654435761u >> 24);   /* not all zero */
    if (madvise(p, len, MADV_PAGEOUT) != 0) { perror("madvise"); return 1; }
    report("paged out");

    pid_t kid[2];
    for (int i = 0; i < 2; i++) {
        kid[i] = fork();
        if (kid[i] == 0) {          /* child: touch nothing, wait to be killed */
            pause();
            _exit(0);
        }
        report(i == 0 ? "1 child" : "2 children");
    }
    for (int i = 0; i < 2; i++) {
        kill(kid[i], SIGKILL);
        waitpid(kid[i], NULL, 0);
    }
    report("children gone");
    munmap(p, len);
    return 0;
}
```

</details>

### How much swap {#swap-size}

Too little swap forces the system to [kill processes](/virtual-memory-in-real-systems#oom-killer) or crash; too much only wastes disk. Solaris's rule: provide as much swap as the virtual memory needing backing exceeds the pageable physical memory. Linux once advised twice the RAM and now needs far less; its `swappiness` setting (60 by default) sets how readily it swaps anonymous pages rather than dropping cached file pages.

**Problem.** A server has 64 GiB of RAM, 8 GiB of it kernel and locked memory. At peak, processes use 92 GiB of virtual memory, 14 GiB of it code and mapped files. Find the least swap, then add 25 percent rounded up to a whole GiB, and the RAM taken by the swap map.

> [!SOLUTION] Show solution
>
> 1. Memory needing swap: $92 - 14 = 78$ GiB. Pageable RAM: $64 - 8 = 56$ GiB.
> 2. Least swap: $78 - 56 = 22$ GiB; with 25 percent, $22 \times 1.25 = 27.5$, so 28 GiB.
> 3. One byte per 4 KiB slot:
>
>    $$
>    \begin{aligned}
>    \frac{28 \cdot 2^{30}}{2^{12}} &= 7340032 \text{ slots}\\
>    &= 7 \text{ MiB of RAM}.
>    \end{aligned}
>    $$
>
> 4. Traps: twice the RAM, 128 GiB, wastes 100; counting code gives 36; forgetting locked memory gives 14, too little, which is the dangerous direction.

<Quiz id="q5" />

## Attaching storage: host, NAS, cloud and SAN {#attachment}

**Host-attached storage** sits on the machine's own ports: SATA, SAS (serial-attached SCSI), NVMe over PCI Express, USB, Thunderbolt, and on servers Fibre Channel, a fast serial link several hosts can share. The host addresses a **target** (a device on the bus) and a **logical unit** inside it, its **LUN**, reads and writes its logical blocks, and builds its own file system on them.

**Network-attached storage** (NAS) is a storage server on the LAN, reached by [remote procedure calls](/interprocess-communication#rpc) over TCP or UDP on IP.

- **File level:** NFS on UNIX and Linux, CIFS or SMB on Windows. A read names a file handle, offset and count; the server's file system finds the blocks. Clients see another file system and can share files with locks.
- **Block level:** iSCSI carries SCSI disk commands, such as READ with a block number and length, inside TCP/IP packets. The client's own file system maps a file offset to, say, block 5000 and asks for that block; the target knows nothing of files. Clients see a disk.

**Cloud storage** sits in a remote data center across the Internet or a WAN (S3, Dropbox, OneDrive, iCloud). Programs use an API of calls such as *put* (upload an object under a name) and *get* (fetch it), with no mount. WAN links are slow and drop often; an NFS client would hang, while an application calling an API can pause and resume a transfer.

A **storage-area network** (SAN) is a private network, usually Fibre Channel, sometimes InfiniBand or iSCSI, linking many hosts to many storage arrays. Switches decide which host sees which storage, so capacity can move between hosts. A SAN serves blocks on its own network; a NAS serves files on the ordinary LAN. A **storage array** has ports, drives and controllers with their own CPU and software, offering RAID, **hot spares** (idle drives onto which a failed one is rebuilt automatically), replication to a second site, compression, deduplication (identical blocks stored once) and snapshots (a frozen view of a volume, kept by writing new data to new blocks).

### How far away is the disk? {#nas-latency}

**Problem.** A program makes 5000 dependent random 4 KiB reads. A local SSD read takes 80 µs. A NAS read on 1 Gb/s Ethernet costs a 300 µs round trip, 50 µs of server software, the transfer, and 80 µs on the server's SSD. Compare the read times, and a 4 GiB copy at 3200 MB/s locally with one over the link.

> [!SOLUTION] Show solution
>
> 1. In network speeds G means $10^9$, so the transfer takes
>
>    $$
>    \frac{4096 \times 8}{10^9}\ \text{s} = 32.768\ \mu\text{s}.
>    $$
>
> 2. A NAS read takes $300 + 50 + 32.768 + 80 = 462.768$ µs, about 463 µs, 5.8 times the local read. The 5000 reads take 0.4 s locally and 2.31 s over the NAS.
> 3. 4 GiB is $4 \cdot 2^{30} = 4294967296$ bytes, or 4294.97 MB since drive and network speeds use $1\ \text{MB} = 10^6$ bytes. Locally: $4294.97 / 3200 = 1.34$ s. 1 Gb/s is 125 MB/s, so the NAS copy takes 34.36 s.
> 4. Traps: reading 1 Gb/s as 1 GB/s gives 4.29 s, eight times too fast; dropping the server's SSD read gives 382.768 µs.

Small dependent reads are bound by the round trip, large copies by the link. With a 40 ms cloud round trip, 5000 dependent reads take at least 200 s, so remote storage needs many requests in flight or data kept close. NFS itself is covered in [VFS, NFS and modern file systems](/vfs-nfs-and-modern-file-systems#nfs).

<Quiz id="q6" />

## RAID: many disks, one reliable store {#raid}

A server has 50 disks, each with a **mean time to failure** (MTTF) of 200000 hours, about 23 years. Across 50 disks, one fails on average every $200000 / 50 = 4000$ hours, about 167 days, and without redundancy each failure loses data. **RAID**, a redundant array of independent (originally "inexpensive") disks, uses redundancy for reliability and parallelism for speed.

### Mirroring and mean time to data loss {#mirroring}

**Mirroring** keeps one logical disk on two physical disks, each a full copy. Writes go to both, reads to either. After one disk fails, the other serves while the failed one is replaced and refilled; that window is the **mean time to repair** (MTTR). Data is lost only if the second disk fails within it.

**Problem.** A mirrored pair has MTTF 200000 hours per disk and MTTR 20 hours, with independent failures. What is the **mean time to data loss** (MTTDL)?

> [!SOLUTION] Show solution
>
> 1. With two disks, the first failure comes after $200000 / 2 = 100000$ hours on average.
> 2. The survivor fails within 20 hours with probability about $20 / 200000 = 1/10000$.
> 3. One first failure in 10000 loses data:
>
>    $$
>    \begin{aligned}
>    \text{MTTDL} &\approx 100000 \times 10000\\
>    &= 10^9 \text{ hours},
>    \end{aligned}
>    $$
>
>    about 114000 years.

For $n$ disks where one failure is survivable and a second during repair is fatal,

$$
\text{MTTDL} \approx \frac{\text{MTTF}^2}{n(n-1)\,\text{MTTR}},
$$

which for a mirror is $\text{MTTF}^2 / (2\,\text{MTTR})$.

> [!DEEPER] Going deeper: deriving MTTDL exactly
>
> Let each disk fail at rate $\lambda = 1/\text{MTTF}$ and repairs finish at rate $\mu = 1/\text{MTTR}$. In state 0 all $n$ disks work; in state 1 one is under repair; a second failure loses data. With $T_0$ and $T_1$ the expected times to loss, state 0 leaves at rate $n\lambda$ to state 1, and state 1 leaves at rate $(n-1)\lambda + \mu$, back to state 0 with probability $\mu / ((n-1)\lambda + \mu)$:
>
> $$
> \begin{aligned}
> T_0 &= \frac{1}{n\lambda} + T_1,\\
> T_1 &= \frac{1 + \mu T_0}{(n-1)\lambda + \mu}.
> \end{aligned}
> $$
>
> Solving gives
>
> $$
> T_0 = \frac{(2n-1)\lambda + \mu}{n(n-1)\lambda^2}.
> $$
>
> Since $\mu \gg \lambda$, dropping $(2n-1)\lambda$ leaves the formula above; for the mirror the exact value is about 0.03 percent larger. The real trap is *independent*: disks from one batch wear out together, and a surge or fire destroys both copies, so real arrays lose data far more often.

### Striping, RAID 0 and RAID 1 {#striping}

**Striping** spreads one logical disk across $n$ disks so they work together. **Bit-level striping** sends bit $i$ of each byte to disk $i$: with 8 disks a 512-byte sector becomes 64 bytes per disk, read in parallel at eight times the rate, but one access at a time. **Block-level striping**, the common form, sends block $i$ to disk $(i \bmod n) + 1$; with 4 disks, block 6 goes to disk 3. Small accesses run on different disks at once, raising throughput; large ones use every disk, cutting response time.

- **RAID 0** stripes chunks (the data kept on one disk before moving to the next) with no redundancy: full capacity, and one lost disk damages every file with a chunk on it.
- **RAID 1** mirrors: every write goes to both disks, two reads run at once, one failure is survived, half the capacity is usable.

RAID 2 (bit striping with a Hamming code) is obsolete: drives detect their own bad sectors, so one parity disk suffices. RAID 3 (byte striping with that parity disk) serves one access at a time and gave way to block-level parity.

![Five grids, one column per disk and one row per stripe. RAID 0 on 4 disks: D0 to D11 with no redundancy. RAID 1 on 2 disks: D0, D1, D2 on both. RAID 4 on 4 disks: three data chunks per stripe and P always on disk 4. RAID 5 on 4 disks, left-symmetric: P on disk 4, then 3, 2, 1 and 4 again in stripes 0 to 4, with each stripe's data starting on the disk after P. RAID 6 on 5 disks: P and Q side by side, moving one disk left each stripe, on disks 4 and 5, then 3 and 4, 2 and 3, 1 and 2.](figures/raid-layouts.svg)

*Figure 4. Where data and redundancy go in RAID levels 0, 1, 4, 5 and 6.*

### Parity rebuilds a lost chunk {#parity-rebuild}

RAID 4, 5 and 6 store with each stripe a parity chunk $P$, the XOR of its data chunks. A value XORed with itself is 0, and XORed with 0 is unchanged.

**Problem.** A stripe holds $D_0 = 10110010$, $D_1 = 01101100$, $D_2 = 11000101$. Compute $P$, then rebuild $D_1$ after its disk fails.

> [!SOLUTION] Show solution
>
> 1. A bit of $P$ is 1 when its column has an odd number of 1s; the first column 1, 0, 1 gives 0, and so on: $P = 00011011$.
> 2. $D_0 \oplus D_2 = 01110111$, and $01110111 \oplus 00011011 = 01101100 = D_1$.
> 3. $D_0 \oplus D_2 \oplus P$ contains $D_0$ and $D_2$ twice each, which cancel, leaving $D_1$.

One parity chunk rebuilds any one lost chunk because the controller knows which disk failed. It cannot locate an unknown bad chunk: rebuilding an erasure is easier than correcting an error.

### RAID 4 and the small-write penalty {#small-write}

**RAID 4** adds one dedicated parity disk, as in Figure 4. Three quarters of the raw capacity holds data and any one disk can be rebuilt, but every write changes some $P$, so the parity disk becomes the bottleneck.

**Problem.** In the stripe above, $D_1$ is overwritten with 11101000. Which I/Os happen, and what is the new $P$?

> [!SOLUTION] Show solution
>
> 1. Read the old $D_1$ (01101100) and the old $P$ (00011011).
> 2. XORing the old $D_1$ out of $P$ and the new one in:
>
>    $$
>    \begin{aligned}
>    P' &= P \oplus D_1 \oplus D_1'\\
>    &= 10011111.
>    \end{aligned}
>    $$
>
> 3. Write $D_1'$ and $P'$. The other data disks are untouched, and $D_0 \oplus D_1' \oplus D_2$ is also 10011111.
> 4. That is 2 reads and 2 writes, the **small-write penalty** of 4 I/Os. Counting only 2 writes is the usual slip.

A write that fills a whole stripe needs no reads, since $P$ comes from the new data alone.

```c title="raid.c"
#include <stdio.h>

static void show(const char *label, unsigned v)
{
    printf("%-14s", label);
    for (int i = 7; i >= 0; i--)
        putchar('0' + ((v >> i) & 1));
    putchar('\n');
}

int main(void)
{
    unsigned d0 = 0xB2, d1 = 0x6C, d2 = 0xC5;  /* 10110010 01101100 11000101 */
    unsigned p = d0 ^ d1 ^ d2;
    show("parity P", p);
    show("rebuilt D1", d0 ^ d2 ^ p);         /* the disk holding D1 failed */

    unsigned new1 = 0xE8;                    /* new D1 = 11101000 */
    unsigned newp = p ^ d1 ^ new1;           /* uses old D1 and old P only */
    show("new P", newp);
    show("full XOR", d0 ^ new1 ^ d2);        /* the same value, for checking */
    return 0;
}
```

```text output-of="raid.c"
parity P      00011011
rebuilt D1    01101100
new P         10011111
full XOR      10011111
```

### RAID 5 {#raid5}

**RAID 5** rotates $P$ across the disks, so writes spread out: in Figure 4, $P$ sits on disk 4, then 3, 2, 1, and each stripe's data starts on the disk after $P$, Linux md's default *left-symmetric* layout. Capacity is $n - 1$ disks, one failure is survived, and a small write still costs 4 I/Os. While a disk is failed, its chunks are computed on each read by XOR of the others, and its replacement is rebuilt by reading every other disk in full.

**Problem.** Five disks with MTTF 200000 hours form a RAID 5 with MTTR 20 hours. Find the MTTDL and compare it with the mirror.

> [!SOLUTION] Show solution
>
> 1. The first failure comes after $200000 / 5 = 40000$ hours.
> 2. One of the other 4 fails within 20 hours with probability about $4 \times 20 / 200000 = 1/2500$.
> 3. So
>
>    $$
>    \begin{aligned}
>    \text{MTTDL} &\approx 40000 \times 2500\\
>    &= 10^8 \text{ hours},
>    \end{aligned}
>    $$
>
>    about 11400 years, ten times less than the mirror, in return for 4 data disks out of 5.
> 4. The 20 hours: rebuilding 8 TB at 110 MB/s takes $8 \times 10^{12} / (110 \times 10^6) \approx 72700$ s. Bigger disks mean longer repairs and a smaller MTTDL.

> [!DEEPER] Going deeper: unreadable sectors during a rebuild
>
> Data sheets often promise at most one unrecoverable read error per $10^{14}$ bits. Rebuilding one disk of a five-disk RAID 5 of 8 TB disks reads $4 \times 8 \times 10^{12} \times 8 = 2.56 \times 10^{14}$ bits, so about 2.56 errors are expected at that rate, and the chance of none is about $e^{-2.56} \approx 0.077$. With no redundancy left, such an error loses its stripe. Real drives usually beat the bound, but this is why large disks moved to RAID 6.

<Quiz id="q7" />

### RAID 6: P and Q {#raid6}

**RAID 6** keeps two redundant chunks per stripe, $P$ and $Q$, rotating as in Figure 4, and survives any two failures. $Q$ cannot be a second plain XOR, which would repeat the same equation; it weights the chunks differently.

With ordinary numbers: a stripe holds 5, 3 and 4, $P$ is their sum, 12, and $Q$ uses weights 1, 2 and 4, so $Q = 5 + 2 \cdot 3 + 4 \cdot 4 = 27$. If the chunks 5 and 4 are lost, call them $x$ and $y$. Then $P$ gives $x + y = 9$ and $Q$ gives $x + 4y = 21$; subtracting, $3y = 12$, so $y = 4$ and $x = 5$. Two different equations solve two unknowns.

Real RAID 6 does this on bytes, with XOR for addition and Galois-field multiplication for the weights, so results stay one byte: a **Reed–Solomon code**. Capacity is $n - 2$ disks, and a small write reads and writes $D$, $P$ and $Q$, 6 I/Os. Very large arrays place disks in a grid with $P$ and $Q$ for each row and column (**multidimensional RAID 6**), so a disk can be rebuilt from its row or its column.

### Nested RAID: 0+1 versus 1+0 {#nested}

Mirroring and striping combine in two orders, each with four disks and two copies of every chunk.

- **RAID 0+1** stripes, then mirrors: disks 1 and 2 form stripe set X, and disks 3 and 4 form stripe set Y, a copy of X.
- **RAID 1+0** (RAID 10) mirrors, then stripes: disks 1 and 3 form one mirror pair, disks 2 and 4 another, and chunks are striped across the pairs.

Either way, disks 1 and 3 hold chunks 0, 2, 4 and disks 2 and 4 hold 1, 3, 5. The grouping decides what a failure disables: in 0+1 a failed disk takes its whole stripe set offline, in 1+0 only itself.

![Both panels hold chunks 0, 2, 4 on disks 1 and 3 and chunks 1, 3, 5 on disks 2 and 4. Left, RAID 0+1: stripe set X is disks 1 and 2, stripe set Y is disks 3 and 4. Disks 1 and 4 fail, both sets go offline, and the data is lost. Right, RAID 1+0: mirror pair A is disks 1 and 3, pair B is disks 2 and 4. Disks 1 and 4 fail, each pair keeps one disk, and the data survives. RAID 0+1 survives 2 of the 6 double failures, RAID 1+0 survives 4.](figures/nested-raid.svg)

*Figure 5. The same chunks on the same disks, grouped two ways, when disks 1 and 4 fail.*

The program below counts the double failures each survives.

```c title="nested.c"
#include <stdio.h>

/* Disks 0..n-1, h = n/2.
   RAID 1+0: mirror pairs (i, i+h), and data is striped across the pairs.
   RAID 0+1: stripe set X = disks 0..h-1, stripe set Y = disks h..n-1,
   and Y mirrors X. A failed disk takes its whole stripe set offline. */
int main(void)
{
    for (int n = 4; n <= 8; n += 4) {
        int h = n / 2, pairs = 0, ok10 = 0, ok01 = 0;
        for (int a = 0; a < n; a++)
            for (int b = a + 1; b < n; b++) {
                pairs++;
                if (b != a + h)             /* not both copies of a pair */
                    ok10++;
                if ((a < h) == (b < h))     /* both in the same stripe set */
                    ok01++;
            }
        printf("%d disks: %2d double failures, 1+0 survives %2d, 0+1 survives %2d\n",
               n, pairs, ok10, ok01);
    }
    return 0;
}
```

```text output-of="nested.c"
4 disks:  6 double failures, 1+0 survives  4, 0+1 survives  2
8 disks: 28 double failures, 1+0 survives 24, 0+1 survives 12
```

RAID 0+1 survives only when both failures hit one stripe set; RAID 1+0 survives unless a whole pair is lost. The classic trap is disks 1 and 4: disks 2 and 3 still hold every chunk, yet 0+1 has already taken both stripe sets offline. RAID 1+0 is the arrangement usually built.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [RAID levels: where each chunk goes](proses:topic/raid-layout) finds any chunk's disk.
> - [Parity bit by bit, and the small write](proses:topic/raid-write) counts a write's I/Os.
> - [A disk fails: degraded reads and the rebuild](proses:topic/raid-rebuild) rebuilds failed disks.
> - [RAID 10: mirrors striped](proses:setup/storage/12) loses two disks and rebuilds them.

## Choosing a level, and what RAID cannot fix {#choosing}

For $n$ disks:

| Level | Capacity | Failures survived | Small write | Typical use |
|:--|:--|:--|:--|:--|
| 0 | $n$ | 0 | 1 write | speed, expendable data |
| 1, 1+0 | $n/2$ | at least 1 | 2 writes | databases, heavy writes |
| 5 | $n - 1$ | 1 | 4 I/Os | large, mostly read data |
| 6 | $n - 2$ | any 2 | 6 I/Os | large disks, long rebuilds |

RAID 1 rebuilds by copying one disk, RAID 5 by reading all the others, and a hot spare lets a rebuild start at once.

RAID protects against disk failure only. If a bug, a stray pointer or a faulty controller writes wrong data, RAID mirrors it or computes parity over it. A power cut in the middle of a write can leave the copies, or data and parity, disagreeing: the **write hole**. The remedies are writing one copy before the other, or staging writes in **nonvolatile RAM**, a battery-backed cache that survives power loss. A RAID volume also has a fixed size.

ZFS works from the file-system side. Each block pointer holds the block's address and a checksum of its contents, and pointer blocks are checksummed by their own parents up to the root. On a read, ZFS recomputes the checksum; if a faulty controller wrote wrong bytes, the checksums differ, and on a mirror ZFS returns the copy that matches and rewrites the bad one. The checksum lives in the parent because a misdirected or lost write leaves a block that still matches a checksum stored inside itself, while the parent knows what the block should contain. ZFS also pools all disks, and file systems take and return space from the pool; more in [VFS, NFS and modern file systems](/vfs-nfs-and-modern-file-systems#zfs-checksums).

At cloud scale, billions of objects on thousands of servers outgrow a file-system tree. **Object storage** keeps data under an object ID: store an object, get its ID, read it back by ID. Redundancy comes from copies on separate servers, and capacity grows by adding servers (**horizontal scaling**), as in HDFS, Ceph and Amazon S3. When the ID is computed from the object's contents, usually as a hash, the store is called content-addressable: identical objects get the same ID and are kept once.

More numericals on disks, swap and [RAID](/storage-and-io-practice#raid) are in [storage and I/O practice](/storage-and-io-practice); [I/O ports, interrupts and DMA](/io-hardware-interrupts-and-dma) goes beneath the drive.

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, *Operating System Concepts*, mass-storage chapter.
- D. A. Patterson, G. Gibson and R. H. Katz, "A Case for Redundant Arrays of Inexpensive Disks (RAID)", SIGMOD 1988.
- R. W. Hamming, "Error Detecting and Error Correcting Codes", *Bell System Technical Journal* 29(2), 1950.
- Linux kernel documentation and sources; the UEFI specification for GPT.
