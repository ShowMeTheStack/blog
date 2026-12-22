---
title: "Device Drivers III: One Disk Read from bread to the Interrupt"
slug: "xv6-disk-request-end-to-end"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 turns one buffer-cache miss into a virtio request: the chain of three descriptors, the fences and the doorbell, the sleep on the buffer, and the interrupt that completes the request and wakes the reader."
tags: [xv6, risc-v, virtio, device-drivers, interrupts, sleep-wakeup, dma, kernel]
series: "xv6"
series_order: 31
teaches: [xv6-virtio-disk-rw, xv6-three-descriptor-chain, xv6-avail-ring-notify, xv6-virtio-disk-intr, xv6-disk-sleep-wakeup, xv6-disk-read-lifecycle]
mentions: [io-request-lifecycle, dma-cycle-stealing-burst, claim-complete]
prerequisites: [xv6-virtio-queues, the-kernel-io-subsystem]
merged_from: []
---

When the buffer cache misses, the process that called `bread()` needs 1024 bytes that exist only on the disk. [The previous chapter](/xv6-virtio-queues) built the machinery for asking: a table of eight descriptors shared with the device, an available ring that the driver writes and a used ring that the device writes. This chapter sends one request through that machinery. The driver describes the read in three descriptors, publishes it and rings the device's doorbell. The process sleeps while the device copies the block into memory, and an interrupt handler wakes the process, which returns with its block.

