---
title: "Microarchitectural Data Sampling: RIDL, Fallout, ZombieLoad, CacheOut and VERW"
slug: "microarchitectural-data-sampling"
date: "2026-12-24"
updated: "2026-12-24"
description: "Faulting and assisted loads on many Intel cores can be handed whatever sits in the fill buffers, the store buffer or the load ports. This chapter runs that leak on a toy fill buffer, folds in RIDL, Fallout, ZombieLoad, TAA and CacheOut, and explains VERW buffer clearing, why a sibling hyperthread defeats it, and what the defences cost."
tags: [hardware-security, transient-execution, mds, ridl, zombieload, fallout, cacheout, verw, smt]
series: "hardware-security"
series_order: 93
teaches: [hws-mds-class, hws-buffer-sampling, hws-verw-buffer-clearing, hws-mds-and-smt]
mentions: [hws-line-fill-buffer, hws-store-buffer, hws-4k-aliasing]
prerequisites: [meltdown-and-fault-based-transients]
merged_from: []
---

[Meltdown](/meltdown-and-fault-based-transients#race) let a user program read kernel memory by naming a kernel address. The fixes aimed at that address: [kernel page-table isolation](/meltdown-and-fault-based-transients#kpti) (KPTI) removed the kernel from the user's page tables, and [newer Intel processors](/meltdown-and-fault-based-transients#which-cores) stopped passing data to loads that fail their permission check. In May 2019 three groups showed that an attacker does not need to name an address at all. RIDL (van Schaik and colleagues, IEEE Symposium on Security and Privacy 2019), ZombieLoad (Schwarz and colleagues, ACM CCS 2019) and Fallout (Canella, Minkin and colleagues, ACM CCS 2019) read data while it passes through small buffers inside the core. Intel calls the class **microarchitectural data sampling** (MDS).

This chapter runs the attack on a toy fill buffer, folds in these papers and the later TSX Asynchronous Abort and CacheOut results, and treats the defence as deeply: `VERW` buffer clearing, its cost, and why it fails when attacker and victim share a core through simultaneous multithreading (SMT).

**Prerequisites:** [Meltdown and deferred faults](/meltdown-and-fault-based-transients), [the store buffer, fill buffers and load ports](/memory-pipeline-for-attackers#fill-buffers), [what two hyperthreads share](/smt-and-shared-microarchitectural-state#map) and [Flush+Reload](/flush-reload), the receiver used throughout.

## Sampling instead of addressing {#family}

A Meltdown-type attack picks an address. The attacker computes a kernel address, loads from it, and the fault arrives too late to stop the dependent instructions from using the value. Every defence against it works on that address: remove its mapping, or make the failing load return zero.

A sampling attack picks no address. Inside an Intel core, three structures hold data on its way between the execution units and the L1 data cache (Figure 1).

- The **store buffer** holds stores that have executed but have not yet been written to the L1. Fallout's measurements agree with the 56 entries Intel documents for Skylake, split statically between the two hyperthreads of a core.
- The **line fill buffers** hold cache lines in flight between the L1 and the rest of the hierarchy, in both directions: misses on their way in, dirty lines on their way out, uncacheable and non-temporal accesses. ZombieLoad measured 12 entries on Skylake and later cores, shared by both hyperthreads.
- The **load ports** carry each loaded value from the cache to its register.

Two facts matter here. An entry is reused without being erased, so it keeps the last data that passed through it. And on affected processors, a load that is about to fault, or to need a microcode assist, can be handed data from one of these structures before the core decides what the load should really return. The attacker cannot choose the entry. It samples whatever is there, which is data the victim recently loaded or stored, and repeats until the samples make sense.

![The core's execution units, used by two hyperthreads, at the top, the L1 data cache in the middle and the L2 and memory below. Between the execution units and the L1 sit the load ports, shared by both hyperthreads, and the store buffer, drawn as two halves of 28 entries, one per hyperthread. To the right, the fill buffer has 12 entries shared by both hyperthreads. Arrows show loaded values going from the L1 through the load ports, stores going through the store buffer into the L1, and lines moving from the L2 through the fill buffer into the L1. A red dashed arrow from the fill buffer to the load ports shows that a faulting load can be handed a stale fill-buffer entry.](figures/buffers.svg)

*Figure 1. The buffers between an Intel core and its L1 data cache. Each entry keeps the last data that passed through it.*

> [!DEFINITION] Microarchitectural data sampling
> An MDS attack makes a load fault or need a microcode assist, so that the core transiently forwards it data from an internal buffer (store buffer, line fill buffer or load port) without checking that the data belongs to the load's address, and then recovers that data through a covert channel. The attacker controls when it samples but not which data it receives.

Intel catalogued four variants when the papers were published:

| Variant | Leaks from | Across threads |
|---|---|---|
| MFBDS, fill buffer data sampling (CVE-2018-12130), shown by RIDL and ZombieLoad | line fill buffers | yes, shared |
| MSBDS, store buffer data sampling (CVE-2018-12126), shown by Fallout | store buffer | no, split in halves |
| MLPDS, load port data sampling (CVE-2018-12127), shown by RIDL | load ports | yes, shared |
| MDSUM, data sampling of uncacheable memory (CVE-2019-11091), shown by RIDL and ZombieLoad | any of the three | as above |

<Quiz id="q1" />

## How a load receives someone else's data {#faulting-loads}

A load can fail to complete normally in two ways. An **[architectural fault](/out-of-order-execution-for-attackers#faults)** is visible to the program: a page fault, a general-protection fault on a non-canonical address, an alignment fault. A **microcode assist** is invisible: the load hits a corner case the fast path does not handle, such as a page-table entry whose accessed or dirty bit must be set, so the core flushes the pipeline (Intel calls this a machine clear) and runs a microcode routine before redoing the load. Either way, the core gives the doomed load some value in the meantime so that the instructions already issued can drain.

On the affected Intel cores that value can come from a buffer entry that matched the load only on some address bits, or on none. Schwarz and colleagues describe the fill-buffer case as a use-after-free in hardware: the entry was valid for an earlier load and is matched optimistically by the doomed one. Fallout showed the store-buffer case is documented in an Intel patent. When the load's translation fails and its low 12 address bits match an older store, the full address check "may be considered as a hit", and the store's data is forwarded. RIDL found that alignment faults and loads that span two cache lines sample the load ports.

The attacker has several ways to create such a load.

1. **A real fault, suppressed.** Load from an invalid address inside a TSX transaction (Intel's [hardware transactional memory](/flush-reload-variants#prime-abort), which aborts instead of raising the fault), behind a mispredicted branch, or with a signal handler.
2. **A valid page fault.** RIDL's simplest version loads from a freshly allocated page that the operating system has not yet mapped. The demand-paging fault is a normal event, so the attack runs as straight-line code with no error and no suppression.
3. **A microcode assist.** Clearing the accessed bit of one's own page-table entry makes the next load need an assist; ZombieLoad uses this route.
4. **An asynchronous abort.** A TSX transaction that conflicts with an in-flight `clflush` aborts while its loads still execute; this is TSX Asynchronous Abort, [later in this chapter](#cacheout).

After that, every MDS attack runs [the same four steps](/transient-execution-attacks-model#five-steps) (Figure 2). The victim's data passes through a buffer. The attacker's doomed load receives a byte $v$ from a stale entry. A dependent load touches line $v$ of a 256-page probe array, `probe[v * 4096]`. When the core redoes the load or takes the fault, it discards the registers but keeps the cache line, and [Flush+Reload](/flush-reload#cycle) finds which probe page is fast.

![Four rows, one per step. First, the victim's loads bring a line holding the byte 0x72, the letter r, into fill-buffer entry 3. Second, the attacker's load from its own unmapped page receives 0x72 from that entry with no address check. Third, a dependent load touches probe page 114, which is 0x72, so its line is cached. Fourth, the fault is handled and the load is redone with the correct value 0, which touches probe page 0, and the registers are dropped. Below, a strip of probe pages from 0 to 255 shows pages 0 and 114 fast on reload.](figures/timeline.svg)

*Figure 2. One sampling round. The redone load always warms probe page 0, so the receiver ignores it.*

The redone load gets the correct value, 0 on a freshly mapped page, so probe page 0 is always warm and a byte value of 0 carries no information. A buffer full of zeros therefore leaks nothing.

## Sampling on a simulated core {#model}

The model below is a core with a fill buffer of four entries. A miss passes through the next entry in turn, a freed entry keeps its 64 bytes, and `clear()` overwrites every entry, which is what `VERW` does on processors with the mitigation. A load that will fault is served from a random entry, and bits 5:0 of its address pick the byte within the line, as Schwarz and colleagues report for ZombieLoad. The model simulates no real processor; a fixed seed makes every run print the same.

```python id="model-key"
LINE, PAGE = 64, 4096


class FillBuffer:
    """Entries that carry lines between the L1 and memory. A freed entry keeps its bytes."""

    def __init__(self, entries):
        self.data = [bytes(LINE)] * entries
        self.next = 0

    def fill(self, line):                 # a miss or a write-back passes through the next entry
        i = self.next
        self.data[i] = bytes(line)
        self.next = (i + 1) % len(self.data)
        return i

    def clear(self):                      # VERW with the MD_CLEAR microcode: overwrite every entry
        self.data = [bytes(LINE)] * len(self.data)

def sample(core, addr):
    """One round: flush the probe array, transient load and transmit, fault and redo, reload."""
    core.probe.clear()
    entry, v = core.faulting_load(addr)   # the transient value
    core.probe.add(v)                     # transmit: probe[v * PAGE] is now cached
    core.probe.add(0)                     # redone on the attacker's zero page: probe[0] is cached too
    return entry, v, sorted(core.probe)   # receive: the probe pages that reload fast
```

<details><summary>Full program</summary>

```python id="model-full" title="mdsmodel.py"
"""A toy core with a line fill buffer, for the chapter on microarchitectural data sampling.

It simulates no real processor. Lines pass through a small fill buffer on their way into the L1; a freed entry
keeps its last line. A load that will fault is, for a moment, served from some fill-buffer entry without any
address check, and bits 5:0 of its address pick the byte. Everything is seeded, so every run prints the same.
"""
import random

LINE, PAGE = 64, 4096


class FillBuffer:
    """Entries that carry lines between the L1 and memory. A freed entry keeps its bytes."""

    def __init__(self, entries):
        self.data = [bytes(LINE)] * entries
        self.next = 0

    def fill(self, line):                 # a miss or a write-back passes through the next entry
        i = self.next
        self.data[i] = bytes(line)
        self.next = (i + 1) % len(self.data)
        return i

    def clear(self):                      # VERW with the MD_CLEAR microcode: overwrite every entry
        self.data = [bytes(LINE)] * len(self.data)


class Core:
    def __init__(self, entries=4, seed=2026, evict_path=True):
        self.lfb = FillBuffer(entries)
        self.l1 = {}                      # line number -> bytes, the lines the L1 holds
        self.rng = random.Random(seed)
        self.evict_path = evict_path      # do lines evicted from the L1 pass through the fill buffer?
        self.probe = set()                # probe pages whose line is cached

    def load(self, addr, line):           # an ordinary load that misses the L1
        self.lfb.fill(line)
        self.l1[addr // LINE] = bytes(line)

    def evict(self, addr):                # an eviction set pushes this line out of the L1
        line = self.l1.pop(addr // LINE, None)
        if line is not None and self.evict_path:
            self.lfb.fill(line)

    def faulting_load(self, addr):
        """Served from a fill-buffer entry, with no address check, before the core redoes it."""
        entry = self.rng.randrange(len(self.lfb.data))
        return entry, self.lfb.data[entry][addr % LINE]


def sample(core, addr):
    """One round: flush the probe array, transient load and transmit, fault and redo, reload."""
    core.probe.clear()
    entry, v = core.faulting_load(addr)   # the transient value
    core.probe.add(v)                     # transmit: probe[v * PAGE] is now cached
    core.probe.add(0)                     # redone on the attacker's zero page: probe[0] is cached too
    return entry, v, sorted(core.probe)   # receive: the probe pages that reload fast


def leak_byte(core, offset, rounds, before=None):
    """Sample one byte offset many times; return the best nonzero value, its count, the runner-up's count."""
    counts = [0] * 256
    for _ in range(rounds):
        if before:
            before()
        for v in sample(core, 0x7000 + offset)[2]:
            if v:                         # probe[0] is always hot, so 0 carries no information
                counts[v] += 1
    best = max(range(1, 256), key=lambda b: (counts[b], -b))
    return best, counts[best], max(counts[b] for b in range(1, 256) if b != best)


def leak_string(core, n, rounds, before=None):
    text, hits, wrong = '', [], 0
    for off in range(n):
        b, c, w = leak_byte(core, off, rounds, before)
        text += chr(b) if c and 32 < b < 127 else '.'
        hits.append(c)
        wrong = max(wrong, w)
    return text, hits, wrong
```

</details>

Both programs below import the full model above under the module name `mdsmodel`. The first lets three unrelated lines pass through the buffer, then the victim's line, which starts with the eight secret bytes `root:Q7z`. The attacker then samples offset 0 six times.

```python title="one_sample.py"
from mdsmodel import Core, sample, LINE

SECRET = b'root:Q7z' + bytes(LINE - 8)          # the victim's line, starting with its secret
core = Core(entries=4, seed=2026)
for n, addr in enumerate((0x1000, 0x1040, 0x1080)):
    core.load(addr, b'ABC'[n:n + 1] * LINE)     # three other lines pass through first
core.load(0x2000, SECRET)                       # then the victim's secret line
for i, line in enumerate(core.lfb.data):
    print(f'entry {i}: {line[:8].decode()}')
for _ in range(6):
    entry, v, hot = sample(core, 0x7000)         # offset 0 of the attacker's own page
    print(f'faulting load got 0x{v:02x} ({chr(v)}) from entry {entry}; fast probe pages {hot}')
```

```text output-of="one_sample"
entry 0: AAAAAAAA
entry 1: BBBBBBBB
entry 2: CCCCCCCC
entry 3: root:Q7z
faulting load got 0x41 (A) from entry 0; fast probe pages [0, 65]
faulting load got 0x43 (C) from entry 2; fast probe pages [0, 67]
faulting load got 0x41 (A) from entry 0; fast probe pages [0, 65]
faulting load got 0x42 (B) from entry 1; fast probe pages [0, 66]
faulting load got 0x72 (r) from entry 3; fast probe pages [0, 114]
faulting load got 0x72 (r) from entry 3; fast probe pages [0, 114]
```

Four of the six samples are bytes of other lines. CacheOut's authors liken this to drinking from a firehose: the attacker sees whatever the core is moving, from every program on it. Statistics solve this: if the victim touches its secret again and again while other traffic changes, the secret byte comes back more often than any other value at that offset.

In the second program the victim runs once more before every sample: three lines of fresh random bytes, then its secret line. The attacker takes 64 samples at each of the offsets 0 to 7 and keeps, per offset, the most frequent nonzero value. Four more runs, explained later, vary the conditions.

```python title="campaign.py"
import random
from mdsmodel import Core, leak_string, LINE

SECRET_ADDR, ROUNDS = 0x2000, 64
SECRET = b'root:Q7z' + bytes(LINE - 8)
noise = random.Random(7)

def victim(core):                    # one turn of the victim: three other lines, then the secret line
    for k in range(3):
        core.load(0x1000 + 64 * k, bytes(noise.randrange(256) for _ in range(LINE)))
    core.load(SECRET_ADDR, SECRET)

def run(label, before_each, evict_path=True):
    core = Core(entries=4, seed=2026, evict_path=evict_path)
    text, hits, wrong = leak_string(core, 8, ROUNDS, lambda: before_each(core))
    print(f'{label:33} {text}  hits {min(hits)}-{max(hits)} of {ROUNDS}, runner-up <= {wrong}')

run('A same thread, no clearing', victim)
run('B same thread, VERW on return', lambda c: (victim(c), c.lfb.clear()))
run('C sibling thread, VERW on return', lambda c: (c.lfb.clear(), victim(c)))
run('D VERW, then evict (CacheOut)', lambda c: (victim(c), c.lfb.clear(), c.evict(SECRET_ADDR)))
run('E as D, eviction path fixed', lambda c: (victim(c), c.lfb.clear(), c.evict(SECRET_ADDR)), False)
```

```text output-of="campaign"
A same thread, no clearing        root:Q7z  hits 10-25 of 64, runner-up <= 3
B same thread, VERW on return     ........  hits 0-0 of 64, runner-up <= 0
C sibling thread, VERW on return  root:Q7z  hits 10-25 of 64, runner-up <= 2
D VERW, then evict (CacheOut)     root:Q7z  hits 11-21 of 64, runner-up <= 0
E as D, eviction path fixed       ........  hits 0-0 of 64, runner-up <= 0
```

Line A is the attack. The secret entry is one of four, so each secret byte is expected about $64/4 = 16$ times; it came back between 10 and 25 times, while no wrong value at any offset appeared more than 3 times. Line B is the defence on a single thread: the buffer is cleared every time control returns to the attacker, the faulting load receives only zeros, and nothing is recovered. Lines C to E are the subjects of the [SMT section](#smt) and the [CacheOut section](#cacheout).

<Quiz id="q2" />

## RIDL: the fill buffer and the load ports {#ridl}

Van Schaik, Milburn, Österlund, Frigo, Maisuradze, Razavi, Bos and Giuffrida reported RIDL ("Rogue In-Flight Data Load") to Intel in September 2018, and Maisuradze had found the same class independently at Microsoft Research. Their threat model is an unprivileged attacker on the same physical core as the victim: a process, a virtual machine, or JavaScript in a browser. The victim (a process, the kernel, a hypervisor, a virtual machine or an SGX enclave) needs no bug and no speculation of its own; it only has to move its data through the core.

Reverse engineering on a Kaby Lake processor traced the leak to the line fill buffers. Data reaches them when the victim loads or stores it, when a dirty line is written back from the L1, and when the page walker reads page-table entries. RIDL tested 15 processors: every Intel microarchitecture from Nehalem (2008) to Coffee Lake Refresh leaked, and the three AMD Ryzen processors did not. With TSX for suppression, its covert channel across security domains ran at 30 to 115 kB/s.

Targeting is the hard part, and RIDL gave two methods.

- **Synchronise with the victim.** Make it handle the secret on demand. RIDL ran the privileged `passwd` program repeatedly, which reads `/etc/shadow`, and sampled while it did; in a virtual machine it repeatedly tried to log in over SSH, which makes the victim machine read the same file.
- **Filter by known bytes.** Inside the transient window, discard samples that disagree with the bytes already known, so that only consistent samples reach the probe array.

The filter is three instructions. Suppose the attacker has already recovered the two bytes 0x34 and 0x12 at the bottom of an 8-byte value and wants the byte above them. The transient code masks the sampled register $x$ to its low three bytes, subtracts the known 0x3412, and rotates right by 16 bits. For a sample that ends in the bytes 0x56, 0x34, 0x12:

$$
\begin{aligned}
x \wedge \mathtt{0xffffff} &= \mathtt{0x563412}\\
\mathtt{0x563412} - \mathtt{0x3412} &= \mathtt{0x560000}\\
\operatorname{ror}_{16}(\mathtt{0x560000}) &= \mathtt{0x56}.
\end{aligned}
$$

The result 0x56 is a valid index into the 256-page probe array, so the new byte leaks. A sample of other data that ends in 0x74, 0x01, 0x3c gives 0x74013c after the mask and 0x73cd2a after the subtraction, and the rotation moves its low 16 bits, 0xcd2a, to the top of the register, so the index is at least $2^{63}$ and touches nothing. Any sample whose low two bytes are not 0x3412 leaves nonzero bits there and is discarded the same way (Figure 3).

![Two blocks of four rows of eight byte cells, most significant byte first. Top, a sample that matches: the load ends in 56 34 12 after five unknown bytes; the mask keeps 56 34 12; subtracting 3412 leaves 56 and two zero bytes; rotating right by 16 bits leaves 56 in the lowest byte, an index inside the probe array, so the byte leaks. Bottom, a sample of other data: the load ends in 74 01 3c; the mask keeps 74 01 3c; subtracting 3412 gives 73 cd 2a; rotating gives cd 2a in the top bytes and 73 in the lowest, an index far above 255, so nothing is touched. Empty cells are zero bytes.](figures/filter.svg)

*Figure 3. RIDL's mask, subtract and rotate filter. Only samples that agree with the known bytes produce an index inside the probe array.*

With this filter, the `passwd` attack recovered 26 characters of `/etc/shadow`, 21 of them unknown, in 24 hours; the root user's hash entry has 34 characters. Leaking a 4,096-byte kernel page through a speculative read in `copy_from_user()`, with SMAP off, took about 712 seconds,

$$
\frac{4096\ \text{B}}{712\ \text{s}} \approx 5.8\ \text{B/s},
$$

which RIDL rounds to about 6 B/s. From JavaScript in Firefox's engine, on a sibling hyperthread, it leaked a victim's string at about 1 B/s. It also leaked page-table entries, which reveal physical addresses, and enclave registers that microcode saves to memory on an interrupt. Its recommended defence had two halves: flush the buffers whenever the core changes security domain, and disable SMT.

## Fallout: the store buffer {#fallout}

Minkin, Moghimi and colleagues studied the store buffer. The title of their CCS 2019 paper, "Fallout: Leaking Data on Meltdown-resistant CPUs", names the threat model: an unprivileged process on a processor with the hardware Meltdown fix, attacking its own kernel.

The mechanism is the partial match. A store that has executed waits in the store buffer, tagged with its address. When a later load's translation fails, the core compares only the low 12 address bits, the offset within a 4 KiB page, with the waiting stores, and on a match forwards the store's data. Fallout named this **Write Transient Forwarding** (WTF). It differs from [4K aliasing](/memory-pipeline-for-attackers#aliasing), where a valid load is only delayed by a false match: here the failed load receives the data.

1. The kernel, during a system call, stores 42 at offset 7 of a kernel page. The store sits in the buffer for a while after the system call returns.
2. The attacker loads from an address of its own whose page it has made inaccessible, at the same page offset 7.
3. The offsets match, the translation failed, and the core forwards 42. A dependent load touches `probe[42 * 4096]`.
4. The fault squashes everything except the cache line, and Flush+Reload reads 42.

The attacker does not know where the kernel writes, so it scans offsets. Fallout reported that after about 10 kernel stores it recovered the value with about 80% probability. Against the kernel's AES-NI key schedule it found the expanded key by scanning page offsets and recovered the 32 bytes of the last two round keys, for 10 random keys, without errors within two minutes; reversing the key schedule gives the master key. It also broke kernel address randomisation: the kernel had about 490 possible locations, $\log_2 490 \approx 8.9$, roughly 9 bits of entropy, and the attack found the right one every time in 1,000 runs, within about 0.27 seconds.

Fallout also found a regression. On older processors KPTI's page-table switch on the return to user space flushes the store buffer as a side effect, which blocks the attack. Coffee Lake Refresh fixes Meltdown in silicon, so KPTI is off there, and the newer processor was the one exposed. And it showed that **microcode assists** cause transient execution as well as faults do: with the accessed bit of its own page cleared, the attacker's load needs an assist, and Fallout leaked the kernel's store through it with no fault to suppress and no TSX.

Because the store buffer is partitioned between hyperthreads, Fallout cannot read a sibling's stores, with one exception: when a hyperthread goes idle, the busy thread is given the whole buffer, including the idle thread's old entries. Fallout's authors stopped the leak in their tests with an `MFENCE` on the switch from kernel to user mode, and the general fix is to clear the store buffer at every change of domain.

<Quiz id="q3" />

## ZombieLoad: loads that are redone {#zombieload}

Schwarz, Lipp, Moghimi, Van Bulck, Stecklina, Prescher and Gruss named the doomed load a **zombie load**: it will never retire, yet for a few cycles it computes on data it was never meant to have. ZombieLoad's emphasis is the hyperthread. The fill buffer is competitively shared between the two logical cores, so the attacker on one thread samples the lines the victim on the other thread is loading, while the victim runs.

The paper made zombie loads in two ways. In Variant 1 the attacker flushes a line of its own page and loads the same physical line through the kernel's mapping of that page, which it may not access. In Variant 2 the page is mapped twice and the accessed bit of the second mapping is clear, so a load through it needs a microcode assist; a transient load never sets the bit, so every attempt assists again. Clearing that bit needs privilege on Linux, but the authors observed that Windows clears accessed bits periodically. On an i7-8650U, sampling a sibling thread for 10 seconds, Variant 1 with TSX transmitted 5.30 kB/s with 85.74% of the bytes correct, Variant 2 with TSX 7.73 kB/s with 76.28%, and Variant 2 with signal handling only 0.08 kB/s with 52.7%. The attacks recovered AES-NI keys, URLs that a browser on the sibling thread visited, and data across processes, virtual machines, the kernel and SGX enclaves.

ZombieLoad also widened what counts as a leak. A correctly bounds-checked load brings its whole 64-byte line into the fill buffer. If the last valid element sits at the start of a line, the other 63 bytes of that line lie outside the array, yet they are in flight and can be sampled, and an unhardened out-of-bounds prefetch gadget lets an attacker pull chosen kernel data into the buffer. The authors also tried flushing without microcode: flushing the L1 and issuing as many dummy loads as there are fill-buffer entries still left leakage, so a complete fix needed microcode.

<Quiz id="q4" />

## Clearing the buffers with VERW {#verw}

Intel's mitigation, a microcode update shipped in May 2019, gave an obsolete instruction a new job. `VERW` checks whether a segment selector names a writable segment, which modern operating systems never need. With the update, which a processor announces with the CPUID bit `MD_CLEAR`, the memory-operand form of `VERW` also overwrites the store buffer, the fill buffers and the load ports. The register-operand form is not guaranteed to clear. Intel recommends a valid writable data segment selector for the lowest latency (its example stores `DS` on the stack and executes `VERW` on that slot) and a speculation barrier such as `LFENCE` afterwards if code after it might still run speculatively. Executed on a processor without the update, it wastes a few cycles and does nothing.

The operating system clears at the points where data of one domain could be sampled by the next (Figure 4).

- **Return to user space.** Linux executes `VERW` on every exit to user mode, after the user registers are restored, as late as possible, so that kernel data loaded after the clear cannot remain behind.
- **Entry to a virtual machine.** The hypervisor clears before every VM entry, or relies on the [L1 flush it already does for Foreshadow](/meltdown-and-fault-based-transients#l1tf-fixes), which clears the buffers too.
- **Going idle with SMT on.** Before a hyperthread enters a sleep state, the kernel clears, so that its store-buffer entries are not handed to the sibling when the buffer is repartitioned. Linux does this only on processors affected by MSBDS alone, because on the others the shared fill buffer leaks to the sibling anyway.
- **In hardware.** Processors with `MD_CLEAR` clear the buffers themselves on SGX enclave entry and exit and on leaving system management mode.

Processors that report `MDS_NO` (bit 5 of the `IA32_ARCH_CAPABILITIES` register) are not affected by the four variants, and the kernel skips the MDS clearing there (it still clears where a later issue such as TAA needs it).

![Two timelines. Top, one hyperthread: the victim runs in the kernel and fills the buffers, a VERW block at the return to user space wipes them, and the attacker that runs next recovers nothing. Bottom, two hyperthreads of one core: T0 is the victim and runs all the time, loading its line into the shared fill buffer drawn between the rows; T1 is the attacker, whose returns from the kernel are each marked VERW. Red dashed arrows show T1's samples reading the shared fill buffer after each VERW, which T0 has already refilled.](figures/clearing.svg)

*Figure 4. Clearing at the return to user space empties the buffers for the next program on the same thread. A sibling refills them at once.*

The first microcode was itself flawed. RIDL's authors reported that on several of their test processors, such as the i7-7700K (Kaby Lake), `VERW` overwrote the buffers with stale, possibly sensitive data, so data leaked across privilege levels even with SMT off and the mitigation on; Intel said the bug was limited to Skylake-family client processors. Intel's documented software sequences for processors without the update (loads and stores sized to each microarchitecture, 6 KB on Skylake) cleared correctly but cost far more. Clearing is evaluated as the papers measure leaks, by running the attack with it on: ZombieLoad still measured about 0.1 B/s, a residue that CacheOut later explained.

**Problem.** A server core at 3 GHz returns to user space 100,000 times per second. Assume, for the arithmetic, that one clearing costs 600 cycles including the refills it causes. What fraction of the core does the clearing take?

> [!SOLUTION] Show solution
>
> 1. Cycles spent clearing per second:
>
>    $$
>    100{,}000 \times 600 = 6 \times 10^{7}\ \text{cycles/s}.
>    $$
>
> 2. Divide by the cycles available per second:
>
>    $$
>    \frac{6 \times 10^{7}}{3 \times 10^{9}} = 0.02 = 2\%.
>    $$
>
> 3. The cost scales with the transition rate. A program that makes few system calls pays almost nothing, while one that does many small I/O operations or exits a VM often pays in proportion.

<Quiz id="q5" />

## Why a sibling thread defeats the clearing {#smt}

Line C of the campaign is the reason SMT matters. The attacker's thread clears the buffer on each of its own returns from the kernel, and then the victim on the sibling thread loads its secret line again, so the secret comes back as in line A. The clearing is an event in one thread's instruction stream, while the fill buffer and the load ports belong to the core and the sibling uses them concurrently. The Linux documentation says so: `VERW` does not protect against attacks across hyperthreads, and every MDS variant except MSBDS can be attacked from a sibling.

A system has three responses.

- **Turn SMT off.** Linux offers `mds=full,nosmt` as the complete mitigation. The price is the throughput SMT gave: ZombieLoad cites gains of 30% to 40% for some workloads, and Apple stated that its full mitigation, which disables hyperthreading, may reduce performance by up to 40 percent on highly multithreaded tasks.
- **Schedule by trust.** [Core scheduling](/smt-and-shared-microarchitectural-state#isolation) lets only tasks of one trust group share a core. That stops one user process from sampling another, but the kernel is a victim whenever either thread enters it, so a complete scheme must also bring the sibling into the kernel with it, as ZombieLoad and Intel both point out; the same holds for a hypervisor and its guests.
- **Report it.** SGX does not trust the operating system's scheduler, so its remote attestation tells the verifier whether hyperthreading is enabled, and a verifier may refuse such a platform.

The store buffer is the exception: each thread has its own half, so MSBDS leaks only within a thread or across the repartitioning at idle, which idle clearing covers on processors affected by MSBDS alone. Fallout alone would not have forced SMT off.

<Quiz id="q6" />

## TAA and CacheOut: refilling the buffers after the clear {#cacheout}

Intel's newest processors in 2019, such as Cascade Lake, reported `MDS_NO`. RIDL's authors had already sent Intel a TSX-based variant in 2018, and in November 2019 it was disclosed as **TSX Asynchronous Abort** (TAA, CVE-2019-11135). The attacker flushes a line, then loads from it inside a TSX transaction. The conflict aborts the transaction asynchronously, and loads still in flight sample the internal buffers, on processors that resisted the original variants. Only the attacker needs TSX. The fixes were the same `VERW` clearing and, because the primitive needs TSX, microcode that lets the operating system turn TSX off on processors made from late 2018 on (`TAA_NO`, bit 8 of the same register, marks processors that are not affected).

Clearing assumes the secret is in the buffers at the moment of the switch. Van Schaik, Minkin, Kwong, Genkin and Yarom published CacheOut (IEEE Symposium on Security and Privacy 2021), which moves the secret back into the buffer afterwards. It relies on a path Intel had not documented, though RIDL had already seen it: a modified line evicted from the L1 data cache is written back through a fill buffer. The attack (Figure 5) runs after the victim has written its secret, so that the modified line sits in the L1, and after the kernel has executed `VERW` on the switch:

1. The attacker loads its own lines that map to the L1 set holding the victim's line. Bits 11:6 of an address select one of [the 64 sets of the 32 KiB L1](/caches-for-attackers#geometry), so the attacker chooses the set.
2. The victim's modified line is evicted, is written back through a fill buffer, and is now in flight, well after the clear.
3. A TAA load samples it. CacheOut's variant, TAA-NG, also controls which byte of the 64-byte entry the load reads; plain TAA was limited to the at most 8 bytes the victim's own access touched, leaving 56 of every 64 out of reach. Set bits and byte offset together fix the low 12 address bits, so repeating over all 64 sets dumps whole 4 KiB pages.

For data the victim only reads, CacheOut evicts the line before the victim's next read, so the refill passes through the fill buffer; that variant needs the victim on the sibling thread.

![Left, the L1 data cache, one of whose sets holds the victim's secret line. Step 1: the attacker's own lines for the same set are loaded. Step 2: the secret line is evicted into the fill buffer, which VERW had emptied at the context switch. Step 3: the attacker's TAA load reads one chosen byte of that entry. Below, the low 12 bits of an address: bits 11:6 choose the set and bits 5:0 choose the byte, together any byte of a 4 KiB page.](figures/cacheout.svg)

*Figure 5. CacheOut. Eviction moves the victim's line into the fill buffer after VERW has cleared it, and the attacker picks both the set and the byte.*

The paper measured up to 2.85 KiB/s on a Whiskey Lake processor that Intel had designed to resist MDS, against the 0.1 B/s residue ZombieLoad had seen. `VERW` even helped the attacker in two of three settings: clearing first left the evicted line as almost the only data in the buffer, and the rates for same-thread and cross-thread victim writes rose from 26 and 343 B/s to 81 and 2,433 B/s. Line D of the campaign shows the same effect: after the clear the runner-up count is 0, because the evicted secret line (a line the victim has written) is the only nonzero data the faulting load can find. CacheOut recovered OpenSSL AES and RSA keys, derandomised kernel and hypervisor address randomisation in under two seconds, read kernel stack canaries, and extracted SGX attestation keys from fully updated machines.

Intel named the issue L1D Eviction Sampling (L1DES, CVE-2020-0549) and shipped microcode that removes the leaky path, which is line E: with the eviction path closed, nothing comes back. Turning TSX off also removes the sampling primitive, but a malicious operating system can turn it back on, so SGX needed the microcode fix.

<Quiz id="q7" />

> [!DEEPER] Going deeper
> **Later members of the family.** The same pattern, a stale value forwarded to a transient load, kept recurring. Vector Register Sampling (CVE-2020-0548), disclosed with L1DES, leaks values from vector registers that were never stored to memory. The MMIO stale data issues of 2022 move data into fill buffers through accesses to device memory; Intel added the `FB_CLEAR` capability bit (bit 17), which says that `VERW` also overwrites the fill buffers on processors that report `MDS_NO`. Moghimi's Downfall (USENIX Security 2023), which Intel calls Gather Data Sampling (CVE-2022-40982), makes a transiently executed vector gather instruction forward stale data from internal vector registers; it is fixed by microcode that changes gather, or by disabling AVX, and `VERW` does not help. Register File Data Sampling (CVE-2023-28746) affects Intel Atom cores and is mitigated with `VERW`. The next chapter, [load value injection](/load-value-injection#direction), runs the pattern in reverse: the attacker plants the stale value, and the victim's own faulting load computes on it.
>
> **Why RISC-V and Arm cores have not shown MDS.** None of these results needs anything specific to x86 except the forwarding decision. A core is safe from this class when a load that faults or needs an assist receives either zero or its architecturally correct data, and when fill-buffer and store-buffer entries are matched on the full physical address before their data is forwarded. Those are rules a designer of an out-of-order RISC-V core can state and test in RTL simulation by planting a secret in a buffer, issuing a faulting load, and checking what dependent instructions receive. [Transient execution on open RISC-V cores](/transient-execution-on-riscv-cores) collects the published results.

## Mitigations side by side {#mitigations}

| Attack | Fix | Cost and limits |
|---|---|---|
| RIDL (fill buffers, load ports) | `VERW` at transitions; SMT off; `MDS_NO` silicon | clearing on every return; SMT off loses its throughput |
| Fallout (store buffer) | `VERW` at transitions and before idle | partitioned, so no cross-thread leak except at repartitioning |
| ZombieLoad (fill buffers) | `VERW`; SMT off or core scheduling | 0.1 B/s residue with clearing |
| TAA (all three) | `VERW`; TSX off (`TAA_NO`) | hit `MDS_NO` processors |
| CacheOut (fill buffers, refilled by L1 evictions) | L1DES microcode; TSX off | `VERW` alone is bypassed |

One idea runs down the "Fix" column: processors already sold cannot stop forwarding, so software erases the buffers whenever the core changes security domain. Erasing at a switch has two gaps: it cannot stop a sibling running at the same time, which costs SMT or careful scheduling, nor data that re-enters the buffer after the switch, which needed microcode that removes the path. The permanent fix is [silicon in which a doomed load receives no stale data](/hardware-defences-against-speculation#classes), which `MDS_NO` and `TAA_NO` report.

## A last exercise {#exercise}

A cloud provider runs virtual machines of different customers on a host whose processors are affected by MFBDS and MSBDS, have the `MD_CLEAR` microcode and support TSX. The hypervisor clears the buffers on every VM entry. Customer A's VM and customer B's VM are scheduled on the two hyperthreads of one core. Which variants can B's VM use against A's VM, and what single scheduling change removes the most risk?

> [!SOLUTION] Show solution
>
> 1. **MFBDS works.** The fill buffers are shared by the two hyperthreads, and A's loads pass through them while B samples. Clearing at VM entry happens in B's thread before B runs, which does not stop A's later loads from refilling the buffer, as line C of the campaign shows.
> 2. **TAA works for the same reason** while TSX is enabled in the guest, since it samples the same shared buffers.
> 3. **MSBDS crosses only at repartitioning.** A's stores sit in A's half of the store buffer, but when A's thread goes idle the buffer is repartitioned and B can see A's old entries. This setup does not clear at idle (Linux skips idle clearing when the fill buffer leaks to the sibling anyway), so this narrow path stays open; it is far weaker than MFBDS, and step 4 removes it too.
> 4. **Change:** never place two customers on sibling threads. Core scheduling by VM gives each core to one customer at a time, which removes every cross-thread variant at once, at the cost of idling a sibling when no thread of the same customer is ready. Clearing at VM entry still protects the next customer on the same thread, and turning TSX off removes TAA and CacheOut's primitive.

## Sources {#sources}

- van Schaik et al., "RIDL: Rogue In-Flight Data Load", IEEE Symposium on Security and Privacy, 2019, and the authors' two addenda.
- Canella et al., "Fallout: Leaking Data on Meltdown-resistant CPUs", ACM CCS, 2019.
- Schwarz et al., "ZombieLoad: Cross-Privilege-Boundary Data Sampling", ACM CCS, 2019.
- van Schaik et al., "CacheOut: Leaking Data on Intel CPUs via Cache Evictions", IEEE Symposium on Security and Privacy, 2021.
- Intel, "Deep Dive: Intel Analysis of Microarchitectural Data Sampling"; the Linux kernel documentation on MDS, TAA, MMIO stale data and core scheduling; Apple, "Additional mitigations for speculative execution vulnerabilities in Intel CPUs".
