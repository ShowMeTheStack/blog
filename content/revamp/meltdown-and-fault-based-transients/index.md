---
title: "Meltdown and Its Relatives: Deferred Faults, KPTI, Foreshadow and the Meltdown Variants"
slug: "meltdown-and-fault-based-transients"
date: "2026-12-24"
updated: "2026-12-24"
description: "A load that fails its permission check can still hand the forbidden byte to the instructions after it. This chapter runs Meltdown on a simulated core, explains kernel page-table isolation and its cost, folds in Foreshadow and the L1 terminal fault, and tabulates the Meltdown variants with their fixes."
tags: [hardware-security, meltdown, transient-execution, kpti, foreshadow, l1tf, sgx, cache-side-channels]
series: "hardware-security"
series_order: 92
teaches: [hws-meltdown-us, hws-kpti-kaiser, hws-meltdown-variants, hws-foreshadow-l1tf]
mentions: [hws-transient-window, hws-spectre-vs-meltdown-class]
prerequisites: [speculative-store-bypass]
merged_from: []
---

Every operating system relies on one bit in each page-table entry: the bit that says whether user code may touch the page. In January 2018 Lipp and eleven colleagues showed that on many Intel processors this bit is checked too late. A user program could read any kernel address and, through the kernel's map of physical memory, the memory of every other process on the machine. They published the attack as "Meltdown: Reading Kernel Memory from User Space" at the USENIX Security Symposium in 2018. No software bug is involved, so a bug-free kernel was as exposed as any other.