The operating systems series tells the same path in general terms as the [life of a read](/the-kernel-io-subsystem#life-of-a-read). Here every step is a line of xv6.

**Prerequisites:** the virtio queues chapter for [the descriptor table and the two rings](/xv6-virtio-queues#virtqueue) and for [`alloc3_desc()`](/xv6-virtio-queues#alloc); [the buffer cache](/xv6-disk-layout-and-buffer-cache#bread-brelse) for `bread()`; [sleep and wakeup](/xv6-sleep-and-wakeup#sleep-prepare) for `sleep_prepare()` and `sleep()`; [device interrupts](/xv6-device-interrupts-and-kerneltrap#devintr) for `devintr()`.

## One read, start to finish {#overview}

A `read()` of a file passes through `sys_read()` and `fileread()` to `readi()`, which works out which disk block holds the requested bytes and asks the buffer cache for it:

```c id="bread-up"
struct buf *
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if (!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}
```

Full function: [`bread()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/bio.c#L91-L102).

[`bget()`](/xv6-disk-layout-and-buffer-cache#bget) returns the buffer locked. If the buffer was recycled for this block, its `valid` flag is 0, and `bread()` calls `virtio_disk_rw(b, 0)`, where the second argument 0 means read. That call returns only when the block's bytes are in `b->data`. Writes use the same function: `bwrite()` calls `virtio_disk_rw(b, 1)`, and only the log calls `bwrite()`. Everything in this chapter applies to both directions, and the text says where they differ.

Figure 1 shows the whole path for block 42. Two flows of control share the work. The reading process runs the top half: it builds the request, starts the device and sleeps. The interrupt handler runs the bottom half: it notices the completion and wakes the reader. They meet at two things, the flag `b->disk` and the sleep channel `b`. The [console driver](/xv6-console-and-uart#halves) splits its work between the same two halves.

![Ten steps in time order, each tagged with who runs it. Process: readi() needs block 42 and bread() calls bget(), which misses. Process: virtio_disk_rw(b, 0) builds three descriptors with a header saying read sector 84. Process: it puts the head into the available ring, fences, adds 1 to idx, fences and notifies. Process: sleep_prepare(b), release of the disk lock, sleep(). Scheduler: the hart runs another process or waits for an interrupt. Device: it reads sectors 84 and 85, copies them into b->data by DMA, writes status 0 and the used ring. Interrupt: the PLIC, a trap and devintr(), where plic_claim() returns 1. Interrupt: virtio_disk_intr() sets b->disk to 0 and calls wakeup(b), then plic_complete(1). Scheduler: the reader is RUNNABLE and the scheduler switches to it. Process: free_chain() and release; bread() sets valid and readi() copies the bytes out.](figures/end-to-end.svg)

*Figure 1. One read of block 42. The process runs the first four steps and the last one; the device and the interrupt handler run in between while the process sleeps.*

## From a block number to a sector {#sector}

A virtio block device addresses its storage in sectors of 512 bytes, whatever block size the file system above it uses. The request header, the first thing the device reads, names the sector:

```c id="blkreq-up"
#define VIRTIO_BLK_T_IN  0 // read the disk
#define VIRTIO_BLK_T_OUT 1 // write the disk

// the format of the first descriptor in a disk request.
// to be followed by two more descriptors containing
// the block, and a one-byte status.
struct virtio_blk_req {
  uint32 type; // VIRTIO_BLK_T_IN or ..._OUT
  uint32 reserved;
  uint64 sector;
};
```

From [kernel/virtio.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio.h#L89-L99).

The header is 16 bytes: a 4-byte type, 4 reserved bytes and an 8-byte sector number. The type names the direction as seen from memory: IN (0) moves data into memory, which is a disk read, and OUT (1) moves data out of memory onto the disk.

xv6's blocks are `BSIZE` = 1024 bytes, two sectors each, so [the first line](xv6:kernel/virtio_disk.c#L218) of `virtio_disk_rw()` converts:

$$
\text{sector} = \text{blockno} \cdot \frac{\text{BSIZE}}{512} = 42 \cdot 2 = 84.
$$

Block 42 starts at byte $84 \cdot 512 = 43008$ of the disk image, which is also $42 \cdot 1024$. The header names only the first sector. The length of the data buffer, 1024 bytes, tells the device to transfer sectors 84 and 85.

<Quiz id="q1" />

## Three descriptors for one request {#chain}

`virtio_disk_rw()` first takes the driver's lock and three free descriptors:

```c id="rw-alloc-up"
void
virtio_disk_rw(struct buf *b, int write)
{
  uint64 sector = b->blockno * (BSIZE / 512);

  acquire(&disk.vdisk_lock);

  // the spec's Section 5.2 says that legacy block operations use
  // three descriptors: one for type/reserved/sector, one for the
  // data, one for a 1-byte status result.

  // allocate the three descriptors.
  int idx[3];
  while (1) {
    if (alloc3_desc(idx) == 0) {
      break;
    }
    sleep_prepare(&disk.free[0]);
    release(&disk.vdisk_lock);
    sleep();
    acquire(&disk.vdisk_lock);
  }
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L215-L236).

`disk.vdisk_lock` is a spinlock that protects the queue and the driver's bookkeeping. Holding it also keeps interrupts off on this hart, as every spinlock does in xv6. If [`alloc3_desc()`](/xv6-virtio-queues#alloc) cannot find three free descriptors, it gives back the ones it took, and the process sleeps on the address of `disk.free[0]`, a channel that stands for "a descriptor was freed". `free_desc()` calls `wakeup(&disk.free[0])` every time it frees one, and the woken process tries again. With eight descriptors and three per request, at most two requests are in flight, [as the previous chapter counted](/xv6-virtio-queues#alloc), so a third reader waits here.

Next the driver fills in the header. It lives in `disk.ops`, indexed by the head of the chain, so each request in flight has its own:

```c id="rw-header-up"
  struct virtio_blk_req *buf0 = &disk.ops[idx[0]];

  if (write)
    buf0->type = VIRTIO_BLK_T_OUT; // write the disk
  else
    buf0->type = VIRTIO_BLK_T_IN; // read the disk
  buf0->reserved = 0;
  buf0->sector = sector;

  disk.desc[idx[0]].addr = (uint64)buf0;
  disk.desc[idx[0]].len = sizeof(struct virtio_blk_req);
  disk.desc[idx[0]].flags = VRING_DESC_F_NEXT;
  disk.desc[idx[0]].next = idx[1];
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L241-L253).

The first descriptor points at the header: 16 bytes, flag `NEXT`, followed by `idx[1]`. The address is the header's kernel virtual address used as a physical one, which works because the kernel maps RAM at equal virtual and physical addresses, [the direct map](/xv6-virtio-queues#dma) that the previous chapter relied on for DMA. The second and third descriptors describe the data and the status byte:

```c id="rw-data-up"
  disk.desc[idx[1]].addr = (uint64)b->data;
  disk.desc[idx[1]].len = BSIZE;
  if (write)
    disk.desc[idx[1]].flags = 0; // device reads b->data
  else
    disk.desc[idx[1]].flags = VRING_DESC_F_WRITE; // device writes b->data
  disk.desc[idx[1]].flags |= VRING_DESC_F_NEXT;
  disk.desc[idx[1]].next = idx[2];

  disk.info[idx[0]].status = 0xff; // device writes 0 on success
  disk.desc[idx[2]].addr = (uint64)&disk.info[idx[0]].status;
  disk.desc[idx[2]].len = 1;
  disk.desc[idx[2]].flags = VRING_DESC_F_WRITE; // device writes the status
  disk.desc[idx[2]].next = 0;
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L255-L268).

The data descriptor covers the buffer's 1024 bytes in place. The device copies straight into or out of the buffer cache by [DMA](/io-hardware-interrupts-and-dma#dma), and no extra copy is made. The flag `VRING_DESC_F_WRITE` is named from the device's point of view, and this trips up many readers. On a disk read the device writes memory, so the data descriptor carries `WRITE`. On a disk write the device only reads `b->data`, and the flag is clear. The status descriptor always carries `WRITE`, because the device always writes the status. It has no `NEXT` flag, which ends the chain; its `next` field of 0 is ignored.

Before handing over the chain, the driver sets the status byte to 0xff, and the device later overwrites it. It writes 0 for success, 1 for an I/O error and 2 for an unsupported request. A value of 0xff is none of these, so a status the device never wrote cannot be mistaken for success.

The virtio standard requires this order: every buffer the device reads comes before every buffer it writes. Figure 2 shows both chains for block 42 when the allocator hands out descriptors 0, 1 and 2.

![Two tables of three descriptors. Reading block 42 with virtio_disk_rw(b, 0): descriptor 0 points at disk.ops[0], 16 bytes, flag NEXT, read by the device; descriptor 1 points at b->data, 1024 bytes, flags NEXT and WRITE, written by the device; descriptor 2 points at the status byte, 1 byte, flag WRITE, written by the device; the header holds type 0 (IN) and sector 84. Writing block 42 with virtio_disk_rw(b, 1): the same, except that descriptor 1 has only NEXT and the device reads it, and the header holds type 1 (OUT). The chain is 0 to 1 to 2, and the status byte starts as 0xff before the device writes it.](figures/chains.svg)

*Figure 2. The chains for reading and for writing block 42. Only the data descriptor's flags and the header's type differ.*

<Quiz id="q2" />

## Publishing the request and ringing the doorbell {#notify}

The chain is ready, but the device does not know about it yet. Publishing it takes three stores, separated by two fences:

```c id="rw-post-up"
  // record struct buf for virtio_disk_intr().
  b->disk = 1;
  disk.info[idx[0]].b = b;

  // tell the device the first index in our chain of descriptors.
  disk.avail->ring[disk.avail->idx % NUM] = idx[0];

  io_fence();

  // tell the device another avail ring entry is available.
  disk.avail->idx += 1; // not % NUM ...

  io_fence();

  *R(VIRTIO_MMIO_QUEUE_NOTIFY) = 0; // value is queue number
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L270-L284).

The first two lines prepare for the completion. `b->disk = 1` says that the device owns the buffer until further notice. `disk.info[head].b = b` lets the interrupt handler, which learns only the head of a finished chain, find the buffer. Both are written before the request is published, so a completion always finds them set.

Then the head goes into the next entry of the available ring, `ring[idx % NUM]`, and `idx` grows by one. The counter itself is never reduced modulo `NUM`, as the comment says; [the previous chapter](/xv6-virtio-queues#virtqueue) explains why a free-running 16-bit counter works.

**The fences.** The device is a second observer of memory, and on RISC-V a hart may make two of its stores to different addresses visible to other observers in the opposite order. `io_fence()` is the instruction `fence iorw, iorw`, which orders every earlier memory and device access of the hart before every later one, as [the previous chapter](/xv6-virtio-queues#dma) showed; the RISC-V course explains [fences for memory-mapped I/O](/riscv-loads-stores-and-memory-ordering#mmio). Each fence here protects one step, as Figure 3 shows for a ring whose `idx` is 6.

![Program order of the stores that post one request when avail->idx is 6 and the head is 0: avail->ring[6 % 8] = 0, then io_fence(), then avail->idx += 1, which makes it 7, then io_fence(), then the write of 0 to QUEUE_NOTIFY. Without the first fence the device may see idx 7 while ring[6] still holds an old head, and start the wrong chain. Without the second fence the notify may arrive while idx still reads 6; the device finds nothing new, and the request waits for a later notify.](figures/fences.svg)

*Figure 3. The two fences in `virtio_disk_rw()`. Each one keeps the device from acting on a half-published request.*

- The first fence makes the ring entry, and every descriptor, header and status byte written before it, visible before the new `idx`. Without it the device could read `idx` 7, look at `ring[6]`, find an old head there and run an old chain again.
- The second fence makes the new `idx` visible before the notification. Without it the device could react to the notification, read `idx` as 6 and find no new work. The request would then sit in the ring until some later request's notification, and if no other request comes, the reader sleeps forever.

The fence's `"memory"` clobber also stops the compiler from moving loads and stores across it, which matters because the queue's memory is not declared `volatile`.

**The doorbell.** The last line writes the queue's number, 0, to the `QueueNotify` register at offset 0x050 of the device's register page at `VIRTIO0`. The value says which queue has news; the ring says what the news is. Under QEMU the store leaves the guest's code and runs QEMU's device model at once, which reads the available ring and starts the transfer. On real hardware the notification is a write that travels over the bus to the controller. xv6 notifies on every request and leaves the available ring's flags at 0, which asks the device to notify it of every completion. It refused `VIRTIO_RING_F_EVENT_IDX` when it [negotiated features](/xv6-virtio-queues#features) at boot, and it never reads the used ring's flags.

> [!DEEPER] Going deeper
> **Notification suppression.** A driver that keeps many requests in flight does not want to write the doorbell for each one, and a device that completes many does not want to interrupt for each one. Virtio offers two mechanisms. Without `VIRTIO_RING_F_EVENT_IDX`, each side sets a flag in its own ring: the device sets `VIRTQ_USED_F_NO_NOTIFY` in the used ring while it is busy anyway, and the driver sets `VIRTQ_AVAIL_F_NO_INTERRUPT` in the available ring while it polls. With `EVENT_IDX`, each side publishes the index at which it next wants to hear from the other. Linux's virtio-blk driver adds a batch of requests to the ring and then calls `virtqueue_kick_prepare()`, which reads these hints to decide whether a notification is needed at all. xv6 makes one synchronous request per process. It refuses `EVENT_IDX`, never sets `VIRTQ_AVAIL_F_NO_INTERRUPT` and ignores any `VIRTQ_USED_F_NO_NOTIFY` the device sets, so it writes the doorbell for every request and the device notifies it of every completion.
>
> **Older xv6.** Earlier releases called `__sync_synchronize()` at the same two places and slept with `sleep(b, &disk.vdisk_lock)`, which released the lock inside the call. `io_fence()` states the intent in the instruction, since `fence iorw, iorw` names device input and output as well as memory reads and writes, and the split `sleep_prepare()` and `sleep()` make the caller release the lock itself.

<Quiz id="q3" />

## Sleeping on the buffer {#sleep}

The request is now the device's business. The reader waits for it:

```c id="rw-wait-up"
  // Wait for virtio_disk_intr() to say request has finished.
  while (b->disk == 1) {
    sleep_prepare(b);
    release(&disk.vdisk_lock);
    sleep();
    acquire(&disk.vdisk_lock);
  }

  disk.info[idx[0]].b = 0;
  free_chain(idx[0]);

  release(&disk.vdisk_lock);
}
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L286-L298).

