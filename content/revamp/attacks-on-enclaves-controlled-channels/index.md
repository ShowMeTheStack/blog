---
title: "Attacking Enclaves from the OS: Controlled Channels, Page-Table Side Channels and Their Successors"
slug: "attacks-on-enclaves-controlled-channels"
date: "2026-12-23"
updated: "2026-12-23"
description: "An enclave hides its memory from the operating system, but the operating system still owns its page tables. This chapter shows how page faults and the accessed and dirty bits reveal which pages an enclave touches, what that leaks, what the defences cost, and where the other attacks on enclaves fit."
tags: [hardware-security, sgx, enclaves, side-channels, controlled-channel, page-tables, page-faults, trusted-execution]
series: "hardware-security"
series_order: 48
teaches: [hws-controlled-channel-attack, hws-page-fault-sequence-leak, hws-accessed-dirty-bit-attacks, hws-enclave-attack-landscape]
mentions: [hws-sgx-paging, pte-a-d-bits, page-fault-causes]
prerequisites: [sgx-attestation-and-sealing]
merged_from: []
---

An SGX enclave keeps its code and data away from the operating system: the EPC is encrypted outside the processor, and the EPCM check stops any outside access to an enclave page. The same design leaves the operating system in charge of the enclave's page tables, its interrupts and its scheduling, because the OS must still manage memory and processor time for everyone. This chapter shows that this is enough to read a surprising amount of an enclave's secrets without ever touching its memory. The attacker watches *which* pages the enclave uses, through page faults first and then through the accessed and dirty bits of the page tables, and turns that sequence into the text or key the enclave was processing.

The attack was named by Xu, Cui and Peinado in 2015 (IEEE Symposium on Security and Privacy), who called it a **controlled-channel attack**. In 2017, Van Bulck and colleagues (USENIX Security) and Wang and colleagues (ACM CCS) showed that the operating system can learn the same pages without causing a single page fault. Each of these is reproduced below on a small model of an enclave, followed by the defences and what they cost, and a map of the other attacks on enclaves with the chapter that covers each.

