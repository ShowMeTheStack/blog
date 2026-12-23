---
title: "Inside a System-on-Chip: Memory Maps, Buses, Initiators and Who Checks What"
slug: "soc-anatomy-for-security"
date: "2026-12-23"
updated: "2026-12-23"
description: "A key in a chip is safe only if every block that can reach its address is checked on the way. This chapter teaches memory maps, initiators and targets, the AXI, AHB, APB and TileLink buses, DMA as a second initiator, and where PMP, PMAs, IOMMUs, IOPMPs and target-side firewalls sit."
tags: [hardware-security, soc, memory-map, axi, tilelink, dma, pmp, pma, interconnect]
series: "hardware-security"
series_order: 4
teaches: [hws-memory-map, hws-initiator-and-target, hws-amba-axi-ahb-apb, hws-tilelink, hws-dma-as-initiator, hws-who-checks-what, hws-pma-vs-pmp]
mentions: [bus-master-slave, dma-cycle-stealing-burst, memory-mapped-vs-port-mapped-io, pmpcfg-pmpaddr]
prerequisites: [threat-models-and-the-tcb, bus-structure-and-operation, riscv-pmp]
merged_from: []
---

A microcontroller keeps its secret key somewhere: in a few words of SRAM, in a register of a crypto engine, or in a block of flash. Whatever holds the key answers to an address. The security question for the whole chip is therefore which blocks can send a request to that address, along which wires, and which piece of hardware checks each request on the way.

