---
title: "DMA Attacks and IOMMUs: Other Initiators on the Bus"
slug: "dma-attacks-and-iommus"
date: "2026-12-23"
updated: "2026-12-23"
description: "PMP, the MPU and the MMU check only what the core issues. A DMA engine, a plugged-in Thunderbolt device or malware on a peripheral's own processor reaches memory without them. This chapter teaches DMA attacks, how an IOMMU translates and checks device accesses, why Thunderclap still broke systems with the IOMMU on, and what a microcontroller without an IOMMU can do."
tags: [hardware-security, dma, iommu, thunderbolt, pcie, thunderclap, risc-v, iopmp, memory-isolation]
series: "Hardware Security"
series_order: 39
teaches: [hws-dma-attack, hws-iommu-translation, hws-iommu-pitfalls-thunderclap, hws-mcu-dma-isolation]
mentions: [hws-dma-as-initiator, stale-data-and-dma, nested-paging]
prerequisites: [cheriot-for-microcontrollers, io-hardware-interrupts-and-dma]
merged_from: []
---

Every protection unit in this part so far sits inside the core: [PMP](/riscv-pmp#check) and [Smepmp](/smepmp-machine-mode-lockdown) in the hart's load-store path, the [MPU](/cortex-m-exceptions-and-mpu#mpu) and the [SAU](/trustzone-m#attribution) in a Cortex-M, [CHERI bounds](/cheriot-for-microcontrollers#bus) in the register file. A chip has other initiators. A DMA engine, a network card, a GPU or a debug port issues its own reads and writes, and none of them passes through the core. This chapter is about what those initiators can do, what an IOMMU does about it, where the IOMMU has fallen short in practice, and what a microcontroller without one can do instead.

**Prerequisites:** [SoC anatomy](/soc-anatomy-for-security#dma) for initiators, targets and the DMA engine as a second initiator, and [I/O hardware](/io-hardware-interrupts-and-dma#dma) for how a transfer is programmed. Two-stage page tables appear once; [nested paging](/protection-virtual-everything#nested-paging) and [two-stage translation](/two-stage-translation#three-addresses) cover them.

## Why the core's checks miss a DMA transfer {#core-side}

An initiator starts bus transactions and a target answers them. The core is one initiator. A [DMA engine](/soc-anatomy-for-security#dma) is another: software writes a descriptor with a source, a destination and a length, a trigger starts the copy, the engine issues its own reads and writes, and an interrupt reports completion. The descriptor holds the addresses the engine will use, and on a system without an IOMMU those are physical addresses.

PMP, the MPU and the MMU all live in the core's path to memory. They decide what the core may touch. When a task programs a DMA channel, the only access they see is the task's store to the channel's registers, which the task is allowed to make. The engine's own reads and writes enter the interconnect through the engine's port and meet no check at all unless the chip puts one on that path.

![Top: the core with a PMP box inside it, and a DMA engine without any box, both connected to an interconnect bar. Below the bar, a memory with a shaded key region. An arrow from the core to the key is crossed out at the PMP; an arrow from the DMA engine goes straight to the key. Bottom: the same picture with an IOMMU box on the DMA engine's path and the engine's arrow crossed out at the IOMMU.](figures/dma-bypass.svg)

*Figure 1. The core's checks sit in the core. A DMA engine reaches memory through its own port, so a check for it must sit on its own path.*

Four kinds of attacker use this gap.

- **A [confused deputy](/trustzone-m#pin).** Software that may program the engine is tricked into writing a descriptor whose source is memory it may not read itself. A driver bug, a malicious third-party module or a task that was given a DMA channel for its own buffers all fit. On a microcontroller a single bad descriptor copies the keys out of protected SRAM or writes over the kernel.
- **A plugged-in initiator.** FireWire, PCI Express cards and Thunderbolt all let an external device issue memory transactions. The attacker needs physical access for seconds and no software on the machine.
- **Malware on a peripheral's own processor.** Network cards, graphics cards and management controllers run firmware on their own cores. Code there reads host memory by DMA and is invisible to anything the host runs.
- **A debug probe.** JTAG, SWD and the RISC-V Debug Module give an external probe a path to memory, either through the halted core or through a system bus access port that is an initiator in its own right. A chip that leaves the port open after manufacturing has handed out DMA to anyone with a cable; [debug ports](/debug-ports-as-attack-surface) have a chapter of their own.

The model below has a core, a DMA engine and, later, an IOMMU on the engine's path. With no IOMMU the engine's request for the key goes straight to memory:

```python id="dma-fn"
def dma(dev, op, addr, iommu=None, now=0, data=None):
    if iommu is None:
        pa, why = addr, "ok"             # the address goes straight to memory
    else:
        pa, why = iommu.translate(dev, addr, op, now)
    if pa is not None and op == "r":
        why += f"  data {mem.get(pa, 0):#_x}"
    if pa is not None and op == "w":
        mem[pa] = data
    print(f"t={now / 1000:5.1f} ms  dev {dev} {op} {addr:#011_x}  {why}")
```

```text id="bare-out"
-- no IOMMU: the engine reads the key
t=  0.0 ms  dev 5 r 0x8020_3000  ok  data 0xc0de_cafe
```

`dma()` is the engine: with no IOMMU it uses the address as given. The next sections put an IOMMU on that path and show where it has failed.

<Quiz id="q1" />

## Physical attacks: FireWire, PCI Express and Thunderbolt {#physical}

The first widely used DMA attacks came over FireWire. In 2004 Dornseif showed at PacSec that a FireWire controller performs physical-memory reads and writes on behalf of any node on the cable, so a laptop or an iPod plugged into a running computer could dump its memory and patch its login check. Tools that read keys from memory or get past a locked screen over FireWire followed, and the same trick was shown over ExpressCard and PCI Express slots.

Thunderbolt made this ordinary. It carries PCI Express over a cable to an external connector, and Thunderbolt 3 carries it over USB-C, the connector also used for charging and displays. A docking station, a charger or a projector can contain a small board that speaks PCI Express. It is a full initiator the moment it is plugged in, and it may announce any vendor and device identity it likes, which lets it choose the driver that will talk to it. In 2016 Frisk published PCILeech, a tool that turns a cheap PCI Express board into a memory reader and writer, and several generations of research platforms did the same.

Without an IOMMU such a device reads all of memory. It scans for disk-encryption keys, which have recognisable key schedules, it reads the screen buffer and the clipboard, and it writes over the code of the kernel's password check or inserts its own code. The defence vendors adopted was the IOMMU: Apple turned it on by default in 2012, and later Windows added Kernel DMA Protection for Thunderbolt ports and Linux turned the IOMMU on for them. What happened once the IOMMU was on is the subject of the Thunderclap section below.

## DMA malware inside the machine: DAGGER {#dma-malware}

A peripheral does not have to be plugged in by an attacker. In 2012 Stewin and Bystrov (DIMVA) described DMA malware, code that runs on a device's own processor and attacks the host, and built DAGGER, a keystroke logger that runs on Intel's Management Engine. The Management Engine is a separate processor in the chipset with its own memory, which the host cannot read, its own DMA path to host memory, and its own out-of-band network channel. Anti-virus software on the host cannot see it, and a firmware zero-day on the engine is all the attacker needs.

DAGGER has three parts. It searches host memory for the keyboard buffer, it copies every keystroke out of that buffer as it arrives, and it sends the keystrokes to the attacker over the engine's network channel. The host takes no part. The search is the interesting step. Address-space randomisation does not hide the buffer, because DMA works on physical addresses and nothing stops the malware from reading the kernel's page tables and walking them to find the data it wants. DAGGER ran against both Linux and Windows.

The authors also evaluated Intel's VT-d IOMMU as a countermeasure and reported its limits. An IOMMU has to be on before the malware runs, its tables have to be out of the device's reach, and the firmware that sets it up has to be trusted, which on a machine whose management engine is already compromised is a lot to ask. Still, a correctly configured IOMMU stops a device that only has DMA, and that is the mechanism to understand next.

<Quiz id="q2" />

## The IOMMU: page tables for devices {#iommu}

An IOMMU is an MMU for devices. Each transaction that arrives from a device carries an identity. The IOMMU looks up a context for that identity, the context points to page tables, and the tables translate the address the device used, the **I/O virtual address** (IOVA), to a physical address and say whether a read or a write is permitted. A translation found in the tables is kept in an **IOTLB**, a cache of recent translations, so that most transactions avoid the table walk. A translation that fails produces an error response to the device and a record for software. Intel's VT-d, AMD's AMD-Vi and Arm's SMMU all follow this pattern, and so does the RISC-V IOMMU.

The identity on PCI Express is the **requester ID**, 16 bits made of an 8-bit bus number, a 5-bit device number and a 3-bit function number, so $2^{16} = 65536$ identities are possible. VT-d indexes a root table of 256 entries by the bus number and a context table of 256 entries by device and function; the context entry holds the root of that device's page tables. The Arm SMMU reads a stream ID from the transaction and uses it the same way.

A worked example with friendly numbers. The kernel gives device 5 one page of a network buffer: it writes a table entry that maps IOVA page 0x1000 to physical page 0x8020_7000 with read permission, and it tells the device to fetch its packet from IOVA 0x1000. The device's read of IOVA 0x1234 reaches physical address 0x8020_7234, because the low 12 bits pass through unchanged. A read of IOVA 0x2000 finds no entry and faults. A write to IOVA 0x1000 finds the entry, fails the permission check and faults. A read of the key's physical address, 0x8020_3000, is just another IOVA with no entry.

The model's IOMMU is one method: find the device's table, find the page, check the permission, keep the result in the IOTLB. In the full program the method also serves a queue of unmapped pages and a flush timer, the lazy invalidation that the Thunderclap section explains; the version shown here leaves those two lines out.

```python id="translate"
    def translate(self, dev, iova, op, now):
        key = (dev, iova >> 12)
        if key not in self.iotlb:        # IOTLB miss: walk this device's table
            entry = self.tables.get(dev, {}).get(iova >> 12)
            if entry is None:
                return None, f"fault: no mapping for device {dev}"
            self.iotlb[key] = entry
        pa_page, perms = self.iotlb[key]
        if op not in perms:
            return None, "fault: " + op + " not permitted"
        return (pa_page << 12) | (iova & (PAGE - 1)), "ok"
```

The script runs three scenarios. The first is the mapped device from the worked example. The second maps the buffer page read-write and lets the device write past the buffer into a kernel pointer that shares the page. The third uses an IOMMU in lazy mode, which keeps a translation in its IOTLB for a while after the kernel unmaps the page, and the last two output lines give the length of that window at two unmap rates. The second and third scenarios are the two Thunderclap findings, and that section explains them and the numbers.

```python id="scenario"
print("-- IOMMU on, device 5 mapped read-only to its buffer page")
io = IOMMU()
io.map(5, 0x1000, 0x8020_7000, "r")
dma(5, "r", 0x1000, io)
dma(5, "r", 0x8020_3000, io)
dma(5, "w", 0x1000, io, data=0x41)

print("-- sub-page exposure: a receive buffer shares its page with a pointer")
io.map(5, 0x1000, 0x8020_7000, "rw")
dma(5, "w", 0x1800, io, data=0xBAD0_0000)
print(f"kernel function pointer is now {mem[0x8020_7800]:#_x}")

print("-- deferred invalidation: the mapping is gone, the IOTLB entry is not")
io = IOMMU(lazy=True)
io.map(5, 0x1000, 0x8020_7000, "r")
dma(5, "r", 0x1000, io, now=0)           # fills the IOTLB
io.unmap(5, 0x1000, now=0)
dma(5, "r", 0x1000, io, now=4_000)
dma(5, "r", 0x1000, io, now=12_000)
```

```text id="model-out"
-- IOMMU on, device 5 mapped read-only to its buffer page
t=  0.0 ms  dev 5 r 0x0000_1000  ok  data 0x45
t=  0.0 ms  dev 5 r 0x8020_3000  fault: no mapping for device 5
t=  0.0 ms  dev 5 w 0x0000_1000  fault: w not permitted
-- sub-page exposure: a receive buffer shares its page with a pointer
t=  0.0 ms  dev 5 w 0x0000_1800  ok
kernel function pointer is now 0xbad0_0000
-- deferred invalidation: the mapping is gone, the IOTLB entry is not
t=  0.0 ms  dev 5 r 0x0000_1000  ok  data 0x45
t=  4.0 ms  dev 5 r 0x0000_1000  ok  data 0x45
t= 12.0 ms  dev 5 r 0x0000_1000  fault: no mapping for device 5
window at  10 unmaps/ms: 10.00 ms
window at 100 unmaps/ms: 2.56 ms
```

<details><summary>Full program</summary>

```python title="dma_model.py"
# dma_model.py: a toy system with a core, a DMA engine and an optional
# IOMMU on the engine's path to memory. The core's own checks (PMP, the
# MMU) never see the engine's transactions; the IOMMU does. Time is in
# microseconds. Deterministic: no randomness, no clocks.

PAGE = 4096
FQ_SIZE, FQ_TIMEOUT_US = 256, 10_000     # deferred-invalidation queue limits

mem = {0x8020_3000: 0xC0DE_CAFE,        # the key, in a page the task may not read
       0x8020_7000: 0x45,                # first byte of a packet in the receive buffer
       0x8020_7800: 0x8000_1234}         # a kernel function pointer beside the buffer


class IOMMU:
    def __init__(self, lazy=False):
        self.tables = {}                 # device_id -> {iova page: (pa page, perms)}
        self.iotlb = {}                  # (device_id, iova page) -> (pa page, perms)
        self.queue = []                  # (t_unmap, device_id, iova page) awaiting a flush
        self.lazy = lazy

    def map(self, dev, iova, pa, perms):
        self.tables.setdefault(dev, {})[iova >> 12] = (pa >> 12, perms)
        self.iotlb.pop((dev, iova >> 12), None)   # a new mapping replaces a cached one

    def unmap(self, dev, iova, now):
        del self.tables[dev][iova >> 12]
        if not self.lazy:                # strict: the IOTLB entry dies with the mapping
            self.iotlb.pop((dev, iova >> 12), None)
            return
        self.queue.append((now, dev, iova >> 12))
        if len(self.queue) >= FQ_SIZE:   # a full queue forces a flush
            self.flush()

    def flush(self):
        for _, dev, page in self.queue:
            self.iotlb.pop((dev, page), None)
        self.queue.clear()

    def translate(self, dev, iova, op, now):
        if self.queue and now - self.queue[0][0] >= FQ_TIMEOUT_US:
            self.flush()                 # the timer fired
        key = (dev, iova >> 12)
        if key not in self.iotlb:        # IOTLB miss: walk this device's table
            entry = self.tables.get(dev, {}).get(iova >> 12)
            if entry is None:
                return None, f"fault: no mapping for device {dev}"
            self.iotlb[key] = entry
        pa_page, perms = self.iotlb[key]
        if op not in perms:
            return None, "fault: " + op + " not permitted"
        return (pa_page << 12) | (iova & (PAGE - 1)), "ok"


def dma(dev, op, addr, iommu=None, now=0, data=None):
    if iommu is None:
        pa, why = addr, "ok"             # the address goes straight to memory
    else:
        pa, why = iommu.translate(dev, addr, op, now)
    if pa is not None and op == "r":
        why += f"  data {mem.get(pa, 0):#_x}"
    if pa is not None and op == "w":
        mem[pa] = data
    print(f"t={now / 1000:5.1f} ms  dev {dev} {op} {addr:#011_x}  {why}")


print("-- no IOMMU: the engine reads the key")
dma(5, "r", 0x8020_3000)

print("-- IOMMU on, device 5 mapped read-only to its buffer page")
io = IOMMU()
io.map(5, 0x1000, 0x8020_7000, "r")
dma(5, "r", 0x1000, io)
dma(5, "r", 0x8020_3000, io)
dma(5, "w", 0x1000, io, data=0x41)

print("-- sub-page exposure: a receive buffer shares its page with a pointer")
io.map(5, 0x1000, 0x8020_7000, "rw")
dma(5, "w", 0x1800, io, data=0xBAD0_0000)
print(f"kernel function pointer is now {mem[0x8020_7800]:#_x}")

print("-- deferred invalidation: the mapping is gone, the IOTLB entry is not")
io = IOMMU(lazy=True)
io.map(5, 0x1000, 0x8020_7000, "r")
dma(5, "r", 0x1000, io, now=0)           # fills the IOTLB
io.unmap(5, 0x1000, now=0)
dma(5, "r", 0x1000, io, now=4_000)
dma(5, "r", 0x1000, io, now=12_000)
for rate in (10, 100):                   # unmaps per millisecond
    print(f"window at {rate:3d} unmaps/ms: {min(FQ_TIMEOUT_US / 1000, FQ_SIZE / rate):.2f} ms")
```

</details>

Three more facts about a real IOMMU matter before the Thunderclap section.

**Unmapping has two halves.** When the driver is done with a buffer it clears the table entry and it must also invalidate the IOTLB, or the stale cached translation keeps working. Invalidation is a command to the IOMMU, and it costs time, which is why operating systems are tempted to batch it.

**Interrupts are memory writes.** A message-signalled interrupt is a store by the device to a special address. Without a check, a device can raise any interrupt vector it likes. IOMMUs therefore translate interrupt writes too: VT-d has an interrupt remapping table, and the RISC-V IOMMU has an MSI page table that directs a device's interrupt to the right guest interrupt file of an [IMSIC](/riscv-plic#aia).

**Two stages in a virtual machine.** When a device is handed to a guest, the guest programs the device with its own addresses. The guest's first-stage tables take the IOVA to a guest physical address and the hypervisor's second-stage tables take that to a real one, the same [two-stage walk](/two-stage-translation#hgatp) that the hart performs under [nested paging](/protection-virtual-everything#nested-paging). On most application processors the interconnect, not the IOMMU, keeps device accesses coherent with the caches; where it does not, [stale data](/replacement-and-write-policies#stale-data) in a cache is one more thing the driver must handle, with or without an IOMMU.

<Quiz id="q3" />

### The RISC-V IOMMU in one diagram {#riscv-iommu}

The RISC-V IOMMU specification reached version 1.0 in 2023. It supports device identities up to 24 bits wide and process identities (the PCI Express PASID) up to 20 bits wide, and it reuses the hart's page-table formats: Sv39, Sv48 and Sv57 for the first stage and Sv39x4, Sv48x4 and Sv57x4 for the second, with Sv32 and Sv32x4 on 32-bit systems.

![A flow from top to bottom. A transaction from device 5 with IOVA 0x1234 enters the IOMMU. Inside the IOMMU, the ddtp register points to a device directory table; its entry for device 5 is a device context with four fields: tc, iohgatp, ta, fsc. iohgatp points to second-stage tables and fsc to first-stage tables; together they produce the physical address 0x8020_7234, which the IOTLB caches. Below the IOMMU, three in-memory queues: the command queue from software to the IOMMU, the fault queue and the page-request queue from the IOMMU to software. A register page of 4 KiB at the top holds capabilities, ddtp and the queue registers.](figures/riscv-iommu.svg)

*Figure 2. The RISC-V IOMMU. The device directory table maps a device identity to a device context, the context names the page tables, and three memory-resident queues carry commands in and faults and page requests out.*

Software talks to it through a 4 KiB page of memory-mapped registers. The `capabilities` register says what the implementation supports, and reports 0x10 for version 1.0. The `ddtp` register selects the mode and the root of the **device directory table** (DDT): mode Off refuses every inbound transaction, Bare passes them through untranslated, and 1LVL, 2LVL and 3LVL select a radix tree with one, two or three levels. In the base format a device identity is split into three indices, bits 6:0, 15:7 and 23:16, so a one-level table serves $2^7 = 128$ devices and three levels serve all 24 bits.

A leaf of the DDT is a **device context** of 32 bytes (64 in the extended format that adds the MSI fields). Its four 64-bit fields are `tc`, the translation control bits, among them V for valid, EN_ATS and EN_PRI for the PCI Express address-translation and page-request services, and PDTV, which says whether the device has a process directory; `iohgatp`, the mode and root of the second-stage tables, as `hgatp` on a hart; `ta`, the translation attributes; and `fsc`, which holds either the first-stage root or the root of a **process directory table** that maps a process identity to a 16-byte process context with its own first-stage root. With both stages Bare the device sees physical addresses, as if no IOMMU were there.

Three queues in memory connect software and hardware. The **command queue** carries 16-byte commands from software: `IOTINVAL.VMA` and `IOTINVAL.GVMA` invalidate cached first-stage and second-stage translations, `IODIR.INVAL_DDT` and `IODIR.INVAL_PDT` drop cached device and process contexts, `IOFENCE.C` waits until earlier commands have completed, and `ATS.INVAL` tells a device to drop its own cached translations. The **fault queue** carries 32-byte records with the device identity, the cause and the faulting address. The **page-request queue** carries page requests from devices that use PRI. Every lesson of the next section applies here unchanged: a mapping of one 4 KiB page exposes the whole page, and a mapping is gone only when the `IOTINVAL` command has been fetched and completed.

<Quiz id="q4" />

## Thunderclap: the IOMMU is on and the data still leaks {#thunderclap}

In 2019 Markettos, Rothwell, Gutstein, Pearce, Neumann, Moore and Watson (NDSS) asked what a malicious peripheral can do against an operating system that uses its IOMMU. Their platform, Thunderclap, is an FPGA board whose Arm core runs a software model of an Intel 82574L network card taken from the QEMU emulator, with an adversarial part added. It plugs in over PCI Express or Thunderbolt, and to the host it is a working network card with a stock driver. The question is what the driver, the network stack and the kernel allocator expose to a card that behaves badly.

The first finding was how rarely the IOMMU was in use. Of the systems in their survey, macOS was the only one that enabled it by default. The Enterprise edition of Windows used it only for its virtualisation-based security container, and the other editions could not use it at all. Linux and FreeBSD could, with a setting. For the rest of the study they turned it on, and the attacks below all work with the IOMMU enabled and used as the operating system intends.

**Spatial exposure: a page is the unit.** The IOMMU maps 4 KiB pages. Network buffers are smaller, so whatever the kernel allocator placed next to a buffer on the same page is exposed with it. On macOS a packet lives in an **mbuf** of 256 bytes, so one page holds $4096 / 256 = 16$ of them, and an mbuf carries a pointer to a custom free function. macOS also used one shared set of IOMMU tables for every device, so an mbuf exposed to one device was exposed to all of them, and the mbufs were allocated once at boot and stayed mapped. The attack writes a chosen address over the free-function pointer of an mbuf it can reach, and the kernel calls it. macOS randomises the kernel's base by a slide that is a multiple of 2 MiB, so the low 21 bits of every kernel address are fixed and the card can recognise kernel pointers in the windows it is shown; with the slide known it ran a root shell. The same attack worked on FreeBSD, which has per-device tables but the same mbuf layout and no kernel randomisation. On Linux, receive buffers of 2 KiB share their 4 KiB pages with other allocations, which leaves $4096 - 2048 = 2048$ bytes of someone else's data in every mapped page; the authors found the dispatch table of the network address translation code there, which a card can rewrite to redirect packets.

![A 4 KiB page drawn as a tall rectangle. The top half, 2048 bytes, is labelled receive buffer, mapped for device 5 with read and write. The bottom half, also 2048 bytes, is labelled other kernel data and holds a small box marked function pointer. A network card on the left sends its intended packet into the buffer and writes a chosen address into the function pointer box, with the note: one 4 KiB page, the mapping covers all of it.](figures/subpage.svg)

*Figure 3. Sub-page exposure. The kernel meant to expose a 2 KiB buffer; the IOMMU can only expose the page, and the other half holds a pointer the kernel will later call.*

**Temporal exposure: the device decides when it is done.** A driver maps a buffer, hands the IOVA to the card in a descriptor ring, and unmaps it when the card reports the buffer used. A card that never reports keeps the window open while the kernel reuses the page for other things, and the Thunderclap card watched system-call stacks, UNIX-domain socket traffic and the plaintext of a VPN go by in windows that should have been closed. Linux adds a second kind of window on purpose. Its default lazy mode, used for devices it trusts, queues unmapped IOVAs, in one queue per processor, and flushes the IOTLB when a queue holds 256 entries or 10 ms after the first entry arrived, whichever comes first, because an invalidation per unmap costs too much. A device that cached the translation can still use it until the flush. A flush invalidates every translation cached for that device's address space (the whole domain, which is more than the queued entries), so for a driver whose unmaps pass through one processor's queue at $r$ per millisecond, the longest a stale translation can survive is

$$
w = \min\left(10\ \text{ms},\ \frac{256}{r}\ \text{ms}\right),
$$

which the model prints at the end of its output: 10 ms at 10 unmaps per millisecond, and 2.56 ms at 100. Unmaps spread over several processors can only shorten the window, because any queue's flush clears every translation cached for that address space. The model's device reads a page that was unmapped at time 0, succeeds at 4 ms and fails at 12 ms.

![A timeline from 0 to 12 ms. At 0 the driver unmaps the buffer; the table entry is gone but an IOTLB entry stays. A shaded band from 0 to 10 ms is labelled stale translation still works. At 4 ms a device read succeeds; at 10 ms the flush timer fires; at 12 ms the same read faults.](figures/window.svg)

*Figure 4. Deferred invalidation. Between the unmap and the flush, the IOTLB still answers for a mapping the kernel believes is gone.*

**Address translation services.** PCI Express lets a device translate addresses itself and then send requests marked as already translated, which the IOMMU passes through. A device that claims the capability gets this trust. The authors modified their card to advertise it; Linux enabled it, and the card then had unrestricted access to memory. Intel's later Linux work turns the IOMMU on for Thunderbolt ports and disables ATS on them.

**Identity.** The requester ID is whatever the device puts in its packets. Per-device tables separate honest devices from each other; a malicious device chooses the identity whose driver is weakest or whose mappings are widest.

**What stops it and what it costs.** The authors list the defences and their prices. Invalidating the IOTLB synchronously on every unmap closes the deferred window, and earlier work had measured up to 80 percent lower throughput for high-performance I/O. Allocator hygiene, keeping I/O buffers in their own pools so that no kernel pointer shares a page with them, closes the sub-page attacks at little cost, and segregating I/O data per device closes more at the cost of more mappings and more IOTLB pressure on caches of 64 or so entries. Bounce buffers that copy data in and out of a permanently mapped region close both spatial and temporal windows at the cost of the copy. Disabling ATS for external ports is free. Vendors shipped some of these: Apple has blinded the mbuf pointers since a 2017 update, Windows added Kernel DMA Protection for Thunderbolt devices in 2018, and Linux enabled the IOMMU for Thunderbolt ports and treats every device behind such a port as untrusted: it gets strict invalidation instead of the lazy queue, a bounce buffer for any mapping that does not fill a page, and no ATS. The lazy window and the sub-page exposure above remain for the devices inside the machine, which is where DMA malware runs. A prompt that asks the user to approve a Thunderbolt device shows a name the device chose, so it is not a defence.

<Quiz id="q5" />

<Quiz id="q6" />

## Microcontrollers without an IOMMU {#mcu}

A Cortex-M or a small RISC-V microcontroller has no IOMMU. The [MPU](/cortex-m-exceptions-and-mpu#mpu) and PMP check the core; the DMA controller's master port goes around them, and most microcontrollers have one or two such controllers plus DMA-capable peripherals. [TrustZone-M](/trustzone-m#attribution) adds a security attribute to transactions, and the memory and peripheral protection units in front of the targets filter on it, but that gives two worlds, which is coarse when the problem is one buggy task among many.

In 2022 Mera, Chen, Sun, Kirda and Lu (NDSS) built D-Box, a software answer on top of FreeRTOS-MPU for Cortex-M3 and M4. The threat model is a firmware built from first-party and third-party code with a confused-deputy bug in the DMA management code, a malicious third-party task with its own DMA use, or a write primitive that reaches the DMA controller's registers. The design has four rules.

1. Only a trusted DMA task may touch the controller's registers; the MPU region that covers them belongs to that task alone, and the transfer descriptors live in kernel memory where no ordinary task can write them.
2. A task asks for a transfer through a request queue, naming a peripheral, a direction and a buffer.
3. The DMA task accepts a request only if the buffer lies inside the requesting task's own MPU regions (its stack or its declared regions) and the task holds a **capability** for the peripheral with that direction (a software token kept by the kernel, not a hardware [CHERI capability](/cheri-capabilities#fields)). A capability can carry extended access rights that also name an off-chip device behind an I2C or SPI bus.
4. Completion comes back as a notification; a rejected request is reported to the requester, and an MPU violation ends the task.

Because the policy reuses the regions the MPU already enforces for the core, a task cannot make the engine do anything it could not do itself. The model below is the check in twelve lines.

```python id="dbox"
TASKS = {
    "sensor": {"regions": [(0x2000_0000, 0x2000_0800)],
               "caps": {"ADC1": "r", "SPI1": "rw"}},
    "radio":  {"regions": [(0x2000_0800, 0x2000_1000)],
               "caps": {"USART2": "w"}},
}


def inside(buf, n, regions):
    return any(lo <= buf and buf + n <= hi for lo, hi in regions)


def check(task, op, periph, buf, n):
    t = TASKS[task]
    if op not in t["caps"].get(periph, ""):
        return "rejected: no %s capability for %s" % (op, periph)
    if not inside(buf, n, t["regions"]):
        return "rejected: buffer outside the task's regions"
    return "accepted"
```

```text id="dbox-out"
sensor r ADC1   0x2000_0100 +64   accepted
sensor w SPI1   0x2000_0400 +16   accepted
sensor w SPI1   0x2000_8000 +32   rejected: buffer outside the task's regions
radio  r ADC1   0x2000_0900 +64   rejected: no r capability for ADC1
radio  w USART2 0x2000_0f80 +256  rejected: buffer outside the task's regions
radio  w USART2 0x2000_0a00 +100  accepted
```

<details><summary>Full program</summary>

```python title="dbox_check.py"
# dbox_check.py: a D-Box style check of DMA requests on a microcontroller
# with an MPU and no IOMMU. Only a trusted DMA task may program the
# controller. It accepts a request only if the buffer lies inside the
# requesting task's own regions and the task holds a capability for the
# peripheral with the right permission (r: peripheral to buffer, w: buffer
# to peripheral). Deterministic: a fixed list of requests.

TASKS = {
    "sensor": {"regions": [(0x2000_0000, 0x2000_0800)],
               "caps": {"ADC1": "r", "SPI1": "rw"}},
    "radio":  {"regions": [(0x2000_0800, 0x2000_1000)],
               "caps": {"USART2": "w"}},
}


def inside(buf, n, regions):
    return any(lo <= buf and buf + n <= hi for lo, hi in regions)


def check(task, op, periph, buf, n):
    t = TASKS[task]
    if op not in t["caps"].get(periph, ""):
        return "rejected: no %s capability for %s" % (op, periph)
    if not inside(buf, n, t["regions"]):
        return "rejected: buffer outside the task's regions"
    return "accepted"


REQUESTS = [
    ("sensor", "r", "ADC1", 0x2000_0100, 64),      # samples into its own buffer
    ("sensor", "w", "SPI1", 0x2000_0400, 16),      # its own bytes out to SPI
    ("sensor", "w", "SPI1", 0x2000_8000, 32),      # the key, out to SPI
    ("radio", "r", "ADC1", 0x2000_0900, 64),       # no capability
    ("radio", "w", "USART2", 0x2000_0F80, 256),    # crosses into the next region
    ("radio", "w", "USART2", 0x2000_0A00, 100),    # fine
]
for task, op, periph, buf, n in REQUESTS:
    print(f"{task:<6} {op} {periph:<6} {buf:#011_x} +{n:<3}  {check(task, op, periph, buf, n)}")
```

</details>

The third request is the confused deputy: the sensor task's SPI capability is real, but the buffer it names is the key region, which is in no region of its own. The fifth starts inside the radio task's region and runs 256 bytes past its end, which the check catches because it tests the whole range.

![A microcontroller block diagram. Three task boxes, sensor, radio and the trusted DMA task, sit above a kernel bar. Only the DMA task has an arrow to the DMA controller's registers; the other two have arrows to a request queue in the kernel. The DMA controller has its own arrow into SRAM, which is divided into the sensor region, the radio region and a kernel region holding the key. A note on the DMA task reads: buffer inside the requester's regions and a capability for the peripheral, or rejected.](figures/mcu-compartments.svg)

*Figure 5. D-Box style DMA compartments. The MPU keeps the controller's registers to one trusted task, and that task applies the same regions to every transfer it programs.*

The cost is small on a Cortex-M3 at 32 MHz with 8 MPU regions. A context switch grows from 287 to 292 cycles, which is 1.74 percent, and validating a request takes between 569 and 792 cycles, 657 on average. The validation is paid once per transfer, so it dominates short transfers: writing a single byte to SPI took 134 percent longer than with unprotected DMA, while transfers of 50 bytes or more stayed under 10 percent. The limits are the usual ones of a software design: a bug in the DMA task or the kernel undoes it, and it assumes no other master path exists, so a peripheral with its own DMA that the MPU does not cover is outside the model.

The hardware answers put the check on the initiator's path or in front of the target. TrustZone-M's memory protection controllers filter by the security attribute. RISC-V's answer is the [IOPMP](/iopmp-protection-for-bus-initiators#tables), a protection table for bus initiators with source identities and memory domains, and [WorldGuard](/worldguard-and-world-ids#tag-and-checker) tags every transaction with a world identity that targets check. Both are the next two chapters.

<Quiz id="q7" />

## Why an IOMMU is not enough {#not-enough}

An interviewer who asks this wants the list, with a reason for each item.

- **Granularity.** The unit of protection is a page. Anything that shares a page with an I/O buffer is exposed, and kernel allocators were not written with that in mind.
- **Time.** A mapping lives until the device says it is done and the IOTLB is invalidated. Lazy invalidation adds a window of up to 10 ms on Linux's defaults for the devices it trusts, and a device that withholds completions stretches windows for as long as it likes.
- **Identity.** The requester ID comes from the device. A malicious device picks the identity, the driver and the mappings it prefers, and PCI Express bridges can forward spoofed identities unless access control services are enabled.
- **Translated requests.** A device that advertises ATS is trusted to translate for itself unless the operating system refuses the capability.
- **Boot.** Devices can issue DMA before the operating system has programmed the IOMMU, so firmware must set it up first and protect its own tables.
- **Interrupts.** Without interrupt remapping a device can inject any interrupt.
- **The driver.** The IOMMU moves the attack surface from memory to the driver and the data structures it shares with the device, which is thousands of lines of code written on the assumption that the device is honest.
- **Cost.** IOTLB misses, table walks and invalidations are paid on every transfer, which is why operating systems left the IOMMU off and why they batch invalidations.

Every item on this list is about access, whether a transaction may reach its target at all. A DMA engine that reads only its own memory still shares the interconnect with the core, and what it can learn from how long its transfers take is a separate question, taken up in the chapter on [bus contention channels](/bus-contention-and-dma-timing-channels).

The IOMMU is still the right tool, and no later design in this series removes it. What the later designs add is a check that is cheap enough to stay on, with units of protection that match what the software hands out.

<Quiz id="q8" />

## Exercise: size the window {#exercise}

A driver on the lazy Linux defaults unmaps 40 receive buffers per millisecond, all on one processor. A card whose firmware is malicious cached a translation for a buffer, waits 5 ms after the driver unmapped it, and reads the page again. Does the read succeed? What unmap rate would be needed to make the window shorter than 1 ms?

> [!SOLUTION] Show solution
>
> 1. The queue of 256 entries fills after
>
>    $$
>    \frac{256}{40} = 6.4\ \text{ms},
>    $$
>
>    which is less than the 10 ms timer, so the longest window is 6.4 ms.
>
> 2. The card reads at 5 ms, inside the longest window, so the read can succeed. It is guaranteed only if the buffer was among the first entries of the batch: an entry queued $t_q$ ms after the batch began is flushed at 6.4 ms, so the read succeeds when $6.4 - t_q > 5$, that is for entries queued in the first 1.4 ms (the first $40 \times 1.4 = 56$ of the 256). Later entries have already been flushed and the read faults.
>
> 3. For a window of 1 ms the queue must fill within 1 ms, so the rate must exceed
>
>    $$
>    \frac{256}{1} = 256
>    $$
>
>    unmaps per millisecond. Below that rate the queue sets the window; the timer only matters when fewer than 25.6 unmaps per millisecond arrive, because then the queue never fills before 10 ms.

With strict invalidation the window is zero in both cases, and the [next chapter](/worldguard-and-world-ids#tag-and-checker) turns to a RISC-V design that tags every transaction with a world identity and checks it in front of the target, without paging at all.

## Sources {#sources}

- A. T. Markettos, C. Rothwell, B. F. Gutstein, A. Pearce, P. G. Neumann, S. W. Moore and R. N. M. Watson, "Thunderclap: Exploring Vulnerabilities in Operating System IOMMU Protection via DMA from Untrustworthy Peripherals", NDSS 2019.
- P. Stewin and I. Bystrov, "Understanding DMA Malware", DIMVA 2012 (LNCS 7591).
- A. Mera, Y. H. Chen, R. Sun, E. Kirda and L. Lu, "D-Box: DMA-enabled Compartmentalization for Embedded Applications", NDSS 2022.
- RISC-V IOMMU Architecture Specification, version 1.0, RISC-V International, 2023.
- Intel Virtualization Technology for Directed I/O, Architecture Specification.
- The Linux kernel's IOMMU DMA layer, for the lazy flush-queue defaults.
