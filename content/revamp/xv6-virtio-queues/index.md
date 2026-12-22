---
title: "Device Drivers II: the virtio Disk, Its Registers and Virtqueues"
slug: "xv6-virtio-queues"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 finds QEMU's virtio disk, agrees with it on features through the status register, and builds the shared memory that carries every disk request: the descriptor table, the available ring, the used ring and the allocator behind them, all read and written by the device through DMA."
tags: [xv6, risc-v, virtio, device-drivers, dma, mmio, virtqueue, kernel]
series: "xv6"
series_order: 30
teaches: [xv6-virtio-mmio-registers, xv6-virtio-status-handshake, xv6-virtio-feature-negotiation, xv6-virtqueue-three-areas, xv6-virtio-desc-allocator, xv6-dma-in-xv6]
mentions: [dma-cycle-stealing-burst, mmio-fence-io, buses-controllers]
prerequisites: [xv6-console-and-uart, io-hardware-interrupts-and-dma]
merged_from: []
---

The [UART](/xv6-console-and-uart) moves one byte at a time, and the CPU copies every byte through a register. A disk moves blocks of 1024 bytes, and xv6's disk reads and writes those blocks in RAM by itself. Every block the file system reads or writes passes through one file, `kernel/virtio_disk.c`. When the [buffer cache](/xv6-disk-layout-and-buffer-cache#bread-brelse) misses, or has to write a block back, it calls `virtio_disk_rw()`, and the driver asks the disk to move 1024 bytes between the disk and a buffer in RAM. Before the first request, the driver has to find the disk, agree with it on what both sides understand, and set up the shared memory through which requests and completions travel. This chapter covers that setup and the data structure at its centre, the virtqueue. [The next chapter](/xv6-disk-request-end-to-end) follows one read from `bread()` to the interrupt that completes it, through the same top half and bottom half as the UART driver.