**Prerequisites:** [paging the EPC](/intel-sgx-enclaves-and-measurement#paging) for how SGX lets the OS evict and restore enclave pages, the [accessed and dirty bits](/riscv-sv39-page-tables#a-d-bits) of a page-table entry, and [page faults](/riscv-satp-tlb-and-page-faults#page-faults) as a class of trap.

## What the operating system still controls {#os-powers}

SGX's threat model treats the operating system as an attacker, and a strong one. Figure 1 lists what the hardware protects and what the OS still owns.

![Two columns. Left, under "SGX protects", three boxes: the contents of enclave pages, encrypted in DRAM and checked by the EPCM; the mapping, each page where it was added; and the registers, saved in the SSA at an exit and cleared. Right, under "The OS still controls", five boxes: page tables with their present, A and D bits; the page-fault handler, which gets the page number; interrupts and timers; scheduling, cores and hyperthreads; and the OCALL services such as files, network and time. An arrow leads to a band at the bottom: the OS sees which page is used, and when, while the bytes inside the page stay hidden.](figures/os-control-map.svg)

*Figure 1. SGX protects what is inside an enclave page. The operating system keeps control of everything that decides when and how the pages are reached.*

The OS's powers fall into a few groups. It writes the **page tables**, so it can mark any enclave page not present, read-only or non-executable, and it can read and clear the accessed and dirty bits that the processor sets on each page-table entry. It owns the **page-fault handler**: when an enclave touches a page that is not mapped, the processor performs an [asynchronous enclave exit](/intel-sgx-enclaves-and-measurement#entry-exit-aex) (AEX), saves and clears the enclave's registers, and calls the OS with the faulting address. SGX clears the low 12 bits of that address first, so the OS learns the page and nothing about the offset inside it. The OS also controls the **interrupts and timers**, so it can stop the enclave whenever it likes, and the **scheduler**, so it decides which core runs the enclave and what runs on the sibling hyperthread. Finally, it answers every **OCALL**: file reads, network traffic and the time of day all come from the attacker.

None of these lets the OS read a byte of enclave memory. What they give it is a view of the enclave's *behaviour*: which pages it uses, in what order, and how long it runs between events. Whenever that behaviour depends on a secret, the behaviour is a side channel.

These channels differ from the cache attacks of later chapters in one important way. A cache attack measures time, so every observation carries noise from other programs and from the hardware, and an attacker repeats the measurement many times and uses statistics. A page fault is an architectural event: it happens, every time, exactly when the enclave first touches an unmapped page. Xu and colleagues stressed this in their title, which calls the channel **deterministic**. One run of the victim gives a complete, noise-free record.

<Quiz id="q1" />

## The controlled channel, step by step {#controlled-channel}

Consider an enclave that renders text, the job FreeType did in Xu's experiments. To keep the arithmetic friendly, each letter's glyph is a 64 by 64 bitmap stored at one byte per pixel, which is exactly 4096 bytes, one page. The 26 glyphs sit one after another starting at address 0x40000, so the glyph of letter number $i$ (A is 0) occupies the page at 0x40000 + $i$ × 0x1000; H is letter 7, so its glyph is the page at 0x47000, and the enclave reads it row by row before writing the letter into an output buffer on the page at 0x80000, one page that every letter uses. The enclave's code is public, since it was measured when the enclave was built, so the attacker knows this layout. Only the text is secret.

The attack has three steps, shown in Figure 2.

1. **Unmap.** Before the enclave runs, the OS clears the present bit of every page it wants to watch: the 26 glyph pages and the buffer page.
2. **Record and remap.** The enclave touches a watched page and faults. The OS's handler records the page number, maps that page again so the enclave can make progress, and unmaps the page it had mapped at the previous fault, so that a later return to that page faults again. Then it resumes the enclave.
3. **Decode.** After the run, the OS translates the list of pages into letters, using its knowledge of the layout.

![A timeline with two lanes, the enclave on the left and the OS fault handler on the right, time running down. The enclave renders H, E, L, L, O. Each glyph read and each buffer write that reaches an unmapped page sends a fault arrow to the OS lane, labelled with the page the OS learns: 0x47000, 0x80000, 0x44000, 0x80000, 0x4B000, 0x80000, 0x4B000, 0x80000, 0x4E000 and 0x80000; beside each glyph page the decoded letter is written: H, E, L, L, O. A note on the right says the 64 reads of one glyph cause one fault, because the page stays mapped until the next fault.](figures/fault-timeline.svg)

*Figure 2. The controlled channel on the rendering enclave. Each glyph page faults once per letter, and the buffer page between letters makes repeated letters visible.*

The model in this chapter's program is a page table with present, accessed and dirty bits, a TLB that SGX empties at every enclave exit, and a fault handler that receives only the page number. The attacker's part fits in one function:

```python id="cc-attack"
def attack(secret, watched):
    m, log = Machine(), []
    for page_addr in watched:                  # step 1: unmap the watched pages
        m.pt[page_addr // PAGE].present = False
    last = None
    def handler(page_addr):                    # step 2: the OS's fault handler
        nonlocal last
        log.append(page_addr)                  # record the page number
        m.pt[page_addr // PAGE].present = True       # map this page again
        if last is not None:
            m.pt[last // PAGE].present = False       # unmap the previous one
        last = page_addr
    m.on_fault = handler
    render(m, secret)                          # the enclave runs, unaware
    text = ''.join(letter_of(a) for a in log if a != BUFFER)   # step 3: decode
    return log, text, m
```

The program runs the attack twice on the secret HELLO, once watching only the glyph pages and once watching the buffer page as well:

```text id="cc-out"
glyph pages only: faults  4, recovered HELO
glyphs + buffer : faults 10, recovered HELLO
first faults   : 0x47000 0x80000 0x44000 0x80000
memory accesses: 325
```

<details><summary>Full program</summary>

```python id="cc-full"
from ccmodel import Machine, render, letter_of, GLYPHS, BUFFER, PAGE

def attack(secret, watched):
    m, log = Machine(), []
    for page_addr in watched:                  # step 1: unmap the watched pages
        m.pt[page_addr // PAGE].present = False
    last = None
    def handler(page_addr):                    # step 2: the OS's fault handler
        nonlocal last
        log.append(page_addr)                  # record the page number
        m.pt[page_addr // PAGE].present = True       # map this page again
        if last is not None:
            m.pt[last // PAGE].present = False       # unmap the previous one
        last = page_addr
    m.on_fault = handler
    render(m, secret)                          # the enclave runs, unaware
    text = ''.join(letter_of(a) for a in log if a != BUFFER)   # step 3: decode
    return log, text, m

glyph_pages = [GLYPHS + i * PAGE for i in range(26)]
for name, watched in [('glyph pages only', glyph_pages),
                      ('glyphs + buffer', glyph_pages + [BUFFER])]:
    log, text, m = attack('HELLO', watched)
    print(f'{name:16}: faults {m.faults:2}, recovered {text}')
print('first faults   :', ' '.join(hex(a) for a in log[:4]))
print('memory accesses:', m.accesses)
```

The model it imports:

```python id="cc-model"
# A toy model of an enclave whose page tables belong to an untrusted OS.
# Only what the attacks need is modelled: page-table entries with Present, Accessed
# and Dirty bits, a TLB that is flushed on every enclave exit, page faults that
# report the page number only, and an enclave that renders text from a glyph table.
PAGE = 4096
GLYPHS = 0x40000            # 26 glyph bitmaps, 64 x 64 pixels at one byte each
BUFFER = 0x80000            # the output buffer the enclave draws into
ROW = 64                    # bytes per glyph row


class PTE:
    def __init__(self):
        self.present, self.accessed, self.dirty = True, False, False


class Machine:
    """One enclave thread. The OS owns the page tables and the fault handler."""

    def __init__(self):
        pages = [GLYPHS // PAGE + i for i in range(26)] + [BUFFER // PAGE]
        self.pt = {vpn: PTE() for vpn in pages}
        self.tlb = set()                       # cached translations (page numbers)
        self.on_fault = lambda page_addr: None   # the OS's page-fault handler
        self.after_access = lambda vpn: None     # a spy on another core, if any
        self.faults = self.exits = self.accesses = 0

    def aex(self):
        """Asynchronous enclave exit: SGX flushes the TLB of this core."""
        self.exits += 1
        self.tlb.clear()

    def access(self, va, write=False):
        self.accesses += 1
        vpn = va // PAGE
        while vpn not in self.tlb:             # TLB miss: walk the page table
            pte = self.pt[vpn]
            if not pte.present:
                self.faults += 1
                self.aex()                     # a page fault is an exit
                self.on_fault(vpn * PAGE)      # low 12 bits cleared
                continue                       # ERESUME retries the access
            pte.accessed = True                # the walker sets A ...
            pte.dirty = pte.dirty or write     # ... and D on a write
            self.tlb.add(vpn)
        self.after_access(vpn)
        return (va // ROW) % 251               # stand-in for the byte stored there

    def interrupt(self):
        """An inter-processor interrupt: the enclave exits and is resumed."""
        self.aex()


def render(m, text):
    """The enclave's secret-dependent code: draw each letter of text."""
    drawn = 0
    for pos, ch in enumerate(text):
        glyph = GLYPHS + (ord(ch) - ord('A')) * PAGE
        for row in range(64):
            drawn += m.access(glyph + row * ROW)   # read one row of the bitmap
        m.access(BUFFER + pos, write=True)     # write the letter to the buffer
    return drawn


def render_oblivious(m, text):
    """The same output with an access pattern that does not depend on text."""
    drawn = 0
    for pos, ch in enumerate(text):
        want = ord(ch) - ord('A')
        for letter in range(26):               # touch every glyph page, in order
            keep = -(letter == want)           # all ones for the wanted glyph, else 0
            for row in range(64):
                byte = m.access(GLYPHS + letter * PAGE + row * ROW)
                drawn += byte & keep           # keep it without branching on the secret
        m.access(BUFFER + pos, write=True)
    return drawn


def letter_of(page_addr):
    """What the OS knows from the public binary: which page holds which glyph."""
    return chr(ord('A') + (page_addr - GLYPHS) // PAGE)
```

</details>

The second line is the attack working: HELLO comes back exactly, from 10 page faults. The enclave made $5 \times (64 + 1) = 325$ memory accesses, but only the first access to each page after it was unmapped trapped, which is why 64 row reads of one glyph cost a single fault.

The first line shows the property that every page-fault attack has to design around. A fault reports a *change* of page. When the enclave reads the L glyph twice in a row, the page is still mapped from the first L, so the second L causes no fault and the attacker sees HELO. The fix is to watch a page the victim touches between the two events, here the buffer page, which turns each letter into a pair of faults. Xu and colleagues describe the same step in general terms: they reduce each trace to the pages being tracked, merge consecutive repeats, and add pages to the tracked set until the sequence that identifies an event is unique.

Their three case studies show how far this goes on real libraries. They ran FreeType, the Hunspell spell checker and the libjpeg image decoder inside two shielding systems, Haven and InkTag; Haven was designed for SGX, and since no SGX processor was yet available they ran a version of it that relied on Windows system calls for memory management and did not model SGX's performance. For FreeType they watched only code pages and counted faults per glyph, because each character's outline runs a different sequence of drawing commands; on *The Wonderful Wizard of Oz*, 39,719 words, all 10 recovered files were identical to the input. Hunspell looks up each word in a hash table spread over many pages, so the fault sequence identifies the bucket, which narrows the word to a few dictionary entries; with a language model to choose among them, about 88% of the words came back exactly. From libjpeg the fault counts inside the inverse DCT recovered recognisable outlines of the images. The attack slowed FreeType on Haven by a factor of 3.74 over the whole book, a slowdown the authors argue could hide in the timing noise of a cloud server for a screenful of text.

> [!DEEPER] Going deeper
> Real instructions complicate the handler. An x86 instruction can span two code pages and touch two data locations, each of which may cross a page boundary, so a handler that always unmaps the previous page can make the enclave fault forever on one instruction. Xu and colleagues detect consecutive faults on adjacent pages and alternating faults on two pages, and then leave both mapped until the next fault. They also avoided the present bit itself: setting a reserved bit (bit 51) in the page-table entry makes every access fault just as reliably, without confusing the operating system's own memory manager, and pinning the victim to one core avoided cross-core TLB shootdowns. The same faults defeated address-space randomisation: the first two code-page faults of each loaded binary were enough to find where it had been placed. On SGX specifically, the OS can also take a page away by evicting it with EWB instead of unmapping it, which produces the same fault on the next access.

<Quiz id="q2" />

<Quiz id="q3" />

## One page is the unit: what a fault can and cannot reveal {#granularity}

The glyph example leaks the whole secret because each secret value lives on its own page. Most secret-dependent accesses are finer than that, and the page size then decides how much leaks. A fault tells the attacker the page, so one lookup into a table reveals which page the entry sits on and nothing more. If the index is uniformly random and each page holds a fraction $p_j$ of the entries, one lookup reveals

$$
H = -\sum_j p_j \log_2 p_j \ \text{bits}.
$$

Figure 3 draws three layouts. A table of 256 entries of 64 bytes covers 16 KiB, four pages of 64 entries each, so a lookup reveals the top 2 bits of its 8-bit index and hides the low 6. An AES T-table of 256 four-byte entries covers 1 KiB; if it starts at the beginning of a page it lies on one page, and page faults reveal nothing about its index. The same table placed at page offset 0xE00 straddles a boundary: entries 0 to 127 fill the last 512 bytes of the first page and entries 128 to 255 fall on the next, so every lookup reveals the top bit of the index.

![Three strips of memory with page boundaries drawn as thick vertical lines. Strip one: a 16 KiB table of 256 entries of 64 bytes spanning four pages, labelled entries 0-63, 64-127, 128-191 and 192-255, so the page gives the top 2 bits of the index. Strip two: a 1 KiB T-table of 256 four-byte entries starting at offset 0 of one page, labelled "one page: 0 bits". Strip three, a zoomed view around a page boundary: the same table starting at offset 0xE00 of page A, with entries 0-127 before the boundary and 128-255 from the start of page B up to offset 0x200, labelled "page = top bit of the index".](figures/table-pages.svg)

*Figure 3. The page an entry falls on is all a fault reveals, so the leak depends on how the table lies across page boundaries.*

The program computes the formula for five layouts. The last column repeats the calculation for an observer who sees 64-byte cache lines instead of pages, which is what the [cache attacks](/cache-attack-classes) of Part IX see:

```python id="gran-code"
from math import log2
from collections import Counter

def leak(n, size, offset, unit):
    """Bits one lookup reveals to an observer who sees which units it touches."""
    seen = Counter()
    for i in range(n):                         # a uniformly random index i
        start = offset + i * size
        seen[tuple(range(start // unit, (start + size - 1) // unit + 1))] += 1
    return len(seen), abs(sum(c / n * log2(c / n) for c in seen.values()))

tables = [('26 glyphs x 4096 B', 26, 4096, 0),
          ('256 x 64 B', 256, 64, 0),
          ('256 x 4 B at 0x000', 256, 4, 0x000),
          ('256 x 4 B at 0xE00', 256, 4, 0xE00),
          ('256 x 4 B at 0xF00', 256, 4, 0xF00)]
print('table               index bits  pages  page bits  line bits')
for name, n, size, offset in tables:
    pages, page_bits = leak(n, size, offset, 4096)
    _, line_bits = leak(n, size, offset, 64)
    print(f'{name:19} {log2(n):10.2f} {pages:6} {page_bits:10.2f} {line_bits:10.2f}')
```

```text id="gran-out"
table               index bits  pages  page bits  line bits
26 glyphs x 4096 B        4.70     26       4.70       4.70
256 x 64 B                8.00      4       2.00       8.00
256 x 4 B at 0x000        8.00      1       0.00       4.00
256 x 4 B at 0xE00        8.00      2       1.00       4.00
256 x 4 B at 0xF00        8.00      2       0.81       4.00
```

The glyph table leaks everything, $\log_2 26 = 4.70$ bits per letter. The 64-byte table leaks 2 of its 8 bits through faults but all 8 through cache lines, and the aligned T-table, invisible to faults, still leaks 4 bits per lookup to a cache observer. Alignment matters even at page granularity: the T-table at 0xF00 leaks 0.81 bits, less than one bit because the split is uneven.

**Problem.** A 2 KiB table of 512 four-byte entries starts at offset 0xA00 of a page. How many bits does one lookup with a uniformly random index reveal through page faults?

> [!SOLUTION] Show solution
>
> 1. The first page has 0x1000 − 0xA00 = 0x600 = 1536 bytes left after the table's start, which hold $1536 / 4 = 384$ entries.
> 2. The other $512 - 384 = 128$ entries fall on the next page. The table is 2048 bytes long and 1536 of them are on the first page, so the remaining 512 bytes end at offset 0x200 of the second page, and the table touches exactly two pages.
> 3. The probabilities are $p_1 = 384/512 = 0.75$ and $p_2 = 0.25$, so
>
>    $$
>    \begin{aligned}
>    H &= -0.75 \log_2 0.75\\
>      &\quad - 0.25 \log_2 0.25\\
>      &= 0.311 + 0.5 = 0.81 \text{ bits}.
>    \end{aligned}
>    $$
>
> 4. The attacker learns whether the index is below 384, which is 0.81 bits on average.

This page limit is the reason the controlled channel has successors. An obvious defence is to keep all secret-dependent code and data inside one page, which defeats a pure page-fault observer, and one of the compiler defences in the next sections works this way. Two kinds of attack go below the page. Cache attacks, which an attacker can mount with the OS's help on the very lines the enclave uses, see 64-byte lines. Single-stepping, which Part XI of this series covers in [its own chapter](/single-stepping-enclaves-and-mcus), interrupts the enclave after every instruction; in 2020 Moghimi and colleagues (USENIX Security) combined it with page faults in CopyCat, counting how many instructions the enclave executes on each page, which makes a branch visible even when both sides sit on the same page, as long as they execute different numbers of instructions.

<Quiz id="q4" />

## Spying without page faults: accessed and dirty bits {#ad-bits}

A controlled-channel attack is loud. Every observation is a fault, so the enclave exits once per page change, millions of times for a whole book, and an enclave that could count its own exits would notice. The defences of the next section do exactly that. In 2017 two groups showed independently that the OS does not need faults at all: Van Bulck, Weichbrodt, Kapitza, Piessens and Strackx (USENIX Security) and Wang and colleagues (ACM CCS, the "Leaky Cauldron" paper, which called its version **sneaky page monitoring**).

The tool is a pair of bits that the hardware maintains for the OS's own benefit. When the page walker uses a page-table entry, it sets the entry's **accessed** (A) bit, and on the first write through it, the **dirty** (D) bit. The OS clears the bits and later reads them to choose which pages to evict. SGX does not stop this: the page walk is the ordinary walk over the OS's page tables, and the EPCM check runs after it. So the OS can clear the A bits of the glyph pages, let the enclave run, and read which bits came back set. The D bit adds whether the page was written, which distinguishes a read from a write to the same page.

There is a catch, and it shapes the whole attack. The walker sets A only when it walks, which happens on a TLB miss. Once a translation is in the TLB, later accesses to that page set nothing, even if the OS has cleared the bit in the meantime. The attacker therefore has to empty the TLB to see a page again, and SGX does that on every enclave exit. Van Bulck's spy runs on another core, watches one **trigger page** in a tight loop, and when that page's A bit flips it sends an **inter-processor interrupt** (IPI) to the enclave's core. The IPI causes an AEX, which flushes the TLB; the spy reads and clears the other A bits and the OS resumes the enclave. An interrupt, unlike a fault, says nothing about the enclave, and from the enclave's side it looks like any other interrupt. Figure 4 shows the loop.

![Two cores side by side. On the victim core the enclave runs and its accesses go through the TLB; a miss starts a page walk that sets the A bit in the page-table entry in memory. On the spy core a loop: step 1, poll the trigger page's A bit; step 2, when it is set, send an IPI to the victim core; step 3, the AEX flushes the victim's TLB; step 4, read the A bits of the watched pages and record the set; step 5, clear the A bits and let the enclave resume. A note says no page fault occurs and the enclave sees only an ordinary interrupt.](figures/ad-polling.svg)

*Figure 4. Accessed-bit spying. The spy needs interrupts only to empty the TLB, and an interrupt carries no information about the enclave.*

The program runs a spy of this kind against the same rendering enclave, with the buffer page as the trigger:

```python id="ad-spy"
def spy(secret, every):
    """Watch Accessed bits; interrupt after every `every`-th buffer write (0: never)."""
    m, seen, writes = Machine(), [], 0
    glyphs = [GLYPHS // PAGE + i for i in range(26)]
    def collect():                             # read the A bits, then clear them
        touched = [letter_of(v * PAGE) for v in glyphs if m.pt[v].accessed]
        if touched:
            seen.append('{' + ','.join(touched) + '}')
        for v in glyphs:
            m.pt[v].accessed = False
    def after_access(vpn):                     # the spy, on another core
        nonlocal writes
        if every == 0:
            collect()                          # poll after every access
        elif vpn * PAGE == BUFFER:
            writes += 1
            if writes % every == 0:
                m.interrupt()                  # IPI: the AEX flushes the TLB
                collect()
    m.after_access = after_access
    render(m, secret)
    collect()                                  # once more after the enclave returns
    return seen, m
```

```text id="ad-out"
polling, no IPIs   : {H} {E} {L} {O}     faults 0, exits 0
IPI every write    : {H} {E} {L} {L} {O} faults 0, exits 5
IPI every 2nd write: {E,H} {L} {O}       faults 0, exits 2
```

<details><summary>Full program</summary>

```python id="ad-full"
from ccmodel import Machine, render, letter_of, GLYPHS, BUFFER, PAGE

def spy(secret, every):
    """Watch Accessed bits; interrupt after every `every`-th buffer write (0: never)."""
    m, seen, writes = Machine(), [], 0
    glyphs = [GLYPHS // PAGE + i for i in range(26)]
    def collect():                             # read the A bits, then clear them
        touched = [letter_of(v * PAGE) for v in glyphs if m.pt[v].accessed]
        if touched:
            seen.append('{' + ','.join(touched) + '}')
        for v in glyphs:
            m.pt[v].accessed = False
    def after_access(vpn):                     # the spy, on another core
        nonlocal writes
        if every == 0:
            collect()                          # poll after every access
        elif vpn * PAGE == BUFFER:
            writes += 1
            if writes % every == 0:
                m.interrupt()                  # IPI: the AEX flushes the TLB
                collect()
    m.after_access = after_access
    render(m, secret)
    collect()                                  # once more after the enclave returns
    return seen, m

for label, every in [('polling, no IPIs', 0), ('IPI every write', 1),
                     ('IPI every 2nd write', 2)]:
    seen, m = spy('HELLO', every)
    print(f'{label:19}: {" ".join(seen):19} faults {m.faults}, exits {m.exits}')
```

</details>

The three lines show what the A bit measures. With polling alone and no interrupts, each glyph page is seen the first time it is used and never again, because its translation stays in the TLB: the second L disappears. With one IPI per letter the spy recovers HELLO with no page fault and 5 exits instead of 10. With one IPI per two letters the spy gets the *set* of pages touched since the last read, {E,H}, and loses both the order inside the interval and the number of repeats; the final {O} comes from reading the bits once more after the enclave returns. Precisely, an A bit records that at least one page walk used the entry since the bit was cleared, which is at least one access since the last TLB flush.

The real attack faces a latency the model ignores. A spy cannot react instantly: in Van Bulck's measurements on a run of no-op instructions, an A-bit spy interrupted the enclave on average about 430 instructions after the trigger access, so the enclave keeps running and touching pages before the IPI lands. The attack therefore works on **page sets**, the pattern of pages accessed between two trigger hits, which an offline run of the public binary on a known input turns into a dictionary. Van Bulck and colleagues used it on the EdDSA signing code of the Libgcrypt library inside an enclave and recovered the full 512-bit secret session key, from which the long-term key follows; the attack on one version interrupted the enclave about 40,000 times. Wang and colleagues compared the cost on the same kind of target: recovering a 512-bit EdDSA key took about 71,000 page faults with the controlled channel, 33,000 interrupts with A bits alone, and 1,300 interrupts when the spy timed the stretch between two pages instead of sampling inside it. An ordinary signing run already causes more than 1,500 exits, so 1,300 extra interrupts are hard to tell apart from normal operation.

### Reading page tables through the cache {#pte-cache}

Van Bulck and colleagues went one step further. A page walk reads the page-table entry from memory, and page tables are ordinary memory owned by the OS, outside the EPC and unencrypted. When the walk loads an entry, its cache line becomes cached, so a spy that flushes the line and times a reload, or times the flush itself (the Flush+Flush technique), sees the walk happen without looking at the A bit at all. A 64-byte line holds eight 8-byte entries, so one line covers $8 \times 4 = 32$ KiB of the enclave's address space, a coarser unit than a page. In exchange the spy reacts almost at once: with Flush+Flush, 99.84% of the interrupts arrived within the very instruction that touched the trigger page. Because this variant measures time, it is no longer noise-free: with it the authors recovered 485 of the 512 key bits in a single run. Masking the A and D bits would not stop it, because the walk still has to read the entry.

Wang and colleagues removed the interrupts entirely. On a core with hyperthreading the two hardware threads share the TLB, so an attacker thread on the sibling can evict the enclave's translations by touching memory of its own, and the enclave never exits. The A bits then report the pages used since the last eviction, at no cost an exit counter can see.

> [!DEEPER] Going deeper
> RISC-V lets an implementation choose how A and D are maintained, and the choice changes this attack. Under the Svade behaviour the hardware never writes the entry: an access to a page whose A bit is clear raises a page fault, and the kernel sets the bit. On such a core, clearing A is the same as unmapping the page, and the A-bit attack turns back into the controlled channel, loud again. With hardware updating (the Svadu extension with its enable bit set, as QEMU starts its harts), the walker sets the bits as on x86, and the stealthy attack carries over. The specification also allows the A bit to be set by a speculative access that never happens architecturally, which gives a spy extra observations of paths the enclave only predicted. A RISC-V enclave design such as Keystone sidesteps the question by giving the enclave its own page tables, as the [next chapter](/riscv-enclaves-keystone-and-penglai#lifecycle) explains.

<Quiz id="q5" />

## Defences and what they cost {#defences}

The defences fall into three groups, according to which part of the attack they remove: the secret-dependent access pattern, the attacker's silence, or the attacker's control of the page tables. Figure 5 places them on the attack loop.

![A loop of four boxes: the enclave accesses a secret-dependent page; the OS observes it (a page fault, an A or D bit, or a cached page-table line); the OS decodes the page sequence; the OS repeats. Three defence labels point at the loop. "Make the access pattern independent of the secret" (oblivious code, ORAM) points at the first box. "Detect the attack" (T-SGX, Déjà Vu, exit counting) points at the observation arrow. "Take the page tables away from the OS" (Sanctum, Keystone, Autarky) points at the second box.](figures/defence-map.svg)

*Figure 5. Three places to break the controlled channel. Only the first removes the leak itself; the others limit who can observe it.*

**Remove the secret-dependent pattern.** If the sequence of pages does not depend on the secret, no observer of pages learns anything, whether it uses faults, A bits or page-table cache lines. The rendering enclave can be rewritten to read every glyph page for every letter and keep the right bytes with a mask instead of a branch:

```python id="obl-code"
def render_oblivious(m, text):
    """The same output with an access pattern that does not depend on text."""
    drawn = 0
    for pos, ch in enumerate(text):
        want = ord(ch) - ord('A')
        for letter in range(26):               # touch every glyph page, in order
            keep = -(letter == want)           # all ones for the wanted glyph, else 0
            for row in range(64):
                byte = m.access(GLYPHS + letter * PAGE + row * ROW)
                drawn += byte & keep           # keep it without branching on the secret
        m.access(BUFFER + pos, write=True)
    return drawn
```

The program runs both versions under the controlled-channel attack with all 27 pages watched, for the secrets HELLO and WORLD:

```text id="obl-out"
render          : reads  325, faults  10, traces of HELLO and WORLD equal: False
render_oblivious: reads 8325, faults 135, traces of HELLO and WORLD equal: True
both draw the same pixels: True
```

<details><summary>Full program</summary>

```python id="obl-full"
from ccmodel import Machine, render, render_oblivious, GLYPHS, BUFFER, PAGE

def trace(draw, secret):
    """Run draw() under the controlled-channel attack on all 27 pages."""
    m, log, last = Machine(), [], None
    for vpn in m.pt:
        m.pt[vpn].present = False
    def handler(page_addr):
        nonlocal last
        log.append(page_addr)
        m.pt[page_addr // PAGE].present = True
        if last is not None:
            m.pt[last // PAGE].present = False
        last = page_addr
    m.on_fault = handler
    drawn = draw(m, secret)
    return log, drawn, m

pixels = []
for draw in (render, render_oblivious):
    a, drawn, m = trace(draw, 'HELLO')
    b, _, _ = trace(draw, 'WORLD')
    pixels.append(drawn)
    print(f'{draw.__name__:16}: reads {m.accesses:4}, faults {m.faults:3},'
          f' traces of HELLO and WORLD equal: {a == b}')
print('both draw the same pixels:', pixels[0] == pixels[1])
```

</details>

The trace no longer depends on the text, and the drawing is unchanged, which is how such a defence is evaluated: run it on different secrets and check that everything the attacker can observe is identical. The price is visible too. Each letter now costs $26 \times 64 = 1664$ reads instead of 64, and the whole string 8325 accesses instead of 325, about 26 times as many; for the attacker it is 27 faults per letter whatever the letter. This brute-force approach is fine for a 26-entry table and hopeless for a dictionary or an image. Oblivious RAM hides the pattern of a large data structure at a cost that grows roughly with the logarithm of its size, and compilers can do part of the work: Shinde and colleagues (ACM AsiaCCS 2016) transformed programs so that secret-dependent code and data are reached through the same pages in the same order whatever the secret, which they called deterministic multiplexing. Xu and colleagues already noted the catch: a JPEG image or a document is a much larger and more scattered secret than a cryptographic key, and finding all of it in a legacy program is itself a large job.

**Detect the attack.** An enclave cannot see a page fault, but it can notice that it is being interrupted too often. T-SGX, by Shih, Lee, Kim and Peinado (NDSS 2017), runs enclave code inside Intel TSX hardware transactions. A page fault inside a transaction is suppressed: the processor aborts the transaction and jumps to the enclave's own abort handler, and the OS's handler never learns the faulting address. Benign interrupts also abort transactions, so T-SGX retries, and terminates the program when one transaction aborts more than 10 times, a threshold the authors chose because the controlled channel needs millions of faults. It costs about 50% on average on the nbench suite. Its limits came quickly: the A-bit attacks above interrupt a given block of code at most 10 times and so stay below the threshold, and Intel later listed TSX among the deprecated technologies of its client processors, which removes the mechanism T-SGX depends on. Déjà Vu, by Chen, Zhang, Reiter and Zhang (ACM AsiaCCS 2017), builds a reference clock inside the enclave, protected by TSX so the OS cannot stop it silently, and checks that each code path runs about as long as expected; an attack that interrupts often shows up as a slowdown. Both are heuristics. They stop attacks that make many exits, and they do nothing against the hyperthread variant that makes none.

**Take the page tables away from the OS.** The cleanest fix removes the OS from the enclave's paging. Sanctum, by Costan, Lebedev and Devadas (USENIX Security 2016), gives each enclave its own page tables inside its own memory, and [Keystone on RISC-V](/riscv-enclaves-keystone-and-penglai#lifecycle) does the same, so the OS never sees an enclave fault or an enclave A bit. Sanctum also partitions the last-level cache by page colouring and flushes the per-core caches and TLB when an enclave is entered or left, so that the OS cannot watch the enclave's cache lines either; Keystone partitions the cache only through an optional plugin. The cost is flexibility: the OS can no longer reclaim an enclave page quickly, and on x86 a malicious hypervisor still walks its own extended page tables, which set A and D bits for every guest page, as Van Bulck and colleagues pointed out. Autarky, by Orenbach, Baumann and Silberstein (EuroSys 2020), proposes small changes to SGX instead. On an enclave page fault the processor would report a fixed address inside the enclave, so the OS learns only that some fault occurred; a pending-exception flag would force the OS to re-enter the enclave through its own fault handler, so faults cannot be hidden from it; and in a self-paging enclave every page-table entry would have to have A and D already set, or the access faults, so clearing them gains the OS nothing. Autarky adds no cost to execution without page faults, but it remains a proposal.

SGX itself added smaller help. With the EXINFO feature that came with SGX2, alongside dynamic memory management (EDMM), an enclave can read the address and error code of a page fault from its save area after re-entry, and AEX-Notify, by Constable and colleagues (USENIX Security 2023), lets an enclave run a handler after every exit before it resumes. Both give enclave software the information the original design withheld; AEX-Notify was designed mainly against single-stepping and is covered with it. [EDMM](/intel-sgx-enclaves-and-measurement#lifecycle) adds a signal of its own: a heap page added with EAUG on first touch arrives through a page fault the OS handles.

| Defence | Stops | Does not stop | Cost |
|---|---|---|---|
| Oblivious code, ORAM | faults, A/D bits, page-table cache lines | cache lines, unless also line-oblivious | 26 times the reads in the model; grows with the data |
| T-SGX | page-fault attacks | A/D spying with few exits; hyperthread eviction | about 50% (nbench); needs TSX |
| Déjà Vu | attacks with many exits | attacks without exits | a clock thread and instrumented code |
| Enclave page tables (Sanctum, Keystone) | OS faults and A/D bits | hypervisor A/D bits if ported to x86; cache channels unless the LLC is partitioned (Sanctum partitions it, Keystone only with its cache plugin) | the OS cannot reclaim pages quickly |
| Autarky (proposed) | faults and A/D bits | cache channels | none without faults; needs new hardware |

<Quiz id="q6" />

## The landscape of attacks on enclaves {#landscape}

Page-table channels are one entry in a long list. Nilsson, Bideh and Brorsson surveyed the published attacks on SGX in 2020 and grouped them into seven classes by mechanism: controlled channels, cache attacks, branch-prediction attacks, speculative-execution attacks, rogue data cache loads, microarchitectural data sampling and software-based fault injection. They sorted the mitigations into four kinds as well: microcode patches, system design, compiler and SDK changes, and application design. The table follows their classes. It gives interrupt-driven attacks and load value injection rows of their own, because this series covers them in separate chapters, and it adds bugs in the enclave's interface, which the survey lists separately. The last column names the chapter that covers each class.

| Class | What the attacker uses and sees | Examples | Chapter |
|---|---|---|---|
| Page tables | faults, A/D bits, page-table cache lines; pages | Xu et al.; Van Bulck et al.; Wang et al. | this one |
| Interrupts | an interrupt per instruction; instruction counts and latency | SGX-Step, Nemesis, CopyCat | [single-stepping](/single-stepping-enclaves-and-mcus), [interrupt latency](/interrupt-latency-side-channels) |
| Caches | shared cache sets; 64-byte lines | Brasser et al., Götzfried et al. | [cache attack classes](/cache-attack-classes) |
| Branch prediction | shared predictor state; branch directions | branch shadowing | [beyond the cache](/beyond-the-cache-core-timing-channels) |
| Speculative execution | mistrained predictors; enclave data | SgxPectre | [Spectre v2](/spectre-branch-target-injection-and-bhi) |
| Rogue data cache load | a faulting load served from L1; enclave data | Foreshadow | [Meltdown and Foreshadow](/meltdown-and-fault-based-transients) |
| Data sampling | fill and load buffers; in-flight data | ZombieLoad, RIDL, CacheOut | [MDS](/microarchitectural-data-sampling) |
| Load value injection | injected values in transient loads | LVI | [LVI](/load-value-injection) |
| Fault injection | undervolting from software; wrong results | Plundervolt, VoltJockey | [undervolting](/undervolting-and-dvfs-fault-attacks) |
| Interface bugs | ECALL and OCALL arguments | Iago attacks, SDK bugs | [the TEE as a target](/trusted-execution-environments-concepts#tee-as-target) |

Three things stand out in the table. First, the page-table and interrupt classes are the ones SGX's design hands to the attacker on purpose: page tables and interrupts stay with the OS by design, while the other classes exploit shared hardware or software bugs. Second, the classes compose. Single-stepping makes a page-fault attack instruction-precise, as CopyCat showed, and Foreshadow begins by clearing the present bit of an enclave page so that a load faults and leaks the cached data transiently. Third, the mitigations differ in who must act. Intel answered Foreshadow, data sampling and Plundervolt with microcode updates and new attestation versions, so a remote verifier can refuse unpatched machines, as the [attestation chapter's TCB recovery](/sgx-attestation-and-sealing#tcb) described. Page-table and cache channels remain the enclave developer's problem, to be solved by application design or by the compiler.

The same classes reach the other TEEs of this part. Published examples include bugs in Secure-world C code that fully compromise TrustZone-M systems (Luo and colleagues, IEEE Internet of Things Journal 2022), multiple coordinated voltage glitches that defeat glitch protections on TrustZone-M (Saß, Mitev and Sadeghi, USENIX Security 2023), single-stepping of TrustZone-M through timer interrupts (M-Step, Rodrigues and colleagues, USENIX Security 2026), and faults that skip the instructions a RISC-V security monitor uses to rewrite PMP at a context switch, demonstrated on Keystone (Nashimoto, Suzuki, Ueno and Homma, IACR TCHES 2022). Confidential virtual machines inherit the page-table class one level up, because the hypervisor owns the nested page tables; [SEVered](/confidential-vms-amd-sev#severed) watches nested page faults to find a guest's pages.

<Quiz id="q7" />

## A last exercise {#last-exercise}

An enclave checks a password one character at a time against a stored table and returns as soon as a character differs. The comparison code is on one page, and the stored password and the enclave's copy of the guess sit together on a second page with nothing else on it. The OS can run the controlled channel and the A-bit spy described here, but it has no cache or timing measurements. Which of the following can it learn: the length of the correct prefix of a guess, the stored password itself, or nothing?

> [!SOLUTION] Show solution
>
> 1. Every comparison reads the code page and this one data page, so the set of pages is the same for every guess, and each fault or A bit only says that both pages were used.
> 2. What changes with the guess is how many times the loop runs. A page-fault observer sees no new fault inside the loop, because both pages stay mapped, so a plain controlled channel learns nothing.
> 3. Unmapping one of the two pages does not help either: the comparison instruction needs the code page and the data page at once, so the handler has to leave both mapped, and the loop runs without further faults.
> 4. The copy matters. If the enclave compared against the guess where the caller left it, in untrusted memory, the OS could place the guess across a page boundary and unmap the page after the boundary. A fault then means the comparison reached that character, which leaks the prefix length with page faults alone; this is the old TENEX password attack. Copying inputs into the enclave first is part of the defence.
> 5. An attacker with a finer tool can count iterations, for example by single-stepping and counting instructions, as CopyCat did. With that count the OS learns the length of the correct prefix and can find the password one character at a time.
> 6. With the guess copied inside, the page-level channels of this chapter alone give nothing, which is the lesson of the page limit, and a constant-time comparison that always reads every character removes the leak for the finer attacks too.

## Sources {#sources}

- Xu, Cui and Peinado, "Controlled-Channel Attacks: Deterministic Side Channels for Untrusted Operating Systems", IEEE S&P 2015.
- Van Bulck, Weichbrodt, Kapitza, Piessens and Strackx, "Telling Your Secrets Without Page Faults: Stealthy Page Table-Based Attacks on Enclaved Execution", USENIX Security 2017.
- Wang, Chen, Pan, Zhang, Wang, Bindschaedler, Tang and Gunter, "Leaky Cauldron on the Dark Land: Understanding Memory Side-Channel Hazards in SGX", ACM CCS 2017.
- Nilsson, Bideh and Brorsson, "A Survey of Published Attacks on Intel SGX", arXiv preprint 2020.
- Shih, Lee, Kim and Peinado, "T-SGX: Eradicating Controlled-Channel Attacks Against Enclave Programs", NDSS 2017.
- Orenbach, Baumann and Silberstein, "Autarky: Closing Controlled Channels with Self-Paging Enclaves", EuroSys 2020.
