---
title: "Interconnection Standards: PCI, PCI Express, SCSI and SATA"
slug: "interconnection-standards"
date: "2026-12-13"
updated: "2026-12-13"
description: "How the standard interconnects of a computer move data: the shared PCI bus and its configuration scheme, SCSI, SATA and SAS for disks, FireWire, and the serial point-to-point links of PCI Express, with bandwidth worked out per lane and checked on a real machine."
tags: [computer-architecture, io, pci, pci-express, pcie, scsi, sata, sas, firewire, nvme, bus-timing, bandwidth]
series: "coa"
series_order: 45
teaches: [pci-bus-transactions, pci-configuration, pcie-lanes-and-bandwidth, scsi, sata-sas, firewire, real-machine-pci-tree]
mentions: [usb-tree-and-addressing, isochronous-traffic, differential-signalling, bus-master-slave, centralized-vs-distributed-arbitration, synchronous-bus-timing, memory-mapped-vs-port-mapped-io, dma-cycle-stealing-burst, interrupts, disk-controller-and-buffer, nvme, 8b10b-encoding, link-training]
prerequisites: [bus-structure-and-operation, arbitration-and-interrupts, serial-interfaces-and-usb]
merged_from: []
---

A disk controller, a network card and a graphics card are built by different companies, yet each plugs into machines whose processors it has never seen. That works because each follows an interconnection standard. The [previous chapter](/serial-interfaces-and-usb) covered serial interfaces and USB. This chapter covers the other standards in common use: FireWire, PCI, SCSI, SATA, SAS and PCI Express.

The chapter follows the history. It starts with PCI, a shared parallel bus with a clock, studies one of its transfers cycle by cycle, and shows how software finds the devices on it at power-on. It then looks at SCSI and SATA, the standards for disks, and ends with PCI Express, where each device has its own serial link. A real desktop machine shows both trees, the PCI devices and the USB devices, and the speed of one of its links.

**Prerequisites:** [bus structure and operation](/bus-structure-and-operation) for masters, slaves and synchronous bus timing, [arbitration and interrupts](/arbitration-and-interrupts) for who gets the bus, and [serial interfaces and USB](/serial-interfaces-and-usb) for serial links and the USB tree. Rates are in powers of ten: 1 MB/s is $10^6$ bytes per second and 1 Gb/s is $10^9$ bits per second.

## What a standard fixes {#what-a-standard-fixes}

A standard fixes three things: the connector, the signals on its pins, and the rules for a transfer. A device that follows them works with any processor whose machine provides the same connector, because the processor-specific part stays inside the bridge or host controller.

