---
title: "The Memory Pipeline for Attackers: Store Buffer, Store-to-Load Forwarding, Disambiguation and Fill Buffers"
slug: "memory-pipeline-for-attackers"
date: "2026-12-23"
updated: "2026-12-23"
description: "How an out-of-order core really answers a load: the store buffer, store-to-load forwarding and its partial address checks, memory disambiguation, and the fill buffers between the L1 and the rest of memory. A small simulated memory pipeline shows each mechanism and the exact moment each later attack exploits."
tags: [hardware-security, microarchitecture, store-buffer, store-to-load-forwarding, memory-disambiguation, line-fill-buffer, mds, spectre-v4]
series: "hardware-security"
series_order: 12
teaches: [hws-store-buffer, hws-store-to-load-forwarding, hws-memory-disambiguation-prediction, hws-line-fill-buffer, hws-load-ports-and-mshr, hws-4k-aliasing]
mentions: [write-buffer, nonblocking-caches, store-buffering-litmus-test, merging-write-buffer]
prerequisites: [out-of-order-execution-for-attackers, a-primer-on-cache-coherence-protocols]
merged_from: []
---

In the instruction set, a load is simple: it names an address and receives the value most recently stored there. Inside an out-of-order core that answer is assembled from several places. The value may still sit in a buffer of stores that have not reached the cache. The store that wrote it may not yet know its own address. The cache line may be on its way from the next level, held in a buffer of lines in flight. Each of these shortcuts is safe architecturally, because the core checks its guesses and repairs wrong ones before any instruction retires. Each also creates a moment in which a load holds a value it should not have, or waits for a time that depends on other code's addresses. Speculative store bypass (Spectre variant 4), the data sampling attacks RIDL, ZombieLoad and Fallout, and address-aliasing leaks such as Spoiler all start from one of these moments.

This chapter follows loads and stores through the memory side of the core, with a small Python model of the pipeline for each mechanism and the real sizes on named cores at the end. The attacks have their own chapters; the goal here is to know exactly what they use.

**Prerequisites:** [out-of-order execution for attackers](/out-of-order-execution-for-attackers) for the reorder buffer, squashes and transient windows, and [cache coherence](/a-primer-on-cache-coherence-protocols) for line states and the store-buffering test.

## Loads and stores in an out-of-order core {#lsq}