Spectre attacks, as the [taxonomy chapter](/transient-execution-attacks-model#two-types) explains, get their transient instructions from a misprediction, such as the memory dependence guess behind [speculative store bypass](/speculative-store-bypass#gadget). Meltdown-type attacks get them from a fault, which takes effect only when the faulting instruction retires. This chapter runs the original attack on a small simulated core, then follows the defence the industry deployed (kernel page-table isolation), the attack that defence did not stop (Foreshadow), and the family of variants that Canella and colleagues uncovered.

**Prerequisites:** [faults are taken at retirement](/out-of-order-execution-for-attackers#faults) and [how long the transient window lasts](/out-of-order-execution-for-attackers#window), [Flush+Reload](/flush-reload) as the receiver, and [the Sv39 page-table entry](/riscv-sv39-page-tables#pte) with its U and V bits.

## The kernel inside every address space {#mapped}

A system call has to be cheap, because programs make many thousands of them per second. For that reason every mainstream kernel in 2017 kept itself mapped in the upper part of every process's address space, so that entering the kernel needed no change of page tables. The page-table entries for kernel pages carry a supervisor-only mark (the U/S bit cleared on x86, the U bit clear in a RISC-V Sv39 entry), and the hardware refuses user-mode accesses to them.

The kernel also needs to reach every physical page, for instance to fill a page with a file's contents. Linux and macOS therefore map all of physical memory at a fixed range of kernel addresses, the **direct-physical map**; Windows maps a large fraction of it through its memory pools. The only thing standing between a user program and the data of every other program is then the supervisor bit of the direct-map entries.

Our model machine keeps the same layout at a scale that fits in a figure. Virtual addresses have 16 bits and pages are 4 KiB, so there are 16 virtual pages. Pages 0 to 7 (addresses 0x0000 to 0x7FFF) belong to the user, and pages 8 to 15 are the kernel's direct map of the machine's 8 physical frames: page $8 + f$ maps frame $f$, so frame 3 appears at kernel address 0xB000 in every process. That frame belongs to another process and holds the string "Squeamish".

![A toy 16-bit address space. On the left, 16 virtual pages: pages 0 to 3 are mapped user pages, pages 4 to 7 are unmapped user space, and pages 8 to 15 are the kernel's direct map, marked supervisor-only. On the right, 8 physical frames. Arrows connect user pages 0 to 3 with frames 0 to 3 and kernel pages 8 to 15 with frames 0 to 7. Kernel page 11, at address 0xB000, points to frame 3, which holds the string Squeamish belonging to another process.](figures/address-space.svg)

*Figure 1. The model's address space. Through the direct map, every physical frame has a kernel virtual address, and only the supervisor bit protects it.*

## A permission check that loses a race {#race}

A fast core checks a load's permission bits while it is already reading the cache. As the [chapter on out-of-order execution](/out-of-order-execution-for-attackers#faults) showed, a fault is recorded in the load's reorder-buffer entry and taken only when the load reaches the head. The architecture requires that the forbidden value never appears in a register; it says nothing about what dependent instructions see before the fault is taken. The Meltdown paper calls this a race between the permission check and the instructions after the load.

On x86 the paper's core sequence is four instructions: `mov al, byte [rcx]` loads a byte from the kernel address in `rcx`, `shl rax, 0xc` multiplies it by 4096, a `jz` retries if the value is zero, and `mov rbx, qword [rbx + rax]` touches one line of a probe array of 256 pages. The attack has three steps, the access, transmit and receive steps of the [general model](/transient-execution-attacks-model#five-steps).

1. **Read.** A user-mode load reads the kernel byte. Translation succeeds, because the kernel is mapped, so the data is on its way; the failed permission check waits in the reorder buffer.
2. **Transmit.** Before the fault is taken, dependent instructions turn the byte $v$ into the address $\text{probe} + 4096\,v$ and load it, filling one cache line. The page-sized stride keeps the prefetcher from filling neighbouring slots.
3. **Receive.** The fault arrives, the registers are rolled back, and the cache line stays. The attacker times each of the 256 probe pages with [Flush+Reload](/flush-reload#cycle); the fast page number is the byte.

The threat model is modest: unprivileged code on the machine, no physical access, and a bug-free kernel with KASLR, SMAP, SMEP and non-executable memory enabled.

In the model below, a faulting load is squashed `WINDOW` = 30 cycles after it issues, data arrives after 4 cycles from L1, 14 from L2 and 200 from DRAM, and the transmit load issues one cycle after the data. The switch `forward` chooses between the two behaviours of real cores: hand the byte to dependents (the Meltdown design), or hand them a zero.

```python id="specsim-load"
    def load(self, va, enclave=False):
        """One user-mode load. Returns (value its dependents see or None, cycle it arrives, fault or None)."""
        pte = self.pt.get(va // PAGE)
        if pte is None:                              # nothing mapped: there is no frame to read
            return None, None, 'page fault'
        pa = pte.frame * PAGE + va % PAGE
        if not pte.present:                          # terminal fault: the walk stops here ...
            if self.l1tf and pa // LINE in self.cache.l1:
                return self.mem[pa], L1_LAT, 'page fault'   # ... but L1 was looked up in parallel
            return None, None, 'page fault'
        fault = None if pte.user and pte.key not in self.pkru_disabled else 'page fault'
        if fault is None and pte.frame in self.epc and not enclave:
            return 0xFF, L1_LAT, None                # abort page: no fault, every bit reads as 1
        lat = self.cache.access(pa)
        if fault and not self.forward:
            return 0, lat, fault                     # the fixed design hands dependents a zero
        return self.mem[pa], lat, fault

    def transmit(self, value, t):
        """The transient instructions: shift the value, then load probe slot `value` if there is time."""
        if value is not None and t + 1 < WINDOW:
            self.cache.access(PROBE + value * PAGE)
```

The not-present and enclave branches matter later, for Foreshadow. For Meltdown-US, a kernel page has `user` false, so `fault` is set, and a forwarding core still returns the byte.

<details><summary>Full program</summary>

```python id="specsim-full"
"""A toy core for the Meltdown chapter. It is a simulation and models no real processor.

Virtual addresses have 16 bits and pages are 4 KiB, so there are 16 virtual pages. Pages 0-7 belong to user space;
pages 8-15 are the kernel's direct map of the 8 physical frames (page 8 + f maps frame f). A load checks its page's
permissions while it reads the data; a fault is taken WINDOW cycles after the load issues, and until then younger
instructions may use whatever value the load handed them. A squash restores registers and leaves the cache alone.
"""
PAGE, LINE, FRAMES = 4096, 64, 8
KERNEL = 8 * PAGE                      # first kernel virtual address, 0x8000
L1_LAT, L2_LAT, DRAM_LAT = 4, 14, 200  # load latency in cycles by where the line is
WINDOW = 30                            # cycles from the faulting load's issue until its fault squashes younger work
PROBE = 0x100000                       # physical base of the receiver's probe array: 256 slots, one per page
THRESHOLD = 100                        # a reload of at most 100 cycles counts as a hit


class PTE:
    def __init__(self, frame, present=True, user=True, write=True, key=0):
        self.frame, self.present, self.user, self.write, self.key = frame, present, user, write, key


class Cache:
    """Two levels of cached line numbers. An access fills both levels; nothing is evicted except by flush."""
    def __init__(self):
        self.l1, self.l2 = set(), set()

    def latency(self, pa):
        n = pa // LINE
        return L1_LAT if n in self.l1 else L2_LAT if n in self.l2 else DRAM_LAT

    def access(self, pa):
        lat = self.latency(pa)
        self.l1.add(pa // LINE)
        self.l2.add(pa // LINE)
        return lat

    def flush(self, pa):
        self.l1.discard(pa // LINE)
        self.l2.discard(pa // LINE)

    def flush_l1(self):
        self.l1.clear()


class Machine:
    def __init__(self, forward=True, l1tf=True):
        self.mem = bytearray(FRAMES * PAGE)
        self.cache = Cache()
        self.forward = forward         # True: a faulting load hands its data to dependents (the Meltdown design)
        self.l1tf = l1tf               # True: a not-present PTE still sends its frame number to the L1 lookup
        self.pt = {v: PTE(v) for v in range(4)}                         # user pages 0-3 -> frames 0-3
        self.pt.update({8 + f: PTE(f, user=False) for f in range(FRAMES)})  # the kernel's direct map
        self.epc, self.pkru_disabled = set(), set()   # enclave frames; protection keys the thread may not use

    def place(self, pa, data, where):
        """Put bytes in memory and their lines in 'L1', 'L2' or 'DRAM' (uncached)."""
        self.mem[pa:pa + len(data)] = data
        for a in range(pa, pa + len(data)):
            self.cache.flush(a)
            if where in ('L1', 'L2'):
                self.cache.access(a)
            if where == 'L2':
                self.cache.l1.discard(a // LINE)

    def kpti(self):
        """Kernel page-table isolation: the user page table no longer maps the kernel."""
        for v in range(8, 16):
            self.pt.pop(v, None)

    def load(self, va, enclave=False):
        """One user-mode load. Returns (value its dependents see or None, cycle it arrives, fault or None)."""
        pte = self.pt.get(va // PAGE)
        if pte is None:                              # nothing mapped: there is no frame to read
            return None, None, 'page fault'
        pa = pte.frame * PAGE + va % PAGE
        if not pte.present:                          # terminal fault: the walk stops here ...
            if self.l1tf and pa // LINE in self.cache.l1:
                return self.mem[pa], L1_LAT, 'page fault'   # ... but L1 was looked up in parallel
            return None, None, 'page fault'
        fault = None if pte.user and pte.key not in self.pkru_disabled else 'page fault'
        if fault is None and pte.frame in self.epc and not enclave:
            return 0xFF, L1_LAT, None                # abort page: no fault, every bit reads as 1
        lat = self.cache.access(pa)
        if fault and not self.forward:
            return 0, lat, fault                     # the fixed design hands dependents a zero
        return self.mem[pa], lat, fault

    def transmit(self, value, t):
        """The transient instructions: shift the value, then load probe slot `value` if there is time."""
        if value is not None and t + 1 < WINDOW:
            self.cache.access(PROBE + value * PAGE)

    def reload(self):
        """Receiver: time slots 1-255 and return the fast ones (a hit on slot 0 carries no information)."""
        return [s for s in range(1, 256) if self.cache.access(PROBE + s * PAGE) <= THRESHOLD]

    def flush_probe(self):
        for s in range(256):
            self.cache.flush(PROBE + s * PAGE)


def read_byte(m, va, tries=1):
    """Meltdown on one address: flush, faulting load plus transmit, reload. None: no fast slot."""
    for _ in range(tries):
        m.flush_probe()
        value, t, fault = m.load(va)
        m.transmit(value, t)
        fast = m.reload()
        if fast:
            return fast[0]
    return None


def transient(m, value, fault, t=L1_LAT):
    """Transmit what a possibly faulting instruction hands its dependents; return the fast slot or None."""
    m.flush_probe()
    m.transmit(value if fault is None or m.forward else 0, t)
    fast = m.reload()
    return fast[0] if fast else None


# The Meltdown family on the same core. Each function returns the slot the receiver sees (None: nothing).
def variant_us(fixed):               # user load from the kernel's direct map; fix: KPTI
    m = Machine()
    m.place(3 * PAGE, b'S', 'L1')
    if fixed:
        m.kpti()
    value, t, fault = m.load(KERNEL + 3 * PAGE)
    return transient(m, value, fault, t)


def variant_gp(fixed):               # user read of a system register (it holds 0x5A); fix: microcode returns 0
    return transient(Machine(forward=not fixed), 0x5A, '#GP')


def variant_nm(fixed):               # lazy FPU switch left 0xC3 from the last process; fix: eager switching
    return transient(Machine(), 0x00, None) if fixed else transient(Machine(), 0xC3, '#NM')


def variant_rw(fixed):               # store 0x2A over a read-only entry holding 0x10, then load the entry
    m = Machine(forward=not fixed)   # fix: no store-to-load forwarding before the write permission is checked
    return transient(m, 0x2A if m.forward else 0x10, None)


def variant_pk(fixed):               # page 2 carries protection key 1, which this thread has disabled
    m = Machine(forward=not fixed)   # fix: the load hands over no data when the key check fails
    m.pt[2].key, m.pkru_disabled = 1, {1}
    m.place(2 * PAGE, b'k', 'L1')
    value, t, fault = m.load(2 * PAGE)
    return transient(m, value, fault, t)


def variant_br(fixed):               # array of 64 bytes at page 1, index 4096 lands on page 2
    m = Machine()                    # fix: a fence after the bound check, so the read waits for the check
    m.place(2 * PAGE, b'b', 'L1')
    if fixed:
        return transient(m, None, '#BR')
    value, t, _ = m.load(1 * PAGE + 4096)
    return transient(m, value, '#BR', t)


def dump(m, va, n, tries=1):
    return bytes(read_byte(m, va + i, tries) or 0 for i in range(n))   # no fast slot reads as 0


def seen(slot):
    return 'nothing' if slot is None else hex(slot)


def show(data):
    return ''.join(chr(b) if 32 < b < 127 else '.' for b in data)
```

</details>

## Meltdown-US step by step on the model {#model}

Take the first byte, "S", which is 0x53 or 83. The load issues at cycle 0 and the line is in L1, so the byte arrives at cycle 4. The probe load for slot 83 issues at cycle 5, long before the squash at cycle 30. After the squash, the receiver times slots 1 to 255; slot 83 answers in 4 cycles and all the others in 200, so the byte is 83.

![A timeline from cycle 0 to cycle 30 and beyond. The faulting load issues at cycle 0. With the line in L1 the byte arrives at cycle 4 and the probe load issues at cycle 5; with the line in L2 the byte arrives at cycle 14 and the probe load issues at cycle 15. The fault squashes younger instructions at cycle 30, marked with a vertical line. With the line in DRAM the byte would arrive at cycle 200, after the squash, so no probe load issues. Below, the probe array's slot 83 stays cached after the squash.](figures/timeline.svg)

*Figure 2. The race in the model. The transmit load must issue before cycle 30, so the byte leaks if it arrives from L1 or L2 and is lost if it comes from DRAM.*

The program below reads all nine bytes through the direct map at 0xB000, with the secret in L1, in L2 and in DRAM, on both designs. It then retries the DRAM case and finally turns on KPTI, the defence of a later section.

```python title="meltdown_us.py"
from specsim import Machine, KERNEL, PAGE, dump, show

SECRET = b'Squeamish'                  # another process's data in physical frame 3
VA = KERNEL + 3 * PAGE                 # the same bytes seen through the kernel's direct map: 0xb000
for forward in (True, False):
    print('faulting load forwards its data:', 'yes' if forward else 'no (the fixed design)')
    for where in ('L1', 'L2', 'DRAM'):
        m = Machine(forward=forward)
        m.place(3 * PAGE, SECRET, where)
        print(f'  secret in {where:4}: read {show(dump(m, VA, len(SECRET)))!r}')
m = Machine()
m.place(3 * PAGE, SECRET, 'DRAM')
print('secret in DRAM, two tries per byte:', repr(show(dump(m, VA, len(SECRET), tries=2))))
m = Machine()
m.place(3 * PAGE, SECRET, 'L1')
m.kpti()
print('with KPTI, secret in L1:', repr(show(dump(m, VA, len(SECRET)))))
```

```text output-of="meltdown_us"
faulting load forwards its data: yes
  secret in L1  : read 'Squeamish'
  secret in L2  : read 'Squeamish'
  secret in DRAM: read '.queamish'
faulting load forwards its data: no (the fixed design)
  secret in L1  : read '.........'
  secret in L2  : read '.........'
  secret in DRAM: read '.........'
secret in DRAM, two tries per byte: 'Squeamish'
with KPTI, secret in L1: '.........'
```

The DRAM row is worth reading closely. The first byte arrives at cycle 200, after the squash, so the receiver sees no fast slot and records a zero (printed as a dot). The squashed load still completed its cache fill, and the other eight bytes share its 64-byte line, so they leak from L1. A retry does the same on purpose: the first attempt brings the line in and the second wins the race. On the fixed core every attempt transmits a zero, which touches slot 0, the one slot the receiver ignores.

<Quiz id="q1" />

## Making the attack practical {#practical}

The model leaves out three problems that the paper solved on real machines.

**The fault itself.** A real fault kills the program. The paper either catches it with a signal handler, wraps the sequence in an [Intel TSX](/flush-reload-variants#prime-abort) transaction (which aborts silently on a fault and keeps the cache changes), or puts the faulting load behind a mispredicted branch so that it never faults architecturally. Transactions were fastest, because no trap into the kernel is needed.

**The bias toward zero.** On the Intel cores studied, a faulting load's destination register appears to be cleared, presumably so that a crash dump never shows the forbidden value. When the clearing wins the race, the transmit sends a zero. Hence the `jz` in the sequence: while the value read is zero, the transient code reads again, until it sees a nonzero byte or the fault ends the loop. The receiver skips slot 0 and treats "no hit" as a zero byte, as the model's receiver does.

**Speed and errors.** The race is easiest to win when the data is close to the core. The paper reports up to 582 KB/s with an error rate of 0.003% for kernel data in L1 (TSX, Core i7-8700K), and 12.4 KB/s for data in L3 but not L1. Uncached data leaked at under 10 B/s on most systems, raised to 3.2 KB/s with prefetching tricks. The paper's introduction and conclusion quote 503 KB/s, the Core i7-6700K result from its first version. The attack also worked inside Docker, LXC and OpenVZ containers, which share one kernel and its direct map, so it read the memory of other containers on the host.

> [!DEEPER] Going deeper
>
> **Finding the direct map despite KASLR.** With kernel address-space layout randomisation the direct map starts at a random offset, but only 40 bits are randomised and the map is linear. If the machine has at least 8 GB of physical memory, every 8 GB step inside the randomised range lands somewhere in the map, so the attacker needs at most
>
> $$\frac{2^{40}}{2^{33}} = 2^{7} = 128$$
>
> probes to find a readable address, and then dumps memory from there.
>
> **One bit at a time.** Sending all 8 bits through one transmit costs 256 reloads per byte. The paper's evaluation sends one bit per transient run, so only one probe line needs timing. The price is the bias toward zero. A whole byte of real data is rarely zero, so a zero result usually means the race was lost and the read can be repeated. A single bit is zero about half the time, so a lost race looks like a real 0. The error rates were small either way.

## Why only some processors were affected {#which-cores}

Meltdown does not follow from out-of-order execution as such: instructions after a faulting load also run transiently on the Arm and AMD cores the authors tested. The outcome depends on one design choice in the load unit, whether a load that fails its permission check may pass its data to dependents before the fault is taken.

- On Intel the answer was yes for the out-of-order cores since 2010 that the authors tested, laptops and cloud Xeons alike.
- AMD's answer was no. When Linux introduced page-table isolation, AMD's engineers wrote that their microarchitecture "does not allow memory references, including speculative references, that access higher privileged data when running in a lesser privileged mode when that access would result in a page fault", and Linux leaves the defence off on AMD processors by default.
- Among Arm designs only the Cortex-A75 was affected by the original variant. The authors also reproduced Meltdown on a Samsung Exynos M1 core, a custom implementation of the Arm architecture.
- IBM's POWER7+, POWER8 and POWER9 were also affected; there Linux flushes the L1 data cache on every return to user mode instead of unmapping the kernel.
- In-order cores, which stall younger instructions behind an unfinished load, leave no room for the transmit.

The hardware fix is therefore to let the permission check stop the data. Intel processors from the Whiskey Lake generation onwards do this and report it in bit 0, RDCL_NO, of the `IA32_ARCH_CAPABILITIES` register; kernels that see the bit skip the software defence. The paper also proposed a cheaper check: if the kernel always lives in the upper half of the address space, one address bit tells the load unit that a user-mode access is forbidden before any lookup. RISC-V is in the same position as x86: its privileged architecture says when a page fault is raised, and nothing about what transient dependents of a faulting load may see. An out-of-order RISC-V core is safe from Meltdown-US only if a load that fails the U-bit check returns no data.

<Quiz id="q2" />

## KAISER and kernel page-table isolation {#kpti}

Deployed processors cannot be changed, so the first defence came from the operating system, and it existed already. In 2017 Gruss and colleagues had proposed KAISER ("KASLR is Dead: Long Live KASLR", ESSoS 2017) against timing attacks that located the kernel by [probing its mappings](/beyond-the-cache-core-timing-channels#page-walks). KAISER gives every process two sets of page tables:

- a **user** set, used while the process runs in user mode, which maps user memory and only the few kernel pages that the hardware needs in order to enter the kernel;
- a **kernel** set, used in kernel mode, which maps user memory and the whole kernel, including the direct map.

Every kernel entry (system call, interrupt, exception) switches the page-table root to the kernel set, and every return switches back. While user code runs, kernel addresses translate to nothing, so a Meltdown load has no physical address to read. The Meltdown paper confirmed that with KAISER no kernel or physical memory leaked. Linux merged the design as **kernel page-table isolation** (KPTI); Windows calls its version KVA Shadow and macOS Double Map.

![Two page tables side by side. The user-mode table maps user pages and, in the kernel half, only the entry trampoline, the interrupt descriptor table, the per-CPU area with the task state segment and entry stacks. The kernel-mode table maps user pages and the whole kernel, including the direct map of physical memory. Below, the two top-level tables sit next to each other in one 8 KiB block, the user one at offset 4 KiB, so switching between them flips bit 12 of CR3 on every kernel entry and exit.](figures/kpti.svg)

*Figure 3. KPTI's two address spaces. A Meltdown load from user mode finds no translation for the kernel. The entry code switches tables by flipping one bit of the page-table root.*

KAISER allocates the two top-level tables as one 8 KiB block, the user table at offset 4 KiB, so the switch only sets or clears bit 12 of CR3. Some kernel memory must stay mapped in the user tables because x86 uses it during the transition: the interrupt descriptor table, the entry and exit code, the per-CPU area with the global descriptor table and task state segment, and the stacks the processor pushes registers onto. These pages hold no keys, but they can hold kernel pointers, and one pointer undoes KASLR; the paper therefore suggests reaching the rest of the kernel through a separately randomised trampoline.

KPTI stops only attacks that read across the user-kernel boundary. Variants inside one privilege level, such as the protection-key variant at the end of this chapter, are untouched, and so is Foreshadow.

### What KPTI costs {#kpti-cost}

Each kernel entry and exit writes CR3, which the Linux documentation puts "on the order of a hundred cycles". Without PCID, the feature that tags TLB entries with an address-space number, every CR3 write also flushes the whole TLB, so each system call is followed by a burst of page walks. With PCID the TLB keeps both sets of entries.

A small calculation shows how much of the cost the CR3 writes explain. Take a server core at 3 GHz making 50,000 system calls per second, with two CR3 writes per call:

$$
\begin{aligned}
50{,}000 \times 2 \times 100 &= 10^{7} \text{ cycles per second},\\
\frac{10^{7}}{3 \times 10^{9}} &\approx 0.33\%.
\end{aligned}
$$

Gregg reported an overhead of about 2% at that rate on Linux, in a test that touched almost no memory, and traced it to the extra cycles in the system-call path. The CR3 writes alone, at 0.33%, are only part of that. TLB refills add more as the working set grows: at 5,000 system calls per second with a 100 MB working set, the overhead was about 2.1% without PCID and about 0.5% with it. KAISER's authors had measured an average of 0.28% and a maximum of 0.68% on PARSEC, pgbench and SPLASH-2x, which make few system calls. KPTI's cost grows with the rate of kernel entries and falls sharply with PCID, which is why I/O-heavy servers felt it and compute-bound programs did not.

**Problem.** Using the same model, two CR3 writes of 100 cycles per system call on a 3 GHz core, at what system-call rate do the CR3 writes alone take 1% of the core?

> [!SOLUTION] Show solution
>
> 1. One percent of a 3 GHz core is
>
>    $$0.01 \times 3 \times 10^{9} = 3 \times 10^{7} \text{ cycles per second}.$$
>
> 2. Each system call costs $2 \times 100 = 200$ cycles of CR3 writes, so the rate is
>
>    $$\frac{3 \times 10^{7}}{200} = 150{,}000 \text{ calls per second}.$$
>
> 3. Real overheads reach 1% at much lower rates, because each entry and exit also runs extra kernel code, and without PCID the TLB refills after each switch add more.

<Quiz id="q3" />

<Quiz id="q4" />

## Foreshadow: reading enclaves through the L1 cache {#foreshadow}

Intel SGX keeps an [enclave's](/intel-sgx-enclaves-and-measurement#enclave-model) memory secret even from the operating system, and plain Meltdown fails against it for an unexpected reason. A read of enclave memory from outside is not a fault: SGX's [abort-page semantics](/intel-sgx-enclaves-and-measurement#epcm-check) return all ones (the value $-1$) and drop writes. With no fault there is no race, and the transient code only sees the value 0xFF in place of the secret.

In 2018 Van Bulck, Minkin, Weisse and seven colleagues found a way round this ("Foreshadow: Extracting the Keys to the Intel SGX Kingdom with Transient Out-of-Order Execution", USENIX Security 2018). The abort-page check runs only after the ordinary page-table check has passed, so the attacker, who controls the page tables, makes the ordinary check fail: `mprotect` with no access rights clears the **present** bit of the entry. Now an access faults, and on the affected Intel cores it faults in a way Intel later named the **L1 terminal fault** (L1TF).

At an entry with the present bit clear (or a reserved bit set), the processor stops the translation at once. But the L1 data cache is indexed with the low address bits in parallel with translation, and the entry's frame-number field still reaches the tag comparison. If L1 holds a line with that physical tag, its data is forwarded to the transient instructions. The walk never finished, so neither the enclave check nor any other check ran on that address.

![A diagram of the L1 terminal fault. A virtual address splits into a page number and a page offset. The page number selects a page-table entry with present bit 0 and frame number 2; the translation stops there with a terminal fault, drawn as a cross. The frame number 2 still goes to the L1 tag comparison, while the page offset bits select the L1 set in parallel. The tag matches the line from frame 2, which holds the enclave byte 0x4b, and the byte is forwarded to the transient instructions. L2 and DRAM are greyed out: they are never consulted, because the walk was aborted.](figures/l1tf.svg)

*Figure 4. The L1 terminal fault. The walk stops at a not-present entry, but its frame number still selects data in L1, and only in L1.*

So only L1 can leak, and the paper measured it. Of 100,000 attempts with the secret in L1, 96,594 passed the authors' check that the line was still cached, and every one recovered the secret. With the secret in L2, none of 98,610 attempts succeeded, although L2 is only 6 cycles slower. Meltdown on kernel memory has no such limit, because its translation succeeds. To get enclave data into L1, a privileged attacker lets the enclave run, or evicts a page with `ewb` and reloads it with `eldu`, which leaves the plaintext in L1.

With root privileges the median success rate per cache line was 99.92% with TSX and 97.32% without. The authors extracted the keys of Intel's own architectural enclaves, the Launch Enclave's key and the Quoting Enclave's report and provisioning seal keys, with a 100% success rate, and forged attestations that the genuine quoting service signed. That breaks the remote attestation SGX exists to provide. Intel assigned CVE-2018-3615 and stated that all SGX-capable Core processors were affected.

In the model, the enclave's byte "K" (0x4b) sits in frame 2, mapped at user page 2.

```python title="foreshadow.py"
from specsim import Machine, PAGE, read_byte, seen

def enclave(present=True, where='L1', flush=False, sibling=False):
    m = Machine()
    m.epc.add(2)                              # frame 2 is enclave memory, mapped at user page 2
    m.place(2 * PAGE, b'K', where)            # the enclave's secret byte, 0x4b
    m.pt[2].present = present                 # the host clears the present bit (mprotect)
    if flush:
        m.cache.flush_l1()                    # L1 flushed when the enclave exits
    if sibling:
        m.cache.access(2 * PAGE)              # the enclave, still running on the sibling thread
    return seen(read_byte(m, 2 * PAGE))

print('present, outside the enclave:', enclave())
print('not present, secret in L1:   ', enclave(present=False))
print('not present, secret in L2:   ', enclave(present=False, where='L2'))
print('not present, L1 flushed:     ', enclave(present=False, flush=True))
print('L1 flushed, sibling thread:  ', enclave(present=False, flush=True, sibling=True))
for invert in (False, True):                  # a swapped-out page: the PTE holds a swap offset of 5
    m = Machine()
    m.place(5 * PAGE, b'v', 'L1')             # frame 5 belongs to another process
    m.pt[1].present, m.pt[1].frame = False, (~5 & 0xFFFF) if invert else 5
    print('swapped PTE,', 'inverted:' if invert else 'as stored:', seen(read_byte(m, 1 * PAGE)))
```

```text output-of="foreshadow"
present, outside the enclave: 0xff
not present, secret in L1:    0x4b
not present, secret in L2:    nothing
not present, L1 flushed:      nothing
L1 flushed, sibling thread:   0x4b
swapped PTE, as stored: 0x76
swapped PTE, inverted: nothing
```

The abort page gives 0xff, a cleared present bit with the line in L1 gives the secret, and a line only in L2 or flushed from L1 gives nothing. The fifth line and the last two belong to the next two sections.

<Quiz id="q5" />

## Foreshadow-NG: the operating system and the hypervisor {#foreshadow-ng}

Intel's analysis, published with Foreshadow and written up by Weisse and the same authors as "Foreshadow-NG", showed that the flaw has nothing to do with enclaves: any not-present entry whose frame field names data in L1 is a window onto it. Intel lists three cases: CVE-2018-3615 for SGX, CVE-2018-3620 for the operating system and System Management Mode, and CVE-2018-3646 for virtualisation.

**Foreshadow-OS.** A kernel that swaps a page out marks the entry not present and may use the other bits, typically to record where on the swap device the page went. If that offset looks like the frame number of another process's page, a user program touching the swapped-out address reads that frame's L1 contents. In the model, user page 1 records a swap offset of 5, frame 5 holds another process's byte "v", and the program reads 0x76, the byte "v". RISC-V has the same convention: for an Sv39 entry with V = 0, the privileged specification leaves all other bits to software, so an L1TF-style flaw in a RISC-V core would expose kernels that keep swap information there.

**Foreshadow-VMM.** This case was the most serious for cloud providers. A guest controls its own page tables and can write any frame number into a not-present entry. The terminal fault in the guest's tables cuts translation short before the hypervisor-controlled second stage, and the guest-physical frame number goes to L1 as if it were host-physical. A malicious virtual machine can read whatever its core's L1 holds, including hypervisor data and other guests' data.

## Stopping L1TF {#l1tf-fixes}

Each case has a different party in control of the page tables, so each got its own defence.

- **PTE inversion (operating system).** Linux inverts the address bits of every entry it marks not present, so the frame field points far above installed memory, where nothing can be cached. The last line of the model's output shows the effect. The kernel documentation calls this mitigation always on and free of performance impact. Intel's alternative is to clear the field and keep the first 4 KiB of physical memory free of secrets.
- **L1D flush on VM entry (hypervisor).** The hypervisor cannot trust the guest's entries, so it empties L1 before entering a guest, with the flush command added by microcode (bit 0 of `IA32_FLUSH_CMD`). Linux reports slowdowns between 1% and 50%, depending on how often the guest exits, so KVM by default flushes only after exits whose handlers could have touched sensitive data.
- **Simultaneous multithreading.** The other hardware thread of the core can bring secrets back into the shared L1 while the guest runs. The fifth line of the model's output shows this: L1 was flushed, the enclave kept running on the sibling thread, and the secret leaked again. The complete defence keeps guests off cores shared with the hypervisor or other guests, by core scheduling or by turning SMT off, the [isolation options](/smt-and-shared-microarchitectural-state#isolation) for shared core state.
- **SGX microcode and TCB recovery.** Intel's update flushes L1 on every enclave exit and derives different attestation keys with hyperthreading on and off, so a remote verifier can refuse platforms where a sibling thread could watch an enclave. It also raised the CPU's security version for [TCB recovery](/sgx-attestation-and-sealing#tcb).
- **System Management Mode.** L1 is flushed on leaving SMM, and SMM code gathers all logical cores on entry and exit.

Processors that enumerate RDCL_NO are immune to L1TF as well as to Meltdown, and bit 3 of the same register tells the hypervisor it may skip the flush on VM entry. AMD and the other non-Intel vendors were not affected.

<Quiz id="q6" />

## The Meltdown family {#variants}

Canella, Van Bulck, Schwarz and colleagues, in "A Systematic Evaluation of Transient Execution Attacks and Defenses" (USENIX Security 2019), asked which other faults could play the role of the page fault. They classified Meltdown-type attacks by the exception that opens the window and, for page faults, by the page-table check that is ignored, and named each variant systematically; the [taxonomy chapter's tree](/transient-execution-attacks-model#taxonomy) placed these names, and this section explains how each one works. Two variants in their table were new.

![A tree of Meltdown-type attacks. The root branches by exception: page fault, general protection (Meltdown-GP), device not available (Meltdown-NM) and bound range exceeded (Meltdown-BR). The page-fault branch splits by the ignored check: the U/S bit (Meltdown-US), the present bit (Meltdown-P), the R/W bit (Meltdown-RW) and the protection key (Meltdown-PK). A dashed box lists exceptions after which no leak was found: divide error, alignment check, stack-segment fault, invalid opcode, no-execute fetches and SMAP violations.](figures/variant-tree.svg)

*Figure 5. The Meltdown family, classified by the exception that opens the window and, for page faults, by the check that is ignored.*

- **Meltdown-GP** reads a system register that user code may not read, such as a model-specific register through `rdmsr`. The general-protection fault comes after the value has reached the transient instructions. Arm published it first as "Variant 3a"; Intel then found it on its cores and released microcode updates. AMD reported that its processors are not susceptible.
- **Meltdown-NM** (Lazy FP, Stecklina and Prescher, 2018) attacks a context-switch shortcut. A kernel can leave the previous process's floating-point and vector registers in place and mark the unit unavailable, saving them only when the next process first uses it. That first use raises a device-not-available fault, and before it is taken the transient instructions read the previous owner's registers, which may hold key material. The fix is eager switching, saving and restoring the registers on every switch, which Linux has done by default since 2016; with no fault, there is no window.
- **Meltdown-RW**, first named "Spectre 1.2" by Kiriansky and Waldspurger, the authors of [Spectre 1.1](/spectre-bounds-check-bypass#spectre-1-1), uses a store to a read-only page. On affected cores the store's data is [forwarded](/memory-pipeline-for-attackers#forwarding) to a younger load of the same address before the write permission is checked, so code that keeps function-pointer tables in read-only pages can be steered to an attacker-chosen gadget transiently, inside one privilege level.
- **Meltdown-PK** (new) defeats Intel's memory protection keys, which let a process lock part of its own memory without a system call. A load from a page whose key is disabled faults, and the data is forwarded anyway. Attacker and victim share a process and a privilege level, so unmapping the kernel does not help; Intel recommends a separate address space for such data, and cores that enumerate RDCL_NO with protection keys fix it in silicon. The authors demonstrated it on an Amazon EC2 instance.
- **Meltdown-BR** (new) uses the x86 instructions that check an array index and raise a bound-range-exceeded exception: the 32-bit `bound` instruction and Intel's MPX. The out-of-bounds read runs before the exception is taken, with no predictor involved, which makes it a Meltdown-type relative of [Spectre v1](/spectre-bounds-check-bypass#gadget). It worked on AMD as well as Intel, the first Meltdown-type effect shown on AMD. The defence is a fence after each bound check.

The program runs each variant on the model, unfixed and fixed.

```python title="variants.py"
from specsim import variant_us, variant_gp, variant_nm, variant_rw, variant_pk, variant_br, seen

rows = [('Meltdown-US', '#PF', variant_us, 'KPTI'),
        ('Meltdown-GP', '#GP', variant_gp, 'no data on fault'),
        ('Meltdown-NM', '#NM', variant_nm, 'eager FPU switch'),
        ('Meltdown-RW', '#PF', variant_rw, 'no early forwarding'),
        ('Meltdown-PK', '#PF', variant_pk, 'no data on fault'),
        ('Meltdown-BR', '#BR', variant_br, 'fence after bound')]
print(f'{"variant":12} {"fault":5} {"unfixed":8} {"fixed":8} fix')
for name, fault, run, fix in rows:
    print(f'{name:12} {fault:5} {seen(run(False)):8} {seen(run(True)):8} {fix}')
```

```text output-of="variants"
variant      fault unfixed  fixed    fix
Meltdown-US  #PF   0x53     nothing  KPTI
Meltdown-GP  #GP   0x5a     nothing  no data on fault
Meltdown-NM  #NM   0xc3     nothing  eager FPU switch
Meltdown-RW  #PF   0x2a     0x10     no early forwarding
Meltdown-PK  #PF   0x6b     nothing  no data on fault
Meltdown-BR  #BR   0x62     nothing  fence after bound
```

The Meltdown-RW row reads differently. Nothing secret is read: unfixed, the transient code uses the value 0x2a that the faulting store wrote, and fixed, it uses 0x10, the entry really in memory. What the attacker gains is control over the transient code.

The table lists, for each variant, the vendors on which Canella and colleagues report at least one vulnerable model, and the deployed fixes.

| Variant | Exception, bit ignored | What leaks | Crosses an isolation boundary | Vulnerable vendors | Fix |
|---|---|---|---|---|---|
| Meltdown-US | page fault, U/S | kernel and physical memory | yes | Intel, Arm | KPTI; RDCL_NO hardware |
| Meltdown-P (L1TF) | page fault, present | L1 data of any domain | yes | Intel | PTE inversion, L1D flush, SMT isolation |
| Meltdown-GP | general protection | system registers | yes | Intel, Arm | Intel: microcode; Arm: dummy register values |
| Meltdown-NM | device not available | another process's FPU registers | yes (process to process) | Intel | eager FPU switching |
| Meltdown-RW | page fault, R/W | transient writes to read-only data | no | Intel, Arm | no forwarding before the check |
| Meltdown-PK | page fault, protection key | memory locked by a key | no (within one process) | Intel | separate address space; RDCL_NO hardware |
| Meltdown-BR | bound range exceeded | out-of-bounds array data | no | Intel, AMD | fence after the bound check |

The study found no leak after division errors, alignment checks, segment-limit faults, invalid opcodes, fetches from non-executable pages or SMAP violations; a division by zero transiently yields 0 on the Intel and AMD cores tested. The authors' hypothesis is that only faults, which arise in the middle of execution, open a Meltdown window, while checks made early in the pipeline stop the instruction before it reaches the reorder buffer. Tests on fully patched systems showed the limit of the deployed fixes: on an Intel core immune to Meltdown-US without KPTI, Meltdown-RW, Meltdown-PK and Meltdown-BR still worked, because the deployed fixes targeted attacks that cross from one protection domain into another.

<Quiz id="q7" />

## Where the model stops {#limits}

The model makes the race deterministic: a byte from L1 or L2 always leaks and a byte from DRAM never does, apart from the line-fill effect. On real cores the outcome is a probability that depends on the core, the load on its ports and the attacker's tricks, as the paper's 12.4 KB/s from L3 and few bytes per second from DRAM show. The model also clears nothing on a fault, while the bias toward zero shows that real Intel cores clear something, too late. Finally, every leak here comes from a cache holding the secret at a known physical address. The [next chapter](/microarchitectural-data-sampling) drops that condition: on several Intel cores, faulting and assisting loads forward data from the fill buffers, store buffer and load ports, wherever it is in flight, and the defences there clear buffers rather than caches. The chapter after it, on [load value injection](/load-value-injection#direction), turns the same forwarding around: the attacker plants a value for the victim's faulting load to pick up.

## Sources {#sources}

- Lipp, Schwarz, Gruss, Prescher, Haas, Fogh, Horn, Mangard, Kocher, Genkin, Yarom and Hamburg, "Meltdown: Reading Kernel Memory from User Space", USENIX Security Symposium, 2018.
- Gruss, Lipp, Schwarz, Fellner, Maurice and Mangard, "KASLR is Dead: Long Live KASLR", Engineering Secure Software and Systems (ESSoS), 2017.
- Van Bulck, Minkin, Weisse, Genkin, Kasikci, Piessens, Silberstein, Wenisch, Yarom and Strackx, "Foreshadow: Extracting the Keys to the Intel SGX Kingdom with Transient Out-of-Order Execution", USENIX Security Symposium, 2018.
- Weisse, Van Bulck, Minkin, Genkin, Kasikci, Piessens, Silberstein, Strackx, Wenisch and Yarom, "Foreshadow-NG: Breaking the Virtual Memory Abstraction with Transient Out-of-Order Execution", technical report, 2018.
- Canella, Van Bulck, Schwarz, Lipp, von Berg, Ortner, Piessens, Evtyushkin and Gruss, "A Systematic Evaluation of Transient Execution Attacks and Defenses", USENIX Security Symposium, 2019.
- Stecklina and Prescher, "LazyFP: Leaking FPU Register State using Microarchitectural Side-Channels", arXiv preprint, 2018.
- Gregg, "KPTI/KAISER Meltdown Initial Performance Regressions", 2018; the Linux kernel documentation on page table isolation and on L1TF.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture.