This is the sleep loop of [the sleep and wakeup chapter](/xv6-sleep-and-wakeup#sleep-prepare), with the buffer's address as the channel, `b->disk == 1` as the condition and `disk.vdisk_lock` as the lock that protects the condition. The driver has two such pairs:

| | completion | free descriptors |
|---|---|---|
| channel | `b` | `&disk.free[0]` |
| sleeps while | `b->disk == 1` | `alloc3_desc()` fails |
| lock | `disk.vdisk_lock` | `disk.vdisk_lock` |
| woken by | `virtio_disk_intr()` | `free_desc()` |

![Two lanes in time order. Left, the reader in virtio_disk_rw(): post and notify with the lock held; sleep_prepare(b), so the channel is b; release of the lock; sleep(), which finds the channel still b and marks the process SLEEPING; later acquire of the lock, RUNNING again, and the test b->disk == 0, which leaves the loop. A dashed box between release and sleep() says that a wakeup there makes sleep() return at once. Right, the interrupt handler virtio_disk_intr(): b->disk = 0 with the lock held, then wakeup(b), which sets the channel to 0 and the reader RUNNABLE; an arrow leads from wakeup to the sleeping reader.](figures/sleep-wakeup.svg)

*Figure 4. The sleep and wakeup pair of one request. The reader registers its channel before it lets go of the lock, so the handler's wakeup cannot be lost.*

Figure 4 follows the pair through time. Four questions about it come up often in vivas and interviews.

**Why can the wakeup not be lost?** The interrupt handler sets `b->disk` and calls `wakeup(b)` while holding `disk.vdisk_lock`. The reader tests `b->disk` and calls `sleep_prepare(b)` while holding the same lock. So either the handler runs entirely before the test, and the loop never sleeps, or it runs after `sleep_prepare()` and finds the reader's channel set. If the wakeup comes in the window between `release()` and `sleep()`, it clears the channel, and `sleep()` sees the cleared channel and returns at once. The sleep and wakeup chapter [proves this for every order](/xv6-sleep-and-wakeup#proof).

**Why sleep on the buffer?** Each request in flight has its own buffer, so `b` is a channel that names exactly one request. When two readers wait and one request completes, `wakeup(b)` makes only the right reader runnable. A single channel for the whole disk would also be correct, because each reader re-tests its own `b->disk`, but every completion would wake every waiter, and all but one would go straight back to sleep.

**Why a loop?** `sleep()` can return before the request is done. The plainest case is a kill: `kkill()` marks a sleeping process RUNNABLE. The disk wait never looks at `p->killed`, so the killed process tests `b->disk`, finds it still 1 and goes back to sleep. A process killed in the middle of a disk read finishes the read and dies later, on its way back to user space. It cannot leave early, because the device is still going to write into `b->data`, and the descriptors must stay allocated until it has.

**What does the sleeper hold?** It holds the buffer's sleep-lock, taken in `bget()`, so no other process can use the buffer while the device fills it. It holds no spinlock: it released `disk.vdisk_lock` before `sleep()`, and [`sched()`](/xv6-scheduler-and-swtch#sched) panics if a process switches away holding any spinlock besides its own `p->lock`. While it sleeps, its hart runs the scheduler, which picks another runnable process or, finding none, stops in a `wfi` instruction until an interrupt is pending.

Once the loop ends, the reader clears `info[head].b`, frees its three descriptors with `free_chain()` and releases the lock. Each `free_desc()` inside `free_chain()` calls `wakeup(&disk.free[0])`, which wakes any reader waiting for descriptors.

**Problem.** Processes A, B and C call `bread()` for blocks 10, 20 and 30, in that order, at about the same time, and none of the blocks is cached. Describe the descriptor table after all three have entered `virtio_disk_rw()` and before any request completes. The device then completes B's request and after it A's. When does C's request start, and which descriptors does it get?

> [!SOLUTION] Show solution
>
> 1. A takes the lowest free descriptors, 0, 1 and 2, so its head is 0. B takes 3, 4 and 5, head 3. Both post their heads and sleep on their buffers.
> 2. C's `alloc3_desc()` takes 6 and 7, finds no third descriptor, gives both back and returns -1. C sleeps on `&disk.free[0]` and holds no descriptor. Six descriptors are in use and two are free, and the available ring has two new entries.
> 3. The interrupt handler finds B's head 3 and then A's head 0 in the used ring and wakes B and A. Neither frees anything in the handler.
> 4. Whichever of A and B runs first calls `free_chain()`. Its three calls to `free_desc()` each call `wakeup(&disk.free[0])`, which makes C RUNNABLE.
> 5. When C runs, it re-acquires the lock and takes the three lowest free descriptors: 3, 4 and 5 if only B has freed its chain by then, and 0, 1 and 2 if A has freed its chain. Either way C's head goes into the third new entry of the available ring.

<Quiz id="q4" />

<Quiz id="q5" />

## What the device does {#device}

On the notification, QEMU's virtio-blk model compares the available ring's `idx` with the last value it saw, finds one new entry and reads its head. It follows the chain through the descriptor table, reads the header (type IN, sector 84), reads 1024 bytes at offset 43008 of the image file and copies them into `b->data`, the physical address in the second descriptor. Then it writes 0 into the status byte.

It reports the completion in the used ring. The element holds `id`, the head of the chain, and `len`, the number of bytes the device wrote into the chain's writable buffers. For a read that is the data and the status, $1024 + 1 = 1025$ bytes. For a write it is the status byte alone, so 1. xv6 never reads `len`. The device writes the element first and then increases `used->idx`, the mirror of the driver's order for the available ring.

Last, it sets bit 0 of its `InterruptStatus` register, "the used ring changed", and raises its interrupt line, which is PLIC source 1 on QEMU's virt machine. For a write, the same steps run with the data going from `b->data` to the image. Because xv6 refused `VIRTIO_BLK_F_FLUSH` and `VIRTIO_BLK_F_CONFIG_WCE` when it [negotiated features](/xv6-virtio-queues#features), the device keeps its cache in writethrough mode, so a completed write is in the image file when the status says 0. The device may complete requests in any order. The used ring carries the head of each finished chain for that reason.

## The interrupt {#intr}

The PLIC passes source 1 to every hart, since [`plicinithart()`](xv6:kernel/plic.c#plicinithart) enables it for each hart's supervisor context with a threshold below the source's priority. A hart with supervisor interrupts enabled traps, through `usertrap()` if it was running user code or `kerneltrap()` if it was in the kernel, and both call [`devintr()`](/xv6-device-interrupts-and-kerneltrap#devintr):

```c id="devintr-up"
  if (scause == 0x8000000000000009L) {
    // this is a supervisor external interrupt, via PLIC.

    // irq indicates which device interrupted.
    int irq = plic_claim();

    if (irq == UART0_IRQ) {
      uartintr();
    } else if (irq == VIRTIO0_IRQ) {
      virtio_disk_intr();
    } else if (irq) {
      printk("unexpected interrupt irq=%d\n", irq);
    }

    // the PLIC allows each device to raise at most one
    // interrupt at a time; tell the PLIC the device is
    // now allowed to interrupt again.
    if (irq)
      plic_complete(irq);

    return 1;
```

From [kernel/trap.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L192-L212), part of [`devintr()`](xv6:kernel/trap.c#devintr).

The cause is a supervisor external interrupt (code 9 with the interrupt bit set). `plic_claim()` reads the hart's claim register and gets 1, `VIRTIO0_IRQ`. If several harts take the trap at once, only one of them claims source 1; the others read 0 and do nothing. After the handler, `plic_complete(1)` tells the PLIC that the source may interrupt again. The RISC-V course describes [the claim and complete protocol](/riscv-plic#claim-complete) in detail.

The handler starts by acknowledging the device:

```c id="intr-ack-up"
void
virtio_disk_intr()
{
  acquire(&disk.vdisk_lock);

  // the device won't raise another interrupt until we tell it
  // we've seen this interrupt, which the following line does.
  // this may race with the device writing new entries to
  // the "used" ring, in which case we may process the new
  // completion entries in this interrupt, and have nothing to do
  // in the next interrupt, which is harmless.
  *R(VIRTIO_MMIO_INTERRUPT_ACK) = *R(VIRTIO_MMIO_INTERRUPT_STATUS) & 0x3;

  io_fence();
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L300-L313).

`InterruptStatus` has two bits: bit 0 for "the used ring changed" and bit 1 for "the configuration changed". Writing the bits that were set into `InterruptACK` clears them, and the device lowers its line. The race in the comment is harmless because of how the loop below works. A completion that the device adds after the acknowledgement either shows up in this handler's loop, which reads `used->idx` afresh on every test, or raises a new interrupt whose handler then finds nothing to do.

Can the handler deadlock with `virtio_disk_rw()` on the same hart, since both take `disk.vdisk_lock`? It cannot, because [`acquire()` turns interrupts off](/xv6-spinlocks#why-interrupts-off) on its hart, through [`push_off()`](/xv6-spinlocks#push-off), until the matching `release()`, so a disk interrupt never arrives on a hart that holds the lock. It may arrive on another hart, which then spins briefly until the lock is free.

The rest of the handler walks the used ring:

```c id="intr-loop-up"
  // the device increments disk.used->idx when it
  // adds an entry to the used ring.

  while (disk.used_idx != disk.used->idx) {
    io_fence();
    int id = disk.used->ring[disk.used_idx % NUM].id;

    if (disk.info[id].status != 0)
      panic("virtio_disk_intr status");

    struct buf *b = disk.info[id].b;
    b->disk = 0; // disk is done with buf
    wakeup(b);

    disk.used_idx += 1;
  }

  release(&disk.vdisk_lock);
}
```

From [kernel/virtio_disk.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/virtio_disk.c#L315-L333).

`disk.used_idx` is the driver's own count of completions it has handled; `disk.used->idx` is the device's count of completions it has posted. Every element between the two is a finished request. The fence at the top of the loop orders the read of `used->idx` before the read of the element, the mirror image of the device writing the element before the index. For each element the handler takes the head `id`, checks the status byte, finds the buffer through `info[id].b`, clears `b->disk` and wakes the sleeper. xv6 has no recovery path for a failed transfer, so a nonzero status stops the kernel with a panic.

The handler does not free the descriptors. The woken reader frees them itself, after it has stopped looking at `info[head]`. This keeps the handler short and leaves each chain owned by one process from allocation to release.

Because the loop runs until the counters agree, one interrupt can complete several requests, in whatever order the device finished them. Figure 5 shows two requests that finish out of order before the hart takes the interrupt.

![Three moments. A reads block 10 with head 0 and B writes block 20 with head 3, posted in that order: avail->idx 6, used->idx 4, disk.used_idx 4; the available ring holds 0 in entry 4 and 3 in entry 5, and used ring entries 4 and 5 are old. The device finished B first, then A: used->idx 6, used entry 4 holds id 3 and entry 5 holds id 0. After virtio_disk_intr(): the loop ran twice, woke B and then A, and disk.used_idx is 6.](figures/two-completions.svg)

*Figure 5. Two completions in the opposite order of their requests, handled by one interrupt. The `id` in each used element, through `info[id].b`, names the buffer to wake.*

**Problem.** Process A reads block 10 and then process B writes block 20, with nothing else in flight. Both ring counters and `disk.used_idx` are 4 before A posts. The device finishes B's request first and then A's, and both finish before the hart takes the interrupt. Give each request's sector and head, the ring entries, and what `virtio_disk_intr()` does. What happens if the device raises a second interrupt afterwards?

> [!SOLUTION] Show solution
>
> 1. A's header names sector $10 \cdot 2 = 20$; `alloc3_desc()` hands it descriptors 0, 1 and 2, so its head is 0. B's header names sector $20 \cdot 2 = 40$ with type OUT; it gets descriptors 3, 4 and 5, head 3, and its data descriptor has no `WRITE` flag.
> 2. A writes `avail->ring[4 % 8]` = 0 and B writes `avail->ring[5 % 8]` = 3, so `avail->idx` goes from 4 to 6.
> 3. The device writes used element $4 \bmod 8 = 4$ with id 3 (B) and element $5 \bmod 8 = 5$ with id 0 (A), raising `used->idx` from 4 to 6.
> 4. The handler acknowledges the interrupt. Its loop runs twice: for element 4 it finds `info[3].b`, B's buffer, and wakes B; for element 5 it finds `info[0].b` and wakes A. `disk.used_idx` ends at 6. Each reader then re-acquires the lock in turn, finds its own `b->disk` at 0 and frees its own chain.
> 5. A second interrupt finds `disk.used_idx` equal to `used->idx`, so the loop body never runs. The handler acknowledges and returns, which is the harmless case the comment describes.

<Quiz id="q6" />

## Back in the reader {#return}

`wakeup(b)` only marks the reader RUNNABLE. Some time later the scheduler on one of the harts chooses it, possibly a different hart from the one it slept on, and `swtch()` returns into `sched()` and then `sleep()`. The reader re-acquires the lock, finds `b->disk` at 0 and leaves the loop. It clears `info[head].b`, frees its chain and releases the lock. Back in `bread()`, `b->valid` becomes 1 and the locked buffer goes up to `readi()`, which copies the requested bytes to the user's buffer with `either_copyout()` and releases the buffer. `fileread()` returns the count to `sys_read()`, and the process goes back to user space. The whole round trip crosses the boundary between user and kernel twice, once at the system call and once at its return.

Where the interrupt itself is taken depends on what the harts are doing. A hart idling in the scheduler sits in `wfi` with interrupts off, which is allowed because [`wfi`](/riscv-privilege-levels#wfi) resumes on a pending interrupt even when interrupts are disabled. At the top of its loop the scheduler turns interrupts on for a moment, the trap enters `kerneltrap()` with no current process, and the handler's `wakeup(b)` makes the reader RUNNABLE, so the same loop can pick it a moment later. A hart running a user program takes the trap through `usertrap()`. `devintr()` returns 1 for a device interrupt and 2 for the timer, and both trap handlers call `yield()` only for 2. The interrupted program therefore carries on, and the reader waits until some hart's scheduler scans the process table: an idle hart as soon as it leaves `wfi`, a busy one after its next timer interrupt.

Counting what one cache miss cost makes the price of a disk read concrete: one device register write for the notification, one interrupt with one claim and one complete, one sleep and one wakeup, two context switches (away from the reader and back to it), and 1024 bytes moved by DMA without the CPU. On a disk with moving parts the wait is milliseconds; under QEMU it is short, but the code path is the same. A buffer cache hit costs none of these.

The site xv6, line by line, walks this path in its tour [a disk read end to end](https://xv6.jyotiprakash.org/tours/29-a-disk-read-end-to-end.html), and its concept page on [the life of an I/O request](xv6:concept/io-request-lifecycle) links each step to [virtio_disk_rw()](xv6:kernel/virtio_disk.c#virtio_disk_rw) and [virtio_disk_intr()](xv6:kernel/virtio_disk.c#virtio_disk_intr).

<Quiz id="q7" />

## Lab: the requests behind wc and ln {#lab}

This lab makes the driver print every request a command makes, so that the steps of this chapter show up on the console.

**Read.** [virtio_disk_rw()](xv6:kernel/virtio_disk.c#virtio_disk_rw) and [virtio_disk_intr()](xv6:kernel/virtio_disk.c#virtio_disk_intr), and [bread()](xv6:kernel/bio.c#bread) above them.

**Change.** Apply the patch below to `kernel/virtio_disk.c`. `virtio_disk_rw()` prints the direction, block, sector and head after it notifies the device, and a line when its wait is over; `virtio_disk_intr()` prints one line per completion. Process 1 is `init` and process 2 is the shell, and a child of the shell keeps the name `sh` until its `exec()` has loaded the new program, so the trace leaves out the reads that load programs and shows only the requests the commands themselves make. One global flag is enough for one process at a time on one hart.

<details><summary>Full patch</summary>

```diff id="disktrace-diff"
--- a/kernel/virtio_disk.c
+++ b/kernel/virtio_disk.c
@@ -17,2 +17,3 @@
 #include "virtio.h"
+#include "proc.h"
 
@@ -213,2 +214,4 @@
 }
+
+static int tracing; // this request comes from a command
 
@@ -220,2 +223,4 @@
   acquire(&disk.vdisk_lock);
+  struct proc *p = myproc();
+  tracing = p->pid > 2 && strncmp(p->name, "sh", 16) != 0;
 
@@ -284,2 +289,5 @@
   *R(VIRTIO_MMIO_QUEUE_NOTIFY) = 0; // value is queue number
+  if (tracing)
+    printk("rw: %s block %d sector %ld head %d\n",
+           write ? "write" : "read", b->blockno, sector, idx[0]);
 
@@ -293,2 +301,4 @@
 
+  if (tracing)
+    printk("rw: block %d done\n", b->blockno);
   disk.info[idx[0]].b = 0;
@@ -326,2 +336,4 @@
     b->disk = 0; // disk is done with buf
+    if (tracing)
+      printk("intr: head %d block %d\n", id, b->blockno);
     wakeup(b);
```

</details>

**Run.** Start from a fresh disk image, so that the file system is the one mkfs made: `rm -f fs.img`, then boot with `make qemu CPUS=1` and count the words of the README twice.

**Observe.**

```text id="disktrace-out"
$ wc README
rw: read block 48 sector 96 head 0
intr: head 0 block 48
rw: block 48 done
rw: read block 49 sector 98 head 0
intr: head 0 block 49
rw: block 49 done
rw: read block 50 sector 100 head 0
intr: head 0 block 50
rw: block 50 done
48 336 2441 README
$ wc README
48 336 2441 README
```

Each request takes descriptors 0, 1 and 2, because nothing else is in flight, so its head is 0, and each sector is twice its block number. The three lines of a request always come in this order. The first is printed with the disk lock held and interrupts off on the only hart, so the interrupt can be taken only after it, and the reader runs again only after the interrupt has woken it.

`wc` reads the file 512 bytes at a time, but the disk sees only three requests, one per block of the 2441-byte file, which sits in blocks 48 to 50 right after the root directory's block 47. The second `wc README` makes no request at all, because the three blocks are still in the buffer cache.

**Check.** Now make a second name for the file with `ln README r`. The link changes README's inode, which lives in block 33, and adds an entry to the root directory in block 47, inside one [log transaction](/xv6-logging#commit). Before you run it, predict the requests: which blocks, which direction, and in what order. Then run it and compare.

> [!SOLUTION] Show solution
>
> ```text id="ln-out"
> $ ln README r
> rw: write block 3 sector 6 head 0
> intr: head 0 block 3
> rw: block 3 done
> rw: write block 4 sector 8 head 0
> intr: head 0 block 4
> rw: block 4 done
> rw: write block 2 sector 4 head 0
> intr: head 0 block 2
> rw: block 2 done
> rw: write block 33 sector 66 head 0
> intr: head 0 block 33
> rw: block 33 done
> rw: write block 47 sector 94 head 0
> intr: head 0 block 47
> rw: block 47 done
> rw: write block 2 sector 4 head 0
> intr: head 0 block 2
> rw: block 2 done
> ```
>
> 1. Every block `ln` needs is already in the buffer cache, so it makes no reads. Its six requests are all writes, so each data descriptor went to the device without the `WRITE` flag. Blocks 33 and 47 were read at boot, when the root directory was first searched. The log blocks were cached at boot, when init (process 1, not traced) created `console` on the fresh image in a transaction of its own. On an image that has booted before, `console` already exists, and the trace starts with reads of blocks 3 and 4.
> 2. `commit()` first copies the two changed blocks into the log's slots: block 33 into block 3 and block 47 into block 4.
> 3. It then writes the log header, block 2, which now records two blocks. This write is the commit point.
> 4. It installs the blocks at their homes, 33 and then 47, and finally writes the header again with a count of 0.
> 5. The process waited for each write before it started the next, so the six requests went to the disk one at a time, each with head 0.

<Quiz id="q8" />