[Physical memory protection](/threat-models-and-the-tcb#pmp) (PMP) answers that question for one block, the processor core. This chapter answers it for the whole system-on-chip (SoC): the memory map, the blocks that send requests, the buses that carry them, and every place where a request can be checked.

**Prerequisites:** [threat models and the trusted computing base](/threat-models-and-the-tcb), [buses and how they operate](/bus-structure-and-operation) for bus cycles and arbitration, and [RISC-V PMP](/riscv-pmp) for `pmpcfg` and `pmpaddr`.

## The memory map {#memory-map}

A 32-bit core can name 4 GiB of addresses. The **memory map** of a chip says which block answers each range of them. Memories have ranges, and so does every peripheral: its control and data registers are read and written with ordinary loads and stores. This is memory-mapped I/O, as opposed to the separate I/O instructions of [port-mapped I/O](/memory-and-io-around-the-processor). A read from a peripheral register can have a side effect: reading a UART's receive register removes a byte from its queue.

Here is the small microcontroller that the chapter uses throughout. Addresses are written with an underscore between the upper and lower 16 bits.

| Range | Size | Target |
|---|---|---|
| 0x0000_0000 to 0x0000_3FFF | 16 KiB | boot ROM |
| 0x1000_0000 to 0x1003_FFFF | 256 KiB | flash |
| 0x2000_0000 to 0x2000_FFFF | 64 KiB | SRAM; the upper half, from 0x2000_8000, holds keys |
| 0x4000_0000 to 0x4000_0FFF | 4 KiB | UART |
| 0x4000_1000 to 0x4000_1FFF | 4 KiB | timer |
| 0x4000_2000 to 0x4000_2FFF | 4 KiB | DMA controller registers |
| 0xE000_0000 to 0xE000_0FFF | 4 KiB | debug module |

![A vertical bar of the address space, not to scale, from the lowest address at the top to the highest at the bottom. Coloured bands, each labelled with its start address and size: the boot ROM, the flash, the SRAM with its upper half shaded red as key storage, the UART, the timer and the DMA registers, and the debug module. Grey gaps between the bands are labelled no target.](figures/memmap.svg)

*Figure 1. The example microcontroller's memory map. The gaps have no target.*

The **address decoder** in the interconnect turns an address into a choice of target. It compares the address with each range and routes the request to the one that matches. If none matches, the decoder answers itself with an error, and the core turns that error into an exception. On a RISC-V core this is the same access-fault exception that a PMP denial raises.

Decoders are often built cheaply, and that matters for security. Suppose the decoder selects the boot ROM whenever bits 31 to 28 of the address are 0, and the ROM uses only the low 14 bits. Then the 16 KiB ROM answers at 0x0000_0000, again at 0x0000_4000, and so on through the whole 256 MiB slice, a total of $2^{28} / 2^{14} = 2^{14} = 16\,384$ times. Each copy is an [**alias**](/hardware-vulnerability-classes-and-cwe#alias-bug): a second address for the same bytes. A check that names one address range, such as a PMP entry over 0x0000_0000 to 0x0000_3FFF, says nothing about the alias at 0x0000_4000. [Memory-aliasing attacks on PMP](/memory-aliasing-attacks-on-pmp) build on exactly this.

**A real microcontroller.** The Espressif ESP32-C6, a RISC-V microcontroller with Wi-Fi, publishes its map in its technical reference manual (TRM). The instruction bus and the data bus see the same map, so one address names the same byte for fetches and for loads.

| Range | Size | Target |
|---|---|---|
| 0x4000_0000 to 0x4004_FFFF | 320 KiB | ROM |
| 0x4080_0000 to 0x4087_FFFF | 512 KiB | high-performance (HP) SRAM |
| 0x4200_0000 to 0x42FF_FFFF | 16 MiB | external flash, through a cache and an address-translating MMU |
| 0x5000_0000 to 0x5000_3FFF | 16 KiB | low-power (LP) SRAM |
| 0x6000_0000 to 0x600C_FFFF | 832 KiB | peripheral registers |

Everything else is reserved. You can check a size from its range: 0x4087_FFFF minus 0x4080_0000 plus one is 0x8_0000, which is 524,288 bytes or 512 KiB. The manual adds that every internal memory sits behind a permission-control module, which [returns later](#who-checks).

**An application processor.** Larger chips follow the same idea with more pieces. QEMU's `virt` board, a virtual RISC-V machine that runs Linux, starts its blocks at these addresses:

| Start | Block |
|---|---|
| 0x0 | debug module |
| 0x1000 | boot ROM |
| 0x200_0000 | core-local interruptor (CLINT) |
| 0xC00_0000 | platform-level interrupt controller (PLIC) |
| 0x1000_0000 | UART |
| 0x1000_1000 | virtio (virtual) devices |
| 0x2000_0000 | flash |
| 0x3000_0000 | PCI Express windows |
| 0x8000_0000 | DRAM |

Software learns this map from a [device tree](/riscv-boot-sbi-and-device-trees). The devices in the PCI Express window can send requests of their own, which is the subject of the next section.

<Quiz id="q1" />

## Initiators, targets and the interconnect {#initiators}

A block that starts a bus transaction is an **initiator**; a block that answers is a **target**. Older texts say [master and slave](/bus-structure-and-operation); RISC-V documents and recent papers use initiator and target, and OpenTitan says host and device.

The initiators of a typical chip are:

- the **core**, often with two ports, one for instruction fetch and one for loads and stores;
- a **DMA engine**, which copies data between memories and peripherals without the core;
- the **debug module**, which can read and write memory on behalf of a debugger;
- **accelerators** with their own DMA, such as a crypto engine or a radio;
- a **second core**, perhaps a small low-power one;
- on application chips, **PCI Express or USB devices**, which reach memory through a root complex.
- on FPGA SoCs such as the Zynq-7000, **logic in the programmable fabric**, which reaches DRAM through AXI ports into the processor system.

Targets are memories and peripheral registers. Some blocks are both. A DMA controller is a target when the core writes its registers and an initiator when it performs the copy. The configuration registers of every protection unit in this chapter are targets too, which decides who may reprogram the unit.

The **interconnect** joins them. In a small chip it is one shared bus; in most chips it is a crossbar: each initiator has a decoder for its requests, each target has an arbiter that picks one request when several arrive, and transfers to different targets proceed in parallel.

Every request carries an address, a direction (read or write), a size, and some attributes. Which attributes exist depends on the protocol. They may include whether the request is privileged, whether it is secure, whether it is an instruction fetch, and an identifier of the initiator. A check can decide only on what travels with the request, and that limits where it can be placed.

![A block diagram. Top row, initiators: a core with a PMP box inside it, a DMA engine with an IOPMP box in front of it, a debug module and a crypto engine. Middle: a wide band labelled crossbar: decode and arbitrate. Bottom row, targets: boot ROM, flash, SRAM with a firewall box in front of it, and an APB bridge leading to the UART, timer and DMA registers. Numbered red circles mark the check points: one at the initiators, two in the interconnect, three in front of a target.](figures/soc.svg)

*Figure 2. Initiators, targets and the three places a check can sit: (1) at the initiator, (2) in the interconnect, (3) in front of the target.*

<Quiz id="q2" />

## AMBA buses: AXI, AHB and APB {#amba}

Arm's AMBA family supplies the most common on-chip protocols, on Arm and RISC-V chips alike. AXI and AHB carry high-performance traffic between cores, memories and DMA; APB carries slow register accesses to peripherals.

**AXI** splits a transaction over five independent channels:

- **AR**, read address: where to read, how much, and the attributes;
- **R**, read data, flowing back with a response code;
- **AW**, write address;
- **W**, write data, with a byte strobe per byte lane;
- **B**, write response.

Each channel has a `VALID` signal driven by the sender and a `READY` signal driven by the receiver, and a transfer happens in a clock cycle where both are high. Because the channels are separate, an initiator can have many reads and writes in flight. Transaction IDs (`ARID`, `AWID`) let responses to different IDs return out of order.

![The five AXI channels drawn as arrows between an initiator on the left and a target on the right: AR and AW carry an address and the protection bits to the target, W carries data and byte strobes, and R and B bring data and responses back. A box below lists the three protection bits and decodes one example value as privileged, non-secure, data.](figures/axi.svg)

*Figure 3. The five AXI channels and the three protection bits that travel on AR and AW.*

Arm's TrustZone splits a chip into a secure world for trusted firmware and a non-secure, or normal, world for everything else. The three protection bits `ARPROT` and `AWPROT`, together called AxPROT, carry the privilege, the world and the kind of access:

| Bit | 0 means | 1 means |
|---|---|---|
| AxPROT[0] | unprivileged | privileged |
| AxPROT[1] | secure | non-secure |
| AxPROT[2] | data | instruction |

Take `ARPROT` = 0b011, which is 3. Bit 0 is 1, so the read is privileged; bit 1 is 1, so it is non-secure; bit 2 is 0, so it reads data. This is an operating-system kernel in Arm's normal world reading data. A user program in the secure world fetching an instruction sends 0b100, which is 4.

The polarity of bit 1 is easy to get backwards: 1 means non-secure. A TrustZone address space controller in front of DRAM, such as Arm's TZC-400, holds a table of regions and refuses a request with AxPROT[1] = 1 that touches a secure region. The core sets the bit from the world it is running in, so normal-world software cannot clear it. [TrustZone for application processors](/trustzone-for-application-processors) builds on this.

A target answers on R or B with a two-bit response: OKAY (0b00), EXOKAY (0b01, an exclusive access succeeded), SLVERR (0b10, the target refused) or DECERR (0b11, no target at that address; the interconnect's default target sends it). A firewall that denies a request answers SLVERR or DECERR, and the initiator sees a bus error. On a RISC-V core that error becomes a load, store or instruction access fault; on an Arm core it is an external abort.

**AHB** is older and simpler: one address phase and one data phase per transfer, pipelined so that the next address overlaps the current data. Its `HPROT` signal has four bits in AHB-Lite: bit 0 is 0 for an opcode fetch and 1 for data, bit 1 is 1 for privileged, and bits 2 and 3 mark bufferable and cacheable. The data/instruction bit has the opposite sense to AxPROT[2], so an AXI-to-AHB bridge must invert it. AHB5 adds `HNONSEC`, 1 for non-secure. The ESP32-C6's DMA engine reaches internal RAM over AHB.

**APB** serves peripheral registers. It has no pipelining and no bursts. Every transfer has a setup phase, in which `PSEL` selects the peripheral, and an access phase, in which `PENABLE` is high, so a transfer takes at least two cycles. The peripheral stretches the access phase by holding `PREADY` low and reports an error with `PSLVERR`. APB4 added `PPROT`, with the same three bits as AxPROT, and `PSTRB` byte strobes. A bridge from AXI to APB should copy AxPROT into `PPROT`. If the bridge or an older APB peripheral drops those bits, the peripheral cannot tell a secure request from a non-secure one, and any check on security state must happen before the bridge.

<Quiz id="q3" />

## TileLink {#tilelink}

TileLink is the open interconnect protocol from SiFive and Berkeley, used by [Rocket Chip](/open-riscv-cores-for-security-research#rocket-cva6) and [BOOM](/open-riscv-cores-for-security-research#boom-xiangshan), by many SiFive cores, and in its simplest form by OpenTitan. Like AXI it uses valid/ready handshakes on separate channels, but it defines three conformance levels, and the number of channels depends on the level.

| Level | Channels | Operations |
|---|---|---|
| TL-UL, uncached lightweight | A and D | `Get`, `PutFullData`, `PutPartialData`; one beat each |
| TL-UH, uncached heavyweight | A and D | adds atomics, hints and multi-beat bursts |
| TL-C, cached | A, B, C, D and E | adds the coherence messages for caches |

Requests travel on A and responses on D. A TL-UL device needs nothing else, which is why OpenTitan's peripherals use TL-UL: about as few wires as APB, but with requests and responses split so that several can be in flight. OpenTitan's version allows no bursts, carries a source identifier with each request, and signals errors with a `d_error` bit in the response.

TL-C adds three channels for agents that keep cached copies. A cache asks for a block with `Acquire` on A and receives it with `Grant` or `GrantData` on D, then confirms with `GrantAck` on E. The memory side can demand a block back with `Probe` on B, and the cache answers on C with `ProbeAck` or `ProbeAckData`; a cache that evicts a dirty block sends `Release` or `ReleaseData` on C and gets `ReleaseAck` on D. Each cached copy holds a permission: None, Branch (a read-only copy) or Trunk (a writable copy). The channels are ordered A, B, C, D, E, and a message on a later channel must never wait for one on an earlier channel, which keeps the protocol free of deadlock.

Two facts matter for security. The base specification defines no privilege or security bits; implementations add them as user fields, as OpenTitan does with an `instr_type` field and integrity bits on every request and response. And on TL-C, data also moves through `Grant` and `ProbeAck` messages, so a filter that inspects only A-channel requests does not see every way data moves between caches. Protection units are therefore usually placed on TL-UL or TL-UH links in front of devices, where A and D are the whole conversation.

<Quiz id="q4" />

## One store, traced end to end {#trace}

Follow one access through the example chip. A task in U-mode writes a byte to the UART's data register at 0x4000_0000.

1. The core's load-store unit computes the address and raises its request. In the same cycle the PMP compares the address with its entries. PMP logic is combinational, so it adds no cycle, and on a core like [Ibex](/open-riscv-cores-for-security-research#ibex), a small open-source RISC-V microcontroller core, a denied data request never leaves the core.
2. The crossbar decodes 0x4000_0000 to the port of the APB bridge and arbitrates. With no other initiator asking, it grants at once.
3. If the chip has a firewall in front of the bridge, it compares the initiator's identity and mode with its rules.
4. The bridge drives the APB setup phase, then the access phase; the UART latches the byte at the end of the access phase.
5. The write response travels back, and the core's store completes.

The program below counts the cycles under latencies assumed for a small microcontroller: one cycle for each step, plus any wait states the peripheral adds.

```python title="trace.py"
# trace.py: one U-mode store to the UART's data register, cycle by cycle.
# Latencies are the chapter's assumptions for a small MCU, not one chip's.
def trace(firewall, wait_states):
    steps = [("core issues store, PMP checks address", 1),
             ("crossbar decodes 0x4000_0000, grants", 1)]
    if firewall:
        steps.append(("firewall checks initiator and mode", 1))
    steps += [("APB setup phase: PSEL = 1", 1),
              ("APB access phase: PENABLE = 1", 1 + wait_states),
              ("write response OKAY reaches core", 1)]
    cycle = 0
    for what, n in steps:
        first = cycle + 1
        cycle += n
        span = f"{first}" if n == 1 else f"{first}-{cycle}"
        print(f"  cycle {span:>3}  {what}")
    print(f"  total {cycle} cycles")


for fw, ws in [(False, 0), (True, 0), (True, 2)]:
    print(f"firewall {'on' if fw else 'off'}, {ws} wait states")
    trace(fw, ws)
```

```text output-of="trace" id="trace-out"
firewall off, 0 wait states
  cycle   1  core issues store, PMP checks address
  cycle   2  crossbar decodes 0x4000_0000, grants
  cycle   3  APB setup phase: PSEL = 1
  cycle   4  APB access phase: PENABLE = 1
  cycle   5  write response OKAY reaches core
  total 5 cycles
firewall on, 0 wait states
  cycle   1  core issues store, PMP checks address
  cycle   2  crossbar decodes 0x4000_0000, grants
  cycle   3  firewall checks initiator and mode
  cycle   4  APB setup phase: PSEL = 1
  cycle   5  APB access phase: PENABLE = 1
  cycle   6  write response OKAY reaches core
  total 6 cycles
firewall on, 2 wait states
  cycle   1  core issues store, PMP checks address
  cycle   2  crossbar decodes 0x4000_0000, grants
  cycle   3  firewall checks initiator and mode
  cycle   4  APB setup phase: PSEL = 1
  cycle 5-7  APB access phase: PENABLE = 1
  cycle   8  write response OKAY reaches core
  total 8 cycles
```

The store takes 5 cycles on the plain path. A firewall that needs a registered cycle makes it 6, and a peripheral that holds `PREADY` low for 2 cycles makes it 8. Every check placed on the bus costs latency on every access through it, whether or not the access is ever denied; the PMP inside the core costs none here because it works in parallel with address generation. In 2026, Cunha and colleagues built three target-side protection units on AXI and measured them (IEEE Transactions on Computers): their two units based on world IDs added 2 cycles per transaction, and an IOPMP added at least 3, plus one more for each memory domain it searched before the matching one.

![Five boxes stacked from top to bottom: the core's load-store unit with PMP, the crossbar decoder, an optional firewall drawn dashed, the APB bridge and the UART data register, each with the cycle in which it acts. A green arrow on the left carries the OKAY response back to the core. Red notes on the right say how each step refuses a request: PMP raises a fault before any bus request, the decoder answers DECERR, the firewall answers SLVERR and the peripheral answers PSLVERR.](figures/path.svg)

*Figure 4. One U-mode store with a firewall on the path: where it can be refused and the cycle in which each step happens.*

<Quiz id="q5" />

## DMA: a second initiator {#dma}

A **direct memory access** (DMA) engine moves data so that the core does not have to run a copy loop. Software writes a descriptor (source, destination, length) into the DMA's registers or into a list in RAM, a trigger starts the transfer, the engine issues its own reads and writes, and it raises an interrupt when it is done. How the engine shares the bus with the core, by [cycle stealing or in bursts](/memory-and-io-around-the-processor), does not change the point here.

The point is that the engine's reads and writes enter the interconnect through its own port. [PMP](/threat-models-and-the-tcb#pmp) sits in the core's load-store path. It checks the core's requests and nothing else, so a DMA transfer never passes through it. If software that PMP keeps away from the key can make the DMA engine read the key, PMP has protected nothing.

The model below makes this concrete for the example chip. The key sits at 0x2000_8000 in the upper half of the SRAM. PMP denies the U-mode task that address. The operating system has given the task a DMA channel for its own buffers, so the task may write the DMA registers. The firewall, when switched on, sits in front of the SRAM and lets only the core in M-mode reach the key region.

```python id="checks"
def pmp_ok(who, mode, addr):             # in the core: sees only the core
    return who != "core" or mode == "M" or not in_secret(addr)


def firewall_ok(who, mode, addr):        # in front of SRAM: sees everyone
    return not in_secret(addr) or (who == "core" and mode == "M")


def access(who, mode, addr, firewall):
    if not pmp_ok(who, mode, addr):
        return "fault: PMP in the core"
    target = decode(addr)
    if target is None:
        return "bus error: no target"
    if firewall and target == "sram" and not firewall_ok(who, mode, addr):
        return "bus error: SRAM firewall"
    return "ok: " + target
```

<details><summary>Full program</summary>

```python title="soc_model.py"
# soc_model.py: a toy microcontroller with one memory map, three initiators
# (core, DMA, debug) and checks in two places: PMP in the core, a firewall
# in front of the SRAM. It replays the same story twice, without and with
# the firewall, and prints who decided each access.

KIB = 1024
MAP = [                                  # (base, size, target)
    (0x0000_0000, 16 * KIB, "rom"),
    (0x1000_0000, 256 * KIB, "flash"),
    (0x2000_0000, 64 * KIB, "sram"),
    (0x4000_0000, 4 * KIB, "uart"),
    (0x4000_1000, 4 * KIB, "timer"),
    (0x4000_2000, 4 * KIB, "dma-regs"),
    (0xE000_0000, 4 * KIB, "debug"),
]
SECRET = (0x2000_8000, 0x2001_0000)      # upper half of SRAM: keys


def decode(addr):
    for base, size, name in MAP:
        if base <= addr < base + size:
            return name
    return None                          # no target answers


def in_secret(addr):
    return SECRET[0] <= addr < SECRET[1]


def pmp_ok(who, mode, addr):             # in the core: sees only the core
    return who != "core" or mode == "M" or not in_secret(addr)


def firewall_ok(who, mode, addr):        # in front of SRAM: sees everyone
    return not in_secret(addr) or (who == "core" and mode == "M")


def access(who, mode, addr, firewall):
    if not pmp_ok(who, mode, addr):
        return "fault: PMP in the core"
    target = decode(addr)
    if target is None:
        return "bus error: no target"
    if firewall and target == "sram" and not firewall_ok(who, mode, addr):
        return "bus error: SRAM firewall"
    return "ok: " + target


def run(firewall):
    mem = {0x2000_8000: 0x5EC2E7}        # the key, in secure SRAM
    log = []

    def go(who, mode, op, addr, data=None):
        result = access(who, mode, addr, firewall)
        if result.startswith("ok") and op == "load":
            data = mem.get(addr, 0)
            result += f" {data:#x}"
        elif result.startswith("ok") and op == "store":
            mem[addr] = data
        log.append(f"{who:5} {mode} {op:5} {addr:#011_x}  {result}")
        return data

    go("core", "U", "load", 0x2000_8000)                 # direct read
    go("core", "U", "store", 0x4000_2000, 0x2000_8000)   # DMA source
    key = go("dma", "-", "load", 0x2000_8000)            # DMA reads
    if key is not None:
        go("dma", "-", "store", 0x2000_0200, key)        # DMA writes
    go("core", "U", "load", 0x2000_0200)                 # task reads copy
    go("core", "U", "load", 0x3000_0000)                 # unmapped
    print("firewall", "on" if firewall else "off")
    for line in log:
        print("  " + line)


run(firewall=False)
run(firewall=True)
```

</details>

```text output-of="soc_model" id="soc-out"
firewall off
  core  U load  0x2000_8000  fault: PMP in the core
  core  U store 0x4000_2000  ok: dma-regs
  dma   - load  0x2000_8000  ok: sram 0x5ec2e7
  dma   - store 0x2000_0200  ok: sram
  core  U load  0x2000_0200  ok: sram 0x5ec2e7
  core  U load  0x3000_0000  bus error: no target
firewall on
  core  U load  0x2000_8000  fault: PMP in the core
  core  U store 0x4000_2000  ok: dma-regs
  dma   - load  0x2000_8000  bus error: SRAM firewall
  core  U load  0x2000_0200  ok: sram 0x0
  core  U load  0x3000_0000  bus error: no target
```

Read the first run line by line. The task's direct load of the key faults in the core. Its store to the DMA registers is allowed, because that channel is its own. The DMA engine then reads the key and writes it to 0x2000_0200, an address in the task's half of the SRAM; neither access passes PMP. The task reads the copy, and the key value 0x5ec2e7 is now in its hands. The last line shows a load from 0x3000_0000, where no target answers.

In the second run the firewall answers the DMA's read with a bus error. The DMA channel stops on the error, as real engines do, so the copy never happens and the task reads zero. The firewall can stop the DMA engine because it sits where every initiator's requests arrive and each request says which initiator sent it.

![Two message diagrams with columns for the task, PMP, the DMA engine and the SRAM. Without a firewall, the task's own load of the key stops at PMP, but the task programs the DMA engine, the DMA engine reads the key and writes a copy into the task's half of the SRAM, and the task reads the copy. With a firewall drawn as a red bar in front of the SRAM, the DMA engine's read ends in a bus error and the task reads zero.](figures/dma.svg)

*Figure 5. The DMA bypass. PMP checks only the core's path; the firewall in front of the SRAM sees the DMA engine's request too.*

Descriptors kept in RAM are ordinary data, so any bug that lets an attacker write that RAM lets the attacker steer the engine. On PCs the same problem appears with PCI Express, Thunderbolt and FireWire devices, which can read host memory unless an IOMMU stops them; [DMA attacks and IOMMUs](/dma-attacks-and-iommus) tells those stories.

> [!DEEPER] Going deeper
> **An ESP32-C6 DMA descriptor.** The ESP32-C6's general-purpose DMA (GDMA) has three transmit and three receive channels shared by the peripherals that use DMA, and follows linked lists of descriptors kept in internal RAM. Each descriptor is three 32-bit words. Word DW0 holds the owner bit (bit 31: 1 means the DMA may use the buffer, 0 means the CPU), `suc_eof` (bit 30: send an end-of-frame flag and raise the interrupt), `length` in bits 23 to 12 (valid bytes) and `size` in bits 11 to 0 (buffer size). DW1 points to the buffer and DW2 to the next descriptor, 0 for the last.
>
> To send 100 bytes from a 128-byte buffer as the last descriptor with an end-of-frame flag: the owner bit gives 0x8000_0000, `suc_eof` gives 0x4000_0000, a length of 100 (0x64) shifted left by 12 gives 0x6_4000, and a size of 128 gives 0x80; their sum is DW0 = 0xC006_4080, and DW2 = 0. The three words take 12 bytes.
>
> The GDMA checks that a descriptor's buffer address lies between 0x4080_0000 and 0x4087_FFFF, the whole HP SRAM, and refuses others with a descriptor-error interrupt. That range check is about where the DMA can work at all. Whether this particular transfer may touch this particular buffer is decided elsewhere, by the permission manager of the [next section](#who-checks). The manual's GDMA feature list says the DMA can address at most 384 KiB of internal RAM while the descriptor check accepts all 512 KiB; when a manual contradicts itself like this, design for the smaller number until the vendor clarifies.

## Who checks what {#who-checks}

Every check on the chip sits at one of the three places of Figure 2, and each place sees different requests.

| Protection unit | Where | What it sees | Who programs it |
|---|---|---|---|
| PMP (RISC-V), MPU (Arm Cortex-M) | in the core | the core's own fetches, loads and stores, with its privilege mode | M-mode (privileged code on Arm) |
| MMU with page tables | in the core | the core's virtual addresses in S-mode and U-mode | the kernel |
| IOMMU (Arm: SMMU) | between a device and the interconnect | the device's DMA addresses, by device ID | the kernel or hypervisor |
| IOPMP | at an initiator, in the interconnect, or in front of a target | requests tagged with a requester ID (RRID; earlier drafts said source ID) | M-mode or a secure monitor |
| Firewall, TrustZone controller, world-ID filter | in front of a target | every initiator's requests, with their ID and attributes | secure firmware |

Two design philosophies follow. An **initiator-side** check stops a bad request close to where it starts, needs no identifier on the bus, and costs one unit per initiator. Its weakness is coverage: every initiator needs its own unit, and an initiator without one, such as a DMA engine on a small microcontroller, bypasses the policy. A **target-side** check protects one resource against every initiator at once, with one unit per protected target. Its weakness is identification: the unit must know who sent each request, and the identifier must be attached by hardware in a way software cannot forge.

In 2024, Pinto and colleagues [made this case](/threat-models-and-the-tcb#papers) for automotive microcontrollers that run several independent software stacks on one chip (arXiv preprint): PMP gives no protection against DMA engines and crypto accelerators, so every initiator must carry a hardware identifier that target-side units can trust. RISC-V's WorldGuard proposal attaches such a world ID to every transaction and allows at most 32 worlds. Counting one identifier per non-CPU initiator function and per hart and privilege level, the authors estimated that a small, a medium and a high-end automotive chip need 16, 43 and 82. Cunha and colleagues' 2026 study adds that vendors already ship many incompatible target-side units (Arm's TZC-400, NXP's XRDC2, Infineon's master tags), and that a denied access can be answered with a bus error such as DECERR or with poisoned data. [WorldGuard and world IDs](/worldguard-and-world-ids) and [IOPMP](/iopmp-protection-for-bus-initiators) take these designs apart.

**The ESP32-C6 as a worked case.** The chip combines both philosophies. Its manual gives a table of which unit checks which initiator:

| Initiator | ROM | HP SRAM | LP SRAM | HP peripherals |
|---|---|---|---|---|
| HP CPU | PMP | PMP | PMP, then APM | PMP, then APM |
| LP CPU | n/a | APM | APM | APM |
| Other initiators, such as GDMA | n/a | APM | APM | n/a |

An n/a entry means the manual lists no access path for that pair. PMP lives in the HP CPU and has 16 entries. The access permission management (APM) unit is a target-side unit. A trusted-execution controller assigns each initiator one of four security modes: the trusted-execution mode TEE, or the rich-execution modes REE0, REE1 and REE2. The HP CPU is in TEE mode while in M-mode. APM then compares each request's initiator ID, security mode, address and access type with up to 16 address ranges (4 in each low-power APM). Initiators in TEE mode may do anything; the REE modes get only the read, write and execute rights configured per range. For the HP CPU, PMP is checked first and APM only if PMP allows.

At power-up only the HP CPU is in TEE mode; every other initiator starts in REE2, and APM blocks all REE requests until TEE software opens a range. A refused read returns 0, a refused write is dropped, an interrupt is raised, and APM records the initiator ID, mode, address and reason. Overlapping ranges combine permissively: if one range allows a read and another denies it, the overlap is readable. That is the opposite of PMP, where the lowest-numbered matching entry decides alone, and it means a stray APM range can only widen access.

**Who protects the protection.** A protection unit's configuration registers are targets on the same interconnect. If the DMA engine can write the firewall's rule table, the firewall stops nothing. Every design therefore protects its own configuration: PMP entries are written only by M-mode instructions and can be locked until reset, the ESP32-C6's APM registers accept writes only from initiators in TEE mode, and target-side units usually reserve one of their own rules for their configuration port.

<Quiz id="q6" />

## Physical memory attributes and PMP {#pma}

RISC-V separates two questions about an address. **Physical memory attributes** (PMAs) describe what the hardware at that address can do. **Physical memory protection** (PMP) says what software in a given mode may do there.

PMAs include whether a region is main memory or I/O, which access widths it supports, whether it can be read, written or executed, whether it supports atomic operations, whether it is cacheable and coherent, and whether it is **idempotent**, meaning that repeating an access has no extra effect. Main memory is idempotent. A UART's receive register is not: each read removes a byte. The privileged specification forbids speculative or redundant accesses to non-idempotent regions, so a core must not prefetch or replay a read from such a register.

PMAs are fixed by the platform, are the same for every privilege mode, and are checked on every access. Most of them are wired into the chip; some platforms let M-mode set a few. PMP is configured by M-mode software, differs by privilege mode, and binds M-mode only through locked entries (or under [Smepmp](/smepmp-machine-mode-lockdown)). When either check fails, the core raises the same exception, an access fault: cause 1 for an instruction fetch, 5 for a load and 7 for a store.

Suppose M-mode code jumps to a UART register with no PMP entry configured, on a chip whose PMAs mark the UART region as not executable. PMP allows everything to M-mode here, but the PMA check refuses the fetch, so it raises an instruction access fault. The specification leaves executability to the platform: QEMU's virt board does not mark its UART this way, so there the fetch reads the UART's zero bytes and raises an illegal-instruction exception (cause 2).

On the ESP32-C6 the PMAs are programmable. Besides its 16-entry PMP, the core has a PMA unit with 16 entries of its own, set through custom CSRs that only M-mode can write. Each entry can be locked, applies to every privilege mode, and can mark a region invalid so that any access faults.

Ibex shows a subtler interaction. Its PMP holds back denied loads and stores before they reach the data bus. Fetch addresses are checked too, but the request is not held back: it goes out on the bus, and the denied fetch raises an instruction access fault only when the instruction would be used. Ibex's documentation therefore tells integrators to put no device with read side effects on the instruction bus.

> [!REALRUN] On a real machine
> A bare-metal RISC-V program on QEMU's `virt` board, running in M-mode, made six accesses. It first locked one PMP entry over a RAM page with no permissions, which binds M-mode as well. The trap handler records `mcause` and `mtval` and skips the access. Addresses and values are in hexadecimal.
>
> ```text output-of="probe" id="probe-out"
> load  80002000 RAM word   ok    005ec2e7
> load  10000005 UART LSR   ok    00000060
> load  08000000 no device  fault cause 5 mtval 08000000
> store 08000000 no device  fault cause 7 mtval 08000000
> fetch 08000000 no device  fault cause 1 mtval 08000000
> load  80003000 PMP-locked fault cause 5 mtval 80003000
> ```
>
> The UART's line-status register reads 0x60: transmitter empty and idle. Address 0x0800_0000 lies in a gap of the board's memory map, so the load, store and fetch each fault with the cause for their kind of access. The load from the locked page faults with exactly the same cause, 5, as the load from the gap. The cause code says what kind of access failed; whether PMP, a PMA or the interconnect refused it is not encoded, and a handler that needs to know must work it out from `mtval` and the memory map.

<details><summary>Full program</summary>

```asm title="probe.S"
# probe.S: six accesses on QEMU's virt machine, made from M-mode with no
# firmware. A word of RAM, the UART's line-status register, an address no
# device decodes (load, store and instruction fetch) and a RAM page behind
# a locked PMP entry with no permissions. The trap handler records mcause
# and mtval and skips the access, so every refusal is printed.
        .equ UART, 0x10000000
        .equ HOLE, 0x08000000           # a gap below the PLIC: no device decodes it
        .option norvc
        .section .text.init
        .globl _start
_start: la   sp, _stack_top
        la   t0, trap
        csrw mtvec, t0
        la   t0, locked                 # PMP entry 0: the 4 KiB page "locked",
        srli t0, t0, 2                  # NAPOT, L = 1, R = W = X = 0: even
        ori  t0, t0, 0x1ff              # M-mode may not touch it
        csrw pmpaddr0, t0
        li   t0, 0x98
        csrw pmpcfg0, t0

        la   a0, word
        la   a1, s_ram
        call load
        li   a0, UART + 5
        la   a1, s_lsr
        call load
        li   a0, HOLE
        la   a1, s_hole
        call load
        li   a0, HOLE
        la   a1, s_hole
        call store
        li   a0, HOLE
        la   a1, s_hole
        call fetch
        la   a0, locked
        la   a1, s_pmp
        call load
        j    pass

# ---- the probes: a0 = address, a1 = label
load:   la   t3, s_load
        j    1f
store:  la   t3, s_store
        j    1f
fetch:  la   t3, s_fetch
1:      addi sp, sp, -48
        sd   ra, 0(sp)
        sd   s0, 8(sp)
        sd   s1, 16(sp)
        sd   s2, 24(sp)
        sd   s3, 32(sp)
        mv   s0, a0                     # address
        mv   s1, a1                     # label
        mv   s3, t3                     # kind of access
        mv   a0, s3
        call puts
        mv   a0, s0
        call puthex
        mv   a0, s1
        call puts
        la   t0, cause
        li   t1, -1
        sd   t1, 0(t0)                  # -1: no trap yet
        li   s2, 0
        la   t0, s_store
        beq  s3, t0, 2f
        la   t0, s_fetch
        beq  s3, t0, 3f
        la   t0, s_lsr
        beq  s1, t0, 12f
        lwu  s2, 0(s0)                  # memory: a 32-bit word
        j    4f
12:     lbu  s2, 0(s0)                  # the UART register is 8 bits wide
        j    4f
2:      sw   zero, 0(s0)
        j    4f
3:      jalr ra, 0(s0)                  # a fetch fault returns here (handler sets mepc = ra)
4:      la   t0, cause
        ld   t1, 0(t0)
        bgez t1, 5f
        la   a0, s_ok
        call puts
        mv   a0, s2
        call puthex
        j    6f
5:      la   a0, s_fault
        call puts
        la   t0, cause
        ld   a0, 0(t0)
        addi a0, a0, '0'
        call putc
        la   a0, s_tval
        call puts
        la   t0, tval
        ld   a0, 0(t0)
        call puthex
6:      li   a0, '\n'
        call putc
        ld   ra, 0(sp)
        ld   s0, 8(sp)
        ld   s1, 16(sp)
        ld   s2, 24(sp)
        ld   s3, 32(sp)
        addi sp, sp, 48
        ret

# ---- trap: record mcause and mtval, skip the access
        .align 2
trap:   csrr t0, mcause
        la   t1, cause
        sd   t0, 0(t1)
        csrr t2, mtval
        la   t1, tval
        sd   t2, 0(t1)
        li   t1, 1
        bne  t0, t1, 7f
        csrw mepc, ra                   # instruction access fault: back to the caller
        mret
7:      csrr t0, mepc
        addi t0, t0, 4                  # every instruction is 4 bytes (norvc)
        csrw mepc, t0
        mret

# ---- output on the UART
putc:   li   t0, UART
        sb   a0, 0(t0)
        ret
puts:   addi sp, sp, -16
        sd   ra, 0(sp)
        sd   s0, 8(sp)
        mv   s0, a0
8:      lbu  a0, 0(s0)
        beqz a0, 9f
        call putc
        addi s0, s0, 1
        j    8b
9:      ld   ra, 0(sp)
        ld   s0, 8(sp)
        addi sp, sp, 16
        ret
puthex: li   t1, 28                     # eight hex digits of the low 32 bits
        li   t0, UART
10:     srl  t2, a0, t1
        andi t2, t2, 15
        addi t2, t2, '0'
        li   t3, '9'
        ble  t2, t3, 11f
        addi t2, t2, 'a' - '0' - 10
11:     sb   t2, 0(t0)
        addi t1, t1, -4
        bgez t1, 10b
        ret

        .include "exit.S"

        .section .rodata
s_load:  .string "load  "
s_store: .string "store "
s_fetch: .string "fetch "
s_ram:   .string " RAM word   "
s_lsr:   .string " UART LSR   "
s_hole:  .string " no device  "
s_pmp:   .string " PMP-locked "
s_ok:    .string "ok    "
s_fault: .string "fault cause "
s_tval:  .string " mtval "

        .section .data
        .align 3
cause:  .dword 0
tval:   .dword 0
        .align 12
word:   .word 0x5ec2e7
        .align 12
locked: .space 4096
```

</details>

<Quiz id="q7" />

## Clocks, resets and power domains {#reset-power}

Security also depends on what happens when parts of a chip start, stop or sleep.

**Reset values.** A register that holds a security setting must come out of reset in its safe state: locked, denied or zero. A protection unit whose rule table resets to "allow all" is open until boot code programs it, and any initiator that runs before then, a DMA engine started by the boot ROM or a debugger, gets everything. [MITRE's hardware weakness list](/hardware-vulnerability-classes-and-cwe#cwe-view) names this case CWE-1271, an uninitialized value on reset for registers holding security settings. SRAM is the opposite case. Reset does not clear it, so a key that one boot stage left in SRAM is still there after a warm reset unless software or hardware scrubs it.

**Retention memory.** Low-power chips keep a small memory powered while everything else sleeps. The ESP32-C6's 16 KiB of LP SRAM keeps its contents in deep sleep. A secret placed there survives too, and the code that runs on wake-up runs before the main protection units have been programmed again.

**Power domains.** A protection unit loses its configuration when its power domain turns off. On the ESP32-C6, after the HP power domain powers down and restarts, the LP CPU has no access to HP SRAM by default. TEE-mode software can set `LP_TEE_FORCE_ACC_HPMEM_EN` to let it in without any APM check, a deliberate bypass that must itself be protected.

**Clocks and voltage.** Protection units are logic, and logic gives wrong answers when its clock is too fast or its supply too low. A deliberate [glitch](/what-is-hardware-security#faults) can turn a denial into an allow; [fault models](/fault-models) and the fault-injection part of the course treat this in detail.

**Debug.** The debug module is an initiator that can usually reach every address. A chip that [leaves it enabled](/what-is-hardware-security#debug) in the field has given an outsider an initiator that nothing checks; [debug ports as an attack surface](/debug-ports-as-attack-surface) covers life-cycle states and authenticated debug.

**Where the core starts.** The reset address is part of the map as well. Ibex reads it from a 32-bit input, `boot_addr_i`, which must be 256-byte aligned. The vector table starts at the boot address, and the first instruction is fetched from the boot address plus 0x80 (the low byte replaced by 0x80). With `boot_addr_i` = 0x0010_0000, the first fetch is at 0x0010_0080 and the timer interrupt, number 7, jumps to 0x0010_0000 + 4 × 7 = 0x0010_001C. Whatever sits at the boot address runs first and in M-mode, so it must be immutable ROM. The ESP32-C6 samples two strapping pins at reset to choose between booting from flash and a download mode over UART or USB. Of its two flash paths, only the one that copies the next stage into SRAM supports secure boot, and an eFuse can disable the other; [secure boot and chains of trust](/secure-boot-and-chains-of-trust) builds on this.

## Exercise: list every path to the key {#exercise}

A chip has the example map of this chapter. The core has PMP; the DMA engine has an IOPMP in front of it that allows it only the lower half of the SRAM; there is no firewall in front of the SRAM; a crypto engine with its own DMA port is configured by M-mode; and the debug module is enabled. List every initiator that can reach the key at 0x2000_8000 and the check, if any, on its path.

> [!SOLUTION] Show solution
>
> 1. The core in U-mode: PMP denies the key region, so the request faults in the core.
> 2. The core in M-mode: unless the PMP entry is locked or Smepmp's machine-mode lockdown is on, PMP lets M-mode through, and nothing else checks the core. M-mode is trusted by design here.
> 3. The DMA engine: the IOPMP in front of it allows only the lower half of the SRAM, so its read of 0x2000_8000 is refused at the initiator.
> 4. The crypto engine's DMA port: nothing checks it on its own side and there is no firewall at the SRAM. It reaches the key; this is safe only if the engine cannot be told to copy the key anywhere software can read.
> 5. The debug module: nothing checks it, and it reaches the key.
>
> Two paths are unchecked: the crypto engine and the debug module. A firewall in front of the SRAM that admits only the core in M-mode and the crypto engine closes the debug module's own bus path, at the cost of a cycle or more on every SRAM access. It does not close debug completely: a debugger can halt the core and read memory through it in Debug Mode, which runs with M-mode privilege, and the firewall sees an M-mode core request. Debug must therefore be disabled or authenticated in the field. The crypto engine remains trusted by design, so its command interface must never let software make it copy the key out.

The [next chapter](/riscv-security-extensions-map) surveys the RISC-V extensions that add these protection units to the architecture: Smepmp, IOPMP, the control-flow extensions and the rest, with what each protects and how far each has come.

<Quiz id="q8" />
