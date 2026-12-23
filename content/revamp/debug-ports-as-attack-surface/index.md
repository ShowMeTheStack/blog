---
title: "Debug Ports as Attack Surface: JTAG, SWD, the RISC-V Debug Module, Authentication and Life Cycle"
slug: "debug-ports-as-attack-surface"
date: "2026-12-23"
updated: "2026-12-23"
description: "How a debug port reaches every register and every byte of memory, from the JTAG state machine and Arm's SWD to the RISC-V debug module and its system bus access, and how chips keep it closed: debug authentication, life-cycle states with hashed tokens, and the lessons of published attacks on readout protection."
tags: [hardware-security, debug, jtag, swd, riscv-debug, debug-authentication, life-cycle, opentitan, readout-protection]
series: "hardware-security"
series_order: 55
teaches: [hws-jtag-tap, hws-riscv-debug-module, hws-debug-authentication, hws-device-life-cycle-states, hws-debug-attacks]
mentions: [hws-hardware-bug-classes, hws-root-of-trust]
prerequisites: [keys-in-hardware]
merged_from: []
---

A debug port is the one interface on a chip that is designed to read and write everything. During bring-up an engineer halts the core, reads its registers, steps through the boot ROM, dumps RAM and programs flash through a handful of pins. In a shipped product the same pins give the same powers to whoever holds the board. [Secure boot](/secure-boot-and-chains-of-trust#pitfalls) assumes that nobody can halt the core between the signature check and the jump, and [keys in hardware](/keys-in-hardware#otp) assumes that nobody can read the key partition through a side door. A live debug port breaks both assumptions without a single software bug.

This chapter follows the debug path from the pins inward: JTAG and SWD, the RISC-V debug module, debug authentication, and the life-cycle state machine that decides when debug is allowed at all. It ends with published attacks on debug locks and the design rules that answer them.

**Prerequisites:** [Keys in hardware](/keys-in-hardware#otp) for OTP fuses, [secure boot](/secure-boot-and-chains-of-trust#root-and-chain) for the root of trust, [DMA attacks](/dma-attacks-and-iommus#core-side) for why an initiator outside the core escapes the core's checks, and [the RISC-V PMP](/riscv-pmp).

## What a debug port can reach {#reach}

Debug features fall into two groups. **Non-invasive** debug only observes: branch trace, performance counters, samples of the program counter. **Invasive** debug changes the machine: it halts a core, reads and writes registers and memory, sets breakpoints, single-steps, resets the chip and programs flash.

For security the important question is which path a debugger's memory access takes. **Through a halted core**, the debugger makes the core execute loads and stores on its behalf, so the access carries the core's privilege in debug mode, which on RISC-V is machine mode. **Through a bus port**, the debug logic is itself an initiator on the system interconnect and reaches memory and peripherals by physical address without any core taking part. The [DMA chapter](/dma-attacks-and-iommus#core-side) showed why such an initiator escapes checks that live inside the core, such as the PMP or the MMU; a debug bus port is that initiator wired to external pins. On PCs, Intel's Direct Connect Interface carries similar access over a USB port.

The [CWE hardware view](/hardware-vulnerability-classes-and-cwe#cwe-view) lists the weakness twice: CWE-1191, "On-Chip Debug and Test Interface With Improper Access Control", and CWE-1244, "Internal Asset Exposed to Unsafe Debug Access Level or State".

## JTAG and the TAP controller {#jtag}

JTAG is the common name of IEEE Std 1149.1, first published in 1990 and named after the Joint Test Action Group that drafted it. It was designed to test soldered boards: every pin of a compliant chip gets a **boundary-scan cell**, the cells form a shift register around the chip, and a tester can drive a pattern onto the pins (the EXTEST instruction) and capture what comes back (SAMPLE/PRELOAD). The same port later became the standard way into a chip's debug logic.

The port has four signals and an optional fifth: the clock **TCK**, the mode select **TMS**, serial data in **TDI**, serial data out **TDO**, and a reset **TRST**. Chips on a board are usually daisy-chained, the TDO of one feeding the TDI of the next, so every bit sent to the last chip passes through all the others.

Inside each chip the **TAP controller** decides what each clock does. It has 16 states, and the value of TMS at each rising edge of TCK alone picks the next one. The **instruction register** (IR) column of states loads an instruction; the **data register** (DR) column then shifts data through whichever register the instruction selected. Each column has the same seven steps: Select picks the column, Capture loads the register's parallel value into its shift stage, Shift moves one bit from TDI toward TDO per clock, Exit1, Pause and Exit2 let the tester pause a long shift, and Update latches the result.

![The sixteen states of the IEEE 1149.1 TAP controller. Test-Logic-Reset and Run-Test/Idle sit on the left; the data-register column runs down the middle from Select-DR-Scan through Capture-DR, Shift-DR, Exit1-DR, Pause-DR and Exit2-DR to Update-DR, and the instruction-register column runs down the right with the same seven states. Every arrow is labelled with the TMS value that takes it.](figures/tap-fsm.svg)

*Figure 1. The TAP controller. TMS at each rising edge of TCK picks the next state.*

The standard requires a 1-bit BYPASS register, which lets a chain skip a chip, and most chips offer a 32-bit IDCODE register that identifies the part. Every other instruction code is the vendor's choice, and this is where security enters: an instruction can select any register the designer put there, including the transport into the debug logic, flash programming registers, or test structures meant only for the factory.

The program below drives the state machine with TMS sequences and counts the bits that move through the shift register, one on every clock edge taken in a Shift state.

```python id="tap-core"
def walk(state, tms):
    """Apply one TMS bit per TCK rising edge; return the states visited and the bits shifted."""
    path, shifted = [], 0
    for bit in tms:
        shifted += state.startswith('Shift')      # a bit moves through TDI/TDO on every edge in Shift
        state = NEXT[state][int(bit)]
        path.append(state)
    return path, shifted


def scan(nbits, ir):
    """TMS bits for one complete scan of nbits, from Run-Test/Idle back to Run-Test/Idle."""
    return ('1100' if ir else '100') + '0' * (nbits - 1) + '1' + '10'
```

<details><summary>Full program</summary>

```python title="tap.py"
NEXT = {  # state: (next state if TMS = 0, next state if TMS = 1)
    'Test-Logic-Reset': ('Run-Test/Idle', 'Test-Logic-Reset'),
    'Run-Test/Idle': ('Run-Test/Idle', 'Select-DR-Scan'),
    'Select-DR-Scan': ('Capture-DR', 'Select-IR-Scan'),
    'Capture-DR': ('Shift-DR', 'Exit1-DR'),
    'Shift-DR': ('Shift-DR', 'Exit1-DR'),
    'Exit1-DR': ('Pause-DR', 'Update-DR'),
    'Pause-DR': ('Pause-DR', 'Exit2-DR'),
    'Exit2-DR': ('Shift-DR', 'Update-DR'),
    'Update-DR': ('Run-Test/Idle', 'Select-DR-Scan'),
    'Select-IR-Scan': ('Capture-IR', 'Test-Logic-Reset'),
    'Capture-IR': ('Shift-IR', 'Exit1-IR'),
    'Shift-IR': ('Shift-IR', 'Exit1-IR'),
    'Exit1-IR': ('Pause-IR', 'Update-IR'),
    'Pause-IR': ('Pause-IR', 'Exit2-IR'),
    'Exit2-IR': ('Shift-IR', 'Update-IR'),
    'Update-IR': ('Run-Test/Idle', 'Select-DR-Scan'),
}


def walk(state, tms):
    """Apply one TMS bit per TCK rising edge; return the states visited and the bits shifted."""
    path, shifted = [], 0
    for bit in tms:
        shifted += state.startswith('Shift')      # a bit moves through TDI/TDO on every edge in Shift
        state = NEXT[state][int(bit)]
        path.append(state)
    return path, shifted


def scan(nbits, ir):
    """TMS bits for one complete scan of nbits, from Run-Test/Idle back to Run-Test/Idle."""
    return ('1100' if ir else '100') + '0' * (nbits - 1) + '1' + '10'


for start, tms in [('Test-Logic-Reset', '0100'), ('Run-Test/Idle', '1100'), ('Shift-DR', '11111')]:
    path, _ = walk(start, tms)
    print(f'{start} + TMS {tms}: ' + ' > '.join(path))

need = max(walk(s, '11111')[0].index('Test-Logic-Reset') + 1 for s in NEXT)
print(f'ones needed to reach Test-Logic-Reset from the worst state: {need}')
print('four 1s are not enough from:',
      [s for s in NEXT if walk(s, '1111')[0][-1] != 'Test-Logic-Reset'])

ABITS = 7                                          # the DMI address width in this example
for name, nbits, ir in [('IR scan (5-bit IR = 0x11, dmi)', 5, True),
                        (f'DR scan (dmi, {ABITS} + 32 + 2 bits)', ABITS + 34, False)]:
    tms = scan(nbits, ir)
    path, shifted = walk('Run-Test/Idle', tms)
    print(f'{name}: {len(tms)} TCK, {shifted} bits shifted, ends in {path[-1]}')
```

</details>

```text id="tap-out"
Test-Logic-Reset + TMS 0100: Run-Test/Idle > Select-DR-Scan > Capture-DR > Shift-DR
Run-Test/Idle + TMS 1100: Select-DR-Scan > Select-IR-Scan > Capture-IR > Shift-IR
Shift-DR + TMS 11111: Exit1-DR > Update-DR > Select-DR-Scan > Select-IR-Scan > Test-Logic-Reset
ones needed to reach Test-Logic-Reset from the worst state: 5
four 1s are not enough from: ['Capture-DR', 'Shift-DR', 'Pause-DR', 'Capture-IR', 'Shift-IR', 'Pause-IR']
IR scan (5-bit IR = 0x11, dmi): 11 TCK, 5 bits shifted, ends in Run-Test/Idle
DR scan (dmi, 7 + 32 + 2 bits): 46 TCK, 41 bits shifted, ends in Run-Test/Idle
```

The first line answers a classic interview question: from reset, TMS 0100 reaches Shift-DR in four clocks. The second reaches Shift-IR from Run-Test/Idle through Select-IR-Scan. The next two show why JTAG needs no reset pin: five 1s on TMS reach Test-Logic-Reset from every state, and four are not enough from the six states listed. A tester that has lost track of the controller sends five 1s, and so can anyone else who touches the pins.

The last two lines give the cost of a complete scan of $n$ bits from Run-Test/Idle and back: the path into the Shift state, $n$ clocks in Shift (the last with TMS = 1, which leaves for Exit1), and two clocks through Update:

$$
\begin{aligned}
\text{IR scan: } & 4 + n + 2 \text{ clocks}\\
\text{DR scan: } & 3 + n + 2 \text{ clocks}
\end{aligned}
$$

A 5-bit instruction takes 11 clocks, and the 41-bit register of the RISC-V debug transport below takes 46.

<Quiz id="q1" />

<Quiz id="q2" />

## SWD and Arm's debug access ports {#swd}

Arm's **Serial Wire Debug** (SWD) carries the same traffic over two pins, the clock **SWCLK** and a bidirectional data line **SWDIO**, using packets instead of a state machine. The debugger sends an 8-bit request (which port, read or write, which register, a parity bit); after a turnaround clock the target answers with a 3-bit acknowledgement (OK, WAIT or FAULT); then 32 data bits and a parity bit follow. Small Cortex-M parts often offer SWD alone.

JTAG and SWD both lead to the structure of Arm's Debug Interface architecture. A **Debug Port** (DP) terminates the wire protocol and gives access to **Access Ports** (APs). The one that matters here is the **MEM-AP**, on Cortex-M usually an AHB-AP: the debugger writes an address into its transfer address register, reads or writes its data register, and the AP performs that transaction on the system bus. A MEM-AP is a bus initiator in the sense of [the first section](#reach), and every Arm attack in [the attacks section](#debug-attacks) goes through one. Arm's CoreSight is the family of debug and trace components built on these ports.

## The RISC-V debug architecture {#riscv-debug}

The RISC-V Debug Specification, version 1.0, defines debug in three layers (Figure 2). A **Debug Transport Module** (DTM) speaks to the outside world, most often over JTAG, and forwards register accesses over the **Debug Module Interface** (DMI) to the **Debug Module** (DM), which controls the harts and owns the optional system bus port.

![The RISC-V debug architecture. An external debugger connects through the JTAG pins to the Debug Transport Module, which forwards accesses over the Debug Module Interface to the Debug Module. The Debug Module holds dmcontrol, dmstatus, the abstract command registers, the program buffer, authdata and the system bus access registers. One path goes from the Debug Module to the hart, where Debug Mode, dcsr and dpc live and where the PMP checks the hart's own accesses; a second path goes from the system bus access block directly onto the system bus, to RAM, flash and peripherals, without passing the hart or its PMP.](figures/riscv-debug.svg)

*Figure 2. The three layers of RISC-V debug. System bus access bypasses the hart and its PMP.*

**The transport.** A JTAG DTM has an instruction register of at least 5 bits, which resets to 0x01 (IDCODE). Instruction 0x10 selects the control register `dtmcs`, 0x11 selects `dmi`, and 0x1f is BYPASS. For a DM with $a$ address bits, `dmi` is $a + 34$ bits wide: the DM register address, 32 data bits and a 2-bit operation (1 reads, 2 writes). One DR scan through `dmi` is one access, and a read's data comes back in the next scan. With $a = 7$ the register has 41 bits, the 46-clock scan computed above.

**Halting.** Setting bit 31, `haltreq`, of `dmcontrol` (DM address 0x10) asks the selected hart to enter **Debug Mode**. The hart saves its program counter in `dpc` and records why it stopped in the `cause` field of `dcsr`: 3 for a halt request, 1 for an `ebreak`, 4 for a single step. In Debug Mode it executes with machine-mode privilege and all interrupts masked. The status register `dmstatus` (0x11) holds the specification version in its low four bits (3 for version 1.0); bit 7 says whether the debugger is authenticated; bits 8 and 9 (anyhalted, allhalted) say whether any or every selected hart has halted, and bits 10 and 11 (anyrunning, allrunning) do the same for running harts.

**Abstract commands.** A debugger writes a 32-bit command to `command` (0x17) and the DM carries it out. **Access Register** has `cmdtype` 0 in bits 31 to 24, the size `aarsize` in bits 22 to 20 (2 for 32 bits), a `transfer` bit 17, a `write` bit 16 and a register number in bits 15 to 0: 0x0000 to 0x0fff name CSRs, and 0x1000 plus $n$ names $x_n$. The value travels through `data0` (0x04). A failed command leaves an error code in bits 10 to 8 of `abstractcs` (0x16): 2 for an unsupported command, 4 when the hart is running and the command needs it halted.

Reading `a0`, which is $x_{10}$, needs regno 0x1000 + 10 = 0x100a, so the command word is

$$
\begin{aligned}
&(2 \ll 20) \mid (1 \ll 17) \mid \mathtt{0x100a}\\
&= \mathtt{0x00200000} + \mathtt{0x00020000} + \mathtt{0x100a}\\
&= \mathtt{0x0022100a}
\end{aligned}
$$

Two more mechanisms use the hart. The **Access Memory** command asks it to perform a load or store, and the **program buffer** holds a few instructions that it executes in Debug Mode. Both run with machine-mode privilege, and an optional bit, `relaxedpriv`, lets an implementation skip permission checks such as the PMP for them.

**System bus access.** The last mechanism needs no hart. The debugger writes an address to `sbaddress0` (0x39) and reads or writes `sbdata0` (0x3c); with `sbreadonaddr`, `sbreadondata` and `sbautoincrement` set in `sbcs` (0x38), writing `sbaddress0` starts the first read, and each read of `sbdata0` returns one word and starts the next. The block uses physical addresses, works while the harts run, and, in the specification's words, "may provide access to devices that a hart does not have access to". The PMP is part of the hart, so system bus access never meets it.

The program below models a DM with these registers. Authentication is a stand-in, one fixed word written to `authdata`, which [the next section](#debug-auth) replaces with a real protocol. A kernel pointer sits in `mscratch`, and the 8-byte string it points to is the asset.

```python id="dm-session"
memory = {0x2000: int.from_bytes(b'key-', 'little'), 0x2004: int.from_bytes(b'0001', 'little')}
dm = DebugModule(Hart(memory))
print(f'locked: dmstatus=0x{dm.read(DMSTATUS):08x}')
dm.write(COMMAND, access_register(0x100a))
print(f'locked: data0=0x{dm.read(DATA0):08x}, abstractcs=0x{dm.read(ABSTRACTCS):08x}')
dm.write(AUTHDATA, UNLOCK_WORD)
print(f'authenticated: dmstatus=0x{dm.read(DMSTATUS):08x}')
print(f'command word to read a0: 0x{access_register(0x100a):08x}')
dm.write(COMMAND, access_register(0x100a))
print(f'running hart: cmderr={dm.read(ABSTRACTCS) >> 8 & 7}')
dm.cmderr = 0
dm.write(DMCONTROL, HALTREQ | 1)
print(f'halted: dmstatus=0x{dm.read(DMSTATUS):08x}, cause={dm.hart.cause}, dpc=0x{dm.hart.dpc:08x}')
for regno, name in [(0x100a, 'a0'), (0x340, 'mscratch')]:
    dm.write(COMMAND, access_register(regno))
    print(f'abstract read of {name} (regno 0x{regno:04x}): data0=0x{dm.read(DATA0):08x}')
dm.write(SBADDRESS0, dm.read(DATA0))
words = [dm.read(SBDATA0) for _ in range(2)]
text = b''.join(w.to_bytes(4, 'little') for w in words).decode()
print(f'two system bus reads at 0x{dm.read(DATA0):04x}: "{text}"')
```

<details><summary>Full program</summary>

```python title="dm_model.py"
"""A small model of a RISC-V Debug Module: the authentication gate, halting, abstract register
access and system bus access. Register addresses, bit positions and command fields follow the
RISC-V Debug Specification 1.0. Authentication is a stand-in (one fixed word written to
authdata); the chapter's auth program shows the challenge-response a real design would use.
Addresses are small friendly numbers."""
DATA0, DMCONTROL, DMSTATUS, ABSTRACTCS, COMMAND = 0x04, 0x10, 0x11, 0x16, 0x17
AUTHDATA, SBADDRESS0, SBDATA0 = 0x30, 0x39, 0x3c
HALTREQ, AUTHENTICATED, VERSION_1_0 = 1 << 31, 1 << 7, 3
ANYHALTED, ALLHALTED, RUNNING = 1 << 8, 1 << 9, 3 << 10   # RUNNING: anyrunning and allrunning
UNLOCK_WORD = 0x1234


class Hart:
    def __init__(self, memory):
        self.mem, self.halted, self.cause, self.pc, self.dpc = memory, False, 0, 0x1010, 0
        self.x = [0] * 32
        self.x[10] = 42                             # a0, a value the program was using
        self.csr = {0x340: 0x2000}                  # mscratch: a pointer into kernel data

    def register(self, regno):                      # abstract register numbers:
        if 0x1000 <= regno <= 0x101f:               # 0x1000 + n is GPR xn
            return self.x[regno - 0x1000]
        return self.csr[regno]                      # 0x0000-0x0fff are the CSRs


class DebugModule:
    def __init__(self, hart):
        self.hart, self.authenticated = hart, False
        self.data0, self.cmderr, self.sbaddress = 0, 0, 0

    def read(self, addr):
        if addr == DMSTATUS and not self.authenticated:
            return VERSION_1_0                      # only version, authenticated and authbusy show
        if not self.authenticated:
            return 0                                # every other register reads as 0
        if addr == DMSTATUS:
            return (ANYHALTED | ALLHALTED if self.hart.halted else RUNNING) | AUTHENTICATED | VERSION_1_0
        if addr == ABSTRACTCS:
            return self.cmderr << 8
        if addr == DATA0:
            return self.data0
        if addr == SBDATA0:                         # a system bus read: no hart involved
            word = self.hart.mem.get(self.sbaddress, 0)
            self.sbaddress += 4                     # as with sbreadonaddr = sbreadondata = sbautoincrement = 1
            return word
        return 0

    def write(self, addr, value):
        if addr == AUTHDATA:
            self.authenticated = value == UNLOCK_WORD
        elif not self.authenticated:
            return                                  # locked: writes are ignored
        elif addr == DMCONTROL and value & HALTREQ:
            self.hart.halted, self.hart.cause = True, 3      # dcsr.cause 3: haltreq
            self.hart.dpc = self.hart.pc                    # dpc: where the hart stopped
        elif addr == COMMAND:
            self.abstract(value)
        elif addr == SBADDRESS0:
            self.sbaddress = value

    def abstract(self, command):
        cmdtype, aarsize = command >> 24, (command >> 20) & 7
        transfer, write, regno = (command >> 17) & 1, (command >> 16) & 1, command & 0xffff
        if cmdtype != 0 or aarsize != 2:            # the model does Access Register, 32 bits only
            self.cmderr = 2                         # 2: not supported
        elif not self.hart.halted:
            self.cmderr = 4                         # 4: halt/resume (the hart is running)
        elif transfer and not write:
            self.data0 = self.hart.register(regno)  # the value lands in data0


def access_register(regno, aarsize=2, transfer=1, write=0):
    return (0 << 24) | (aarsize << 20) | (transfer << 17) | (write << 16) | regno


memory = {0x2000: int.from_bytes(b'key-', 'little'), 0x2004: int.from_bytes(b'0001', 'little')}
dm = DebugModule(Hart(memory))
print(f'locked: dmstatus=0x{dm.read(DMSTATUS):08x}')
dm.write(COMMAND, access_register(0x100a))
print(f'locked: data0=0x{dm.read(DATA0):08x}, abstractcs=0x{dm.read(ABSTRACTCS):08x}')
dm.write(AUTHDATA, UNLOCK_WORD)
print(f'authenticated: dmstatus=0x{dm.read(DMSTATUS):08x}')
print(f'command word to read a0: 0x{access_register(0x100a):08x}')
dm.write(COMMAND, access_register(0x100a))
print(f'running hart: cmderr={dm.read(ABSTRACTCS) >> 8 & 7}')
dm.cmderr = 0
dm.write(DMCONTROL, HALTREQ | 1)
print(f'halted: dmstatus=0x{dm.read(DMSTATUS):08x}, cause={dm.hart.cause}, dpc=0x{dm.hart.dpc:08x}')
for regno, name in [(0x100a, 'a0'), (0x340, 'mscratch')]:
    dm.write(COMMAND, access_register(regno))
    print(f'abstract read of {name} (regno 0x{regno:04x}): data0=0x{dm.read(DATA0):08x}')
dm.write(SBADDRESS0, dm.read(DATA0))
words = [dm.read(SBDATA0) for _ in range(2)]
text = b''.join(w.to_bytes(4, 'little') for w in words).decode()
print(f'two system bus reads at 0x{dm.read(DATA0):04x}: "{text}"')
```

</details>

```text id="dm-out"
locked: dmstatus=0x00000003
locked: data0=0x00000000, abstractcs=0x00000000
authenticated: dmstatus=0x00000c83
command word to read a0: 0x0022100a
running hart: cmderr=4
halted: dmstatus=0x00000383, cause=3, dpc=0x00001010
abstract read of a0 (regno 0x100a): data0=0x0000002a
abstract read of mscratch (regno 0x0340): data0=0x00002000
two system bus reads at 0x2000: "key-0001"
```

While the DM is locked, `dmstatus` shows only the version 3 and commands are ignored. After authentication bit 7 is set, together with bits 10 and 11 for the running hart (0xc83). The first Access Register command fails with error 4 because the hart is running; after `haltreq`, bits 8 and 9 replace bits 10 and 11 (0x383), the cause is 3 and `dpc` holds the stopped program counter. The command word 0x0022100a reads `a0`, a second command reads `mscratch`, and two system bus reads at that address return the secret. No PMP setting in the hart could have stopped the last step.

Speed matters as well. At one 46-clock DR scan per 32-bit word, reading 64 KiB of RAM takes $16384 \times 46 = 753664$ clocks, about 0.75 s at a TCK of 1 MHz. An open debug port hands over the whole memory in about a second.

> [!DEEPER] Going deeper
> The specification guarantees that debug keeps working whatever the hart's protection says: the PMP must not block fetches, loads or stores to the DM's address range while the hart is in Debug Mode, because the park loop and the program buffer live there. Whether the program buffer and Access Memory honour the PMP elsewhere is the implementation's choice through `relaxedpriv`, and `mprven` in `dcsr` decides whether `mstatus.MPRV` applies, so a debugger can make the hart access memory with a lower mode's translation and permissions. A design that wants debug to respect a security boundary cannot rely on the hart's checks; it has to control the DM as a whole, or filter the system bus port in the interconnect as an [IOPMP](/iopmp-protection-for-bus-initiators) filters any other initiator. The system bus block supports accesses of 8 to 128 bits, and its data need not be coherent with the harts' caches, which the debugger has to handle.

<Quiz id="q3" />

## Debug authentication {#debug-auth}

A chip can disable debug permanently, typically with a fuse, which the RISC-V specification calls "a reasonable solution" for access during manufacturing only. It can ask for a password. Or it can run a challenge-response protocol with a key that belongs to this device alone. Fuses leave no way to analyse a failed part; the other two keep that door open and differ in how well they hold.

**What the RISC-V DM shows while locked.** The specification leaves the protocol open ("arbitrarily complex authentication" through the `authenticated` and `authbusy` bits and the `authdata` register) but fixes the locked behaviour. While `authenticated` is clear, the DM must not interact with the rest of the platform or reveal anything about its harts. Every register reads as 0 and ignores writes, with five exceptions: `authenticated`, `authbusy` and `version` in `dmstatus` are readable, `dmactive` in `dmcontrol` is readable and writable, and so is `authdata`. A chip that cannot be opened through `authdata` should not implement it.

**Arm's authentication signals.** Arm cores take the decision as inputs from the SoC. In Armv8-M, `DBGEN` enables invasive and `NIDEN` non-invasive debug; `SPIDEN` and `SPNIDEN` do the same for the Secure state of [TrustZone-M](/trustzone-m#states). The SoC drives them from fuses, a life-cycle controller or a secure debug controller that has checked a credential, and Secure firmware can override `SPIDEN` and `SPNIDEN` in either direction through `DAUTHCTRL`, which makes the Secure boot code part of the debug policy. A part that ships with `SPIDEN` tied high gives its Secure world to anyone with a probe unless its firmware restricts it, and a part with `SPIDEN` low can still have Secure debug opened by its own Secure firmware.

**Passwords and their weaknesses.** A fixed password is usually the same on every unit, so one leak opens all of them; it must be stored on the chip; and the comparison can leak. Goodspeed showed in 2008 that the bootstrap loader of TI's MSP430, whose password is the 32-byte interrupt vector table at the top of flash, compared the password in a way that leaked through its timing, so it could be found piece by piece. The program below shows the effect on a toy device with a 4-byte password whose check stops at the first wrong byte; the number of comparisons stands in for time.

```python id="auth-core"
def early_exit_check(guess):
    """Return (accepted, steps): steps is the number of byte comparisons made."""
    for i, (g, p) in enumerate(zip(guess, PASSWORD)):
        if g != p:
            return False, i + 1
    return True, len(PASSWORD)


def recover_by_steps():
    known, tries = b'', 0
    for pos in range(len(PASSWORD)):
        for b in range(256):
            tries += 1
            guess = known + bytes([b]) + bytes(len(PASSWORD) - pos - 1)
            ok, steps = early_exit_check(guess)
            if ok or steps > pos + 1:                 # one more comparison: byte pos is right
                known += bytes([b])
                break
    return known, tries


known, tries = recover_by_steps()
print(f'early-exit compare: recovered {known.hex()} in {tries} tries '
      f'(at most {256 * len(PASSWORD)}; exhaustive search {256 ** len(PASSWORD)})')
```

<details><summary>Full program</summary>

```python title="auth.py"
"""Two ways to open a debug port on a toy device. A fixed password checked byte by byte
with an early exit leaks, through the number of steps it takes, how many leading bytes were
right; a challenge-response with a per-device key and a fresh nonce gives a recorded answer
no value later. HMAC-SHA256 stands in for whatever keyed function a real design uses."""
import hashlib
import hmac

PASSWORD = bytes([0x3c, 0xa7, 0x05, 0xe2])          # the toy device's 4-byte debug password


def early_exit_check(guess):
    """Return (accepted, steps): steps is the number of byte comparisons made."""
    for i, (g, p) in enumerate(zip(guess, PASSWORD)):
        if g != p:
            return False, i + 1
    return True, len(PASSWORD)


def recover_by_steps():
    known, tries = b'', 0
    for pos in range(len(PASSWORD)):
        for b in range(256):
            tries += 1
            guess = known + bytes([b]) + bytes(len(PASSWORD) - pos - 1)
            ok, steps = early_exit_check(guess)
            if ok or steps > pos + 1:                 # one more comparison: byte pos is right
                known += bytes([b])
                break
    return known, tries


known, tries = recover_by_steps()
print(f'early-exit compare: recovered {known.hex()} in {tries} tries '
      f'(at most {256 * len(PASSWORD)}; exhaustive search {256 ** len(PASSWORD)})')

MASTER = bytes(range(32))                           # the vendor's secret, never on any device


def device_key(device_id):                          # provisioned into each device's fuses
    return hmac.new(MASTER, b'debug-auth' + device_id, hashlib.sha256).digest()


def response(key, device_id, nonce):
    return hmac.new(key, b'response' + device_id + nonce, hashlib.sha256).digest()


dev_a, dev_b = b'DEV-0001', b'DEV-0002'
nonce1, nonce2 = hashlib.sha256(b'nonce 1').digest()[:16], hashlib.sha256(b'nonce 2').digest()[:16]
answer = response(device_key(dev_a), dev_a, nonce1)   # computed by the vendor's signing service
print(f'device A, nonce 1: response {answer.hex()[:16]}... accepted:',
      hmac.compare_digest(answer, response(device_key(dev_a), dev_a, nonce1)))
print('replayed on device A with nonce 2: accepted:',
      hmac.compare_digest(answer, response(device_key(dev_a), dev_a, nonce2)))
print('replayed on device B with nonce 1: accepted:',
      hmac.compare_digest(answer, response(device_key(dev_b), dev_b, nonce1)))
```

</details>

```text id="auth-out"
early-exit compare: recovered 3ca705e2 in 462 tries (at most 1024; exhaustive search 4294967296)
device A, nonce 1: response 1692480939720352... accepted: True
replayed on device A with nonce 2: accepted: False
replayed on device B with nonce 1: accepted: False
```

Each byte is found as soon as the check takes one more step, so the cost is a sum over the bytes instead of a product: $61 + 168 + 6 + 227 = 462$ guesses here, never more than $4 \times 256 = 1024$, against $256^4 = 4294967296$ for a check that leaks nothing. The defences are a constant-time comparison, a limit on attempts, and a secret that differs from device to device.

**Challenge-response.** Figure 3 shows the protocol that fixes all three problems. The device holds a key $K_\text{dev}$ derived from a vendor master key and its identifier and provisioned into its fuses, as in a [key ladder](/keys-in-hardware#key-ladder). When a debugger connects, the device presents a fresh random challenge. The debugger forwards it to the vendor's signing service, which recomputes $K_\text{dev}$, returns $r = \mathrm{MAC}(K_\text{dev}, \text{id} \parallel \text{challenge})$ and logs who asked. The device recomputes $r$, compares in constant time, and only then sets `authenticated` or drives `DBGEN`. The last three lines of output show the two properties that matter: a recorded response fails with the next challenge and fails on another device.

![A sequence diagram with three columns: the device, the debugger and the vendor's signing service. The device sends its identifier and a fresh challenge to the debugger, the debugger forwards them to the service, the service computes the response with the device key and returns it, the debugger writes it to authdata, and the device compares it in constant time and opens debug.](figures/auth-handshake.svg)

*Figure 3. Challenge-response debug authentication.*

A symmetric scheme still puts a secret on every device. The stronger variant stores only the vendor's public key on the chip: the debugger presents a signed statement from the vendor that names the device, the challenge and the rights granted. Arm's Authenticated Debug Access Control specification follows this pattern and can grant restricted rights instead of full access.

<Quiz id="q4" />

## Device life-cycle states {#life-cycle}

Whether debug should be open depends on when you ask. At wafer test the chip must be fully open, including test structures that reach every flip-flop. In a customer's hands debug must be closed. When a failed unit comes back, the vendor needs debug again, but the customer's secrets must be gone first. At the end of its life the chip should do nothing. A **life-cycle controller** turns this timeline into hardware: it keeps the state in OTP and decodes it into enable signals that the debug module, the test logic, the CPU and the [key manager](/keys-in-hardware#key-manager) obey.

OpenTitan's controller is fully documented, so it serves as the example. It has 21 states: RAW, TEST_UNLOCKED0 to TEST_UNLOCKED7, TEST_LOCKED0 to TEST_LOCKED6, DEV, PROD, PROD_END, RMA and SCRAP. RAW is fresh silicon; the TEST states are the factory's; DEV is for development parts, which keep debug for writing and testing software; PROD and PROD_END are shipped products; RMA (return merchandise authorization) is the state for units sent back for failure analysis; and SCRAP is the end of life. In Table 1, DFT is the test logic, NVM debug the back door into flash and OTP, HW debug the debug module, and Key mgr the key manager.

| State | DFT | NVM debug | HW debug | CPU | Key mgr |
|---|---|---|---|---|---|
| RAW, TEST_LOCKED $n$ | no | no | no | no | no |
| TEST_UNLOCKED0 to 6 | yes | yes | yes | yes | no |
| TEST_UNLOCKED7 | yes | no | yes | yes | no |
| DEV | no | no | yes | yes | yes |
| PROD, PROD_END | no | no | no | yes | yes |
| RMA | yes | yes | yes | yes | yes |
| SCRAP | no | no | no | no | no |

*Table 1. OpenTitan's decoded life-cycle enables.*

RAW, the state of fresh silicon, can only go to a TEST_UNLOCKED state, with the RAW_UNLOCK token, a constant built into the design (Figure 4). TEST_UNLOCKED $n$ may lock into any TEST_LOCKED $m$ with $m \ge n$ without a token, to ship wafers between test sites; TEST_LOCKED $n$ reopens into TEST_UNLOCKED $m$ only for $m > n$ and with the TEST_UNLOCK token, so the indices only go up and the factory gets a bounded number of reopenings. Any test state leaves for DEV, PROD or PROD_END with the TEST_EXIT token. DEV and PROD reach RMA with the device-unique RMA_UNLOCK token; PROD_END is PROD without that door. Every state except SCRAP can go to SCRAP without a token.

![The OpenTitan life-cycle states as a left-to-right diagram. RAW leads to the TEST_UNLOCKED states with the RAW_UNLOCK token. The TEST_UNLOCKED and TEST_LOCKED states sit side by side: locking needs no token and reopening needs TEST_UNLOCK. From the test states, TEST_EXIT leads to DEV, PROD and PROD_END. DEV and PROD lead to RMA with RMA_UNLOCK; TEST_UNLOCKED leads to RMA with no token. Every state leads to SCRAP with no token.](figures/life-cycle.svg)

*Figure 4. OpenTitan's life cycle. Tokens guard every arrow that opens something.*

Four details make the design hard to cheat.

- **Monotonic encoding.** The state occupies 20 OTP words of 16 bits, each with 6 ECC bits. Each word moves through a fixed sequence of values in which every step keeps the bits already set and adds more, and OTP bits can only be set. An attacker who can only set bits can therefore only push the chip forward, toward SCRAP, whose words are all ones. Any two states differ in at least two whole words, and an invalid encoding is treated as fatal.
- **Hashed tokens.** Tokens are 128 bits. The controller hashes the presented token with cSHAKE128 under the customisation string "LC_CTRL" and compares the result with the provisioned value, so reading the fuse array does not yield a usable token.
- **Counted attempts.** An OTP counter allows 24 transitions and attempts in the chip's whole life, and it is incremented before the token is checked. Every attempt ends in an inert post-transition state that needs a reset.
- **Wipe before RMA.** Entering RMA first erases the owner's flash contents in hardware and completes only after the erase is verified.

The program below implements these rules with its own tokens. Its transition method shows the order that matters: count, then hash, then compare.

```python id="lc-core"
class LifeCycle:
    def __init__(self):
        self.state, self.strokes = 'RAW', 0
        self.otp = {name: hashed(secret) for name, secret in SECRETS.items()}   # only hashes are kept

    def transition(self, dst, token=b''):
        need = token_needed(self.state, dst)
        if need is None:
            return f'{self.state} -> {dst}: not a legal transition'
        if self.strokes >= MAX_STROKES:
            return f'{self.state} -> {dst}: transition counter exhausted'
        self.strokes += 1                                   # counted before the token is checked
        if need != 'ZERO' and hashed(token) != self.otp[need]:
            return f'{self.state} -> {dst}: token rejected (stroke {self.strokes})'
        self.state = dst
        how = 'no token' if need == 'ZERO' else need
        return f'{self.state} reached with {how} (stroke {self.strokes})'
```

<details><summary>Full program</summary>

```python title="lifecycle.py"
"""A model of a device life-cycle controller in the style of OpenTitan's: 21 encoded states,
four kinds of 128-bit token, a one-way hash before every comparison, and a transition counter
of 24 strokes that counts attempts. The hash is SHAKE128 with the string "LC_CTRL" prepended,
standing in for the cSHAKE128 customisation the real controller uses. The transition rules are
those of OpenTitan's token matrix; the tokens are the model's own."""
import hashlib

STATES = (['RAW'] + [f'TEST_UNLOCKED{i}' for i in range(8)] + [f'TEST_LOCKED{i}' for i in range(7)]
          + ['DEV', 'PROD', 'PROD_END', 'RMA', 'SCRAP'])
MAX_STROKES = 24
SECRETS = {name: hashlib.sha256(name.encode()).digest()[:16]        # the model's 128-bit tokens
           for name in ('RAW_UNLOCK', 'TEST_UNLOCK', 'TEST_EXIT', 'RMA_UNLOCK')}


def hashed(token):
    return hashlib.shake_128(b'LC_CTRL' + token).digest(16)


def token_needed(src, dst):
    """Which token a transition needs: 'ZERO' for none, None when it is not allowed."""
    if dst == 'SCRAP' and src != 'SCRAP':
        return 'ZERO'
    if src == 'RAW' and dst.startswith('TEST_UNLOCKED'):
        return 'RAW_UNLOCK'
    if src.startswith('TEST_UNLOCKED'):
        n = int(src[-1])
        if dst.startswith('TEST_LOCKED') and int(dst[-1]) >= n or dst == 'RMA':
            return 'ZERO'
        if dst in ('DEV', 'PROD', 'PROD_END'):
            return 'TEST_EXIT'
    if src.startswith('TEST_LOCKED'):
        n = int(src[-1])
        if dst.startswith('TEST_UNLOCKED') and int(dst[-1]) > n:
            return 'TEST_UNLOCK'
        if dst in ('DEV', 'PROD', 'PROD_END'):
            return 'TEST_EXIT'
    if src in ('DEV', 'PROD') and dst == 'RMA':
        return 'RMA_UNLOCK'
    return None


def signals(state):
    test = state.startswith('TEST_UNLOCKED')
    return {'DFT_EN': test or state == 'RMA',
            'NVM_DEBUG_EN': (test and state != 'TEST_UNLOCKED7') or state == 'RMA',
            'HW_DEBUG_EN': test or state in ('DEV', 'RMA'),
            'CPU_EN': test or state in ('DEV', 'PROD', 'PROD_END', 'RMA'),
            'KEYMGR_EN': state in ('DEV', 'PROD', 'PROD_END', 'RMA')}


class LifeCycle:
    def __init__(self):
        self.state, self.strokes = 'RAW', 0
        self.otp = {name: hashed(secret) for name, secret in SECRETS.items()}   # only hashes are kept

    def transition(self, dst, token=b''):
        need = token_needed(self.state, dst)
        if need is None:
            return f'{self.state} -> {dst}: not a legal transition'
        if self.strokes >= MAX_STROKES:
            return f'{self.state} -> {dst}: transition counter exhausted'
        self.strokes += 1                                   # counted before the token is checked
        if need != 'ZERO' and hashed(token) != self.otp[need]:
            return f'{self.state} -> {dst}: token rejected (stroke {self.strokes})'
        self.state = dst
        how = 'no token' if need == 'ZERO' else need
        return f'{self.state} reached with {how} (stroke {self.strokes})'


def report(lc):
    on = [k for k, v in signals(lc.state).items() if v]
    print(f'  {lc.state}: ' + (', '.join(on) if on else 'nothing enabled'))


lc = LifeCycle()
report(lc)
print(lc.transition('TEST_UNLOCKED0', SECRETS['RAW_UNLOCK']))
report(lc)
print(lc.transition('TEST_LOCKED0'))
report(lc)
print(lc.transition('TEST_UNLOCKED1', b'guess' * 3 + b'?'))
print(lc.transition('TEST_UNLOCKED1', SECRETS['TEST_UNLOCK']))
print(lc.transition('PROD', SECRETS['TEST_EXIT']))
report(lc)
print(lc.transition('TEST_UNLOCKED2', SECRETS['TEST_UNLOCK']))
print(lc.transition('RMA', SECRETS['RMA_UNLOCK']))
report(lc)
print(lc.transition('SCRAP'))
report(lc)
print(lc.transition('RMA'))

legal = sum(token_needed(a, b) is not None for a in STATES for b in STATES)
print(f'{len(STATES)} states, {legal} legal transitions')

lc = LifeCycle()                                            # a guessing attack on a fresh device
for dst, name in [('TEST_UNLOCKED0', 'RAW_UNLOCK'), ('PROD', 'TEST_EXIT')]:
    lc.transition(dst, SECRETS[name])
results = [lc.transition('RMA', bytes([i]) * 16) for i in range(30)]
rejected = sum('rejected' in r for r in results)
print(f'from PROD after {lc.strokes - rejected} strokes: {rejected} wrong RMA tokens rejected')
print(f'next attempt: {results[-1]}')
```

</details>

```text id="lc-out"
  RAW: nothing enabled
TEST_UNLOCKED0 reached with RAW_UNLOCK (stroke 1)
  TEST_UNLOCKED0: DFT_EN, NVM_DEBUG_EN, HW_DEBUG_EN, CPU_EN
TEST_LOCKED0 reached with no token (stroke 2)
  TEST_LOCKED0: nothing enabled
TEST_LOCKED0 -> TEST_UNLOCKED1: token rejected (stroke 3)
TEST_UNLOCKED1 reached with TEST_UNLOCK (stroke 4)
PROD reached with TEST_EXIT (stroke 5)
  PROD: CPU_EN, KEYMGR_EN
PROD -> TEST_UNLOCKED2: not a legal transition
RMA reached with RMA_UNLOCK (stroke 6)
  RMA: DFT_EN, NVM_DEBUG_EN, HW_DEBUG_EN, CPU_EN, KEYMGR_EN
SCRAP reached with no token (stroke 7)
  SCRAP: nothing enabled
SCRAP -> RMA: not a legal transition
21 states, 139 legal transitions
from PROD after 2 strokes: 22 wrong RMA tokens rejected
next attempt: PROD -> RMA: transition counter exhausted
```

The walk takes a chip from RAW through a test lock, a rejected guess that still costs stroke 3, a correct reopening, PROD, a refused jump back to test, RMA and SCRAP. The program counts 139 legal transitions among the 21 states, the same edges as the token matrix in OpenTitan's design. The last lines show the counter at work: a device that reached PROD in 2 strokes lets an attacker try 22 wrong RMA tokens and then refuses every transition. With 128-bit tokens, the chance that one of those guesses is right is $22 / 2^{128} \approx 6.5 \times 10^{-38}$.

The controller also obeys the [alert handler](/case-study-opentitan#alert-handler): an escalation moves it into a state that behaves like SCRAP until the next power cycle, which turns debug off as soon as the chip detects an attack. The [OpenTitan case study](/case-study-opentitan#life-cycle-otp-rom) shows the controller's enable signals at work in the whole chip.

<Quiz id="q5" />

## Attacks on debug ports {#debug-attacks}

Published attacks fall into four groups: ports left open, attacks on the chain, attacks on the lock, and attacks around a lock that protects too little.

**Left open, or open in hidden ways.** The most common failure needs no cleverness: production firmware never closes debug, or the lock leaves the dangerous accesses allowed. A subtler version is an undocumented debug function. In 2012 Skorobogatov and Woods (CHES) found an undocumented command in the JTAG logic of Actel ProASIC3 FPGAs that gave access to the protected configuration once a key was supplied; they extracted the key by side-channel analysis and noted that deployed parts could not be patched.

**Attacks on the chain.** In 2010 Rosenfeld and Karri (IEEE Design and Test) looked at the daisy chain itself. Because every bit sent to a chip passes through the chips before it, a malicious chip on the chain can **sniff** data meant for others, such as a key being programmed into a crypto chip; it can **impersonate** another chip by answering in its place; and it can **manipulate** the vectors and responses passing through it, to hide a failed test or alter a firmware image. Their defences are per-chip keys, authentication of the tester and protection of the shifted data, which moves trust from the board wiring into each chip.

**Attacks on the lock: the STM32F0 case.** In 2017 Obermaier and Tatschner (USENIX WOOT) broke the readout protection (RDP) of STM32F0 microcontrollers three ways with cheap equipment. Level 0 leaves debug open, level 1 keeps SWD alive but cuts off flash once a debugger touches the system bus, and level 2 disables debug permanently. The level lives in two option bytes, RDP and its complement nRDP (Figure 5): one 16-bit pattern means level 0, one means level 2, and every other pattern means level 1.

![The 65536 possible values of the 16-bit RDP option field. One value, nRDP 0x55 with RDP 0xAA, means level 0 and opens debug. One value, 0x33 with 0xCC, means level 2 and disables debug. Every one of the remaining 65534 values means level 1. An arrow marks the eight bit flips that separate level 2 from level 0 and a second arrow marks the single bit flip, 0x33CC to 0x33CD, that turns level 2 into level 1.](figures/rdp-encoding.svg)

*Figure 5. The STM32F0 readout-protection encoding.*

1. **Cold-boot stepping at level 1.** Level 1 blocks flash but leaves SRAM readable over SWD. The attack resets the chip, lets it run for a precisely controlled time $nT$, holds it in reset (SRAM keeps its contents), attaches the debugger, dumps SRAM, and repeats with $n + 1$. The snapshots show the program's data every few cycles; the authors recovered firmware from the intermediate values of a bootloader's CRC over the flash image, at about 7 bytes per minute.
2. **Downgrade from level 2.** Reaching level 0 needs eight particular bits changed, four in each direction; reaching level 1 needs any single bit changed, because 65534 of the 65536 patterns mean level 1. The option bytes are flash cells, and ultraviolet light at 254 nm drains the charge that stores a 0 in such a cell, flipping it to 1. After a few hours of UV-C on the decapsulated chip, with a mask over the firmware area, the field read 0x33CD instead of 0x33CC: level 1, with debug back.
3. **A race in the debug interface.** At level 1 the flash lockout is triggered by the debugger's first system-bus access, and that first access is sometimes served before the lock engages. The success rate followed $p_s = 2 / (2 + w)$ for $w$ flash wait states: the lock arrives two bus cycles late. Their extractor power-cycled the chip for every word and read about 45 bytes per second, emptying the largest 256 KiB STM32F0 in under two hours.

The authors recommend that firmware check the protection level at start-up and rewrite it if it has changed, and that a design treat an unrecognised encoding as the most locked state instead of a middle one.

**Faults on the check.** A voltage or clock glitch at the moment the controller reads the life-cycle word, or while a bootloader compares a password, can make the decision come out wrong; the fault part covers [why glitches work](/why-faults-happen-timing-violations) and how they are aimed at [secure boot](/faults-against-secure-boot). Redundant encodings, repeated comparisons (OpenTitan's controller compares the token hash three times) and glitch detectors answer it.

**Cold boot through the port.** A correct lock protects only what it covers. Cold-boot stepping worked because level 1 protected flash and left SRAM exposed; any design in which debug can still reach RAM or registers after a reset leaks what the last program left there, the subject of [physical attacks on memory](/physical-attacks-on-memory).

> [!EXAMPLE] Worked problem: what the encoding allowed
> Using Figure 5, find (a) the Hamming distance from level 2 to level 0, (b) the fewest bit flips that turn level 2 into level 1, (c) how many single faults that only turn 0 into 1, as UV light does, downgrade level 2, and whether such faults can reach level 0, and (d) the expected number of power cycles per word for the race at $w = 3$.

> [!SOLUTION] Show solution
> 1. Level 2 is 0x33CC and level 0 is 0x55AA, and their exclusive OR is $\mathtt{0x33CC} \oplus \mathtt{0x55AA} = \mathtt{0x6666}$, which has eight bits set, so the distance is 8.
> 2. Every pattern other than 0x55AA and 0x33CC is level 1, and no single flip of 0x33CC gives 0x55AA, so any one of the 16 single flips lands in level 1: the distance is 1.
> 3. 0x33CC has 8 bits set and 8 clear. Each of the 8 clear bits, set alone, gives a level-1 pattern, so 8 single faults downgrade it. Reaching 0x55AA also needs the 4 bits that are set in 0x33CC and clear in 0x55AA to be cleared, which a fault that only sets bits cannot do, so UV alone never reaches level 0.
> 4. The success probability per attempt is $p_s = 2/(2+3) = 0.4$, and the number of attempts until the first success is geometric, so the expected number of power cycles per word is $1/p_s = (2+3)/2 = 2.5$.

<Quiz id="q6" />

## Shipping a debug port {#ship}

The attacks map onto a short list of design rules, each with a cost, which is why products still ship with weak locks.

- **Let the life cycle decide, in hardware.** Decoded life-cycle signals enable debug, test logic and flash back doors, and production states turn them off. The cost is a provisioning flow that manages tokens per device.
- **Authenticate with a per-device secret.** Use fresh challenges or vendor-signed statements checked against a public key, compare in constant time and count attempts. The cost is a signing service that must stay available and protected for the product's life.
- **Fail closed.** Make the open state need many specific bits and let every unrecognised value mean the most locked state, the opposite of the STM32F0 choice. The cost is a little more OTP and a dead part when a fault corrupts the word.
- **Enforce on the bus path.** Put the lock where the access is served, at the flash controller or in the interconnect, valid from reset, so there is no window between a debugger appearing and the lock engaging. The cost is area and verification effort.
- **Wipe before reopening.** A return state erases customer secrets in hardware before debug comes back.
- **Verify the policy.** Prove that every state decodes to exactly its row of the table, run fault campaigns against the lock-state read and the token comparison, and probe every debug pin in the penetration test.

> [!DEEPER] Going deeper
> The test logic needs the same care as debug. Scan chains link almost every flip-flop of a chip into long shift registers so the factory can test them, and a chip that leaves scan reachable in the field lets an attacker stop a crypto engine and shift its internal state out. Yang, Wu and Karri showed in 2004 that the scan chain of a hardware DES implementation leaks enough internal state to recover the key. This is why OpenTitan keeps DFT off in every production state, and why its life-cycle TAP stays reachable in SCRAP, so the state can be read out, while everything else is dead.

<Quiz id="q7" />

A last exercise. A microcontroller stores its debug lock in one 16-bit OTP word, written once at the end of production; unprogrammed bits read 0, and an attacker can set individual bits with a laser but never clear one. Propose encodings for three states (open, debug for authenticated users only, permanently closed) and a rule for every other value, so that no attacker-induced change moves the part toward more access.

> [!SOLUTION] Show solution
> 1. Because the attacker can only set bits, every change goes from a pattern to one of its supersets. More access must therefore never be a superset of less access.
> 2. Let the blank word 0x0000 mean open, as it must for an unprogrammed chip; production always programs something else.
> 3. Let authenticated debug be one pattern of eight set bits, say 0x00FF, and permanently closed be 0xFFFF, a superset of every pattern and so the only place set-only faults can end.
> 4. Rule for every other value: permanently closed. Setting any further bit in 0x00FF gives an unrecognised pattern, which closes the part, and setting bits never brings a programmed word back to 0x0000 (open).
> 5. What remains is a fault during the read rather than in the stored bits, which calls for reading the word more than once and comparing, as OpenTitan does with its state and its token hash.

## Sources {#sources}

- IEEE Std 1149.1-2013, *IEEE Standard for Test Access Port and Boundary-Scan Architecture*.
- Arm, *Arm Debug Interface Architecture Specification* (ADIv5), and *Armv8-M Architecture Reference Manual*.
- RISC-V International, *The RISC-V Debug Specification*, version 1.0, ratified.
- lowRISC, OpenTitan life cycle controller documentation and device life cycle specification.
- K. Rosenfeld and R. Karri, "Attacks and Defenses for JTAG", *IEEE Design and Test of Computers*, 2010.
- J. Obermaier and S. Tatschner, "Shedding too much Light on a Microcontroller's Firmware Protection", USENIX WOOT 2017.
- T. Goodspeed, "Practical Attacks against the MSP430 BSL", 25th Chaos Communication Congress, 2008.
- S. Skorobogatov and C. Woods, "Breakthrough Silicon Scanning Discovers Backdoor in Military Chip", CHES 2012.
- B. Yang, K. Wu and R. Karri, "Scan Based Side Channel Attack on Dedicated Hardware Implementations of Data Encryption Standard", International Test Conference 2004.