[USB](/serial-interfaces-and-usb#usb-tree), from the previous chapter, is the first example. It builds a tree of serial point-to-point links from a host through hubs. The host polls every device, gives each one a 7-bit address, and sends a Start of Frame packet every millisecond. Two words from that chapter come back here.

- **[Isochronous](/serial-interfaces-and-usb#isochronous)** traffic arrives at regular intervals, like the samples from a microphone. Late data is useless, so the link reserves time for it in every frame.
- A **[differential](/serial-interfaces-and-usb#differential)** link sends each bit on two wires as opposite voltages. The receiver reads the difference, so noise that hits both wires equally cancels.

The six standards of this chapter span more than thirty years, and they show one trend. Early standards were **parallel shared buses**: many wires, one clock, every device on the same wires. Later standards are **serial point-to-point links**: a few differential pairs, each joining exactly two devices. Serial links won because they are cheaper and faster. A parallel bus is limited by [skew](/bus-structure-and-operation#skew), since the bits of one word travel on different wires and arrive at slightly different times, and every device on a shared bus adds [capacitance and reflections](/bus-structure-and-operation#electrical). A serial link has no skew between the bits of one lane, and its receiver recovers the clock from the data itself.

## FireWire {#firewire}

FireWire was developed by Apple and standardized as IEEE 1394. Like USB it uses differential, point-to-point serial links, but the devices are connected differently.

- **A daisy chain.** The computer connects to a camcorder, the camcorder to a disk, and the disk to a display. Each device repeats what it receives to the next. USB instead fans out from the host through hubs.
- **Isochronous mode tuned for audio and video.** Camcorders and audio interfaces carried FireWire ports for this reason.
- **Peer to peer.** A camcorder can send video straight to the display with no host in between. On USB, every transfer goes through the host.
- **Connectors and power.** The common connector has 6 pins: two twisted pairs for data, one for power and one for ground. The faster 1394b versions use a 9-pin connector. A FireWire port supplies more power than a USB 2.0 port.

The textbook gives rates from 400 Mb/s up to 3.6 Gb/s. The fastest mode actually defined, S3200, runs at about 3.2 Gb/s, and most products ran at 400 or 800 Mb/s. FireWire is rare today: USB took over the cheap end and Thunderbolt the fast end.

> [!DEEPER] Going deeper: how FireWire organizes a bus
>
> - **Addresses.** FireWire uses 64-bit addresses: 10 bits select one of up to 1023 buses, 6 bits select one of up to 63 nodes on a bus, and 48 bits address memory or registers inside the node. A transfer is a read or write to such an address, which is why FireWire behaves more like a bus than like USB's packet pipes.
> - **Topology.** A node may have several ports, so the chain can branch into a tree, but it must contain no loop. After every plug or unplug the bus resets, the nodes elect a root and each node announces itself.
> - **Isochronous cycles.** The root sends a cycle-start packet every 125 µs, 8000 times a second. Isochronous channels transmit first in each cycle, and the rest of the cycle is left for asynchronous transfers.
> - **A security lesson.** Peer-to-peer access with 64-bit addresses means that a device may read and write the host's memory directly. A malicious FireWire device could therefore read a locked machine's memory. Thunderbolt and PCI Express devices raise the same issue, and an I/O memory-management unit that limits which addresses each device may reach is the defense.

<Quiz id="q1" />

## The PCI bus {#pci-bus}

PCI, the Peripheral Component Interconnect, is a parallel bus introduced by Intel in the early 1990s. For about fifteen years it was the main expansion bus of personal computers, and its configuration scheme still runs every PC today.

![The processor connects over the processor bus to the PCI bridge. The bridge also has a port to main memory and one for graphics. Below the bridge runs the shared PCI bus, and three interfaces hang from it: a SATA, SAS or SCSI controller with disks behind it, an Ethernet interface and a USB interface.](figures/pci-system.svg)

*Figure 1. A PCI system. The bridge joins the processor bus, memory and the shared PCI bus.*

The processor bus connects the processor to the **PCI bridge**. The bridge has a port for main memory and often one for graphics. Below it runs the PCI bus, shared by the interfaces plugged into it: a disk controller for SATA, SAS or SCSI, an Ethernet interface and a USB host controller.

The bridge passes commands, responses and data between the two buses. When the processor writes to a device register, the bridge turns the processor-bus write into a PCI write. When a disk controller moves a block into memory by DMA, it becomes the master of the PCI bus and the bridge forwards its writes to memory. Each device register is given an address in the processor's address space, so the processor reaches devices with ordinary loads and stores, as in [memory-mapped I/O](/memory-and-io-around-the-processor#mmio-vs-pmio).

### Signals, commands and address spaces {#pci-signals}

The table lists the main PCI signals. A `#` after a name means that the signal is asserted when its wire is at the low voltage.

| Signal | Lines | Purpose |
|:--|:--|:--|
| CLK | 1 | Bus clock, 33 or 66 MHz |
| FRAME# | 1 | Held asserted while a transaction runs |
| AD | 32 | Address, then data (multiplexed) |
| C/BE# | 4 | Command, then byte enables |
| IRDY# | 1 | Initiator ready |
| TRDY# | 1 | Target ready |
| DEVSEL# | 1 | Target has recognized its address |
| IDSEL | 1 | Chip select during configuration |

The bus master is called the **initiator**, and the device it addresses is the **target**. The C/BE# lines carry the command during the address cycle. During each data cycle they become **byte enables**: each of the 4 lines says whether one byte of the 32-bit word takes part in the transfer, so a single byte can be written without disturbing its neighbours.

PCI has **three address spaces**: memory, I/O and configuration. The 4-bit command names the space and the direction, for example memory read, memory write, I/O read or configuration read. The configuration space is the subject of [a later section](#pci-configuration).

The 32 AD lines carry the address first and then the data. This multiplexing saves 32 pins on every chip and connector. It costs one cycle per transaction, but PCI recovers that cost with **bursts**: the target stores the address, then increments it for every word that follows, so a transaction can move many words after a single address. In PCI, a single-word transfer is simply a burst of length 1.

The bus is shared, so a device must win it before it can be an initiator. Each device has a request and a grant line to a **central arbiter**, usually in the bridge, as in the [arbitration chapter](/arbitration-and-interrupts#bus-masters). The arbiter can grant the bus to the next master while the current transaction is still running, so no cycles are spent on arbitration.

### A read burst, cycle by cycle {#pci-read}

Figure 2 shows a read of four words from memory. As on any [synchronous bus](/bus-structure-and-operation#sync-bus), all signals change shortly after a rising clock edge and are sampled at the next rising edge. A word moves at the edge that ends any cycle in which both IRDY# and TRDY# are asserted.

![Seven clock cycles, numbered 1 to 7. Cycle 1: FRAME# goes low, AD carries the address and C/BE# the command. Cycle 2 is the turnaround: AD is undriven, IRDY# and DEVSEL# go low and C/BE# shows byte enables. In cycles 3, 4, 5 and 6 TRDY# is low and AD carries words 1 to 4; each word moves at the rising edge that ends its cycle, marked in red. FRAME# goes high in cycle 6, the last data phase, while IRDY# stays low. In cycle 7 IRDY#, TRDY# and DEVSEL# go high and AD is released.](figures/pci-read.svg)

*Figure 2. A PCI read of four words. Words move at the red edges, one per cycle once the data starts.*

1. **Cycle 1, address.** The initiator asserts FRAME#, puts the address on AD and the memory-read command on C/BE#.
2. **Cycle 2, turnaround.** The initiator stops driving AD and the target starts. One cycle is left empty so that the two never drive the AD lines at the same time. The initiator asserts IRDY# to say that it can accept data. The target recognizes its address and asserts DEVSEL#. C/BE# now carries byte enables.
3. **Cycle 3.** The target asserts TRDY# and puts word 1 on AD.
4. **Cycles 4 and 5.** Words 2 and 3 follow, one per cycle.
5. **Cycle 6.** The initiator removes FRAME# while IRDY# stays asserted. FRAME# released with IRDY# asserted marks the **last data phase**, so the target knows that word 4 is the final word.
6. **Cycle 7.** IRDY#, TRDY# and DEVSEL# are released, and the bus is free.

Either side can pause a burst. A target that needs more time removes TRDY# for a cycle or more, and an initiator that cannot take the next word removes IRDY#. Each such **wait state** adds one cycle.

> [!DEEPER] Going deeper: writes, retries and wider buses
>
> - **A write needs no turnaround.** The initiator drives both the address and the data, so the first word follows the address in the next cycle. An $n$-word write takes $n + 1$ cycles where a read takes $n + 2$.
> - **Stopping early.** A target that cannot continue asserts a STOP# line. With no data moved this is a **retry**, which tells the initiator to repeat the whole transaction later. A slow device uses it to free the bus while it fetches the data.
> - **Wider and faster.** 64-bit PCI adds 32 more AD lines and 4 more byte enables, and the 66 MHz version doubles the clock. The standard clocks are really $33\tfrac{1}{3}$ and $66\tfrac{2}{3}$ MHz, which is why datasheets quote 133 MB/s for 32-bit PCI and 533 MB/s for 64-bit PCI at 66 MHz. This chapter follows the textbook's round figures of 33 MHz and 132 MB/s.
> - **Back-to-back bursts.** Two transactions by different initiators are separated by an idle cycle, so a stream of 16-word reads takes $16 + 3$ cycles per burst and gives 111.2 MB/s, a little less than the single burst computed below.

### What a burst buys {#burst-rate}

**Problem.** A 32-bit PCI bus runs at 33 MHz, and a read of $n$ words takes $n + 2$ cycles: one for the address, one for the turnaround and $n$ for the data. Find the transfer rate for $n = 1$, 4 and 16.

One cycle lasts $1/(33\text{ MHz}) = 30.3$ ns. Each data cycle moves 4 bytes, so the **peak rate**, with no address or turnaround at all, is

$$
4 \text{ bytes} \times 33 \times 10^6 \text{ s}^{-1} = 132 \text{ MB/s}.
$$

A burst moves $4n$ bytes in $n + 2$ cycles, so its rate is

$$
\text{rate} = \frac{4n \text{ bytes}}{(n+2) \times 30.3 \text{ ns}}.
$$

- **$n = 1$:** 4 bytes in 3 cycles, 90.9 ns, gives 44.0 MB/s, a third of the peak.
- **$n = 4$:** 16 bytes in 6 cycles gives 88.0 MB/s, twice the single-word rate.
- **$n = 16$:** 64 bytes in 18 cycles gives 117.3 MB/s, about 89% of the peak.

The two extra cycles are paid once per burst, so a longer burst spreads them over more words. The fraction of the peak is exactly $n/(n+2)$. This is why PCI favours bursts and why devices move whole cache blocks at a time. The program below tabulates the rates and adds $n = 64$.

```c title="burst.c"
#include <stdio.h>

/* A PCI read burst of n words: 1 address cycle,
   1 turnaround cycle, then n data cycles. */
int main(void)
{
    const double f = 33e6;   /* bus clock in Hz */
    const int width = 4;     /* bytes per data cycle */
    const int n[] = {1, 4, 16, 64};

    printf("cycle %.1f ns, peak %.0f MB/s\n",
           1e9 / f, width * f / 1e6);
    printf("words cycles bytes   MB/s  %%peak\n");
    for (int i = 0; i < 4; i++) {
        int cycles = n[i] + 2;
        double t = cycles / f;               /* s */
        double rate = width * n[i] / t / 1e6;
        printf("%5d %6d %5d %6.1f %6.1f\n", n[i], cycles,
               width * n[i], rate, 100.0 * n[i] / cycles);
    }
    return 0;
}
```

```text output-of="burst.c"
cycle 30.3 ns, peak 132 MB/s
words cycles bytes   MB/s  %peak
    1      3     4   44.0   33.3
    4      6    16   88.0   66.7
   16     18    64  117.3   88.9
   64     66   256  128.0   97.0
```

![Four horizontal bars on one scale, with a dashed line at the 132 MB/s peak. One word gives 44.0 MB/s, 33 percent of the peak; 4 words give 88.0 MB/s, 67 percent; 16 words give 117.3 MB/s, 89 percent; 64 words give 128.0 MB/s, 97 percent.](figures/burst-rate.svg)

*Figure 3. The rate of one read burst approaches the 132 MB/s peak as the burst grows.*

**Problem.** A 32-bit PCI bus runs at 66 MHz. How long does a read burst of 8 words take, and what rate does it achieve?

> [!SOLUTION] Show solution
>
> 1. One cycle at 66 MHz lasts
>
>    $$
>    \frac{1}{66 \times 10^6 \text{ s}^{-1}} = 15.15 \text{ ns}.
>    $$
>
> 2. Eight words need $8 + 2 = 10$ cycles, so the burst takes
>
>    $$
>    10 \times 15.15 \text{ ns} = 151.5 \text{ ns}.
>    $$
>
> 3. The burst moves $8 \times 4 = 32$ bytes, so the rate is
>
>    $$
>    \frac{32 \text{ bytes}}{151.5 \text{ ns}} = 211.2 \text{ MB/s}.
>    $$
>
> 4. The peak at 66 MHz is $4 \times 66 = 264$ MB/s, and $8/10$ of it is the same 211.2 MB/s, 80% of the peak.

<Quiz id="q2" />

## Configuration: finding the devices at power-on {#pci-configuration}

When the machine is switched on, no PCI device has an address yet. Software must find out which slots hold devices, what each device is, and which address ranges it needs, and then assign them. PCI makes this possible without jumpers or switches.

Every PCI interface has a small **configuration ROM**. It states what the device is (a vendor number, a device number and a class such as "mass-storage controller") and which options it has, including how much address space it needs. These ROMs live in the configuration address space. Most of the configuration space is read-only, hence the name ROM, but it also holds registers that software writes.

The trick is in how a slot is selected before it has an address. A bus can have up to 21 connectors, and the IDSEL pin of each connector is wired to a different one of the address lines AD11 to AD31. To reach one slot, software issues a configuration command whose address has that slot's line at 1 and the other 20 lines at 0. Only the device whose IDSEL is high responds. The low lines AD0 to AD10 select a location inside its ROM.

**Example.** A slot's IDSEL is wired to AD16, and software wants ROM location 8. Bit 16 is 1 for the slot, and location 8 sets bit 3:

$$
\begin{aligned}
\text{address} &= 2^{16} + 8\\
&= \texttt{0x00010008}.
\end{aligned}
$$

If no device sits in the slot, nobody asserts DEVSEL#, the bridge ends the transaction itself, and the read returns all ones. A vendor number of 0xFFFF therefore means an empty slot, since no vendor is given that number. The program below scans a toy bus with devices at AD16 and AD20 this way.

```c title="config.c"
#include <stdio.h>

/* Configuration address: the slot's IDSEL line (one of
   AD11..AD31) is 1, and AD0..AD10 pick a ROM location. */
static unsigned long cfg_addr(int idsel, int loc)
{
    return (1UL << idsel) | (unsigned long)loc;
}

/* A toy bus: the vendor ID each slot returns.
   0xFFFF means that nobody answered. */
static unsigned vendor_at(int idsel)
{
    if (idsel == 16) return 0x8086;
    if (idsel == 20) return 0x10DE;
    return 0xFFFF;
}

int main(void)
{
    for (int line = 11; line <= 31; line++)
        if (vendor_at(line) != 0xFFFF)
            printf("AD%d: vendor 0x%04X, location 8 at 0x%08lX\n",
                   line, vendor_at(line), cfg_addr(line, 8));
    return 0;
}
```

```text output-of="config.c"
AD16: vendor 0x8086, location 8 at 0x00010008
AD20: vendor 0x10DE, location 8 at 0x00100008
```

When a device answers, software reads its ROM, picks an address range for each region it needs, writes the start of that range into one of the device's configuration registers, and sets enable bits in its command register (memory or I/O decoding, and bus mastering for DMA). From then on the device responds to ordinary memory or I/O addresses. Drivers return to configuration space mainly to set up interrupts, power management and error reporting. Operating systems run this scan at boot and when a device is hot-plugged.

> [!DEEPER] Going deeper: the real layout of a configuration address
>
> The textbook model, AD0 to AD10 as a location in the ROM, is a simplification of the real PCI format. In a configuration cycle that reaches a slot, AD1 and AD0 are 00, AD7 to AD2 give a register number (64 registers of 4 bytes, 256 bytes in all), and AD10 to AD8 give a **function number**, because one card can hold up to 8 functions, such as a graphics processor and its audio controller. Location 8 of the example is register 2 of function 0, which holds the device's revision and class code.
>
> Software names a device by **bus, device and function** with 8, 5 and 3 bits. The bridge turns the device number into the right IDSEL line, so programs never form the one-hot address themselves. x86 processors reach configuration space through two I/O ports, or through a memory window in which PCI Express gives every function 4096 bytes.
>
> **How much space a device needs.** Each region a device wants is described by a **base address register** (BAR). Software writes all ones to the BAR and reads it back; the device keeps the low bits zero for the size of its region. A readback of 0xFFFFF000 (ignoring the 4 low flag bits) means a 4096-byte region, so software chooses an aligned 4096-byte range and writes its start into the BAR.

<Quiz id="q3" />

<Quiz id="q4" />

### The tree on a real machine {#real-tree}

A Linux machine shows the result of the configuration scan with `lspci`. Each device is named by bus, device and function in hexadecimal, so 01.1 is device 1, function 1 on bus 0.

A modern machine has PCI Express links, which the [PCI Express section](#pcie) describes. For now it is enough that a **root port** is a PCI Express port inside the processor or its support chip, and that each root port leads to a new bus number with one device behind it. Software sees each link as a PCI bridge with a bus behind it, so the scan finds the whole machine as one tree.

> [!REALRUN] On a real machine
>
> On a desktop with an Intel Raptor Lake processor, the PCI tree (with small controllers and empty ports filtered out) and the USB tree look like this:
>
> ```text
> $ lspci -tv | grep -vE 'I2C|SRAM|HECI|SMBus|SPI|LPC|--$' | cut -c1-64
> -[0000:00]-+-00.0  Intel Corporation Raptor Lake-S Host Bridge/D
>            +-01.0-[01]--+-00.0  NVIDIA Corporation GA102 [GeForc
>            |            \-00.1  NVIDIA Corporation GA102 High De
>            +-01.1-[02]----00.0  Kingston Technology Company, Inc
>            +-02.0  Intel Corporation Raptor Lake-S GT1 [UHD Grap
>            +-14.0  Intel Corporation Raptor Lake USB 3.2 Gen 2x2
>            +-14.3  Intel Corporation 700 Series Chipset CNVi WiF
>            +-17.0  Intel Corporation Raptor Lake SATA AHCI Contr
>            +-1b.4-[04]----00.0  ADATA Technology Co., Ltd. XPG G
>            +-1c.2-[06]----00.0  Intel Corporation Device 15fd
>            +-1c.4-[07]--+-00.0  NVIDIA Corporation GA106 [GeForc
>            |            \-00.1  NVIDIA Corporation GA106 High De
>            +-1d.4-[09]----00.0  Phison Electronics Corporation E
>            +-1f.3  Intel Corporation Raptor Lake High Definition
> $ lsusb -t | grep -v 'If [1-9]' | sed -E 's/, Driver=[^,]*//'
> /:  Bus 001.Port 001: Dev 001, Class=root_hub, 480M
>     |__ Port 004: Dev 002, If 0, Class=Human Interface Device, 1.5M
>     |__ Port 008: Dev 003, If 0, Class=Hub, 480M
>     |__ Port 009: Dev 004, If 0, Class=Vendor Specific Class, 480M
>     |__ Port 012: Dev 005, If 0, Class=Hub, 480M
>         |__ Port 003: Dev 010, If 0, Class=Communications, 12M
>         |__ Port 004: Dev 009, If 0, Class=Human Interface Device, 12M
>     |__ Port 013: Dev 006, If 0, Class=Human Interface Device, 12M
>     |__ Port 014: Dev 008, If 0, Class=Wireless, 12M
> /:  Bus 002.Port 001: Dev 001, Class=root_hub, 20000M/x2
>     |__ Port 006: Dev 002, If 0, Class=Hub, 5000M
> ```
>
> - The graphics card behind root port 01.0 has two functions on bus 01: 00.0 is the graphics processor and 00.1 its audio controller.
> - Root port 01.1 leads to bus 02, which holds only a Kingston NVMe SSD. The ADATA and Phison SSDs sit alone on buses 04 and 09 in the same way, so every SSD has a link of its own.
> - 14.0 is the USB controller and 17.0 the SATA controller. Both are inside the **chipset**, the support chip next to the processor that holds most I/O controllers.
> - Both USB root hubs belong to controller 14.0. The last column is the speed, and all four [USB speeds](/serial-interfaces-and-usb#usb) from the previous chapter appear: 1.5M (low), 12M (full), 480M (high) and 5000M (SuperSpeed). The hub on port 012 has two devices below it, a second level of the tree. The 20000M/x2 on bus 002 is USB 3.2 with two lanes of 10 Gb/s, newer than the textbook.
>
> PCI Express kept PCI's configuration scheme unchanged, and the kernel found this whole tree with the configuration scan described above.

## SCSI {#scsi}

SCSI, the Small Computer System Interface, is an ANSI standard bus that suited disks well. The original SCSI used a 50-wire cable and moved 8 bits in parallel at 5 MB/s. A single-ended cable could be up to 6 m long, and a differential one up to 25 m. SCSI-2 and SCSI-3 transfer 8 or 16 bits in parallel with clocks up to 80 MHz, and the fastest parallel version, Ultra-320, moved 16 bits on both edges of its 80 MHz clock for 320 MB/s.

SCSI devices are not in the processor's address space. A **SCSI controller**, itself a device on the PCI bus, connects the SCSI bus to the rest of the machine. The processor talks only to that controller. It builds a command packet in memory (for example "read 2 sectors starting at block 5000") and tells the controller where to find it. The controller sends the command over the SCSI bus and later moves the data into memory by DMA. As on PCI, the device that starts a transfer is the **initiator** and the device that carries it out is the **target**.

The messages on a SCSI bus are therefore high level. A command names blocks on a disk and contains no memory addresses, and the disk's own controller decides how to carry it out.

### Reading two sectors {#scsi-read}

Suppose the processor asks for two sectors that are not next to each other on the disk. Figure 4 follows the exchange on the SCSI bus.

![A sequence diagram with the initiator, the SCSI controller, on the left and the target, the disk controller, on the right, time running downward. 1: the initiator wins arbitration. 2: it selects the target and sends a Read command. 3: the target sends a disconnect message, and the bus is free while the target seeks and reads sector 1. 4: the target wins the bus, reselects the initiator, sends sector 1 and disconnects; the bus is free again while it seeks and reads sector 2. 5: it reselects the initiator and sends sector 2. 6: the initiator has stored the data in memory by DMA and interrupts the processor.](figures/scsi-read.svg)

*Figure 4. A SCSI read of two separate sectors. The bus is free while the disk seeks.*

1. The SCSI controller, as initiator, competes for the bus and wins the arbitration.
2. It selects the disk controller as target and sends it the Read command.
3. The disk must [seek](/protection-and-secondary-storage#access-time) first, which takes milliseconds. The target sends a message that suspends the connection and releases the bus. While the disk seeks, the bus is free for other devices.
4. When sector 1 is in the disk controller's [buffer](/protection-and-secondary-storage#data-buffer), the target competes for the bus, wins it, reselects the initiator, sends the sector and suspends the connection again.
5. The same happens for sector 2, with the bus free during the second seek. After the last sector the connection ends.
6. As the data arrives, the SCSI controller stores it in main memory by [DMA](/memory-and-io-around-the-processor#dma), and at the end it interrupts the processor.

The suspend-and-reselect steps are the point of the design. A seek lasts milliseconds, far longer than sending a command or a sector over the bus, so a bus held by one disk during seeks would sit idle most of the time. With SCSI, several disks can seek at once while the bus carries data for whichever disk is ready.

> [!DEEPER] Going deeper: arbitration, phases and the command set
>
> - **Distributed arbitration.** Each device has an ID, 0 to 7 on an 8-bit bus or 0 to 15 on a 16-bit one. To compete, a device puts its ID on its own data line, and the winner is decided with no central arbiter. This is the distributed scheme from the [arbitration chapter](/arbitration-and-interrupts#distributed). On an 8-bit bus the highest ID wins. On a 16-bit bus the order is 7 down to 0 and then 15 down to 8, so ID 7, which the controller usually takes, stays the highest priority and ID 8 is the lowest.
> - **Phases.** A connection moves through fixed bus phases: arbitration, selection or reselection, command, data, status and message. Once selected, the target decides which phase comes next.
> - **Command queuing.** A disk may accept several tagged commands and execute them in the order that minimizes head movement.
> - **The command set outlived the bus.** The SCSI command blocks, such as a 10-byte READ with a 32-bit block number, are still sent today by SAS disks, USB storage, iSCSI over a network and Fibre Channel.

<Quiz id="q5" />

## ATA, SATA and SAS {#sata-sas}

The bus of IBM's AT personal computer became a standard called **ISA**, the Industry Standard Architecture. A disk interface derived from it, together with the disk-control software it needs, became **ATA**, the AT Attachment. Its serial version is **SATA**, Serial ATA, and the older parallel version is now called **PATA**.

A SATA connector has 7 pins: two differential pairs, one in each direction, and 3 ground wires. Each SATA port normally connects one drive. Its rates are 1.5, 3.0 and 6.0 Gb/s. Every 8 data bits are sent as 10 bits on the wire (the encoding is explained in the [PCI Express section](#pcie-bandwidth)), so 6.0 Gb/s carries at most

$$
6.0 \times 10^9 \times \tfrac{8}{10} \div 8 = 600 \text{ MB/s}.
$$

On the real machine, the SATA controller at 17.0 is an AHCI controller, the standard register interface through which an operating system drives any SATA disk.

**SAS**, Serially Attached SCSI, uses the same kind of point-to-point links as SATA but carries the SCSI command set. Its links send in both directions at the same time, at up to 12 Gb/s in the textbook's generation, and its software is compatible with SCSI. A SAS controller can also drive SATA disks, which is why servers use SAS backplanes that accept both. SAS adds features that servers need: expanders that connect hundreds of drives, and drives with two ports for two controllers.

Since the textbook was written, SATA has stopped at 6 Gb/s, and SAS has reached a fourth generation marketed as 24G, which signals at 22.5 Gb/s. Fast SSDs no longer use either: they attach directly to PCI Express and speak **NVMe**, a command set designed for flash. The real machine above has three such SSDs and no SATA disk at all.

<Quiz id="q6" />

## PCI Express {#pcie}

PCI Express (PCIe) keeps PCI's software model and replaces the shared bus with serial point-to-point links.

![Top: the processor connects to the root complex, which has a port to memory and a link to graphics. A second link goes to a switch, and the switch has a separate link to each of a PCIe slot, Ethernet, USB and a PCI bridge, behind which an old PCI bus continues. Each link is drawn as a double line because it carries traffic both ways. Bottom: one x4 link between a root port and a device, four lanes, each a pair of wires carrying data out and another pair carrying data back.](figures/pcie.svg)

*Figure 5. A PCI Express system. Every link joins exactly two devices, and a link is made of lanes.*

The **root complex** connects to the processor bus and to main memory, and every PCIe link starts there. Its link ports are the root ports seen in the real tree. One link goes to the graphics card. Another goes to a **switch**, which turns one link into several, so that a PCIe slot, an Ethernet interface and a USB controller each get a link of their own. A **bridge** can connect an old PCI bus, so older cards still work.

Every link is serial and point to point, and no wires are shared. Many links therefore carry data at the same time, and each link carries data in both directions at once. A device never waits for another device to release a bus, and adding a device adds bandwidth.

A **lane** is one differential pair in each direction, four wires in all. A link with one lane is an **x1** link (read "by one"). Links are built from 1, 2, 4, 8 or 16 lanes, written x1, x2, x4, x8 and x16, and the data of a transfer is spread over the lanes byte by byte. The lanes are not in step either, but each lane recovers its own clock and the receiver buffers the lanes and realigns them using framing symbols, so skew between lanes costs only a little latency and does not limit the clock rate.

Data travels in packets. A read is a request packet to the device and a completion packet back. Each packet carries a header, a check code and a sequence number, and the receiver acknowledges it or asks for it again.

PCI Express is fully compatible with PCI. Configuration works the same way, and each link looks like a PCI bridge to software, so drivers and operating systems written for PCI kept working.

> [!DEEPER] Going deeper: interrupts and posted writes
>
> - **Interrupts are messages.** PCI has four interrupt wires, INTA# to INTD#, but PCI Express has none. A device raises an interrupt by writing a value to an address that software gave it in its configuration space. This is MSI, message-signalled interrupts, or its larger form MSI-X. PCI's interrupt wires survive only as emulated messages.
> - **Writes are posted, reads are not.** A memory write needs no completion packet, so the sender moves on as soon as the packet leaves. A read waits for a completion packet that carries the data, so every read costs a round trip and a write does not.

### Bandwidth of a lane {#pcie-bandwidth}

The first generation of PCI Express sends 2.5 Gb/s on each differential pair.

The receiver has no clock wire. It recovers the clock from the transitions in the data, so a long run of identical bits would let it drift. **8b/10b encoding** prevents this by sending each 8 data bits as a 10-bit symbol, chosen so that the bits change often and the numbers of 1s and 0s stay balanced. The encoding leaves

$$
2.5 \text{ Gb/s} \times \tfrac{8}{10} = 2.0 \text{ Gb/s}
$$

for data. Packet headers, check codes and acknowledgements take more, and the textbook estimates the useful rate at 1.6 Gb/s, which is 200 MB/s per lane in each direction. An x16 link therefore gives

$$
16 \times 200 \text{ MB/s} = 3.2 \text{ GB/s}
$$

in each direction. A 64-bit PCI bus, by the textbook's figure of 512 MB/s, gives about a sixth of that, shared among all its devices.

Most datasheets quote 250 MB/s per lane for the first generation, because they count only the 8b/10b encoding and leave packet overhead to the application. This chapter uses the textbook's 200 MB/s in its problems and says so.

Each later generation raised the rate on the wire. Rates are given in **gigatransfers per second**, GT/s, the number of bits per second on one lane's wire before the encoding is removed. In the third, fourth and fifth generations the encoding is **128b/130b**: 128 data bits travel in 130 bits on the wire, so the encoding costs about 1.5% where 8b/10b cost 20%. The program below computes the one-direction rate per lane and for x4 and x16 links, counting only the encoding.

```c title="pcie.c"
#include <stdio.h>

/* One PCIe lane, one direction: GT/s times the share
   of line bits that carry data, divided by 8 bits. */
struct gen { const char *name; double gts; int data, line; };

int main(void)
{
    const struct gen g[] = {
        {"1.x", 2.5, 8, 10},    {"2.0", 5.0, 8, 10},
        {"3.0", 8.0, 128, 130}, {"4.0", 16.0, 128, 130},
        {"5.0", 32.0, 128, 130},
    };
    printf("gen   GT/s  lane GB/s   x4 GB/s  x16 GB/s\n");
    for (int i = 0; i < 5; i++) {
        double lane = g[i].gts * g[i].data / g[i].line / 8;
        printf("%-4s %5.1f %10.3f %9.3f %9.3f\n", g[i].name,
               g[i].gts, lane, 4 * lane, 16 * lane);
    }
    return 0;
}
```

```text output-of="pcie.c"
gen   GT/s  lane GB/s   x4 GB/s  x16 GB/s
1.x    2.5      0.250     1.000     4.000
2.0    5.0      0.500     2.000     8.000
3.0    8.0      0.985     3.938    15.754
4.0   16.0      1.969     7.877    31.508
5.0   32.0      3.938    15.754    63.015
```

Each generation doubles the rate per lane. The third generation raised the wire rate by less than double, from 5 to 8 GT/s, and recovered the difference by dropping 8b/10b. The sixth generation doubles again to 64 GT/s by sending two bits per symbol on the wire. It drops 128b/130b and sends fixed-size flits, blocks of 256 bytes protected by error correction and a check code.

### Sizing a link {#sizing-links}

**Problem.** Use the textbook's rate of 200 MB/s per lane in each direction.

1. What is the peak rate of an x4 link?
2. A video-capture card must deliver 700 MB/s. How many lanes does it need?
3. How long does it take to move 1.6 GB over an x8 link, and over a 64-bit PCI bus at 512 MB/s?

> [!SOLUTION] Show solution
>
> 1. In one direction, $4 \times 200 = 800$ MB/s. Counting both directions together gives 1600 MB/s, but a transfer that goes one way, such as a copy from the device into memory, gets only the 800 MB/s.
> 2. The card needs
>
>    $$
>    \frac{700 \text{ MB/s}}{200 \text{ MB/s per lane}} = 3.5 \text{ lanes}.
>    $$
>
>    Lanes come whole, so 4 lanes are needed. An x4 link has exactly 4, so the card takes an x4 link.
> 3. An x8 link gives $8 \times 200 = 1600$ MB/s in each direction, so 1.6 GB, which is 1600 MB, takes
>
>    $$
>    \frac{1600 \text{ MB}}{1600 \text{ MB/s}} = 1 \text{ s}.
>    $$
>
>    The PCI bus needs
>
>    $$
>    \frac{1600 \text{ MB}}{512 \text{ MB/s}} = 3.125 \text{ s},
>    $$
>
>    and only if no other device uses the bus during that time. The x8 link is not shared.
>
> The common mistake is part 1's 1600 MB/s: the two directions add up only when traffic flows both ways at once.

<Quiz id="q7" />

### A real link {#real-link}

On Linux, `lspci -vv` prints each link's capabilities and status, but only for the administrator. The link fields lie beyond the first 64 bytes of the configuration space, and Linux lets an ordinary user read only those 64. The kernel publishes the same link fields as files under `/sys`, which anyone can read.

> [!REALRUN] On a real machine
>
> On the same desktop, the SSD on bus 02 and the graphics card on bus 01:
>
> ```text
> $ lspci -vv -s 02:00.0 | grep -E 'Capabilities|LnkCap|LnkSta'
> 	Capabilities: <access denied>
> $ cd /sys/bus/pci/devices/0000:02:00.0
> $ wc -c < config
> 64
> $ od -A d -t x2 -N 16 config
> 0000000 2646 5013 0406 0010 0201 0108 0010 0000
> 0000016
> $ grep . *_link_*
> current_link_speed:16.0 GT/s PCIe
> current_link_width:4
> max_link_speed:16.0 GT/s PCIe
> max_link_width:4
> $ cd ../0000:01:00.0
> $ grep . *_link_*
> current_link_speed:2.5 GT/s PCIe
> current_link_width:8
> max_link_speed:16.0 GT/s PCIe
> max_link_width:16
> ```
>
> - The configuration file is 4096 bytes long, but an ordinary user reads only 64. Its first 16 bytes are the configuration ROM of the earlier section, in little-endian 16-bit words: vendor 0x2646 (Kingston), device 0x5013, and at byte 8 the revision 01, followed by the 3-byte class code, stored low byte first as 02 08 01 and read as 0x010802: class 01 mass storage, subclass 08 non-volatile memory, interface 02 NVMe. Byte 8 is location 8 of the configuration example.
> - The SSD runs at 16.0 GT/s on 4 lanes, its maximum, which is PCIe 4.0 x4. Per lane that is $16 \times 128/130 = 15.754$ Gb/s, or 1.969 GB/s, so the link carries 7.877 GB/s each way, about eight times the 1.000 GB/s of a first-generation x4 link counted the same way (the textbook's 800 MB/s also deducts packet overhead).
> - The graphics card supports 16 lanes, but its root port offers 8, so the link trained to x8. It also runs at 2.5 GT/s at the moment, because graphics cards lower the link speed while idle to save power.

At power-on, the two ends of a link **train** it: they agree on the widest width and the fastest rate that both support, and the graphics card shows that the result can be less than either end's maximum. Software can lower the rate later to save power, which is why the current and maximum fields differ.

<Quiz id="q8" />

## The standards side by side {#side-by-side}

| Standard | Topology | Data lines | Typical use |
|:--|:--|:--|:--|
| PCI | Shared bus | 32 or 64 | Expansion cards |
| SCSI | Shared bus | 8 or 16 | Disks, servers |
| FireWire | Daisy chain | Serial pairs | Video, audio |
| USB | Tree via hubs | Serial pairs | Peripherals |
| SATA | Link per drive | Serial pairs | Disks, SSDs |
| SAS | Links, expanders | Serial pairs | Server disks |
| PCIe | Links, switches | Lanes | Cards, NVMe SSDs |

The shared parallel buses at the top of the table are gone from new machines, and each serial standard below them keeps something of its predecessor: SAS keeps SCSI's commands, SATA keeps ATA's registers and software, and PCI Express keeps PCI's configuration space so completely that the scan in this chapter still finds every device. The [next chapter](/design-the-io-path-for-a-sensor) uses these standards and the earlier I/O chapters to design the complete path from a sensor to memory, choosing between polling, interrupts and DMA.

## Sources {#sources}

- The structure of the PCI and PCI Express systems, the signal table, the four-word read, the configuration scheme, the SCSI read of two sectors and the bandwidth estimate of 1.6 Gb/s per lane follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, Sections 7.5 and 7.6.
- PCI-SIG, PCI Local Bus Specification, Revision 3.0, for the timing of the last data phase, the turnaround, configuration cycles and base address registers; and the PCI Express Base Specification for lane rates and encodings.
- IEEE 1394 for FireWire, the T10 committee's SCSI standards, and the Serial ATA and SAS specifications for the rates quoted.