The hardware ideas come from other chapters: [registers that live in the address space](/memory-and-io-around-the-processor#mmio-vs-pmio), and [direct memory access](/io-hardware-interrupts-and-dma#dma), in which a device copies data to and from memory without the CPU.

**Prerequisites:** [the console and UART driver](/xv6-console-and-uart) for the two halves of a driver; [DMA](/io-hardware-interrupts-and-dma#dma); [the kernel page table](/xv6-kernel-page-table#kvmmake) for the direct map; [kalloc()](/xv6-kalloc); [sleep and wakeup](/xv6-sleep-and-wakeup#sleep-prepare).

## A disk that QEMU provides {#why-virtio}

On a real computer a disk sits behind a [controller on a bus](/io-hardware-interrupts-and-dma#ports-buses-controllers), such as a SATA controller (AHCI) or an NVMe controller, and the kernel needs a large driver that knows the controller's registers, command formats and error handling. When xv6 runs under QEMU there is no controller chip. The disk is the file `fs.img` on your computer, and the device in front of it is part of QEMU's code. QEMU could imitate a real controller register by register, and xv6 would then need the same large driver.

Virtio takes a different route. It is a standard, maintained by the OASIS consortium, for devices that exist only in virtual machines. The guest knows that it talks to a virtual device, and the interface is designed for software on both sides, with few registers and with the data exchanged through ordinary memory. This approach is called paravirtualization. The ideas of a real storage driver are all present: requests placed in rings in memory, a doorbell register, completions and an interrupt, the same pattern as an [NVMe queue pair](/io-hardware-interrupts-and-dma#nvme). The whole driver is about 330 lines of C.

The standard has two halves. A transport says how the driver finds the device and reaches its registers: PCI on most machines, or a page of memory-mapped registers (virtio over MMIO) on small boards such as QEMU's `virt` machine. A device type says what the device does: device ID 1 is a network card, 2 is a block device, that is, a disk, and further IDs cover consoles, entropy sources and more. xv6 uses one transport, MMIO, and one device type, the block device. The queue described later in this chapter is the same for every device type.

The `Makefile` attaches the disk when it starts QEMU:

```make id="makefile-up"
QEMUOPTS = -machine virt -bios none -kernel $K/kernel -m 128M -smp $(CPUS) -nographic
QEMUOPTS += -global virtio-mmio.force-legacy=false
QEMUOPTS += -drive file=fs.img,if=none,format=raw,id=x0
QEMUOPTS += -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0
```

From [the Makefile](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L177-L180).

The third line opens `fs.img` as a raw image, and the fourth puts a virtio block device in front of it, on the first virtio-mmio slot of the board. The second line matters for a check described below. QEMU's virtio-mmio devices present the older, legacy interface unless told otherwise, and `force-legacy=false` selects the current interface, which reports version 2.

## The register window {#mmio}

QEMU's virt machine places the first virtio-mmio slot one page above the UART, at the address xv6 calls `VIRTIO0`, and wires its interrupt to PLIC source 1 ([kernel/memlayout.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L24-L26)). `kvmmake()` maps that page into the kernel page table at the same virtual address, readable and writable ([kernel/vm.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L32-L33)). Every register in the page is 32 bits wide, and the driver reaches them all through one macro:

```c id="r-macro-up"
// the address of virtio mmio register r.
#define R(r) ((volatile uint32 *)(VIRTIO0 + (r)))
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L19-L20).

So `*R(VIRTIO_MMIO_STATUS) = status` is a 32-bit store to the address `VIRTIO0` plus `0x070`. The `volatile` qualifier tells the compiler that each access has an effect it cannot see. The compiler must then perform every read and write that the code names, in program order, without keeping a copy in a register or merging two stores into one. A device register behaves differently from memory: two reads of the same register can return different values, and a write can start an action in the device.

![A column of 32-bit registers in the page at VIRTIO0, with each offset, name and what the driver does. Identity: 0x000 magic value "virt", 0x004 version 2, 0x008 device ID 2 for a disk, 0x00c vendor ID "QEMU", all read. Features: 0x010 device features, read; 0x020 driver features, written. Queue: 0x030 queue select, written; 0x034 maximum queue size, read; 0x038 queue size, written; 0x044 queue ready, read and written; 0x050 queue notify, written. Interrupt: 0x060 interrupt status, read; 0x064 interrupt acknowledge, written. Status: 0x070, read and written. Queue memory: the low and high halves of the descriptor table address at 0x080 and 0x084, of the available ring at 0x090 and 0x094, and of the used ring at 0x0a0 and 0x0a4, all written.](figures/mmio-window.svg)

*Figure 1. The registers of the virtio-mmio page that xv6 uses, with their offsets from `VIRTIO0` and the direction of each access.*

Figure 1 groups the registers as [virtio.h](xv6:kernel/virtio.h) defines them. Four identity registers say what sits in the slot. The feature registers carry the negotiation described below. The queue registers select a queue and describe its size and memory, and the notify register is the doorbell the driver rings when it has posted work. The interrupt registers tell the driver why the device interrupted and let it acknowledge the interrupt. The status register records how far the driver has come with the device.

[`virtio_disk_init()`](xv6:kernel/virtio_disk.c#virtio_disk_init), which `main()` calls once on hart 0 during boot, begins by reading the identity registers ([lines 68-72](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L68-L72)). It panics with "could not find virtio disk" unless all four are right. The magic value must be the ASCII bytes of the word `virt` (a little-endian load turns them into the constant in the code), the version must be 2, the device ID must be 2 for a block device, and the vendor ID must be QEMU's, whose four bytes spell `QEMU`. Without `force-legacy=false` in the `Makefile`, the version register reads 1, and xv6 stops at this panic.

<Quiz id="q1" />

## The status handshake {#status}

The status register holds one bit per step of the start-up sequence. The driver sets the bits in a fixed order, and the device can refuse a step by leaving a bit clear. `kernel/virtio.h` names four of them:

```c id="status-up"
// status register bits, from qemu virtio_config.h
#define VIRTIO_CONFIG_S_ACKNOWLEDGE 1
#define VIRTIO_CONFIG_S_DRIVER      2
#define VIRTIO_CONFIG_S_DRIVER_OK   4
#define VIRTIO_CONFIG_S_FEATURES_OK 8
```

From [kernel/virtio.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio.h#L35-L39).

The first steps of `virtio_disk_init()`, with the identity check left out:

```c id="init-a-up"
void
virtio_disk_init(void)
{
  uint32 status = 0;

  initlock(&disk.vdisk_lock, "virtio_disk");
  // ...
  // reset device
  *R(VIRTIO_MMIO_STATUS) = status;

  // set ACKNOWLEDGE status bit
  status |= VIRTIO_CONFIG_S_ACKNOWLEDGE;
  *R(VIRTIO_MMIO_STATUS) = status;

  // set DRIVER status bit
  status |= VIRTIO_CONFIG_S_DRIVER;
  *R(VIRTIO_MMIO_STATUS) = status;
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L61-L83).

Writing 0 resets the device, which forgets any earlier negotiation and any queue. That matters when something used the device before the kernel started, such as firmware or a boot loader that read the disk. ACKNOWLEDGE tells the device that the guest has noticed it, and DRIVER that the guest has a driver for this device type. The local variable `status` accumulates the bits, so every write repeats the earlier ones. The register therefore holds 0, then 1, then $1 + 2 = 3$.

Two more steps follow later in the function. After the features are agreed, FEATURES_OK makes the value $3 + 8 = 11$. After the queue is set up, DRIVER_OK makes it $11 + 4 = 15$, and from that moment the device may use the queue. Figure 2 shows the whole sequence and what happens between the writes.

![A column of steps, top to bottom, with the value of the status register beside each write. 0: write 0 to reset the device. 1: ACKNOWLEDGE, the guest has noticed the device. 3: DRIVER, the guest has a driver for this device type. Then, without a write to the status register, the driver reads the device features and writes the driver features. 11: FEATURES_OK. Then the driver reads the status back and panics if FEATURES_OK is no longer set. Then it selects queue 0, checks its size, allocates and zeroes three pages, writes the size and the addresses, and sets queue ready. 15: DRIVER_OK, the device is live and may use the queue.](figures/status-handshake.svg)

*Figure 2. The status register during `virtio_disk_init()`. Each write keeps the bits set before it.*

The order is the one the virtio standard prescribes, and each step gives one side a chance to stop before anything has been sent to the disk. The standard defines two more status bits, which xv6 never uses. A driver sets FAILED (128) when it gives up on a device, and a device sets DEVICE_NEEDS_RESET (64) when it has hit an error it cannot recover from. Where a full driver would set FAILED, xv6 panics.

## Feature negotiation {#features}

Device and driver are written at different times by different people. A newer device may support things an older driver has never heard of, and a driver may want something a particular device lacks. Virtio settles this with feature bits. The device offers a set of bits in the device-features register, the driver writes the subset it wants to the driver-features register, and from then on both sides behave as that subset says. The driver turns off a feature it does not understand simply by not accepting it. xv6 names the bits it cares about:

```c id="features-up"
// device feature bits
#define VIRTIO_BLK_F_RO             5  /* Disk is read-only */
#define VIRTIO_BLK_F_SCSI           7  /* Supports scsi command passthru */
#define VIRTIO_BLK_F_FLUSH          9  /* Cache flush command supported */
#define VIRTIO_BLK_F_CONFIG_WCE     11 /* Writeback mode available in config */
#define VIRTIO_BLK_F_MQ             12 /* support more than one vq */
#define VIRTIO_F_ANY_LAYOUT         27
#define VIRTIO_RING_F_INDIRECT_DESC 28
#define VIRTIO_RING_F_EVENT_IDX     29
```

From [kernel/virtio.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio.h#L41-L49).

Bits 0 to 23 belong to the device type, here the block device, and bits 24 to 37 describe the queues and the transport, the same for every device type. The negotiation itself:

```c id="init-b-up"
  // negotiate features
  uint64 features = *R(VIRTIO_MMIO_DEVICE_FEATURES);
  features &= ~(1 << VIRTIO_BLK_F_RO);
  features &= ~(1 << VIRTIO_BLK_F_SCSI);
  features &= ~(1 << VIRTIO_BLK_F_FLUSH);
  features &= ~(1 << VIRTIO_BLK_F_CONFIG_WCE);
  features &= ~(1 << VIRTIO_BLK_F_MQ);
  features &= ~(1 << VIRTIO_F_ANY_LAYOUT);
  features &= ~(1 << VIRTIO_RING_F_EVENT_IDX);
  features &= ~(1 << VIRTIO_RING_F_INDIRECT_DESC);
  *R(VIRTIO_MMIO_DRIVER_FEATURES) = features;

  // tell device that feature negotiation is complete.
  status |= VIRTIO_CONFIG_S_FEATURES_OK;
  *R(VIRTIO_MMIO_STATUS) = status;

  // re-read status to ensure FEATURES_OK is set.
  status = *R(VIRTIO_MMIO_STATUS);
  if (!(status & VIRTIO_CONFIG_S_FEATURES_OK))
    panic("virtio disk FEATURES_OK unset");
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L85-L104).

xv6 starts from everything the device offers and clears eight bits:

- **RO**, bit 5, says that the disk is read-only. xv6 writes its disk constantly and has no use for the bit. On a read-only disk the first write would come back with an error status, and the driver panics on any status other than 0.
- **SCSI**, bit 7, passes SCSI commands through to the disk. It belongs to the legacy interface.
- **FLUSH**, bit 9, and **CONFIG_WCE**, bit 11, concern a write-back cache in the device. With FLUSH the driver would send flush commands to push cached writes to storage, and with CONFIG_WCE it could switch the cache on or off. xv6 sends no flush commands. When a driver accepts neither bit, QEMU runs the disk write-through: it reports a write as finished only after the data has been flushed to the image file on the host's storage. The [commit of the log](/xv6-logging#commit) relies on exactly that property: once the write of a commit record has finished, the record is on the disk.
- **MQ**, bit 12, offers more than one request queue. xv6 uses only queue 0.
- **ANY_LAYOUT**, bit 27, is a legacy bit about how a request may be split across descriptors. xv6 always uses the same three-descriptor layout.
- **INDIRECT_DESC**, bit 28, lets a descriptor point to a whole table of further descriptors, so that a long request occupies one slot of the queue.
- **EVENT_IDX**, bit 29, lets each side tell the other after which index it next wants a notification or an interrupt, which saves some of both. It gives meaning to fields at the ends of the two rings, which xv6 would otherwise have to maintain.

Every other bit the device offers is accepted as it is. Some of the bits QEMU's disk offers only announce extra information in the device's configuration area, such as its block size, and others allow extra kinds of request, such as discarding blocks. Accepting them obliges xv6 to nothing, since it never reads that information or sends those requests. The lab at the end of the chapter prints the bits a real QEMU offers.

![Three rows of cells, one column for each of the bits 2, 5, 6, 7, 9, 11, 12, 13, 27, 28 and 29. Row offered: the example device offers bits 2, 5, 6, 9, 13 and 29, drawn as filled cells holding 1. Row xv6 clears: crosses at bits 5, 7, 9, 11, 12, 27, 28 and 29. Row accepted: filled cells holding 1 at bits 2, 6 and 13. A bracket under the columns up to bit 13 reads bits 0 to 23: the block device; a second bracket under bits 27 to 29 reads bits 24 and up: queues, transport. At the bottom: accepted = offered without the cleared bits; kept: 2, 6 and 13; dropped: 5, 9 and 29.](figures/features.svg)

*Figure 3. Feature negotiation as two bit masks, for an example device. xv6 takes the device's offer and clears its eight bits; whatever remains is accepted.*

After writing its choice, the driver sets FEATURES_OK and reads the status register back. The device keeps the bit only if it can work with the accepted set. A device that needs a feature the driver turned down clears the bit, and this re-read is the only way it can say no. xv6 then panics with "virtio disk FEATURES_OK unset". The negotiation protects both sides: the device never uses a feature the driver does not understand, and the driver finds out before the first request that the device cannot work in the mode it chose.

The feature registers are 32 bits wide, so `features` holds only bits 0 to 31. The box after the problem says what lies above them.

**Problem.** A device offers exactly the feature bits 1, 9, 13 and 28. Which bits does xv6 write to the driver-features register, as a number? What does the status register hold just after the write of FEATURES_OK, and what will the re-read return if the device accepts the choice?

> [!SOLUTION] Show solution
>
> 1. Bit 9 is FLUSH and bit 28 is INDIRECT_DESC, both in xv6's list, so the driver clears them. Bits 1 and 13 are not in the list, so it keeps them.
> 2. The value written is
>
>    $$
>    2^{1} + 2^{13} = 2 + 8192 = 8194.
>    $$
>
> 3. Before FEATURES_OK the status is $1 + 2 = 3$. The write of FEATURES_OK makes it $3 + 8 = 11$.
> 4. If the device accepts the choice, it keeps every bit, and the re-read returns 11. The test `status & VIRTIO_CONFIG_S_FEATURES_OK` is then non-zero and initialisation continues.

> [!DEEPER] Going deeper
> **Features above bit 31.** The device-features and driver-features registers each show one 32-bit half of a 64-bit feature set, chosen by a selector register (at offsets `0x014` and `0x024`). xv6 never writes the selectors, so both stay at 0 and it sees and sets only bits 0 to 31. The most important high bit is VERSION_1, bit 32, which marks a device that follows virtio 1.0 or later. The standard says a driver must accept it when it is offered; xv6 never does, and QEMU runs the device anyway. A driver meant for other implementations would read both halves and accept VERSION_1.
>
> **The legacy interface.** Before virtio 1.0, MMIO devices reported version 1 and took the queue's location as a single page number, with the three parts of the queue packed into contiguous memory and the used ring starting at an alignment the driver wrote to a QueueAlign register. The current interface takes three separate 64-bit addresses, which lets xv6 put each part in its own page.

<Quiz id="q2" />

## Setting up queue 0 {#queue-setup}

A virtio device can have several queues; a network card has at least one for receiving and one for sending. The block device needs only one, queue 0, and the rest of `virtio_disk_init()` sets it up:

```c id="init-c-up"
  // initialize queue 0.
  *R(VIRTIO_MMIO_QUEUE_SEL) = 0;

  // ensure queue 0 is not in use.
  if (*R(VIRTIO_MMIO_QUEUE_READY))
    panic("virtio disk should not be ready");

  // check maximum queue size.
  uint32 max = *R(VIRTIO_MMIO_QUEUE_NUM_MAX);
  if (max == 0)
    panic("virtio disk has no queue 0");
  if (max < NUM)
    panic("virtio disk max queue too short");

  // allocate and zero queue memory.
  disk.desc = kalloc();
  disk.avail = kalloc();
  disk.used = kalloc();
  if (!disk.desc || !disk.avail || !disk.used)
    panic("virtio disk kalloc");
  memset(disk.desc, 0, PGSIZE);
  memset(disk.avail, 0, PGSIZE);
  memset(disk.used, 0, PGSIZE);
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L106-L128).

Writing 0 to the queue-select register makes the following queue registers refer to queue 0. After the reset the queue must not be ready yet. The maximum queue size is the largest number of descriptors the device can handle in this queue; 0 means that the queue does not exist, and xv6 needs room for its `NUM`, which is 8.

The queue's memory is three areas, described in the next section. Each is much smaller than a page, but `kalloc()` hands out whole pages, and a page boundary satisfies every alignment the standard asks for: 16 bytes for the descriptor table, 2 for the available ring and 4 for the used ring. The pages must be zeroed, because `kalloc()` fills every page it returns with the byte 5 to expose code that reads memory it never initialised. Both rings must start with their index fields at 0.

```c id="init-d-up"
  // set queue size.
  *R(VIRTIO_MMIO_QUEUE_NUM) = NUM;

  // write physical addresses.
  *R(VIRTIO_MMIO_QUEUE_DESC_LOW) = (uint64)disk.desc;
  *R(VIRTIO_MMIO_QUEUE_DESC_HIGH) = (uint64)disk.desc >> 32;
  *R(VIRTIO_MMIO_DRIVER_DESC_LOW) = (uint64)disk.avail;
  *R(VIRTIO_MMIO_DRIVER_DESC_HIGH) = (uint64)disk.avail >> 32;
  *R(VIRTIO_MMIO_DEVICE_DESC_LOW) = (uint64)disk.used;
  *R(VIRTIO_MMIO_DEVICE_DESC_HIGH) = (uint64)disk.used >> 32;

  // queue is ready.
  *R(VIRTIO_MMIO_QUEUE_READY) = 0x1;

  // all NUM descriptors start out unused.
  for (int i = 0; i < NUM; i++)
    disk.free[i] = 1;

  // tell device we're completely ready.
  status |= VIRTIO_CONFIG_S_DRIVER_OK;
  *R(VIRTIO_MMIO_STATUS) = status;

  // plic.c and trap.c arrange for interrupts from VIRTIO0_IRQ.
}
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L130-L153).

The queue-size register receives the size xv6 chose, 8. Each area's address is 64 bits, written as two 32-bit halves: the store to the low register keeps bits 0 to 31 of the address, and the shift by 32 gives the high half. xv6's RAM lies between `0x80000000` and `0x88000000`, below $2^{32}$, so every high half is 0. The driver writes the high halves anyway, so the code would still work with memory above that limit.

Writing 1 to the queue-ready register tells the device that queue 0 is configured. The driver marks its eight descriptors free, and the last write sets DRIVER_OK. The order matters: the device may look at the queue as soon as it sees DRIVER_OK, so everything the device will read has to be in place before that write.

The addresses written here are the ones `kalloc()` returned, and the device will use them to read and write that memory on its own. [The section on DMA](#dma) explains why those are physical addresses and why that is easy in xv6.

## The three parts of a virtqueue {#virtqueue}

A virtqueue is the shared memory through which the driver hands requests to the device and the device hands them back. It has three parts, and each part has one writer.

```c id="desc-up"
// this many virtio descriptors.
// must be a power of two.
#define NUM 8

// a single descriptor, from the spec.
struct virtq_desc {
  uint64 addr;
  uint32 len;
  uint16 flags;
  uint16 next;
};
#define VRING_DESC_F_NEXT  1 // chained with another descriptor
#define VRING_DESC_F_WRITE 2 // device writes (vs read)
```

From [kernel/virtio.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio.h#L51-L63).

The **descriptor table** is an array of `NUM` descriptors, written by the driver. A descriptor describes one buffer in memory: `addr` is the buffer's physical address and `len` its length in bytes. The flag `VRING_DESC_F_NEXT` (1) says that the request continues at the descriptor whose index is in `next`, so a request is a chain of descriptors linked like a list. The flag `VRING_DESC_F_WRITE` (2) says that the device writes this buffer; without it, the device only reads it. The table is a set and not a ring: a chain may use any free descriptors, in any order.

```c id="rings-up"
// the (entire) avail ring, from the spec.
struct virtq_avail {
  uint16 flags;     // always zero
  uint16 idx;       // driver will write ring[idx] next
  uint16 ring[NUM]; // descriptor numbers of chain heads
  uint16 unused;
};

// one entry in the "used" ring, with which the
// device tells the driver about completed requests.
struct virtq_used_elem {
  uint32 id; // index of start of completed descriptor chain
  uint32 len;
};

struct virtq_used {
  uint16 flags; // always zero
  uint16 idx;   // device increments when it adds a ring[] entry
  struct virtq_used_elem ring[NUM];
};
```

From [kernel/virtio.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio.h#L65-L84).

The **available ring** carries requests from the driver to the device. Each entry of `ring` is the index of the first descriptor of a chain, its head. The driver writes the head into the next entry and then increases `idx`. The **used ring** carries completions back, and only the device writes it. Each element holds the head `id` of a finished chain and `len`, the number of bytes the device wrote into the chain's device-writable buffers; xv6 ignores `len`. The device writes the element and then increases its own `idx`. Neither side ever writes the other's ring, so the CPU and the device need no lock between them. They do need ordered writes, which [the next chapter](/xv6-disk-request-end-to-end#notify) adds with fences.

A short program with the same declarations shows how small the three parts are:

```c title="layout.c"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define NUM 8
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;

struct virtq_desc { uint64 addr; uint32 len; uint16 flags, next; };
struct virtq_avail { uint16 flags, idx, ring[NUM], unused; };
struct virtq_used_elem { uint32 id, len; };
struct virtq_used { uint16 flags, idx; struct virtq_used_elem ring[NUM]; };

int main(void)
{
  printf("descriptor %zu bytes, table %zu bytes\n",
         sizeof(struct virtq_desc), NUM * sizeof(struct virtq_desc));
  printf("avail ring %zu bytes, ring[] at offset %zu\n",
         sizeof(struct virtq_avail), offsetof(struct virtq_avail, ring));
  printf("used ring %zu bytes, ring[] at offset %zu\n",
         sizeof(struct virtq_used), offsetof(struct virtq_used, ring));
  return 0;
}
```

```text id="layout-out"
descriptor 16 bytes, table 128 bytes
avail ring 22 bytes, ring[] at offset 4
used ring 68 bytes, ring[] at offset 4
```

The standard gives the sizes as $16 \cdot 8 = 128$ bytes for the table, $6 + 2 \cdot 8 = 22$ bytes for the available ring and $6 + 8 \cdot 8 = 70$ bytes for the used ring. xv6's used ring is 2 bytes shorter because it leaves out a final 16-bit field that only EVENT_IDX uses. The available ring's `unused` field is the matching field at its end. Together the three parts take $128 + 22 + 68 = 218$ bytes, spread over three pages of 4096.

**The indices.** The two `idx` fields count every request ever posted and every completion ever returned; they are never reduced modulo `NUM`. The entry a counter value refers to is `ring[idx % NUM]`. Figure 4 shows the queue after 10 requests have been posted and 9 have completed. The available index is 10 and the used index is 9, so $10 - 9 = 1$ request is in flight. That request was posted when the available index was 9, into entry $9 \bmod 8 = 1$, and its head is descriptor 3. The next request will go into entry $10 \bmod 8 = 2$. The driver also keeps its own counter, `used_idx` in `struct disk`, of how far it has read the used ring; on an interrupt it handles every element from there up to the device's index.

![Top, the descriptor table with entries 0 to 7. Entries 3, 4 and 5 form a chain: 3 points at &disk.ops[3], length 16, flag NEXT, next 4; 4 points at b->data, length 1024, flags NEXT and WRITE, next 5; 5 points at &info[3].status, length 1, flag WRITE, next 0. The other entries are free. Below left, the available ring, written by the driver: flags 0, idx 10; entry 0 holds 0, entry 1 holds 3, entries 2 to 7 hold old values; an arrow leads from entry 1 to descriptor 3, and entry 2 is marked next, since 10 mod 8 = 2. Below right, the used ring, written by the device: flags 0, idx 9; entry 0 holds id 0, entries 1 to 7 hold old values, and entry 1 is marked next, since 9 mod 8 = 1. At the bottom: in flight, 10 − 9 = 1 request.](figures/virtqueue.svg)

*Figure 4. A virtqueue with 10 requests posted and 9 completed. The driver writes the left and middle areas, the device the right one.*

The counters are 16-bit, so after 65535 they wrap to 0. Because 65536 is a multiple of 8, `idx % NUM` keeps cycling through all eight entries across the wrap: $65535 \bmod 8 = 7$ is followed by $0 \bmod 8 = 0$. The number in flight is still the difference of the two counters, taken modulo 65536. The virtio standard requires the size of this kind of queue to be a power of two, and the comment next to `NUM` in `virtio.h` repeats the rule.

<Quiz id="q3" />

<Quiz id="q4" />

## The descriptor allocator {#alloc}

The driver keeps the queue and its own bookkeeping in one structure:

```c id="disk-up"
static struct disk {
  // ...
  struct virtq_desc *desc;
  // ...
  struct virtq_avail *avail;
  // ...
  struct virtq_used *used;

  // our own book-keeping.
  char free[NUM];  // is a descriptor free?
  uint16 used_idx; // we've looked this far in used[2..NUM].
  // ...
  struct {
    struct buf *b;
    char status;
  } info[NUM];
  // ...
  struct virtio_blk_req ops[NUM];

  struct spinlock vdisk_lock;

} disk;
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L22-L59).

`free[i]` is 1 when descriptor `i` is free. `info` and `ops` are indexed by the head of a chain: `info[head].b` is the buffer the request is for, `info[head].status` the byte into which the device writes the result, and `ops[head]` the request header. One spinlock, `vdisk_lock`, protects all of it.

Every disk request uses three descriptors, because it consists of three pieces in three places. The header, which the device reads, says whether to read or write and which sector; it lives in `ops`. The 1024 bytes of data live in the `struct buf`, and the device writes them on a read and reads them on a write. The one-byte status, which the device writes, lives in `info`. A descriptor describes one contiguous buffer with one direction, and the standard requires the buffers the device reads to come before the ones it writes, so the chain is always header, data, status. [The next chapter](/xv6-disk-request-end-to-end#chain) fills these descriptors in. Here we look at how the driver finds three free ones.

```c id="alloc-desc-up"
// find a free descriptor, mark it non-free, return its index.
static int
alloc_desc()
{
  for (int i = 0; i < NUM; i++) {
    if (disk.free[i]) {
      disk.free[i] = 0;
      return i;
    }
  }
  return -1;
}
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L155-L166).

`alloc_desc()` scans `free` from index 0 and takes the first free descriptor, or returns -1 if there is none.

```c id="free-desc-up"
// mark a descriptor as free.
static void
free_desc(int i)
{
  if (i >= NUM)
    panic("free_desc 1");
  if (disk.free[i])
    panic("free_desc 2");
  disk.desc[i].addr = 0;
  disk.desc[i].len = 0;
  disk.desc[i].flags = 0;
  disk.desc[i].next = 0;
  disk.free[i] = 1;
  wakeup(&disk.free[0]);
}
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L168-L182).

`free_desc()` panics on an index out of range and on a descriptor that is already free, which catches a double free at once. It clears the descriptor, marks it free and wakes every process sleeping on `&disk.free[0]`, the channel on which a request waits for descriptors.

```c id="free-chain-up"
// free a chain of descriptors.
static void
free_chain(int i)
{
  while (1) {
    int flag = disk.desc[i].flags;
    int nxt = disk.desc[i].next;
    free_desc(i);
    if (flag & VRING_DESC_F_NEXT)
      i = nxt;
    else
      break;
  }
}
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L184-L197).

`free_chain()` follows the `next` links while the NEXT flag is set and frees each descriptor.

```c id="alloc3-up"
// allocate three descriptors (they need not be contiguous).
// disk transfers always use three descriptors.
static int
alloc3_desc(int *idx)
{
  for (int i = 0; i < 3; i++) {
    idx[i] = alloc_desc();
    if (idx[i] < 0) {
      for (int j = 0; j < i; j++)
        free_desc(idx[j]);
      return -1;
    }
  }
  return 0;
}
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L199-L213).

`alloc3_desc()` takes three descriptors, which need not be adjacent, or none at all: if the second or third is missing, it frees the ones it already took and returns -1. The caller, `virtio_disk_rw()`, holds `vdisk_lock`; when `alloc3_desc()` fails, it sleeps on `&disk.free[0]` and tries again after a wakeup ([lines 226-236](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L226-L236)); the next chapter reads that loop [where `virtio_disk_rw()` takes its descriptors](/xv6-disk-request-end-to-end#chain). The site's page for [`alloc3_desc()`](xv6:kernel/virtio_disk.c#alloc3_desc) links each name in it to its definition.

Giving back a partial allocation matters. Suppose instead the driver took its descriptors one at a time and released `vdisk_lock` between them, sleeping inside `alloc_desc()` whenever none was free and keeping the ones it already had. Four processes on different harts could then take two descriptors each in turn, all eight would be taken, and none of the four could ever get its third. That is a deadlock through [hold and wait](/deadlock-prevention#hold-and-wait), and returning everything before sleeping removes the hold-and-wait condition.

Figure 5 follows three processes, A, B and C, that start requests one after another before any of them finishes. A's request finishes first.

![Six rows, each showing the free array with cells 0 to 7, holding the letter of the process that owns the descriptor or left empty when it is free. Row 1: all eight free. Row 2: A takes 0, 1 and 2. Row 3: B takes 3, 4 and 5. Row 4: C takes 6 and 7, drawn dashed, finds no third, gives both back and sleeps on &disk.free[0]. Row 5: A completes; free_chain frees 0, 1 and 2 and wakes C. Row 6: C takes 0, 1 and 2. At the bottom: cells 6 and 7 never hold a request.](figures/free-array.svg)

*Figure 5. Three simultaneous requests and the free array. The third request waits until one of the first two finishes.*

The figure suggests something stronger. Because `alloc_desc()` always takes the lowest free index and every request holds exactly three, descriptors 6 and 7 never carry a request at all. A program that copies the allocator and tries every order of new requests and completions confirms it. The part that explores the orders:

```c id="alloc-explore"
// Try every order of new requests and completions, depth steps deep.
void explore(struct state s, int depth)
{
  if (s.n > most)
    most = s.n;
  if (depth == 0)
    return;
  struct state t = s; // a new request starts
  if (alloc3_desc(&t, t.chain[t.n]) == 0) {
    for (int i = 0; i < 3; i++)
      ever[t.chain[t.n][i]] = 1;
    t.n++;
    explore(t, depth - 1);
  }
  for (int c = 0; c < s.n; c++) { // request c completes
    t = s;
    for (int i = 0; i < 3; i++)
      t.free[t.chain[c][i]] = 1;
    t.n--;
    for (int i = 0; i < 3; i++)
      t.chain[c][i] = t.chain[t.n][i];
    explore(t, depth - 1);
  }
}
```

<details><summary>Full program</summary>

```c title="alloc.c"
#include <stdio.h>

#define NUM 8

struct state {
  char free[NUM];    // xv6's disk.free[]
  int chain[NUM][3]; // the descriptors of each request in flight
  int n;             // how many requests are in flight
};

int most, ever[NUM];

int alloc_desc(struct state *s) // as in xv6: the lowest free index
{
  for (int i = 0; i < NUM; i++)
    if (s->free[i]) {
      s->free[i] = 0;
      return i;
    }
  return -1;
}

int alloc3_desc(struct state *s, int *idx) // as in xv6: three or none
{
  for (int i = 0; i < 3; i++) {
    idx[i] = alloc_desc(s);
    if (idx[i] < 0) {
      for (int j = 0; j < i; j++)
        s->free[idx[j]] = 1;
      return -1;
    }
  }
  return 0;
}

// Try every order of new requests and completions, depth steps deep.
void explore(struct state s, int depth)
{
  if (s.n > most)
    most = s.n;
  if (depth == 0)
    return;
  struct state t = s; // a new request starts
  if (alloc3_desc(&t, t.chain[t.n]) == 0) {
    for (int i = 0; i < 3; i++)
      ever[t.chain[t.n][i]] = 1;
    t.n++;
    explore(t, depth - 1);
  }
  for (int c = 0; c < s.n; c++) { // request c completes
    t = s;
    for (int i = 0; i < 3; i++)
      t.free[t.chain[c][i]] = 1;
    t.n--;
    for (int i = 0; i < 3; i++)
      t.chain[c][i] = t.chain[t.n][i];
    explore(t, depth - 1);
  }
}

int main(void)
{
  struct state s = { .n = 0 };
  for (int i = 0; i < NUM; i++)
    s.free[i] = 1;
  explore(s, 12);
  printf("most requests in flight: %d\n", most);
  printf("descriptors ever in a request:");
  for (int i = 0; i < NUM; i++)
    if (ever[i])
      printf(" %d", i);
  printf("\n");
  return 0;
}
```

</details>

```text id="alloc-out"
most requests in flight: 2
descriptors ever in a request: 0 1 2 3 4 5
```

The reason is a counting argument. The number of descriptors in use is always 0, 3 or 6. With none in use, a request takes 0, 1 and 2. With three in use, they are either 0, 1 and 2 or 3, 4 and 5, and the lowest three free ones are the other group. With six in use, only 6 and 7 are left, and `alloc3_desc()` takes them and gives them back. So at most $\lfloor 8/3 \rfloor = 2$ requests are ever in flight.

**Problem.** The available index is 0 when processes A, B and C each call `virtio_disk_rw()`, in that order and before any request completes. A's request completes first. Which descriptors does each request use, and into which entry of the available ring does each head go?

> [!SOLUTION] Show solution
>
> 1. A finds all eight descriptors free and takes 0, 1 and 2. Its head 0 goes into entry $0 \bmod 8 = 0$, and the available index becomes 1.
> 2. B takes 3, 4 and 5. Its head 3 goes into entry $1 \bmod 8 = 1$, and the index becomes 2.
> 3. C finds only 6 and 7. `alloc3_desc()` gives them back and C sleeps on `&disk.free[0]`.
> 4. A's request completes. A frees 0, 1 and 2, and each `free_desc()` wakes C.
> 5. C takes 0, 1 and 2. Its head 0 goes into entry $2 \bmod 8 = 2$, and the index becomes 3. Descriptor 0 is the head of two different requests at different times, which is why `info` is indexed by the head and cleared when a request ends.

<Quiz id="q5" />

<Quiz id="q6" />

## DMA: the device works on RAM itself {#dma}

Every address the driver gives the device, in the queue registers and in each descriptor's `addr`, is a physical address. The device reads the descriptor table, follows the chains, reads the request header, moves the data between the disk and the buffer, and writes the status byte and the used ring, all without the CPU. This is direct memory access. On a real machine a DMA engine moves the data over the memory bus and competes with the CPU for it, either a cycle at a time or in bursts, as [the computer organization series](/memory-and-io-around-the-processor#dma) describes. Under QEMU the device is QEMU's own code copying between the image file and the guest's RAM, so there is no bus to share, but the driver's side of the protocol is the same. Figure 6 shows who touches what.

![At the top, three boxes: the CPU running the driver, the PLIC with source 1, and the device, QEMU's virtio-blk. Arrows lead from the device to the PLIC and from the PLIC to the CPU. An arrow labelled register writes, notify leads from the CPU to the device's registers at VIRTIO0. Below, a large box for RAM, direct-mapped so that virtual equals physical, holding the descriptor table, the available ring, the used ring, the headers in disk.ops, the status bytes in disk.info and the 1024-byte data in b->data. An arrow leads from the CPU to RAM: the CPU writes the descriptors and the available ring and reads the used ring, the status and the data. An arrow leads from the device to RAM: by physical address the device reads the descriptors, the available ring and the header, reads or writes the data, and writes the status and the used ring.](figures/dma.svg)

*Figure 6. The CPU and the device share the queue in RAM. Only the registers are reached through the MMIO page, and only the device's interrupt goes through the PLIC.*

The device needs physical addresses because it does not use the CPU's page tables. It knows nothing of `satp`, of which process is running, or of which page table is current, so every address it receives must be one the memory system understands as it stands.

In xv6 this costs nothing, because of the kernel's direct map: `kvmmake()` maps all of RAM at virtual addresses equal to the physical ones. A pointer that `kalloc()` returns is therefore also the page's physical address, and `(uint64)disk.desc` can go straight into a register. The same holds for the data buffers. Each `struct buf` lives in the array `bcache.buf` in the kernel's data, which the direct map also covers, so `(uint64)b->data` is the physical address of the block's bytes. A 1024-byte buffer may cross a page boundary, and that is harmless too, since the direct map puts consecutive virtual pages on consecutive physical ones; the device sees one contiguous buffer.

User memory never reaches the device. A `read()` system call copies from the buffer cache into the process's memory with `either_copyout()`, and a `write()` copies the other way, so the only buffers named in descriptors are kernel buffers. A kernel without a direct map, or one that wanted the device to fill user pages directly, would have to translate each address and make sure that each buffer is physically contiguous or split across several descriptors.

The device reads the queue while the CPU writes it, so the order in which the CPU's accesses become visible matters. The RISC-V memory model lets a hart's stores reach memory out of program order, and it treats an access to a device register as device input or output, separate from memory reads and writes; the [RISC-V course explains the fence sets](/riscv-loads-stores-and-memory-ordering#mmio). xv6 uses the strongest fence for every such ordering:

```c id="io-fence-up"
// fence for memory-mapped IO
static inline void
io_fence()
{
  asm volatile("fence iorw, iorw" ::: "memory");
}
```

From [kernel/riscv.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L370-L375).

`fence iorw, iorw` orders every earlier memory access and device access of the hart before every later one. The `"memory"` clobber tells the compiler that the statement may read or write any memory, so the compiler cannot move loads and stores across it either. `virtio_disk_rw()` calls `io_fence()` twice while it posts a request, and `virtio_disk_intr()` calls it before and during its walk of the used ring. The next chapter shows what each call prevents, when [a request is published](/xv6-disk-request-end-to-end#notify) and when [the interrupt handler walks the used ring](/xv6-disk-request-end-to-end#intr).

> [!DEEPER] Going deeper
> **Caches and DMA.** A device that writes RAM directly can leave a stale copy of the same bytes in a CPU cache, and a device that reads RAM can miss data the CPU has written only into its cache. There are three classic answers: hardware that keeps DMA coherent with the caches (most servers and desktops do), a driver that cleans cache lines before the device reads and invalidates them after the device writes, or mapping DMA buffers uncached. Under QEMU the problem never shows, because the device and the virtual CPU share the host's memory. RISC-V gives software the cache operations it needs on boards where DMA is not coherent through the Zicbom extension (`cbo.clean`, `cbo.inval`, `cbo.flush`); xv6 uses none of them.
>
> **IOMMUs.** Larger machines put an IOMMU between devices and memory. It translates the addresses a device uses through page tables of its own, so a kernel can give a device a contiguous view of scattered pages and restrict which memory each device can reach. With an IOMMU the addresses in descriptors are I/O virtual addresses. xv6's devices sit behind no IOMMU, so the addresses are physical.
>
> **Ordering at start-up.** `virtio_disk_init()` zeroes the three pages with ordinary stores and then writes the device registers without a fence. The RISC-V memory model does not order a memory store before a later device store unless a fence says so, and Linux's `writel()` on RISC-V issues `fence w,o` before every register write for this reason. xv6 relies on QEMU, where the emulated device runs only after the hart's earlier stores to RAM have taken effect. Earlier versions of xv6 used the compiler builtin `__sync_synchronize()` where `virtio_disk_rw()` and `virtio_disk_intr()` now call `io_fence()`, which names the fence the driver needs directly.

<Quiz id="q7" />

## Lab: watching the handshake {#lab}

The lab runs on your own checkout of xv6 at the series' commit. It prints what `virtio_disk_init()` read and wrote, as the device saw it.

**Read.** [`virtio_disk_init()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L61-L153) once more, and decide for each register access whether it can have a side effect in the device.

**Change.** Add a few `printk()` calls at the end of `virtio_disk_init()` in `kernel/virtio_disk.c`. Reading the identity and device-features registers again is harmless; the driver-features register cannot be read back, so the patch prints the variable `features` instead:

```diff id="lab-diff"
--- a/kernel/virtio_disk.c
+++ b/kernel/virtio_disk.c
@@ -150,2 +150,12 @@
   *R(VIRTIO_MMIO_STATUS) = status;
+  printk("virtio: magic %x version %d device %d\n",
+         *R(VIRTIO_MMIO_MAGIC_VALUE), *R(VIRTIO_MMIO_VERSION),
+         *R(VIRTIO_MMIO_DEVICE_ID));
+  printk("virtio: offered %x accepted %lx\n",
+         *R(VIRTIO_MMIO_DEVICE_FEATURES), features);
+  printk("virtio: queue max %d, NUM %d\n", max, NUM);
+  printk("virtio: desc %p\n", disk.desc);
+  printk("virtio: avail %p\n", disk.avail);
+  printk("virtio: used %p\n", disk.used);
+  printk("virtio: status %d\n", *R(VIRTIO_MMIO_STATUS));
 
```

**Run.** Boot with `make qemu CPUS=1`. The lines appear right after `xv6 kernel is booting`, before the shell starts.

**Observe.**

> [!REALRUN] On a real machine
> One boot of the patched kernel under QEMU:
>
> ```text id="lab-out"
> virtio: magic 74726976 version 2 device 2
> virtio: offered 30006e54 accepted 6454
> virtio: queue max 1024, NUM 8
> virtio: desc 0x0000000087f59000
> virtio: avail 0x0000000087f58000
> virtio: used 0x0000000087f57000
> virtio: status 15
> ```
>
> The magic value is the bytes of `virt` read as one little-endian word, the version is 2, and the device ID is 2. The device offers bits 2, 4, 6, 9, 10, 11, 13, 14, 28 and 29. xv6 clears 9, 11, 28 and 29 and accepts the other six: bits 2, 4, 6 and 10 announce information in the configuration area (the largest number of segments per request, the disk's geometry, its block size and its topology), and bits 13 and 14 allow discard and write-zeroes requests, which xv6 never sends. The device could run a queue of 1024 descriptors; xv6 asks for 8. The three ring pages are adjacent, each one page below the one before, near the top of RAM, because `kalloc()` hands out the most recently freed page first and `kinit()` freed the pages in increasing order. Each address is both the kernel's pointer and the physical address the device uses. The final status is 15. The feature bits and the queue limit depend on the QEMU version, so another installation may print other values there.

**Check.** Change `NUM` in `kernel/virtio.h` from 8 to 4 and predict how many requests can be in flight and which descriptors are never used; then boot and confirm that xv6 still works. Finally, predict what happens with `NUM` set to 2, and check your prediction against `alloc3_desc()` and the last quiz question.

<Quiz id="q8" />

The setup is complete when `virtio_disk_init()` returns: the device knows where the queue is, and the driver knows which descriptors are free. [The next chapter](/xv6-disk-request-end-to-end) fills three of them with a real request, rings the doorbell and follows the interrupt that brings the answer back. The site's tour of [a disk read end to end](https://xv6.jyotiprakash.org/tours/29-a-disk-read-end-to-end.html) walks the same path one step at a time.