An out-of-order core executes instructions when their operands are ready, yet it must make memory look as if every load and store ran in program order. Beside the [reorder buffer](/out-of-order-execution-for-attackers#engine), it keeps two queues in program order for this purpose.

- The **load queue**, which Intel calls the load buffer, receives an entry for every load at dispatch. The entry records the load's address once it is computed, its age, and whether the load has executed. It stays until the load retires, so that a later discovery, such as an older store to the same address, can still find the load and squash it.
- The **store queue** receives an entry for every store at dispatch. Intel calls it the store buffer, and this chapter uses that name. A store is split into two micro-operations: store-address computes and translates the address, and store-data delivers the value. Either may finish first, and each fills its half of the entry.

A store differs from a load in one decisive way. It cannot write the cache before it retires, because a write to memory cannot be undone if the store turns out to lie on a mispredicted path or behind a faulting instruction. A store's life therefore has two halves. Before retirement it is speculative, and a [squash](/out-of-order-execution-for-attackers#squash) deletes its entry. After retirement it is committed (Intel says a *senior* store) but still in the buffer, waiting to drain into the L1 (in program order on x86, whose memory model requires it), each store when its cache line is present in a writable state. A committed store whose line misses can wait in the buffer for hundreds of cycles.

A small example shows why loads must look at this buffer. The program writes `x = 42` and a few instructions later reads `x` back. The variable lives at address 0x1040, and the L1 still holds its old value 7. The store enters the store buffer at dispatch; when the load executes a few cycles later, the store has not drained and may not even have retired, so the cache still says 7. The correct answer is 42. Every load must therefore search the store buffer for older stores to the same bytes before it trusts the cache.

![A store of 42 to 0x1040 followed by a load of 0x1040 in the reorder buffer, oldest first. Below, the store buffer as a table with an address column, a data column and a state column: an older committed store of 3 to 0x0F80, and the speculative store of 42 to 0x1040; an arrow labelled drain in order leads from the store buffer to the L1 data cache at the bottom, which still holds 7 at 0x1040; the load's entry in the load queue has an arrow labelled search pointing up to the store buffer, and an arrow from the L1 labelled else read the L1.](figures/lsq.svg)

*Figure 1. The load queue and the store buffer beside the reorder buffer. A store's value reaches the L1 only after it retires and drains; until then, loads find it by searching the buffer.*

The store buffer is the processor-side relative of the [write buffer](/caching-and-performance-of-cpus#read-priority). It is also why two cores that each store to one variable and then load the other's can both read the old values, the outcome of the [store-buffering litmus test](/a-primer-on-cache-coherence-protocols#store-buffering); the x86 model and the weaker [RISC-V model, RVWMO](/riscv-loads-stores-and-memory-ordering#litmus) both allow it, and a fence drains the buffer when a program needs the stronger order. For security, the buffer holds the most recent writes of whatever code ran on this core, possibly the kernel a moment ago, in a structure that every load searches.

<Quiz id="q1" />

## Store-to-load forwarding {#forwarding}

Waiting for the store to drain would cost the load many cycles every time a program writes a value and reads it back, which compiled code does constantly: spilled registers, arguments passed on the stack, fields updated in place. Instead the store buffer hands the value straight to the load. This is **store-to-load forwarding**, and its rule in the architectural case has four parts.

1. The load compares its address with the older stores in the buffer and picks the youngest one that overlaps its bytes. Any even older store to the same bytes has been overwritten by that one in program order.
2. If that store contains all of the load's bytes and its data is ready, the load takes the bytes from the store. AMD's optimization guide for its Zen 3 cores states exactly this condition: an older store that contains all of the load's bytes, whose data is available in the store queue. If the store holds all the bytes but its store-data micro-operation has not run yet, the load waits for the data, not for the drain, and then receives it by forwarding.
3. If the store covers only some of the load's bytes, for example a 1-byte store and an 8-byte load, the value would have to be merged from the store and the cache. Forwarding paths typically do not merge, so the load waits until the store has drained into the L1 and then reads the cache. Optimization manuals call this a store-forwarding stall.
4. If no older store overlaps, the load reads the cache.

The chapter's model implements these rules. Its assumptions in one sentence: an L1 hit and a forwarded value both take 4 cycles, a miss takes 200, a store has drained into the L1 by cycle 20, and a load first compares page offsets and only then full addresses (the next section explains why). The model is one Python module, `lsqsim` (separate from [the out-of-order chapter's](/out-of-order-execution-for-attackers#trace) `specsim`), which the programs below import. Its heart is the load:

```python id="lsqsim-load"
    def load(self, addr, size, t=0, fault=False, wait=True):
        """A load issued at cycle t. Returns (value, cycle the value arrives, how)."""
        how = 'from cache'
        for s in reversed(self.sb):                      # youngest older store first
            if s.addr_at > t:                            # its address is not known yet
                if not wait:
                    self.bypassed.append(s)              # predicted independent: go ahead
                    continue
                t = s.addr_at                            # wait for the address
            if not overlap(s.addr & OFFSET, s.size, addr & OFFSET, size):
                continue                                 # loose check: page offsets differ
            if fault:                                    # no physical address to compare
                if self.wtf:
                    return s.part(s.addr, size), t + FWD, 'forwarded on offset match'
                return 0, t + HIT, 'faults, no data'
            if not overlap(s.addr, s.size, addr, size):
                t, how = t + REISSUE, '4K alias, re-issued'
                continue                                 # same offset, different address
            if s.covers(addr, size):
                return s.part(addr, size), t + FWD, 'forwarded'
            self.drain()                                 # partial overlap: wait for the L1
            return self.read(addr, size), max(t, DRAIN) + HIT, 'waited for the store to drain'
        lat = HIT if addr // LINE in self.cached else MISS
        self.cached.add(addr // LINE)
        return self.read(addr, size), t + lat, how
```

The loop visits older stores from the youngest. Stores whose address is still unknown belong to the [disambiguation section](#disambiguation). The first comparison looks only at page offsets (`OFFSET` is 0xfff, bits 11:0). A store that passes it is compared on the full address and then forwards, makes the load wait for the drain, or turns out to be a different address and costs a re-issue. The `fault` and `wtf` lines come up in the next section.

<details><summary>Full program</summary>

```python title="lsqsim.py" id="lsqsim-full"
"""A toy memory pipeline for the chapter on the memory pipeline. It is a simulation and models no real processor.

Stores wait in a store buffer until they drain to the L1 cache. A load searches the older stores, youngest first:
a cheap check on address bits 11:0 (the page offset), then a full compare. A store that holds all the load's bytes
forwards them; a partial overlap makes the load wait until the store reaches the L1; an offset match on a different
address (4K aliasing) costs the load a re-issue. A load may run ahead of an older store whose address is unknown if
a one-bit wait table lets it; when the store's address arrives and matches, the load and everything after it are
squashed and fetched again. A fill buffer tracks line misses, and a freed entry keeps its old bytes.
"""
HIT, MISS = 4, 200        # load latency in cycles: L1 hit, line from memory
FWD = 4                   # store-to-load forwarding latency
REISSUE = 5               # extra cycles for a load blocked by a false offset match
DRAIN = 20                # cycle by which a store has retired and written the L1
RESTART = 10              # cycles to fetch again after a memory-ordering squash
LINE, PAGE = 64, 4096
OFFSET = PAGE - 1         # 0xfff selects the page-offset bits 11:0
PROBE = 0x8000            # probe array: one line per byte value


def overlap(a, n, b, m):
    return a < b + m and b < a + n


class Store:
    def __init__(self, addr, size, data, addr_at=0):
        self.addr, self.size, self.data, self.addr_at = addr, size, data, addr_at

    def covers(self, addr, size):
        return self.addr <= addr and addr + size <= self.addr + self.size

    def part(self, addr, size):                          # the store's bytes at addr, little-endian
        return (self.data >> 8 * (addr - self.addr)) & ((1 << 8 * size) - 1)


class Core:
    def __init__(self, wtf=False):
        self.mem = bytearray(1 << 16)
        self.sb, self.cached, self.bypassed = [], set(), []
        self.wtf = wtf                                   # forward to a faulting load on an offset match alone

    def put(self, addr, size, value):                    # initial memory contents, line cached
        self.mem[addr:addr + size] = value.to_bytes(size, 'little')
        self.cached.add(addr // LINE)

    def store(self, addr, size, data, addr_at=0):
        self.sb.append(Store(addr, size, data, addr_at))

    def drain(self):                                     # stores retire and write the L1 in program order
        for s in self.sb:
            self.put(s.addr, s.size, s.data)
        self.sb = []

    def load(self, addr, size, t=0, fault=False, wait=True):
        """A load issued at cycle t. Returns (value, cycle the value arrives, how)."""
        how = 'from cache'
        for s in reversed(self.sb):                      # youngest older store first
            if s.addr_at > t:                            # its address is not known yet
                if not wait:
                    self.bypassed.append(s)              # predicted independent: go ahead
                    continue
                t = s.addr_at                            # wait for the address
            if not overlap(s.addr & OFFSET, s.size, addr & OFFSET, size):
                continue                                 # loose check: page offsets differ
            if fault:                                    # no physical address to compare
                if self.wtf:
                    return s.part(s.addr, size), t + FWD, 'forwarded on offset match'
                return 0, t + HIT, 'faults, no data'
            if not overlap(s.addr, s.size, addr, size):
                t, how = t + REISSUE, '4K alias, re-issued'
                continue                                 # same offset, different address
            if s.covers(addr, size):
                return s.part(addr, size), t + FWD, 'forwarded'
            self.drain()                                 # partial overlap: wait for the L1
            return self.read(addr, size), max(t, DRAIN) + HIT, 'waited for the store to drain'
        lat = HIT if addr // LINE in self.cached else MISS
        self.cached.add(addr // LINE)
        return self.read(addr, size), t + lat, how

    def read(self, addr, size):
        return int.from_bytes(self.mem[addr:addr + size], 'little')


def store_then_load(table, pc, st_addr, ld_addr, old, ssbd=False):
    """A store whose address comes from a load that misses, then a load at a known address.
    table: the wait table (a set of load PCs). Returns a dict describing what happened."""
    c = Core()
    c.put(st_addr, 8, old)
    c.put(ld_addr, 8, old if ld_addr == st_addr else old + 4)
    c.store(st_addr, 8, 42, addr_at=1 + MISS)          # the store's address arrives at cycle 201
    wait = ssbd or pc in table
    v, at, how = c.load(ld_addr, 8, t=1, wait=wait)
    c.load(PROBE + (v & 255) * LINE, 1, t=at + 1)       # a dependent load uses the value as an index
    r = {'wait': wait, 'first': v, 'first_at': at, 'squash': False, 'value': v, 'at': at}
    for s in c.bypassed:
        if overlap(s.addr, s.size, ld_addr, 8):         # the store's address matches an executed load
            table.add(pc)                               # remember: this load must wait next time
            r['squash'], r['resolve'] = True, s.addr_at
            r['value'], r['at'], _ = c.load(ld_addr, 8, t=s.addr_at + RESTART)
            c.load(PROBE + (r['value'] & 255) * LINE, 1, t=r['at'] + 1)
    r['probe'] = [b for b in range(256) if (PROBE + b * LINE) // LINE in c.cached]
    return r


class FillBuffer:
    """One entry per line miss in flight (an MSHR with a line of data). A freed entry keeps its old bytes."""
    def __init__(self, mem, n=4):
        self.mem, self.n = mem, n
        self.line, self.free_at = [None] * n, [0] * n
        self.data = [bytes(LINE)] * n

    def miss(self, addr, t):
        ln = addr // LINE
        for i in range(self.n):                          # a secondary miss joins the entry for its line
            if self.line[i] == ln and self.free_at[i] > t:
                return i, self.free_at[i], 'merged'
        i = min(range(self.n), key=lambda j: self.free_at[j])
        start = max(t, self.free_at[i])                  # every entry busy: wait for the first to free
        self.line[i], self.free_at[i] = ln, start + MISS
        self.data[i] = bytes(self.mem[ln * LINE:(ln + 1) * LINE])
        return i, start + MISS, 'new entry' if start == t else 'waited for an entry'

    def clear(self):                                     # overwrite every entry, as buffer clearing does
        self.data = [bytes(LINE)] * self.n
```

</details>

The first program puts the values 7, 11 and 9 in the L1 at 0x1040, 0x1080 and 0x2040, leaves a store of 42 to 0x1040 in the store buffer, and issues loads against it. It then tries a store that covers only part of a load, and finally a load that faults.

```python title="forward.py"
from lsqsim import Core

def show(core, addr, size, **kw):
    v, at, how = core.load(addr, size, **kw)
    print(f'  load {addr:#06x}, {size} bytes: value {v} at cycle {at}, {how}')

c = Core()
for addr, value in [(0x1040, 7), (0x1080, 11), (0x2040, 9)]:
    c.put(addr, 8, value)                        # these lines are in the L1
c.store(0x1040, 8, 42)                           # waits in the store buffer
print('store 42 to 0x1040 is in the store buffer; the L1 still holds 7')
show(c, 0x1040, 8)                               # same address: forwarding
show(c, 0x1040, 4)                               # low 4 bytes, inside the store
show(c, 0x1080, 8)                               # different page offset
show(c, 0x2040, 8)                               # 4096 bytes away: same offset
p = Core()
p.put(0x1040, 8, 7)
p.store(0x1041, 1, 5)                            # one byte inside the 8 the load wants
print('store of byte 5 to 0x1041, then an 8-byte load from 0x1040')
show(p, 0x1040, 8)
for wtf in (True, False):
    f = Core(wtf=wtf)
    f.store(0x1040, 8, 42)
    print('faulting load from unmapped 0x7040,', 'offset match forwards' if wtf else 'no forwarding on a fault')
    show(f, 0x7040, 8, fault=True)
```

```text output-of="forward"
store 42 to 0x1040 is in the store buffer; the L1 still holds 7
  load 0x1040, 8 bytes: value 42 at cycle 4, forwarded
  load 0x1040, 4 bytes: value 42 at cycle 4, forwarded
  load 0x1080, 8 bytes: value 11 at cycle 4, from cache
  load 0x2040, 8 bytes: value 9 at cycle 9, 4K alias, re-issued
store of byte 5 to 0x1041, then an 8-byte load from 0x1040
  load 0x1040, 8 bytes: value 1287 at cycle 24, waited for the store to drain
faulting load from unmapped 0x7040, offset match forwards
  load 0x7040, 8 bytes: value 42 at cycle 4, forwarded on offset match
faulting load from unmapped 0x7040, no forwarding on a fault
  load 0x7040, 8 bytes: value 0 at cycle 4, faults, no data
```

The first two loads find the store. The 8-byte load of 0x1040 receives 42 at cycle 4 although the L1 still holds 7, and the 4-byte load of the same address receives the low half of the store, which is also 42, because its bytes lie inside the store's. The load of 0x1080 overlaps nothing and reads 11 from the cache. The load of 0x2040 is the subject of the next section.

The store of the single byte 5 into 0x1041 cannot be forwarded to an 8-byte load from 0x1040: the load waits until the store reaches the L1 at cycle 20 and then reads both sources merged in the cache, the old 7 in byte 0 and the stored 5 in byte 1:

$$
7 + 5 \times 256 = 1287.
$$

The value arrives at cycle 24, six times later than a forwarded value.

![A flowchart for one load. Take the youngest older store. Decision: do bits 11:0 overlap? If no, go to the next older store, a dashed arrow back to the start. If yes, decision: do the full addresses overlap? If no, this is 4K aliasing: re-issue and go on. If yes, decision: does the store have all of the load's bytes? If no, wait for the drain, then read the L1. If yes, wait for the store's data if it is not ready yet, then forward the store's bytes. A box at the bottom says that when no older store is left, the load reads the L1 data cache.](figures/forwarding.svg)

*Figure 2. The forwarding decision. A cheap check on the page offset comes first; only a store that passes it is compared on the full address.*

<Quiz id="q2" />

## Partial address checks and 4K aliasing {#aliasing}

Comparing a load's full physical address with every older store is expensive. The buffer has dozens of entries, the comparison sits on the path of every load, and the load's own physical address is not known until its TLB lookup finishes. Real designs therefore check in stages. The low 12 bits of an address, bits 11:0, are the offset within a 4 KiB page. Translation leaves them unchanged, so they are known as soon as the virtual address is computed, and a first, cheap check compares only these bits. Intel's term for it is the *loose net*. A store that passes is then compared on more bits (the *fine net*) and finally on the full physical address. AMD states that its Zen 3 cores use linear-address bits 11:0 to decide whether a load may receive forwarded data.

Staged checking makes one pattern slow. Two addresses a multiple of 4096 apart have the same page offset. In the model, the load of 0x2040 follows the store to 0x1040, and

$$
\mathtt{0x2040} - \mathtt{0x1040} = \mathtt{0x1000} = 4096.
$$

Both have 0x040 in bits 11:0, so the loose check reports a possible dependence, the full comparison rejects it, and the load has been held for nothing. In the model it is re-issued 5 cycles later and receives 9 from the cache at cycle 9 instead of cycle 4. This is **4K aliasing**: a false dependence between a load and an older store whose addresses differ by a multiple of 4 KiB. Intel's performance counter for it is named `LD_BLOCKS_PARTIAL.ADDRESS_ALIAS`. A loop that reads one array and writes another can hit it on every iteration when the two arrays start a multiple of 4096 bytes apart, which is why optimization manuals advise offsetting such buffers.

![Two 16-bit addresses in binary, one above the other: 0x1040 is 0001 0000 0100 0000 and 0x2040 is 0010 0000 0100 0000. The first four bits, bits 15:12, are shaded red and labelled page number: page 1 against page 2. The last twelve bits, bits 11:0, are shaded green and labelled page offset, 0x040 in both. Below, a green box says the loose check on bits 11:0 matches, and a red box says the full check finds different addresses, so the load waited for nothing.](figures/alias.svg)

*Figure 3. Why 0x1040 and 0x2040 alias. The page offset, bits 11:0, is identical; only the page number tells them apart.*

So is a load from A + 4096 ever forwarded from a store to A? In the architectural case it is not: forwarding needs the full match, and the alias only delays the load. Partial matching becomes a leak in two other ways, which later chapters build on.

- **Timing.** The delay depends on the addresses of the stores in the buffer. In 2019 Islam and colleagues reported, in the Spoiler paper (USENIX Security), that on Intel Core processors a load is delayed far longer when the low 20 bits of its *physical* address match those of an older store, which they called 1 MB aliasing. User programs do not normally know physical address bits 19 to 12. Timing a load reveals when they match, which gives an attacker 8 bits of the physical mapping, enough to find physically contiguous memory for Rowhammer.
- **Data.** A load [whose translation fails](/out-of-order-execution-for-attackers#faults) has no physical address to compare. Minkin, Moghimi and colleagues reported in 2019, from an Intel patent and their own experiments, that such a load is treated as matching an older store whenever their 12 low address bits match, and transiently receives that store's data. They named this Write Transient Forwarding. Their Fallout attack (ACM CCS 2019) uses it to read the kernel's recent stores from user space. The model's `wtf` switch does the same: the faulting load from the unmapped address 0x7040 receives 42 from the store to 0x1040, since both offsets are 0x040; with the switch off, the load receives nothing.

What stops these leaks differs. The aliasing delay is a property of fast forwarding and stays; the defences against Spoiler are those against Rowhammer and against revealing physical addresses. Forwarding to faulting loads is a design decision. Intel catalogues it as microarchitectural store buffer data sampling (MSBDS, CVE-2018-12126); affected processors overwrite the store buffer with the `VERW` instruction when the operating system switches security domains, and processors that report themselves as not affected by these issues (`MDS_NO`) do not need it.

<Quiz id="q3" />

<Quiz id="q4" />

## Memory disambiguation {#disambiguation}

Forwarding handles older stores whose addresses are known. The hard case is an older store whose address is not yet known, because it depends on a load that missed or on a long computation. The load might depend on that store or might not, and the core has three choices.

- **Wait.** Hold every load until all older store addresses are known. This is always correct, but a load behind a slow store usually waits for nothing, since most loads do not read what the store in flight writes.
- **Speculate.** Let the load read the cache and keep a record in the load queue. When an older store's address arrives, search the load queue for younger loads to the same bytes that have already executed. A match is a **memory-ordering violation**: the load read a stale value, so the core squashes the load and every younger instruction and fetches them again, as after [a mispredicted branch](/out-of-order-execution-for-attackers#trace).
- **Predict.** Speculate on loads that have not caused violations and make the others wait. This is **memory dependence prediction**, and modern cores do it.

The simplest predictor is one bit per load instruction, indexed by the load's address (its PC). The Alpha 21264 had such a wait table of 1024 entries: a load that caused an order violation set its bit, and the whole table was cleared every 16384 cycles so that loads whose behaviour had changed could speculate again. In 1998 Chrysos and Emer proposed store sets (ISCA). A load that caused a violation is linked with the store that caught it, through a store set identifier table indexed by PC and a last fetched store table that names the most recent store of each set, so the load waits for that store only. In their simulations, tables of 16384 and 512 entries, cleared every million cycles, came close to a scheduler that knew every dependence in advance. Intel and AMD do not document their predictors.

The second program models the dangerous case. A store writes 42 to 0x1040, where the cache holds the old value 7, and its address comes from a load that misses, so it is known only at cycle $1 + 200 = 201$. A later load reads an address that is known at once. The predictor is a wait table holding the PCs of loads that must wait, and a dependent load uses whatever value the load receives as an index into a probe array, one cache line per byte value, as a transmit step would.

```python title="disambig.py"
from lsqsim import store_then_load, MISS

LOAD_PC = 0x80                                   # the load instruction's address picks its wait bit
table = set()                                    # wait table: load PCs that must wait

def run(name, ld_addr, ssbd=False):
    r = store_then_load(table, LOAD_PC, 0x1040, ld_addr, old=7, ssbd=ssbd)
    issue = 1 + MISS if r['wait'] else 1
    print(f'{name}: load issues at cycle {issue}, sees {r["first"]} at cycle {r["first_at"]}')
    if r['squash']:
        print(f'  store address known at cycle {r["resolve"]}: it matches, squash;'
              f' load again sees {r["value"]} at cycle {r["at"]}')
    print(f'  probe lines cached: {r["probe"]}')

run('run 1, no wait bit  ', 0x1040)              # the load really depends on the store
run('run 2, wait bit set ', 0x1040)
run('run 3, other address', 0x1080)              # independent, but its wait bit is set
table.clear()                                    # the table is cleared periodically
run('run 4, table cleared', 0x1080)
table.clear()
run('run 5, SSBD on      ', 0x1040, ssbd=True)   # never run a load ahead of an unknown store
```

```text output-of="disambig"
run 1, no wait bit  : load issues at cycle 1, sees 7 at cycle 5
  store address known at cycle 201: it matches, squash; load again sees 42 at cycle 215
  probe lines cached: [7, 42]
run 2, wait bit set : load issues at cycle 201, sees 42 at cycle 205
  probe lines cached: [42]
run 3, other address: load issues at cycle 201, sees 11 at cycle 205
  probe lines cached: [11]
run 4, table cleared: load issues at cycle 1, sees 11 at cycle 5
  probe lines cached: [11]
run 5, SSBD on      : load issues at cycle 201, sees 42 at cycle 205
  probe lines cached: [42]
```

Read the runs in order.

1. The wait bit is clear, so the load issues at cycle 1 and reads the stale 7 from the cache at cycle 5. The dependent load fills probe line 7. At cycle 201 the store's address arrives and matches the executed load, so the core squashes. The model fetches again 10 cycles later, and the load receives 42 by forwarding at cycle $211 + 4 = 215$. The load's wait bit is now set.
2. The load waits for the store's address and receives 42 at cycle 205 by forwarding. Nothing is squashed, and the value arrives 10 cycles earlier than in run 1.
3. A load of 0x1080, which does not depend on the store, runs at the same PC. The bit belongs to the instruction, not to an address, so this load also waits until cycle 201, for nothing.
4. After the table is cleared, the same independent load issues at cycle 1 and has its value at cycle 5, 200 cycles earlier than in run 3.

Runs 3 and 4 are why predictors exist: waiting costs the whole latency of the slow store address, while a violation costs only the restart. Run 1 is why they matter for security. From cycle 5 to cycle 201 the core computed with the value that the program had already overwritten, and the probe line it chose survived the squash: after run 1 the cached probe lines are 7 and 42, after run 2 only 42.

![A timeline with the axis broken between cycle 7 and cycle 200. Store lane: the load that supplies the store's address runs from cycle 1, and the address is known at cycle 201. Load lane: the later load issues at cycle 1 and reads the stale value 7, which arrives at cycle 5; after the squash it is fetched again and receives 42 at cycle 215, with the restart at cycle 211. Probe lane: a dependent load fills probe line 7 at cycle 6, inside a shaded window that lasts until cycle 201. A dashed line at cycle 201 is labelled address matches, squash. Cache lane: probe line 7 is cold until cycle 6 and stays cached after the squash.](figures/disambig.svg)

*Figure 4. Run 1 of the model. The load runs 200 cycles ahead of a store it depends on; the squash repairs the value but not the cache.*

The same machinery squashes for a second reason on x86. Its memory model keeps loads in order with respect to other cores, so a load that executed early is squashed if another core's store invalidates its line before the load retires; Intel counts these as memory-ordering machine clears. In both cases the trigger is the same: information arrives showing that a load which has already executed read a value it should not have.

Run 1 is the window of **speculative store bypass**, Spectre variant 4 (CVE-2018-3639), found independently by Jann Horn of Google Project Zero and Ken Johnson of Microsoft and disclosed in May 2018. An attacker looks for code in which a store overwrites a sensitive value, such as a pointer that has just been sanitised, makes the store's address slow, and relies on the predictor to let a later load read the old value transiently; [the speculative store bypass chapter](/speculative-store-bypass) builds the attack. The defence is run 5. Speculative Store Bypass Disable (SSBD) is a processor control that makes loads wait for the addresses of older stores. In the model it is the `ssbd` flag: the load receives 42 at cycle 205 and only probe line 42 is cached. Its cost is run 3's 200 wasted cycles, paid by every independent load behind a slow store, which is why systems usually enable it only for processes that ask for it, such as sandboxes running untrusted code.

> [!DEEPER] Going deeper
> AMD's Zen 3 cores added predictive store forwarding: the core predicts which older store a load will receive its data from and forwards the data before either address is known, checking the guess later. A wrong prediction is repaired by a squash like a disambiguation miss, but in the window the load can receive a different store's data, a store the program never meant it to read. AMD published a security analysis of the feature in 2021 and provided a control to turn it off, and SSBD turns it off as well. The risk is treated with the attack in [the speculative store bypass chapter](/speculative-store-bypass).

<Quiz id="q5" />

## Miss handling: MSHRs, fill buffers and load ports {#fill-buffers}

When a load misses the L1, the line has to come from the L2 or beyond, which takes tens to hundreds of cycles. A [nonblocking cache](/advanced-cache-optimizations#nonblocking) keeps serving hits and further misses meanwhile. Each outstanding miss occupies a **miss status holding register** (MSHR), which records the line address and the loads waiting for it; Kroft described the organisation in 1981. A second miss to a line already in flight, a secondary miss, joins the existing MSHR instead of sending a new request. When every MSHR is busy, the next miss waits.

On Intel cores the MSHRs of the L1 data cache are the **line fill buffers** (LFBs). Each entry holds the address of a line in flight and room for its 64 bytes, and the structure does more than track misses. Van Schaik and colleagues, in the RIDL paper, list its roles: it makes the cache nonblocking, buffers non-temporal memory traffic, merges loads to the same line (load squashing) and combines writes. Accesses to uncacheable memory and non-temporal stores pass through the fill buffers instead of the L1. Intel documents 10 fill buffers per core for Sandy Bridge and later cores; Schwarz and colleagues, in the ZombieLoad paper, measured 12 on Skylake and newer. AMD's Zen 3 tracks up to 24 outstanding misses in its miss address buffer.

The third program gives the model a fill buffer of 4 entries and sends it six misses.

```python title="fillbuf.py"
from lsqsim import Core, FillBuffer, LINE, MISS

core = Core()
core.mem[0x1048] = 0x53                          # the victim's byte 'S' in line 0x1040
fb = FillBuffer(core.mem, n=4)
misses = [(0x1000, 0), (0x1040, 0), (0x1080, 0), (0x10c0, 0), (0x1048, 1), (0x1100, 2)]
for addr, t in misses:
    i, done, how = fb.miss(addr, t)
    print(f'cycle {t}: miss on {addr:#06x} -> entry {i}, line arrives at cycle {done} ({how})')
print(f'peak: {fb.n} lines of {LINE} bytes per {MISS} cycles = {fb.n * LINE / MISS} bytes per cycle')
print(f'after cycle {max(fb.free_at)} every entry is free; entry 1 still holds byte {fb.data[1][8]:#04x}')
fb.clear()
print(f'after clearing the buffer, entry 1 holds byte {fb.data[1][8]:#04x}')
```

```text output-of="fillbuf"
cycle 0: miss on 0x1000 -> entry 0, line arrives at cycle 200 (new entry)
cycle 0: miss on 0x1040 -> entry 1, line arrives at cycle 200 (new entry)
cycle 0: miss on 0x1080 -> entry 2, line arrives at cycle 200 (new entry)
cycle 0: miss on 0x10c0 -> entry 3, line arrives at cycle 200 (new entry)
cycle 1: miss on 0x1048 -> entry 1, line arrives at cycle 200 (merged)
cycle 2: miss on 0x1100 -> entry 0, line arrives at cycle 400 (waited for an entry)
peak: 4 lines of 64 bytes per 200 cycles = 1.28 bytes per cycle
after cycle 400 every entry is free; entry 1 still holds byte 0x53
after clearing the buffer, entry 1 holds byte 0x00
```

The four misses at cycle 0 take the four entries. The miss at cycle 1 to 0x1048 falls in line 0x1040, which is already in flight, so it joins entry 1 and costs no new request. The miss to 0x1100 finds every entry busy and waits for entry 0 to free at cycle 200, so its line arrives at cycle 400. The fill buffer therefore bounds [memory-level parallelism](/out-of-order-execution-for-attackers#window). By Little's law, the bandwidth that one core's demand misses can draw from memory is at most the number of entries times the line size divided by the latency:

$$
\frac{4 \times 64 \text{ bytes}}{200 \text{ cycles}} = 1.28 \text{ bytes per cycle}.
$$

Hardware prefetchers that fetch into the L2 use their own queue, which is how real cores exceed this bound. The bound is still one reason fill buffers have grown from one core generation to the next.

The last two lines carry the security point. Once a line has been written into the L1, its fill buffer entry is free, but nothing erases its bytes: entry 1 still holds 0x53, the victim's byte, until another miss reuses it. Intel processors also serve some loads speculatively from fill buffer data. A load that faults, or needs a microcode assist, can for a few cycles receive bytes from a fill buffer entry without any address check. The RIDL and ZombieLoad papers (2019) showed that this hands an attacker whatever recently passed through the buffer, from another process, the kernel or an SGX enclave, and from the [sibling hyperthread](/smt-and-shared-microarchitectural-state#smt-recap), because the two threads of a core share the fill buffers.

**Load ports** are the execution units that perform loads. Intel cores typically have two of them and a separate path for store data. A loaded value passes through the port on its way to a register, and Intel reports that stale data there can be sampled too. Intel groups all of these issues as microarchitectural data sampling (MDS): fill buffer data sampling (MFBDS, CVE-2018-12130), the store buffer case of the previous section (MSBDS, CVE-2018-12126), load port data sampling (MLPDS, CVE-2018-12127), and the uncacheable-memory variant (MDSUM, CVE-2019-11091).

![Two load ports and a store-data port above the L1 data cache. Below the L1, the model's line fill buffer after cycle 200, drawn as four entries: entry 0 holds line 0x1100 in flight; entry 1 is free but still holds the victim's byte 0x53; entries 2 and 3 are free and still hold lines 0x1080 and 0x10C0; a box for the L2 and memory feeds lines into the fill buffer, and an arrow carries completed lines up into the L1. A note says that a faulting load may receive an entry's bytes and that both hyperthreads share the entries and ports.](figures/lfb.svg)

*Figure 5. The fill buffer between the L1 and the rest of the hierarchy. A freed entry still holds its last line until it is reused or cleared.*

The defence follows the model's last line. On processors with the `MD_CLEAR` microcode update, the `VERW` instruction also overwrites the store buffer, the fill buffers and the load ports, and operating systems and hypervisors execute it when they return to a less privileged domain or switch to another virtual machine. This is what `clear()` does in the model. It cannot protect against a sibling hyperthread sampling while the victim runs, so the full mitigation also keeps mutually untrusted code off sibling threads or turns simultaneous multithreading off. The attacks and the cost of these mitigations are taught in [the MDS chapter](/microarchitectural-data-sampling).

<Quiz id="q6" />

<Quiz id="q7" />

## One store from issue to L1 {#store-life}

Together, the structures give the life of one store, a common interview question.

1. **Dispatch.** The store receives a reorder buffer entry and a store buffer entry. If the store buffer is full, dispatch stops, and the front end stalls behind it.
2. **Store-address.** A micro-operation computes the virtual address and writes it into the entry, then looks up the TLB and records the physical address. From this point loads can match the store.
3. **Store-data.** A second micro-operation writes the value. Matching loads can now receive it by forwarding.
4. **Retirement.** The store becomes committed. Before this point a squash deletes the entry; after it the store will certainly be written.
5. **Ownership.** The L1 must hold the line in a writable state, Modified or Exclusive in the MESI protocol. If it does not, a fill buffer entry fetches the line with a read-for-ownership request, which also invalidates other cores' copies.
6. **Drain.** Committed stores write the L1 and free their entries; x86 drains them in program order, while weaker models such as RVWMO let stores to different addresses drain out of order. A fence, such as `mfence` on x86 or `fence rw,rw` on RISC-V, makes later loads wait until this step has finished for every earlier store.

Non-temporal stores take a different route at step 5. They are meant for data that will not be read again soon, such as a large buffer being filled. Instead of fetching the line for ownership, the core collects the stores in a write-combining buffer, which on Intel cores is a fill buffer entry, and writes a full line to memory without reading it first and without placing it in the cache. A partially filled buffer is written when it is evicted or when a fence such as `sfence` forces it out. Write combining is the store-side counterpart of the [merging write buffer](/advanced-cache-optimizations#merging-write-buffer). Because writes pass through the fill buffers too, the RIDL authors could leak a victim's writes as well as its reads.

> [!REALRUN] On a real machine
> Store-to-load forwarding is what keeps unoptimised code tolerable. The C function `bump` computes `y = x + 1` and returns `y * 2`. Compiled at `-O0` for 64-bit RISC-V, every variable lives in the stack frame:
>
> ```text output-of="bump_rv"
> bump:
>         addi    sp,sp,-48
>         sd      ra,40(sp)
>         sd      s0,32(sp)
>         addi    s0,sp,48
>         mv      a5,a0
>         sw      a5,-36(s0)
>         lw      a5,-36(s0)
>         addiw   a5,a5,1
>         sw      a5,-20(s0)
>         lw      a5,-20(s0)
>         slliw   a5,a5,1
>         sext.w  a5,a5
>         mv      a0,a5
>         ld      ra,40(sp)
>         ld      s0,32(sp)
>         addi    sp,sp,48
>         jr      ra
> ```
>
> The argument `x` arrives in `a0`, is stored to the frame at `-36(s0)` and loaded back by the very next instruction; `y` is stored at `-20(s0)` and loaded back at once in the same way. Each of these loads runs long before its store could have reached the cache, and on an out-of-order core each is served by forwarding.

## The structures on real cores {#real-cores}

The sizes below come from vendor documents and from the papers that measured them; they change with every core generation, so each number belongs to the named core only.

| Structure | Haswell | Skylake | Zen 3 |
|---|---|---|---|
| Load buffer | 72 | 72 | 72 |
| Store buffer | 42 | 56 | 64 |
| L1 miss buffers | 10 | 12 | 24 |
| Load ports | 2 | 2 | 3 |

With two hyperthreads active on an Intel core, the structures are divided as follows.

| Structure | Two Intel hyperthreads |
|---|---|
| Load buffer | split in half |
| Store buffer | split in half |
| Fill buffers | shared |
| Load ports | shared |

Intel's optimization manual describes the load and store buffers as statically divided between the two hyperthreads of a core (it says so for the Nehalem generation), and the Fallout authors confirmed the static split of the 56-entry store buffer on Skylake-family processors: a thread whose sibling is active has half of it. Intel's guidance on data sampling states that the fill buffers and load ports are [shared between the threads](/smt-and-shared-microarchitectural-state#map) without any partitioning, which is why MDS crosses between hyperthreads. AMD's Zen 3 guide lists its store queue as statically partitioned and its load queue as watermarked, meaning each thread may use only part of it when two run. Zen 3 can execute three memory operations per cycle, all of which may be loads.

Open RISC-V cores have the same structures, and their sizes are configuration parameters rather than secrets. BOOM, the Berkeley out-of-order core, has a load queue, a store queue and a nonblocking data cache with MSHRs; the configuration used in a 2019 replication of Spectre on BOOM had 4 MSHRs. Because the RTL is open, each of these mechanisms can be read, simulated and changed.

<Quiz id="q8" />

## Exercise: a store that clears a secret {#exercise}

A store writes 0 to address 0x5A80 to clear a secret. Shortly after, a load reads 0x7A80, and the store's address depends on a load that missed. Using the rules of this chapter, describe every way the later load can interact with the store, and say which of them could leak the secret.

> [!SOLUTION] Show solution
>
> 1. Compare the addresses. Their difference is $\mathtt{0x7A80} - \mathtt{0x5A80} = \mathtt{0x2000} = 8192$, a multiple of 4096, so bits 11:0 are the same (0xA80) and the two accesses 4K-alias. They are different addresses, so architecturally the load does not depend on the store.
> 2. If the store's address were known, the loose check would match, the full check would reject the match, and the load would be re-issued after a short delay and read the cache. Nothing leaks except the delay, whose existence tells an observer that a recent store shared the load's page offset.
> 3. With the store's address unknown, the disambiguation predictor decides. If it lets the load run, the load reads the cache at 0x7A80, which is the correct value, and no ordering violation follows when the store's address arrives, because the addresses differ. If the predictor makes it wait, the load is merely slower.
> 4. The secret lives at 0x5A80, so the dangerous load would be one from 0x5A80 itself. That load, run ahead of the clearing store, would read the old secret transiently: speculative store bypass. A load from 0x7A80 cannot read the secret in either case, unless it faults on a processor that forwards on a page-offset match, in which case it would receive the store's data, which is 0, and leak nothing about the secret.

[Caches for attackers](/caches-for-attackers#geometry) follows the miss past the fill buffer: which addresses share a set, what evicts a line, and how long each level takes.

## Sources {#sources}

- Chrysos and Emer, "Memory Dependence Prediction using Store Sets", 25th International Symposium on Computer Architecture (ISCA), 1998.
- Kroft, "Lockup-Free Instruction Fetch/Prefetch Cache Organization", 8th International Symposium on Computer Architecture (ISCA), 1981.
- Kessler, "The Alpha 21264 Microprocessor", IEEE Micro, 1999; Compaq, Compiler Writer's Guide for the Alpha 21264, 1999.
- van Schaik, Milburn, Österlund, Frigo, Maisuradze, Razavi, Bos and Giuffrida, "RIDL: Rogue In-Flight Data Load", IEEE Symposium on Security and Privacy, 2019.
- Schwarz, Lipp, Moghimi, Van Bulck, Stecklina, Prescher and Gruss, "ZombieLoad: Cross-Privilege-Boundary Data Sampling", ACM Conference on Computer and Communications Security (CCS), 2019.
- Canella, Genkin, Giner, Gruss, Lipp, Minkin, Moghimi, Piessens, Schwarz, Sunar, Van Bulck and Yarom, "Fallout: Leaking Data on Meltdown-resistant CPUs", ACM CCS, 2019.
- Islam, Moghimi, Bruhns, Krebbel, Gulmezoglu, Eisenbarth and Sunar, "SPOILER: Speculative Load Hazards Boost Rowhammer and Cache Attacks", USENIX Security Symposium, 2019.
- Intel, "Deep Dive: Intel Analysis of Microarchitectural Data Sampling", and security advisory INTEL-SA-00115 (speculative store bypass), 2018-2019.
- AMD, Software Optimization Guide for AMD Family 19h Processors, 2020; AMD, "Security Analysis of AMD Predictive Store Forwarding", 2021.
- Hennessy and Patterson, *Computer Architecture: A Quantitative Approach*, 6th edition, 2017, chapter 3.
