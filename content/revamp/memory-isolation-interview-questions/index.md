---
title: "Memory Isolation Hardware in Interview Questions"
slug: "memory-isolation-interview-questions"
date: "2026-12-23"
updated: "2026-12-23"
description: "Twenty-seven interview questions on memory isolation hardware: PMP priority, partial matches, locking and grain, Smepmp, the cost of reconfiguration, aliasing attacks, CHERI bounds, sealing and revocation, CHERIoT, DMA and IOMMUs, World IDs and the IOPMP, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, pmp, smepmp, cheri, cheriot, dma, iommu, iopmp, worldguard, memory-isolation]
series: "hardware-security"
series_order: 42
teaches: [hws-question-bank-memory-isolation]
mentions: [hws-region-vs-page-checking, hws-mseccfg, hws-lab-pmp-golden-model, hws-memory-aliasing, hws-cheri-concentrate, hws-cheriot-capability-format]
prerequisites: [iopmp-protection-for-bus-initiators]
merged_from: []
---

Interviews for secure-SoC, firmware and platform-security roles return to the same question in many forms: when a load, a store, a fetch or a bus transfer arrives at memory, which piece of hardware decides whether it may proceed, what does it look at, and what does it miss? Part V of this course answered that question for the hart (PMP and Smepmp), for pointers (CHERI and CHERIoT) and for the other initiators on the bus (DMA engines behind an IOMMU, World IDs and the IOPMP). This chapter collects twenty-seven questions on that material. Each question comes first and its full answer sits in a box underneath, so you can work on paper before you compare. Every answer links to the chapter that teaches the idea in depth. Four short Python programs work out the numbers that take more than a line of arithmetic; their models follow the specifications, and their SoCs are invented. The questions grow harder within each group, and the last one is a whiteboard design that uses all of them.

**Prerequisites:** Part V of this series, from [three ways to check a memory access](/isolation-primitives-mpu-pmp-mmu) to [the IOPMP](/iopmp-protection-for-bus-initiators).

## PMP: who decides an access {#pmp-rules}

The first seven questions test the rules of physical memory protection as a security engineer needs them: which entry decides, what a partial match does, what the lock bit freezes, how the grain shows itself, and where PMP sits relative to paging.

### Question 1. Regions or pages? {#regions-or-pages}

A U-mode task on a small core needs a 4 KiB code page, 512 bytes of writable data and 256 bytes of UART registers. (a) How many PMP entries does the policy need, and how many leaf page-table entries would the same policy need under Sv39? (b) The core has 16 PMP entries and runs RV32. How many CSR writes and how many instructions does a context switch spend installing a task with 8 entries from a table in memory, if each write is one load followed by one CSR write?

> [!SOLUTION] Show solution
>
> 1. A region check needs one entry per contiguous region with uniform permissions, so three entries: code, data and UART. A page-based check needs one leaf entry per 4 KiB page that the task touches, so also three leaf entries, but the 512-byte data region and the 256-byte UART region each occupy a whole page, and the page-table pages that hold the leaves come on top ([regions or pages](/isolation-primitives-mpu-pmp-mmu#granularity)).
> 2. The difference is in what the hardware stores. Three PMP entries live in CSRs inside the core and are checked in parallel on every access. Three leaf PTEs live in memory, 8 bytes each, inside 4 KiB tables of 512 entries, and are fetched through a TLB.
> 3. On RV32 each entry has its own address CSR and four configuration bytes share one `pmpcfg` register, so 8 entries need 8 address writes and $\lceil 8/4 \rceil = 2$ configuration writes, 10 CSR writes in all. With one load per write that is 20 instructions ([what a switch costs](/isolation-primitives-mpu-pmp-mmu#switch-cost)).
> 4. The same 8 entries on RV64 need $8 + 1 = 9$ writes, because one `pmpcfg` register holds eight bytes. The saving is one write, which is why toggling preset entries matters more than the register width, as Question 11 shows.

### Question 2. Decode this entry {#decode-entry}

A firmware engineer shows you `pmpaddr0` holding 0x200A3F and the configuration byte 0x1B and asks what region the entry describes, with which rights, and whether it is locked.

> [!SOLUTION] Show solution
>
> 1. The configuration byte 0x1B is binary 0001 1011. Bit 7, the lock bit, is clear. Bits 4 and 3 hold the A field, binary 11, which is NAPOT. Bits 2 to 0 are X = 0, W = 1, R = 1 ([the rules](/pmp-as-a-security-boundary#rules)).
> 2. A NAPOT address register ends in a run of ones that encodes the size: $k$ trailing ones give $2^{k+3}$ bytes. The value 0x200A3F ends in 0x3F, six ones followed by a zero, so the region holds $2^{9} = 512$ bytes.
> 3. The base is the register with its trailing ones and the zero above them cleared, shifted left by two because `pmpaddr` holds address bits above the lowest two: 0x200A3F with the low seven bits cleared is 0x200A00, and $\text{0x200A00} \times 4 = \text{0x802800}$.
> 4. The entry therefore grants read and write access to the 512 bytes from 0x802800 to 0x8029FF, to S-mode and U-mode, and since its lock bit is clear, M-mode accesses that match it succeed whatever the other bits say.

### Question 3. Six accesses, three entries {#six-accesses}

The entry of Question 2 is entry 0. Entry 1 is NAPOT over the 4 KiB code page at 0x802000 with R and X, and entry 2 is NAPOT over 256 bytes of UART registers at 0x100000 with R and W. A U-mode task performs six accesses: a 4-byte load from 0x802010, a 4-byte store to 0x802010, an instruction fetch from 0x802810, a 4-byte store to 0x802810, an 8-byte load from 0x8029FC (the core performs misaligned loads as single accesses), and a 4-byte load from 0x900000, far from the other three regions. Give the outcome and the exception code of each. Then say what happens to the second access when M-mode performs it.

The program below applies the rules of the specification to the table. Its output also holds the lines for Questions 5, 8 and 11 (the grain read-back, the MML encodings and the rewrite cost); come back to those when you reach them.

```python id="pmp-core"
def check(entries, mode, op, addr, size):
    """The lowest entry that matches any byte decides; it must cover all bytes; L=0 lets M-mode through."""
    for i, (a, cfg) in enumerate(entries):
        r = region(entries, i)
        if r and r[0] < addr + size and addr < r[1]:
            if not (r[0] <= addr and addr + size <= r[1]):
                return i, 'fault: partial match'
            if mode == 'M' and not cfg & L:
                return i, 'ok: M-mode, entry unlocked'
            return i, 'ok' if cfg & {'r': R, 'w': W, 'x': X}[op] else 'fault: no ' + op
    return None, 'ok: no match, M-mode' if mode == 'M' else 'fault: no match'
```

<details><summary>Full program</summary>

```python id="pmp-full"
"""PMP questions worked by code: a NAPOT entry decoded, six U-mode accesses through three entries, the
read-back that reveals the grain, four Smepmp encodings under MML, and the cost of rewriting N entries.
The rules are those of the RISC-V privileged specification; the numbers are the chapter's own examples."""
OFF, TOR, NA4, NAPOT = 0, 1, 2, 3
R, W, X, L = 1, 2, 4, 0x80


def napot(pmpaddr):
    """Byte range [base, top) of a NAPOT pmpaddr: k trailing ones give 2^(k+3) bytes."""
    ones = 0
    while (pmpaddr >> ones) & 1:
        ones += 1
    size = 1 << (ones + 3)
    base = (pmpaddr >> (ones + 1)) << (ones + 3)
    return base, base + size


def region(entries, i):
    """Byte range of entry i, or None when it is OFF."""
    a, cfg = entries[i]
    mode = (cfg >> 3) & 3
    if mode == OFF:
        return None
    if mode == TOR:
        return (entries[i - 1][0] << 2 if i else 0), a << 2
    if mode == NA4:
        return a << 2, (a << 2) + 4
    return napot(a)


def check(entries, mode, op, addr, size):
    """The lowest entry that matches any byte decides; it must cover all bytes; L=0 lets M-mode through."""
    for i, (a, cfg) in enumerate(entries):
        r = region(entries, i)
        if r and r[0] < addr + size and addr < r[1]:
            if not (r[0] <= addr and addr + size <= r[1]):
                return i, 'fault: partial match'
            if mode == 'M' and not cfg & L:
                return i, 'ok: M-mode, entry unlocked'
            return i, 'ok' if cfg & {'r': R, 'w': W, 'x': X}[op] else 'fault: no ' + op
    return None, 'ok: no match, M-mode' if mode == 'M' else 'fault: no match'


def mml_rights(l, r, w, x, mode):
    """Allowed accesses under mseccfg.MML = 1 for one L R W X encoding, as a string over rwx."""
    own = ('r' if r else '') + ('w' if w else '') + ('x' if x else '')
    shared = (w and not r) or (l and r and w and x)
    if not shared:                          # L=1: M-mode only; L=0: S/U only
        return own if (mode == 'M') == bool(l) else ''
    if l and r:                             # 1111: read-only for everyone
        return 'r'
    if not l:                               # shared data: never executable
        return 'rw' if mode == 'M' or x else 'r'
    return ('rx' if x else 'x') if mode == 'M' else 'x'   # shared code


def rewrite_cost(n, xlen):
    """CSR writes and instructions (load + csrw) to install n entries from a table in memory."""
    writes = n + -(-n // (xlen // 8))       # one pmpaddr each, plus the packed pmpcfg registers
    return writes, 2 * writes


MCAUSE = {'x': 1, 'r': 5, 'w': 7}
ENTRIES = [(0x200A3F, NAPOT << 3 | R | W),        # entry 0: 512 B of data inside the code page
           (0x2009FF, NAPOT << 3 | R | X),        # entry 1: the 4 KiB code page
           (0x4001F, NAPOT << 3 | R | W)]         # entry 2: 256 B of UART registers

if __name__ == '__main__':
    for i, (a, cfg) in enumerate(ENTRIES):
        lo, hi = region(ENTRIES, i)
        print(f'entry {i}: pmpaddr={a:#x} cfg={cfg:#04x} -> [{lo:#x}, {hi:#x}) {hi - lo} bytes')
    probes = [('r', 0x802010, 4), ('w', 0x802010, 4), ('x', 0x802810, 4),
              ('w', 0x802810, 4), ('r', 0x8029FC, 8), ('r', 0x900000, 4)]
    for n, (op, addr, size) in enumerate(probes, 1):
        i, verdict = check(ENTRIES, 'U', op, addr, size)
        cause = f' mcause={MCAUSE[op]}' if verdict.startswith('fault') else ''
        print(f'A{n} U {op} {addr:#x} size {size}: entry {i} {verdict}{cause}')
    i, verdict = check(ENTRIES, 'M', 'w', 0x802010, 4)
    print(f'A2 again from M-mode: entry {i} {verdict}')
    G = 10
    readback = (2 ** 32 - 1) & ~((1 << G) - 1)       # pmpcfg0 = 0, pmpaddr0 = all ones, grain 2^(G+2)
    low = (readback & -readback).bit_length() - 1
    print(f'grain read-back: lowest set bit {low}, so G={low} and the grain is {2 ** (low + 2)} bytes')
    for n in (0b0010, 0b0011, 0b1010, 0b1111):
        bits = [(n >> k) & 1 for k in (3, 2, 1, 0)]
        print(f'MML LRWX={n:04b}: M {mml_rights(*bits, "M") or "-":3} U {mml_rights(*bits, "U") or "-"}')
    uw = sum('w' in mml_rights((n >> 3) & 1, (n >> 2) & 1, (n >> 1) & 1, n & 1, 'U') for n in range(16))
    mw = sum('w' in mml_rights((n >> 3) & 1, (n >> 2) & 1, (n >> 1) & 1, n & 1, 'M') for n in range(16))
    print(f'encodings that let U-mode write: {uw}; that let M-mode write: {mw}')
    for xlen in (32, 64):
        for n in (8, 16):
            w, ins = rewrite_cost(n, xlen)
            print(f'RV{xlen} rewrite of {n:2} entries: {w} CSR writes, {ins} instructions')
    print(f'RV32 toggle between two 8-entry tasks: {-(-16 // 4)} pmpcfg writes, {2 * -(-16 // 4)} instructions')
```

</details>

```text id="pmp-out" output-of="pmp_q"
entry 0: pmpaddr=0x200a3f cfg=0x1b -> [0x802800, 0x802a00) 512 bytes
entry 1: pmpaddr=0x2009ff cfg=0x1d -> [0x802000, 0x803000) 4096 bytes
entry 2: pmpaddr=0x4001f cfg=0x1b -> [0x100000, 0x100100) 256 bytes
A1 U r 0x802010 size 4: entry 1 ok
A2 U w 0x802010 size 4: entry 1 fault: no w mcause=7
A3 U x 0x802810 size 4: entry 0 fault: no x mcause=1
A4 U w 0x802810 size 4: entry 0 ok
A5 U r 0x8029fc size 8: entry 0 fault: partial match mcause=5
A6 U r 0x900000 size 4: entry None fault: no match mcause=5
A2 again from M-mode: entry 1 ok: M-mode, entry unlocked
grain read-back: lowest set bit 10, so G=10 and the grain is 4096 bytes
MML LRWX=0010: M rw  U r
MML LRWX=0011: M rw  U rw
MML LRWX=1010: M x   U x
MML LRWX=1111: M r   U r
encodings that let U-mode write: 3; that let M-mode write: 3
RV32 rewrite of  8 entries: 10 CSR writes, 20 instructions
RV32 rewrite of 16 entries: 20 CSR writes, 40 instructions
RV64 rewrite of  8 entries: 9 CSR writes, 18 instructions
RV64 rewrite of 16 entries: 18 CSR writes, 36 instructions
RV32 toggle between two 8-entry tasks: 4 pmpcfg writes, 8 instructions
```

> [!SOLUTION] Show solution
>
> 1. Entry 0 covers 0x802800 to 0x8029FF, inside the code page that entry 1 covers, 0x802000 to 0x802FFF, so two entries overlap there, and the lowest-numbered entry that matches any byte of an access decides ([priority and partial matches](/pmp-as-a-security-boundary#example-b)).
> 2. The load from 0x802010 matches only entry 1, which has R, so it succeeds. The store to the same address also resolves at entry 1, which has no W, so it faults with a store/AMO access fault, exception code 7.
> 3. The fetch from 0x802810 resolves at entry 0, because entry 0 has the lower number although entry 1 would have allowed it. Entry 0 has no X, so the fetch raises an instruction access fault, code 1. The store to 0x802810 also resolves at entry 0 and succeeds.
> 4. The 8-byte load from 0x8029FC starts inside entry 0 and ends at 0x802A03, outside it. Entry 0 matches some bytes but not all, so the access fails irrespective of permissions, with a load access fault, code 5. Entry 1 would have covered every byte, but it never gets to decide. The address is only 4-byte aligned, so this verdict depends on the core: one that splits a misaligned load into two aligned 4-byte accesses checks each part separately, entry 0 then entry 1, and both pass; one without misaligned support raises a load address-misaligned exception, code 4, whose priority against the access fault the specification leaves to the implementation. The specification's own example uses an aligned 8-byte access over a 4-byte entry.
> 5. The load from 0x900000 matches no entry. For S-mode and U-mode a miss is a denial when at least one entry is implemented, so it is a load access fault, code 5, and `mtval` holds 0x900000 as the faulting address.
> 6. When M-mode stores to 0x802010, the matching entry has L clear, so the access succeeds regardless of its bits. Only a locked entry constrains M-mode, which is the subject of the next question.

![An address line from 0x802000 to 0x803000 with a wide bar for entry 1 (R X, 4 KiB) and a narrow bar for entry 0 (R W, 512 bytes from 0x802800 to 0x802A00) drawn above it, because the lower number wins. Six arrows mark the accesses: the load and store at 0x802010 land on entry 1 (load ok, store faults), the fetch and store at 0x802810 land on entry 0 (fetch faults, store ok), the 8-byte load at 0x8029FC, performed as one access, straddles the right edge of entry 0 and faults as a partial match, and the load at 0x900000 falls outside every entry.](figures/priority-partial.svg)

*Figure 1. Entry 0 sits inside entry 1 and decides every access that touches it, including the straddling load.*

<Quiz id="q1" />

### Question 4. You locked the wrong entry {#lock-pitfall}

A boot ROM programs entry 2 as a TOR region over its own code with R and X and sets the lock bit, so that even M-mode cannot write the ROM image in RAM. Entries 0 and 1 are left with L clear and A set to OFF, for later use. Months later a reviewer says the ROM image can still be overwritten by M-mode code that runs after boot. Is the reviewer right, and what should the ROM have done?

> [!SOLUTION] Show solution
>
> 1. Locking entry 2 does two things: writes to its configuration and address register are ignored until reset, and because its mode is TOR, writes to `pmpaddr1`, its lower bound, are ignored as well ([what L freezes](/pmp-as-a-security-boundary#lock)).
> 2. The lock does not freeze entry 1's configuration byte or entry 0. M-mode code can program entry 0 as a NAPOT region over the same addresses with any bits it likes. Entry 0 has the lower number, so it matches first, and since its lock bit is clear every M-mode access that matches it succeeds. The ROM protection is bypassed without touching the locked entry.
> 3. The reviewer is right. A locked entry only protects what no lower-numbered entry with L clear can reach. The ROM should either lock every lower-numbered entry too, with A set to OFF and L set, or place the protected region in the lowest entries so that nothing can shadow it ([the pitfall catalogue](/pmp-as-a-security-boundary#pitfalls)).
> 4. Under Smepmp with MML set the gap closes differently: an entry with L clear is S/U-only, so a shadowing entry 0 would deny M-mode instead of admitting it. Question 8 works through those rules.

![Two PMP entries drawn as bars over an address line; entry 1, unused, is not drawn. Entry 2, locked, covers the ROM with R and X. Entry 0, with L clear and programmed later by M-mode over the same range, sits above it. An arrow for an M-mode store to the ROM hits entry 0 first and is admitted; the locked entry 2 below never decides.](figures/lock-shadow.svg)

*Figure 2. A locked entry protects nothing that a lower-numbered entry with L clear also covers.*

### Question 5. Read the grain off the register {#grain}

Firmware writes zero to the configuration byte of entry 0, writes all ones to `pmpaddr0` and reads back a value whose lowest set bit is bit 10. (a) What is the grain of this core, and what is the smallest region an entry can describe? (b) Which address-matching mode is unavailable? (c) The firmware wants to protect 256 bytes of UART registers at 0x100000, as in Question 3. What can it do?

> [!SOLUTION] Show solution
>
> 1. The grain is $2^{G+2}$ bytes, and the read-back reveals $G$ as the index of the lowest set bit: with the mode OFF, bits $G-1$ down to 0 of `pmpaddr` read as zero. Here $G = 10$, so the grain is $2^{12} = 4096$ bytes ([grain and WARL](/pmp-as-a-security-boundary#grain)).
> 2. The smallest region is one grain, 4 KiB. NA4 is unavailable whenever $G \ge 1$, and in NAPOT mode bits $G-2$ down to 0 read as ones, so a NAPOT entry cannot describe fewer than $2^{G+2}$ bytes either.
> 3. The 256-byte UART region cannot be described exactly. The firmware must protect the whole 4 KiB page that contains it, 0x100000 to 0x100FFF, and whatever else sits in that page gets the same rights. This is a reason to place peripherals that need different rights in different pages, which is how a core with a 4 KiB grain behaves like a page-based MMU for this purpose ([the 4 KiB grain run](/lab-pmp-model-and-qemu#grain)).
> 4. The trade is area: coarser grain means fewer comparator bits per entry, which is why a microcontroller core offers it as a build-time parameter.

### Question 6. A trap handler copies from user memory {#mprv}

An M-mode system-call handler must copy 64 bytes from a buffer whose address the U-mode caller supplied. (a) Why is a plain load in M-mode dangerous here, and which two bits of `mstatus` make the hardware do the check for you? (b) Does the same trick protect the handler's instruction fetches? (c) When paging is on, which privilege mode do the page-table walker's own reads get checked as?

> [!SOLUTION] Show solution
>
> 1. A plain M-mode load succeeds for every address that no locked entry forbids, so a caller can pass the address of firmware memory and have the handler copy secrets out for it. This is the confused-deputy pattern that SMAP on x86 and PAN on Arm address ([the threat](/smepmp-machine-mode-lockdown#threat)).
> 2. Setting `mstatus.MPRV` to 1 with `MPP` holding U makes every load and store be translated and checked as if the current mode were U. The 64-byte copy then faults exactly where the caller's own access would have faulted, and the handler needs no table walk of its own ([MPRV](/pmp-as-a-security-boundary#mprv)).
> 3. MPRV affects loads and stores only. Instruction fetches are still checked as M-mode, so the handler keeps executing its own code. An MRET into a lower privilege mode clears MPRV, so the handler cannot forget it switched on.
> 4. Implicit reads of page-table entries during translation are checked by PMP as if made in S-mode, because the walker acts for the S-mode page tables. A PMP table that denies S-mode access to the page tables makes every translation fault ([which accesses PMP checks](/pmp-as-a-security-boundary#paging)).

### Question 7. Page fault or access fault? {#paging-order}

An S-mode kernel maps a device page with a valid PTE that grants read and write, but the physical address of that page falls in a PMP region that denies S-mode writes. A store to the virtual address runs. (a) Which exception is raised, and why that one? (b) The kernel then fixes the PMP table and retries. Which instruction must M-mode execute after writing the PMP CSRs on a core with paging, and why?

> [!SOLUTION] Show solution
>
> 1. Translation runs first and PMP checks the physical address it produces. The PTE is valid and permits the store, so there is no page fault. The physical address then fails the PMP check and the store raises a store/AMO access fault, exception code 7, with `mtval` holding the virtual address ([translation first, then the physical check](/pmp-as-a-security-boundary#paging)).
> 2. The distinction matters for a monitor: a page fault means the OS's own tables disagreed with the access and the OS can handle it; an access fault from PMP means the OS reached for memory the monitor withheld, which is a policy event, often a security one.
> 3. Implementations may cache PMP results alongside translations, including the identity mappings used in M-mode and Bare mode. After writing PMP CSRs, M-mode must execute `SFENCE.VMA` with both register operands zero so that stale cached decisions are discarded. On a core without paging the check is synchronous and no fence is needed.
> 4. Interviewers add a twist here: the fence is needed even if the PMP change concerns M-mode's own accesses, because the cached identity mapping carries the old PMP verdict.

<Quiz id="q2" />

## Smepmp: rules for machine mode {#smepmp}

Three questions on the extension that makes M-mode obey PMP: the truth table under MML, the boot order with MMWP and RLB, and the fault that stops firmware from running user memory.

### Question 8. Four encodings under MML {#mml-table}

With `mseccfg.MML` set, give what M-mode and U-mode may do with a region whose entry has L R W X equal to 0010, 0011, 1010 and 1111. Then, over all sixteen encodings, count how many let U-mode write and how many let M-mode write.

> [!SOLUTION] Show solution
>
> 1. MML changes the meaning of the lock bit. An entry with L = 1 belongs to M-mode only; an entry with L = 0 belongs to S-mode and U-mode only; and the encodings that were reserved before, W = 1 with R = 0, become shared regions ([MML](/smepmp-machine-mode-lockdown#mml), [shared regions](/smepmp-machine-mode-lockdown#shared)).
> 2. L R W X = 0010 is a shared data region: M-mode may read and write it, U-mode may only read it. With X set as well, 0011, U-mode may read and write too. Neither is executable by anyone.
> 3. L R W X = 1010 is a shared code region: both modes may execute it and neither may read or write it as data. With X set, 1011, M-mode gains read access to it. The all-ones encoding 1111 is read-only for everyone, which is how a boot ROM shares a table with user code.
> 4. Counting over the sixteen encodings, the program finds three that let U-mode write: 0110 and 0111, its own read-write regions, and 0011, the shared read-write region. Three let M-mode write: 1110, its own read-write region, and the shared data regions 0010 and 0011. Writable memory is scarce under MML by design, and no encoding lets M-mode write a region it can also execute.

### Question 9. The boot order {#boot-order}

A boot ROM for a core with Smepmp wants M-mode to be unable to execute or read anything it has not explicitly listed, wants its table frozen, and wants to be able to add one more executable region later, after it has verified a signature. In which order does it set and clear RLB, MML and MMWP and lock its entries, and why does the order matter?

> [!SOLUTION] Show solution
>
> 1. MMWP makes M-mode accesses that match no entry fail, turning the default from allow to deny, and MML makes locked entries M-mode-only. Both are sticky: once set they stay set until reset ([mseccfg](/smepmp-machine-mode-lockdown#mseccfg), [MMWP](/smepmp-machine-mode-lockdown#mmwp)).
> 2. RLB, the rule-locking bypass, lets M-mode edit locked entries. It can only be set while no entry is locked; once an entry is locked with RLB clear, RLB stays clear until reset. Under MML a new executable M-mode rule cannot be added at all unless RLB is set. So the ROM sets RLB first ([RLB](/smepmp-machine-mode-lockdown#rlb)).
> 3. Then it programs and locks its entries, including a locked entry with no permissions over the rest of memory where needed, and sets MML and MMWP. At this point every fetch and load by M-mode must hit a locked entry or a shared region with the matching right, or fault.
> 4. The deferred region is the reason RLB is still set: after the signature check, the ROM adds the locked executable entry for the next stage, which MML would otherwise refuse, and only then clears RLB. From then on no locked rule can be removed or changed and no executable M-mode rule can be added until reset; entries with L clear for S-mode and U-mode tasks remain editable, and new locked non-executable rules, such as a read-write data region for M-mode, can still be added to free entries, which is what a monitor needs ([the boot order](/smepmp-machine-mode-lockdown#boot-order)). Clearing RLB too early makes the next stage unloadable; clearing it too late leaves the table editable by whatever runs next.

### Question 10. Firmware jumps into a user buffer {#fetch-fault}

Under MML, M-mode firmware calls a function pointer that an attacker has overwritten with the address of a U-mode buffer. The buffer lies in an entry with L clear and R, W and X set. What happens, which exception code is raised, and what is the x86 and Arm analogue of this protection?

> [!SOLUTION] Show solution
>
> 1. Under MML an entry with L clear grants rights to S-mode and U-mode only. For an M-mode access it grants nothing, so the fetch from the buffer fails with an instruction access fault, exception code 1, before any instruction from the buffer executes ([MML](/smepmp-machine-mode-lockdown#mml)).
> 2. The same rule stops M-mode from reading or writing the buffer as data unless the entry is one of the shared encodings, which is the SMAP side of the protection: firmware must use MPRV, as in Question 6, to touch user memory deliberately.
> 3. On x86 the analogues are SMEP and SMAP, enabled by bits 20 and 21 of CR4, which fault supervisor fetches and data accesses to user pages. On Arm, PXN marks pages as privileged-execute-never and PAN faults privileged data accesses to user-accessible pages ([SMEP and SMAP](/smepmp-machine-mode-lockdown#smep-smap)).
> 4. What MML does not stop: the overwritten pointer may point into M-mode's own locked code, which is the code-reuse problem that Part VII addresses with control-flow integrity ([what Smepmp does not stop](/smepmp-machine-mode-lockdown#limits)).

<Quiz id="q3" />

## Switching, budgets and silicon {#cost}

Four questions on what PMP costs in cycles, entries and area, and on how one tests a PMP unit.

### Question 11. Forty instructions and a window {#switch-cost}

(a) How many CSR writes and instructions does a full rewrite of 16 PMP entries take on RV32, and how many on RV64, counting one load and one CSR write per register? (b) Two tasks each need 8 entries and the core has 16. How many writes does a switch take if both tasks are kept programmed and only the A fields are toggled? (c) A paper on a snapshot engine for PMP reports 283 cycles for the software rewrite and 12 cycles with the engine. By what factor is the switch faster, and what second problem does the engine remove?

> [!SOLUTION] Show solution
>
> 1. On RV32, 16 entries need 16 address writes and $16/4 = 4$ configuration writes, 20 CSR writes and 40 instructions. On RV64 the 16 configuration bytes fit in 2 registers, so $16 + 2 = 18$ writes and 36 instructions ([what a switch has to write](/pmp-in-practice-reconfiguration-and-limits#csr-writes)).
> 2. Toggling leaves every address register alone and rewrites only configuration bytes: the 16 bytes of both tasks are 4 registers on RV32, 8 instructions instead of 40 ([cheaper switches](/pmp-in-practice-reconfiguration-and-limits#toggle)).
> 3. The PMP Snapshot Engine of Larmann and colleagues, published at DATE 2026, stores complete snapshots of all entries in a small memory and loads one into the PMP registers in a single cycle. Their measurement on a CV32E40S core gives 283 cycles for the software rewrite of 16 regions and 12 with the engine, a factor of about 24, which the paper states as 23.8 ([the snapshot engine](/pmp-in-practice-reconfiguration-and-limits#snapshot-engine)).
> 4. The second problem is the window. During the 40-instruction rewrite the table is a mixture of the old and the new task, and a fault that skips a single instruction leaves one entry stale; the paper shows that one skipped instruction suffices at task initialisation. A one-cycle load has no such window, and parity over the snapshot catches corrupted entries ([the inconsistent window](/pmp-in-practice-reconfiguration-and-limits#window)). The price is area: 5.4% of the core for an engine with 8 slots in their 40 nm synthesis.

### Question 12. How many enclaves fit? {#entry-budget}

A Keystone-style security monitor keeps one PMP entry for its own memory, one for the operating system's view of all memory, and gives each running enclave one entry for its memory and one for the buffer it shares with the host. How many enclaves can run at once on a core with 16 entries, and on one with 8? What does the monitor do when the budget runs out?

> [!SOLUTION] Show solution
>
> 1. The monitor's own entry sits at the highest priority and the OS entry at the lowest, two entries. Each enclave costs two more, so with 16 entries $(16 - 2)/2 = 7$ enclaves can be resident, and with 8 entries $(8 - 2)/2 = 3$ ([entry budgets](/pmp-in-practice-reconfiguration-and-limits#entry-budget)).
> 2. The numbers are real: the specification allows 0, 16 or 64 entries, the QEMU virt machine and most application cores offer 16, and the default Rocket configuration offers 8.
> 3. Beyond the budget the monitor must multiplex: on each switch it reprograms an enclave's entries from a table in memory, paying the rewrite cost of Question 11 and reopening the inconsistent window, or it refuses to create the enclave. Keystone also uses the entries dynamically, enabling an enclave's region and disabling the OS entry's permissions on entry, and reversing them on exit ([how a monitor uses the table](/pmp-as-a-security-boundary#monitor)).
> 4. An interviewer then asks for the escape routes: more entries in silicon (64 is allowed), coarser isolation that groups enclaves, or a different mechanism such as [supervisor domains](/confidential-vms-tdx-cca-cove#cove) or capabilities, which Questions 17 to 22 cover.

### Question 13. What do 16 entries cost in silicon? {#area}

A published synthesis of the Ibex core in a 45 nm library reports 57.3 kGE for the baseline core and 81.4 kGE with 16 PMP entries and Smepmp, of which the PMP block itself is 17.5 kGE. (a) What is the relative increase, and what is the PMP block per entry? (b) Why does the rest of the increase not belong to the PMP block? (c) Why does a range check scale linearly with the entry count, and what would make it worse?

> [!SOLUTION] Show solution
>
> 1. The increase is $81.4 - 57.3 = 24.1$ kGE, which is $24.1/57.3 = 42\%$ of the baseline. The PMP block is $17.5/16 \approx 1.1$ kGE per entry, about the size of a small ALU for the whole block ([what the entries cost in silicon](/pmp-in-practice-reconfiguration-and-limits#area)). Riedel and colleagues at lowRISC report these figures in their 2025 comparison of CHERIoT and PMP in Ibex.
> 2. The remaining 6.6 kGE sit in the CSR file, which grows from 7.4 to 13.7 kGE to hold the address and configuration registers, and in the control logic around them. The comparators account for only part of the price; the registers that store the entries account for the rest.
> 3. Each entry compares the access address against its bounds independently, and the priority encoder that picks the lowest match grows with the number of entries, so the logic grows linearly with the count ([the priority encoder](/lab-pmp-checker-in-systemverilog#priority-encoder), [what the unit costs](/lab-pmp-checker-in-systemverilog#cost)). Three parallel channels, as Ibex has for instruction fetch and data, multiply it.
> 4. Finer grain makes it worse, since every comparator bit below the grain is saved by a coarse grain; and TOR regions need a comparison against the previous entry's address as well, which is why some cores limit the modes they implement.

### Question 14. Testing a PMP unit {#testing}

You are handed a SystemVerilog PMP unit with 16 entries and asked how you would gain confidence in it. The designer mentions that the unit matches an access if any byte of it falls in an entry. (a) Construct an access that this unit decides wrongly. (b) Describe the test plan you would run, and what a formal argument would add.

> [!SOLUTION] Show solution
>
> 1. The specification's own example: an entry covering the four bytes 0xC to 0xF and an 8-byte access starting at 0x8, which spans the bytes 0x8 to 0xF and so overlaps the entry. The access touches bytes inside the entry, so an any-byte unit matches and, if the entry grants the right, allows it. The specification requires the matching entry to cover all bytes, so the correct decision is a fault. The same shape appears in Question 3 as the 8-byte load at 0x8029FC under the single-access premise ([planting bugs](/lab-pmp-checker-in-systemverilog#planted-bugs)).
> 2. The plan: a golden model in software that implements the rules as text, a generator with a fixed seed that produces hundreds of scenarios covering every mode, every overlap pattern and accesses that straddle each boundary, and a testbench that compares the unit's decision with the model's for every vector ([the golden model and the testbench](/lab-pmp-checker-in-systemverilog#golden-model), [a random campaign](/lab-pmp-checker-in-systemverilog#random-campaign)).
> 3. Then plant bugs: any-byte matching, a priority encoder that prefers the highest entry, a lock that forgets `pmpaddr(i-1)` in TOR mode. A campaign that catches none of them is too weak, whatever its coverage number says.
> 4. A formal tool adds exhaustiveness: with the model written as assertions, equivalence or bounded model checking proves that for every address, size, mode and table the unit's decision equals the model's, which no finite campaign can do ([how you would prove it](/lab-pmp-checker-in-systemverilog#formal)). The gap it leaves is the model itself: if the model misreads the specification, both agree and both are wrong, which is why the model is also cross-checked against an independent implementation such as QEMU ([the lab's cross-check](/lab-pmp-model-and-qemu#model)).

<Quiz id="q4" />

## Aliasing: the address the check never sees {#aliasing}

Two questions on an attack that leaves PMP's logic intact and changes what an address means.

### Question 15. The firmware behind a mirror {#alias-attack}

A toy SoC has 2 MiB of physical address space but only 1 MiB of DRAM, and its memory controller does not wire address bit 20. Firmware occupies 64 KiB at 0x080000 under a PMP entry that denies S-mode and U-mode everything; a second entry gives the OS the whole 2 MiB. (a) Which address does an OS write to in order to change the firmware word at 0x080000, and why does PMP allow it? (b) How does the OS discover the ignored bit without reading firmware memory? (c) A second controller XORs bit 20 into bit 12 instead of dropping it. What changes?

A model of the controller and the PMP table runs the attack and two defences.

```python id="alias-core"
def find_alias_mask(mem, own):
    """Write a marker at an address the attacker owns, then read it back with one bit flipped, then two."""
    mem.store(own, 0xA5A5)
    single = [1 << k for k in range(SPACE_BITS)]
    pairs = [1 << k | 1 << j for k in range(SPACE_BITS) for j in range(k)]
    for mask in single + pairs:
        if mem.load(own ^ mask) == 0xA5A5:
            return mask
    return 0


FIRMWARE, OS_BASE = 0x080000, 0x100000     # 64 KiB of firmware; the OS owns the upper half of the space
TABLE = [((FIRMWARE >> 2) | 0x1FFF, NAPOT << 3),                 # entry 0: firmware, no S/U rights, M-mode free
         (0x3FFFF, NAPOT << 3 | R | W | X)]                       # entry 1: all 2 MiB for the OS
DEFENCE = [TABLE[0], ((OS_BASE >> 2) | 0x1FFFF, NAPOT << 3 | L), TABLE[1]]   # deny the unpopulated half
```

<details><summary>Full program</summary>

```python id="alias-full"
"""A toy SoC whose memory controller ignores one address bit, so two physical addresses reach one DRAM
cell, and a PMP table that checks the address as issued. The attacker finds the ignored bit from its own
memory, computes the alias of the firmware region and writes through it; then two defences are tried.
Everything is a model: 2 MiB of address space, 1 MiB of DRAM, no real hardware."""
SPACE_BITS, DRAM_BITS = 21, 20              # 2 MiB of addresses, 1 MiB of cells
NAPOT, R, W, X, L = 3, 1, 2, 4, 0x80


class Controller:
    def __init__(self, fold):
        self.cells = {}
        self.fold = fold                    # fold(addr) -> cell index: the hardware's address decoder

    def store(self, addr, value):
        self.cells[self.fold(addr)] = value

    def load(self, addr):
        return self.cells.get(self.fold(addr), 0)


def ignore_bit(addr):                       # variant A: bit 20 is simply not wired
    return addr & ~(1 << DRAM_BITS)


def xor_fold(addr):                         # variant B: bit 20 is XORed into bit 12
    return (addr & (1 << DRAM_BITS) - 1) ^ (((addr >> DRAM_BITS) & 1) << 12)


def napot(pmpaddr):
    ones = 0
    while (pmpaddr >> ones) & 1:
        ones += 1
    base = (pmpaddr >> (ones + 1)) << (ones + 3)
    return base, base + (1 << (ones + 3))


def pmp_allows(entries, mode, op, addr):
    """Lowest matching entry decides; a 4-byte aligned access never splits here."""
    for a, cfg in entries:
        lo, hi = napot(a)
        if lo <= addr < hi:
            if mode == 'M' and not cfg & L:
                return True
            return bool(cfg & {'r': R, 'w': W, 'x': X}[op])
    return mode == 'M'


def find_alias_mask(mem, own):
    """Write a marker at an address the attacker owns, then read it back with one bit flipped, then two."""
    mem.store(own, 0xA5A5)
    single = [1 << k for k in range(SPACE_BITS)]
    pairs = [1 << k | 1 << j for k in range(SPACE_BITS) for j in range(k)]
    for mask in single + pairs:
        if mem.load(own ^ mask) == 0xA5A5:
            return mask
    return 0


FIRMWARE, OS_BASE = 0x080000, 0x100000     # 64 KiB of firmware; the OS owns the upper half of the space
TABLE = [((FIRMWARE >> 2) | 0x1FFF, NAPOT << 3),                 # entry 0: firmware, no S/U rights, M-mode free
         (0x3FFFF, NAPOT << 3 | R | W | X)]                       # entry 1: all 2 MiB for the OS
DEFENCE = [TABLE[0], ((OS_BASE >> 2) | 0x1FFFF, NAPOT << 3 | L), TABLE[1]]   # deny the unpopulated half

if __name__ == '__main__':
    for name, fold in (('ignored bit', ignore_bit), ('xor fold', xor_fold)):
        mem = Controller(fold)
        mem.store(FIRMWARE, 0xC0DE)          # firmware stores its measurement key here
        mask = find_alias_mask(mem, 0x120000)
        print(f'{name}: the marker reappears when the address is XORed with {mask:#x}')
        alias = FIRMWARE ^ mask
        print(f'  alias of {FIRMWARE:#x} is {alias:#x}; same cell: {fold(alias) == fold(FIRMWARE)}')
        direct = pmp_allows(TABLE, 'S', 'w', FIRMWARE)
        via = pmp_allows(TABLE, 'S', 'w', alias)
        print(f'  S-mode store to {FIRMWARE:#x}: {"allowed" if direct else "denied"}; '
              f'to {alias:#x}: {"allowed" if via else "denied"}')
        if via:
            mem.store(alias, 0xBAD)
        print(f'  firmware word read at {FIRMWARE:#x} by M-mode: {mem.load(FIRMWARE):#x}')
        print(f'  with the deny entry: store to {alias:#x} '
              f'{"allowed" if pmp_allows(DEFENCE, "S", "w", alias) else "denied"}')
    n_ignored = 2
    print(f'with {n_ignored} ignored bits every cell has {2 ** n_ignored - 1} other addresses')
```

</details>

```text id="alias-out" output-of="alias_q"
ignored bit: the marker reappears when the address is XORed with 0x100000
  alias of 0x80000 is 0x180000; same cell: True
  S-mode store to 0x80000: denied; to 0x180000: allowed
  firmware word read at 0x80000 by M-mode: 0xbad
  with the deny entry: store to 0x180000 denied
xor fold: the marker reappears when the address is XORed with 0x101000
  alias of 0x80000 is 0x181000; same cell: True
  S-mode store to 0x80000: denied; to 0x181000: allowed
  firmware word read at 0x80000 by M-mode: 0xbad
  with the deny entry: store to 0x181000 denied
with 2 ignored bits every cell has 3 other addresses
```

> [!SOLUTION] Show solution
>
> 1. The controller selects a cell from address bits 19 to 0, so 0x080000 and 0x180000 reach the same cell. PMP checks the address as the hart issued it: 0x180000 lies outside the firmware entry and inside the OS entry, which grants W, so the store proceeds and the controller writes the firmware's cell ([aliasing](/memory-aliasing-attacks-on-pmp)).
> 2. Discovery needs only memory the attacker owns. It writes a marker at one of its own addresses and reads it back with each address bit flipped; the bit whose flip still shows the marker is the one the controller ignores. In the model the mask 0x100000 does it, after at most 21 single-bit probes. With two bits unwired every cell has $2^2 - 1 = 3$ other addresses.
> 3. The XOR-folding controller maps 0x180000 to a different cell than 0x080000, so single-bit flips find nothing, but flipping bits 20 and 12 together, mask 0x101000, does. An address-mapping function makes the search longer, since the attacker must try pairs of bits as well as single bits, but an alias still exists and is still found. The paper that demonstrated this against real RISC-V boards, by Louka and colleagues at the Microarchitecture Security Conference in 2026, created the aliases through a rogue memory-module configuration, in the manner of their earlier BadRAM work against AMD SEV-SNP confidential virtual machines, which rewrote the module's own description of its size, and used them to read a Keystone enclave's memory and extract the platform's measurement key.
> 4. Two defences appear in the output. A locked PMP entry with no permissions over the unpopulated half of the address space makes the aliased store fail, at the cost of one entry per unpopulated range and of knowing where those ranges are. A platform fix is better: the controller or its physical memory attributes should refuse accesses to addresses beyond the installed memory, and firmware should check the memory configuration at boot, which is the mitigation the paper proposes.

![Two address bit strings, 0x080000 and 0x180000, differing only in bit 20, drawn above a memory controller box that drops bit 20 and sends both to the same DRAM cell. Above the controller a PMP box checks each address as issued: the first is inside the firmware entry and denied, the second is inside the OS entry and allowed.](figures/alias.svg)

*Figure 3. PMP judges the address the hart issued; the controller decides which cell it reaches.*

### Question 16. True or false, and the cheap defence {#alias-defences}

Decide and justify: (a) Locking the firmware's PMP entry prevents the aliasing attack of Question 15. (b) Smepmp's MMWP prevents it. (c) Which single addition protects against every alias of the firmware region at the lowest cost, and what does it assume?

> [!SOLUTION] Show solution
>
> 1. False. Locking changes who may edit the entry and whether M-mode is bound by it. The attack never touches the entry; it uses an address the entry does not cover, so the lock is irrelevant ([aliasing defences](/memory-aliasing-attacks-on-pmp)).
> 2. False. MMWP denies M-mode accesses that match no entry. The aliased store is an S-mode store that matches the OS entry, so MMWP never sees a miss. Smepmp constrains what machine mode may touch, while aliasing exploits the gap between the address that is checked and the cell that is reached.
> 3. The cheapest architectural addition is to make unpopulated addresses inaccessible at the platform level, through the physical memory attributes or the controller's decoder, so that no alias exists to reach. It costs no PMP entries and assumes the platform knows its installed memory, which is why a boot-time check of the memory configuration is part of the fix. Where the platform cannot be changed, a locked deny entry per unpopulated range does the job at the cost of entries ([aliasing defences](/memory-aliasing-attacks-on-pmp), [what region checks do not cover](/isolation-primitives-mpu-pmp-mmu#coverage-gaps)).

<Quiz id="q5" />

## CHERI: capabilities and their compression {#cheri}

Six questions on protection carried by the pointer: bounds and tags, compressed bounds in two formats, sealing, revocation and the cost against PMP.

### Question 17. An overflow and a forged pointer {#bounds-and-tags}

A C function holds a capability to a 16-byte buffer at 0x1000 and writes a byte at index 16. A second function receives a capability to a 256-byte structure at 0x1000 with read and write permission and tries, in order, to derive a capability to 0x1080 of length 256 bytes, to add execute permission, and to overwrite the capability in memory with eight bytes of data. For each step say what the hardware does, and name the exception where one is raised.

> [!SOLUTION] Show solution
>
> 1. The store at index 16 targets 0x1010, which is the top of the buffer's bounds [0x1000, 0x1010). The bounds check fails before the store and raises a capability exception with the length-violation cause. A stack canary would have detected the write only later, at function return, and only if the write reached the canary ([bounds](/cheri-capabilities#bounds)).
> 2. Deriving [0x1080, 0x1180) from [0x1000, 0x1100) asks for a top above the source's top. CSetBounds produces the requested capability with its tag cleared, because the result exceeds the source; monotonicity allows only shrinking ([monotonicity](/cheri-capabilities#monotonicity)). Dereferencing the result later raises a tag violation.
> 3. Permissions are changed with CAndPerm, a bitwise AND with the old permissions, so execute cannot be added to a capability that lacks it; the result simply lacks it ([permissions](/cheri-capabilities#permissions)).
> 4. Storing eight bytes of data over a capability in memory clears the tag of that memory word. Whatever bit pattern the attacker writes, loading it back yields an untagged value, and using it as a pointer raises a tag violation. Forging a capability from data is impossible by construction ([the tag](/cheri-capabilities#tag)).

### Question 18. Round the bounds, CHERIoT style {#cheriot-bounds}

CHERIoT packs a 32-bit address and all metadata into 64 bits, with a 4-bit exponent and 9-bit base and top fields. A program requests bounds for 3000 bytes starting at 0x4005 and derives a capability. (a) What exponent is chosen, what bounds result, and how many bytes of padding does the allocator see? (b) What is the representable range, and what happens to a copy of the capability whose address is moved to base + 3100, to base + 4095 and to base + 4096? (c) Why can a request of 511 bytes always be exact while 512 bytes cannot always be?

The program encodes the request, walks the pointer out of bounds, does the same for the 128-bit format of Question 19, and ends with the revocation sweep of Question 21.

```python id="cheri-core"
def cheriot_bounds(base, length):
    """CSetBounds: smallest exponent e with the rounded length in 511 units; returns (e, base, top)."""
    e = max(0, length.bit_length() - MW)
    while True:
        e_eff = 24 if e > 14 else e
        lo, hi = align(base, 1 << e_eff), align(base + length, 1 << e_eff, up=True)
        if (hi - lo) >> e_eff <= (1 << MW) - 1 or e_eff == 24:
            return e_eff, lo, hi
        e += 1


def cheriot_rep_range(lo, e):
    """Addresses that decode to the same bounds: [base, base + 2^(e+9)), everything when e = 24."""
    return (0, 1 << 32) if e == 24 else (lo, lo + (1 << (e + MW)))
```

<details><summary>Full program</summary>

```python id="cheri-full"
"""CHERI questions worked by code: bounds requests rounded in the CHERIoT 64-bit format and in the
128-bit CHERI Concentrate format, a pointer walking out of its representable range, a quarantine-and-sweep
revocation over a toy heap, and the size of the revocation metadata. Integer arithmetic only."""
MW = 9                                           # CHERIoT: 9-bit B and T windows


def align(x, step, up=False):
    return -(-x // step) * step if up else x // step * step


def cheriot_bounds(base, length):
    """CSetBounds: smallest exponent e with the rounded length in 511 units; returns (e, base, top)."""
    e = max(0, length.bit_length() - MW)
    while True:
        e_eff = 24 if e > 14 else e
        lo, hi = align(base, 1 << e_eff), align(base + length, 1 << e_eff, up=True)
        if (hi - lo) >> e_eff <= (1 << MW) - 1 or e_eff == 24:
            return e_eff, lo, hi
        e += 1


def cheriot_rep_range(lo, e):
    """Addresses that decode to the same bounds: [base, base + 2^(e+9)), everything when e = 24."""
    return (0, 1 << 32) if e == 24 else (lo, lo + (1 << (e + MW)))


def cheri128_bounds(base, length):
    """CSetBounds for CHERI-128: below 4 KiB exact; above, bounds are multiples of 2^(E+3)."""
    E = (length >> 13).bit_length()
    if E == 0 and not (length >> 12) & 1:
        return 0, 1, base, base + length         # internal exponent off: byte precision
    while True:
        g = 1 << (E + 3)
        lo, hi = align(base, g), align(base + length, g, up=True)
        if hi - lo < 1 << (E + 13):
            return E, g, lo, hi
        E += 1


class Heap:
    """A toy heap of 16-byte granules with a shadow bit per granule, as CHERIvoke paints it."""
    def __init__(self, base, size):
        self.base, self.size, self.shadow = base, size, set()

    def free(self, lo, hi):                      # quarantine: paint the granules, keep the memory
        self.shadow |= {g for g in range((lo - self.base) // 16, (hi - self.base) // 16)}

    def sweep(self, caps):                       # clear the tag of every capability whose base is painted
        return [(name, lo, hi, tag and (lo - self.base) // 16 not in self.shadow) for name, lo, hi, tag in caps]


if __name__ == '__main__':
    for b, n in ((0x4005, 3000), (0x7001, 600), (0x1000, 511), (0x1000, 512), (0x20000, 20000)):
        e, lo, hi = cheriot_bounds(b, n)
        r0, r1 = cheriot_rep_range(lo, e)
        print(f'CHERIoT base={b:#x} len={n}: e={e} bounds=[{lo:#x}, {hi:#x}) len={hi - lo} pad={hi - lo - n}'
              f' align={1 << e} rep=[{r0:#x}, {r1:#x})')
    e, lo, hi = cheriot_bounds(0x4005, 3000)
    for p in (lo + 3100, lo + 4095, lo + 4096):
        r0, r1 = cheriot_rep_range(lo, e)
        state = 'in bounds' if lo <= p < hi else 'out of bounds, tag kept' if r0 <= p < r1 else 'tag cleared'
        print(f'  pointer {p:#x}: {state}')
    for b, n in ((0x20000, 20000), (0x1001, 1000), (0x400000, 1048577)):
        E, g, lo, hi = cheri128_bounds(b, n)
        print(f'CHERI-128 base={b:#x} len={n}: E={E} align={g} bounds=[{lo:#x}, {hi:#x}) pad={hi - lo - n}')
    heap = Heap(0x1000, 0x100)
    caps = [('pA', 0x1000, 0x1040, True), ('pB', 0x1040, 0x1080, True), ('pB+16', 0x1050, 0x1080, True),
            ('pC', 0x1080, 0x10C0, True), ('pB_reg', 0x1040, 0x1080, True)]
    heap.free(0x1040, 0x1080)
    print(f'free(B): granules painted {sorted(heap.shadow)}')
    for name, lo, hi, tag in heap.sweep(caps):
        print(f'  after sweep {name:6} [{lo:#x}, {hi:#x}) tag={int(tag)}')
    heap_bytes = 228 * 1024
    print(f'shadow bits for a {heap_bytes // 1024} KiB heap: 16 B granule {heap_bytes // 16 // 8} bytes,'
          f' 8 B granule {heap_bytes // 8 // 8} bytes = 1/{heap_bytes // (heap_bytes // 8 // 8)} of the heap')
```

</details>

```text id="cheri-out" output-of="cheri_q"
CHERIoT base=0x4005 len=3000: e=3 bounds=[0x4000, 0x4bc0) len=3008 pad=8 align=8 rep=[0x4000, 0x5000)
CHERIoT base=0x7001 len=600: e=1 bounds=[0x7000, 0x725a) len=602 pad=2 align=2 rep=[0x7000, 0x7400)
CHERIoT base=0x1000 len=511: e=0 bounds=[0x1000, 0x11ff) len=511 pad=0 align=1 rep=[0x1000, 0x1200)
CHERIoT base=0x1000 len=512: e=1 bounds=[0x1000, 0x1200) len=512 pad=0 align=2 rep=[0x1000, 0x1400)
CHERIoT base=0x20000 len=20000: e=6 bounds=[0x20000, 0x24e40) len=20032 pad=32 align=64 rep=[0x20000, 0x28000)
  pointer 0x4c1c: out of bounds, tag kept
  pointer 0x4fff: out of bounds, tag kept
  pointer 0x5000: tag cleared
CHERI-128 base=0x20000 len=20000: E=2 align=32 bounds=[0x20000, 0x24e20) pad=0
CHERI-128 base=0x1001 len=1000: E=0 align=1 bounds=[0x1001, 0x13e9) pad=0
CHERI-128 base=0x400000 len=1048577: E=8 align=2048 bounds=[0x400000, 0x500800) pad=2047
free(B): granules painted [4, 5, 6, 7]
  after sweep pA     [0x1000, 0x1040) tag=1
  after sweep pB     [0x1040, 0x1080) tag=0
  after sweep pB+16  [0x1050, 0x1080) tag=0
  after sweep pC     [0x1080, 0x10c0) tag=1
  after sweep pB_reg [0x1040, 0x1080) tag=0
shadow bits for a 228 KiB heap: 16 B granule 1824 bytes, 8 B granule 3648 bytes = 1/64 of the heap
```

> [!SOLUTION] Show solution
>
> 1. The length 3000 needs 12 bits, and the fields hold 9, so the exponent is $12 - 9 = 3$: bounds become multiples of $2^3 = 8$ bytes. The base 0x4005 rounds down to 0x4000 and the top $\text{0x4005} + 3000 = \text{0x4BBD}$ rounds up to 0x4BC0 as the top. The length is $\text{0x4BC0} - \text{0x4000} = 3008$ bytes, 376 units of 8, within the 511 the fields allow, so no further coarsening is needed. The allocator sees 8 bytes of padding ([bounds with a 9-bit mantissa](/cheriot-for-microcontrollers#bounds), [encoding a request](/cheri-compressed-bounds#set-bounds)).
> 2. The representable range is $[\text{base}, \text{base} + 2^{e+9})$, here [0x4000, 0x5000): the 4096 addresses whose decoding gives the same bounds. The copy at base + 3100, address 0x4C1C, is out of bounds but representable: it keeps its tag, and a dereference raises a length violation. The copy at base + 4095 is the last representable address. At base + 4096, address 0x5000, the address leaves the range, so the address-setting instruction clears the tag ([the representable range](/cheri-compressed-bounds#representable-range)).
> 3. Below 512 bytes the exponent is 0 and the fields address single bytes, so any base and length are exact. At 512 bytes the length needs 10 bits and the exponent becomes 1, so the base and top must be even; the request at 0x1000 happens to be exact, but one at 0x1001 would gain two bytes of padding, one at each end. CHERIoT's specification says the same: objects up to 511 bytes are always precise.
> 4. The exponent 24 is the escape for the whole address space: the encoded field value 15 means 24, which lets the root capability span $2^{32}$ bytes with 9-bit fields ([a capability in 64 bits](/cheriot-for-microcontrollers#format)).

![A number line from 0x4000 up to 0x5000, left to right. The request from 0x4005 to 0x4BBD is a dark bar; the rounded bounds from 0x4000 to 0x4BC0 extend it by 5 bytes on the left and 3 on the right, marked as padding; a lighter bar labelled representable range covers the whole line up to 0x5000 at the right. Three pointer marks: 0x4C1C out of bounds but tagged, 0x4FFF the last representable address, 0x5000 tag cleared.](figures/cheriot-bounds.svg)

*Figure 4. The 3000-byte request at 0x4005 under the CHERIoT encoding: rounded bounds, padding, and the representable range of 4096 bytes.*

### Question 19. The same request in 128 bits {#cheri128}

The 128-bit CHERI Concentrate format of CHERI-RISC-V keeps 14 bits of mantissa and an internal exponent (Morello uses the same scheme with a 16-bit mantissa, so it stays byte-precise up to 16 KiB). (a) For a request of 20000 bytes at 0x20000, what alignment do the bounds need, and how much padding results? (b) For 1000 bytes at 0x1001? (c) An allocator asks for $2^{20} + 1$ bytes at 0x400000 and derives the capability. What happens, and which two instructions let an allocator avoid the surprise?

> [!SOLUTION] Show solution
>
> 1. Lengths below 4096 bytes use the exponent 0 and byte precision, so the 1000-byte request at 0x1001 is exact with no alignment requirement ([the 128-bit format](/cheri-compressed-bounds#cheri-128)).
> 2. For 20000 bytes the exponent is $E = 2$, since the length's highest bit must land in the window, and the bounds must be multiples of $2^{E+3} = 32$ bytes. Both 0x20000 and $\text{0x20000} + 20000 = \text{0x24E20}$ are multiples of 32, so the padding is zero, but a base of 0x20010 would have been rounded down and the length padded. The same request under the 9-bit CHERIoT fields needed alignment 64 and 32 bytes of padding, as the output shows: fewer mantissa bits mean coarser bounds.
> 3. For $2^{20} + 1$ bytes the exponent is 8 and the alignment 2048 bytes. The top $\text{0x400000} + 2^{20} + 1$ rounds up to 0x500800, so the capability covers 2047 bytes the program never asked for, and a neighbouring allocation placed there would be reachable through it. This is why allocators pad and align large objects ([alignment, padding and the allocator](/cheri-compressed-bounds#alignment)).
> 4. The instructions CRRL (round representable length) and CRAM (representable alignment mask) compute, for a requested length, the smallest length and the base alignment that give exact bounds, so the allocator sizes and aligns the block before it derives the capability and the exact set-bounds instruction never traps.

<Quiz id="q6" />

### Question 20. Sealed, sentry, invoked {#sealing}

(a) A compartment hands a client a sealed capability to its private data. Can the client load through it, and can it change its address? (b) What is a sentry, and why do function returns use one? (c) Describe what the invoke instruction checks when the client calls the compartment with a sealed code and a sealed data capability.

> [!SOLUTION] Show solution
>
> 1. A sealed capability carries an object type and is immutable: loads and stores through it raise a seal violation, and so does changing its address or bounds. The client can only store it, pass it on and present it to an instruction that unseals, which needs a capability with the unseal permission for that type. The seal makes the capability a token the client holds but cannot use ([sealing](/cheri-sealing-and-temporal-safety#sealing)).
> 2. A sentry is a sealed entry capability: a code capability that can only be jumped to, so that the target's bounds and permissions are installed as the new program counter capability without the caller being able to read or alter the code it points to. A jump-and-link creates one for the return address, so a callee holds a return capability it can only return through; it cannot derive a data pointer into the caller's code or redirect it ([sentries](/cheri-sealing-and-temporal-safety#sentries)). CHERIoT adds the caller's interrupt state to the sentry's type, so returning restores it.
> 3. The invoke instruction takes a sealed code capability and a sealed data capability. It checks that both are tagged, that both are sealed with the same object type, that both carry the invoke permission, that the code one is executable and the data one is not, and that the entry address lies within the code bounds. It then unseals both at once, jumps to the code and places the unsealed data capability in a register the callee expects. The compartment's private data becomes reachable only together with the compartment's code ([a compartment call](/cheri-sealing-and-temporal-safety#compartment-call)).
> 4. The interviewer's follow-up is about the caller's own secrets: the callee receives the caller's register file, so a compartment switch routine clears or saves what the callee must not see, which is what the CHERIoT switcher does ([what a compartment call does](/cheriot-for-microcontrollers#call)).

### Question 21. Freeing memory safely {#revocation}

A heap holds objects A, B and C of 64 bytes each from 0x1000 upward. Five capabilities exist: to A, to B, to B + 16 bytes, to C, and a copy of B's capability in a register. The program frees B. (a) Why do bounds and tags alone not stop a use after free? (b) Trace what quarantine-and-sweep revocation does to the five capabilities. (c) For a 228 KiB heap, how many bytes of revocation metadata does a 16-byte granule need, and an 8-byte granule? (d) How does CHERIoT reach the same guarantee without a sweep?

> [!SOLUTION] Show solution
>
> 1. The capability to B stays tagged and in bounds after B is freed. If the allocator reuses B's bytes for a new object, the old capability reads and writes the new object: spatial safety says nothing about time ([why bounds do not stop a dangling pointer](/cheri-sealing-and-temporal-safety#use-after-free)).
> 2. Revocation first quarantines B so it cannot be reused, and paints one shadow bit per granule of B, granules 4 to 7 of the 16-byte grid. A sweep then visits every capability in memory and registers and clears the tag of each whose base falls on a painted granule. Of the five, the capability to B, the interior one to B + 16 and the copy in the register lose their tags, because the check uses the base rather than the current address and so catches interior pointers; A and C keep theirs. Only then is B returned to the allocator ([quarantine and sweep](/cheri-sealing-and-temporal-safety#revocation)).
> 3. With 16-byte granules the heap has $228 \times 1024 / 16 = 14592$ granules and the bitmap is $14592 / 8 = 1824$ bytes. With 8-byte granules it is 3648 bytes, exactly $1/64$ of the heap, the 1.56% that CHERIoT reports for its revocation bits. CHERIvoke, which introduced the shadow bitmap on CHERI, sweeps when the quarantine reaches a quarter of the heap and reports 4.7% average execution-time overhead on SPEC CPU2006; Cornucopia moves the sweep into the kernel and reports 5.8% sequentially and 1.9% with the sweep offloaded ([Cornucopia](/cheri-sealing-and-temporal-safety#cornucopia)).
> 4. CHERIoT checks the revocation bit on every capability load instead: when a tagged capability is loaded, the hardware reads the bit of the granule holding the capability's base and clears the tag in the pipeline if it is set. A dangling capability becomes unusable as soon as `free` returns, and the sweep that clears the bits for reuse runs in the background ([the load filter](/cheriot-for-microcontrollers#load-filter)).

<Quiz id="q7" />

### Question 22. CHERIoT or PMP for a microcontroller? {#cheriot-vs-pmp}

A team must isolate a dozen components on a 32-bit microcontroller and asks you to compare PMP compartments with CHERIoT. Give the comparison an interviewer expects: granularity, what each stops, switch cost, memory, and area, with the published figures you know and their caveats.

> [!SOLUTION] Show solution
>
> 1. Granularity. PMP isolates regions: 16 entries, shared by every task and by the monitor, each describing an aligned range. CHERIoT isolates objects: every pointer carries byte-precise bounds up to 511 bytes and rounded bounds above, so a compartment can hand another a single buffer, or a single byte of a device register, without a table entry ([what it costs against PMP](/cheriot-for-microcontrollers#cost)).
> 2. What each stops. PMP stops a task from touching memory outside its regions; within a region a buffer overflow or a dangling pointer is invisible to it. CHERIoT stops spatial errors at every pointer, stops forgery through the tag, stops use after free through the load filter, and confines a compartment's fault to that compartment, which the RTOS restarts; its case study restarts a network stack in about 0.27 seconds.
> 3. Switch cost. A PMP-based domain switch measured on a small RISC-V SoC takes 446 to 479 cycles with a full table rewrite, and the tables are the budget of Question 12. A CHERIoT cross-compartment call takes 209 cycles on average for an empty call, more when the callee's stack must be zeroed, and compartments are limited by memory rather than by entries: the RTOS reports 83 bytes of fixed overhead per added compartment. The two measurements come from different cores and different operations, so quote them as orders of magnitude.
> 4. Area. In the lowRISC synthesis of Question 13, Ibex grows from 57.3 kGE to 81.4 with 16 PMP entries and Smepmp, and to 90.3 kGE with CHERIoT, 11% more than the PMP variant, with the register file nearly doubling to hold 64-bit capabilities. The CHERIoT paper's own 28 nm synthesis puts CHERIoT with its load filter about 4.5% above PMP. Memory costs come on top: one tag bit per 8 bytes and the revocation bits. At the system level both are small, 0.6% against 1% of the OpenTitan chip's logic, because security peripherals dominate it.
> 5. The caveat an interviewer wants to hear: CHERIoT needs the whole toolchain and RTOS to be capability-aware, and legacy binaries do not run unchanged; PMP needs only a monitor. Which matters more depends on whether the dozen components are yours to recompile.

## Other initiators: DMA, worlds and the IOPMP {#bus}

Four questions on accesses that never pass through the hart's PMP: a DMA engine's transfers, the IOMMU that translates them, the World IDs that tag them and the IOPMP that filters them.

### Question 23. The IOMMU is on and the data still leaks {#thunderclap}

A laptop enables its IOMMU for every Thunderbolt device. A network driver allocates 2 KiB packet buffers from the kernel's general allocator and maps each for the device. (a) How much memory beyond the buffer can the device read or write, and why? (b) The kernel defers IOMMU invalidations in a queue of 256 entries flushed every 10 ms. What does a malicious device gain from that? (c) Name three mitigations and the cost of the one that closes the window completely.

> [!SOLUTION] Show solution
>
> 1. An IOMMU maps pages. A 2 KiB buffer mapped for the device exposes the whole 4 KiB page, so the other 2 KiB, allocated to some other part of the kernel, are readable and writable by the device. Thunderclap, the 2019 study by Markettos and colleagues, found kernel dispatch tables in those other halves on Linux and function pointers inside 256-byte network buffers on macOS and FreeBSD, enough to take over the kernel through a device ([Thunderclap](/dma-attacks-and-iommus#thunderclap)).
> 2. When the driver unmaps a buffer, the mapping stays usable until the IOTLB invalidation is performed. With a flush queue of 256 entries and a 10 ms timer, a mapping lingers up to 10 ms after unmap, or until 256 unmaps have accumulated, whichever comes first; at a hundred thousand unmaps per second the queue fills in 2.56 ms. A device that withholds completions keeps windows open while the pages are reused, and Thunderclap observed system-call stacks and VPN plaintext through such windows.
> 3. Mitigations: bounce buffers in dedicated pages so no unrelated data shares a mapped page; per-device address spaces so one device cannot read another's buffers; blinding of function pointers in shared structures; and synchronous invalidation, which closes the time window completely but, in measurements the paper cites, can cut I/O throughput by as much as 80% for demanding workloads, with IOTLBs of only 64 entries making every miss expensive ([why an IOMMU is not enough](/dma-attacks-and-iommus#not-enough)).

### Question 24. Translating for a device {#iommu}

A RISC-V IOMMU receives a read from a PCIe device. (a) What identifies the device, how wide is the identifier, and how does the IOMMU find the device's context? (b) The device is assigned to a virtual machine. How many stages of translation does the read undergo? (c) Which mode of the IOMMU's directory pointer makes every inbound transaction fail, and which passes everything through untranslated?

> [!SOLUTION] Show solution
>
> 1. A PCIe requester ID of 16 bits, bus, device and function, becomes the IOMMU's device ID, which the RISC-V IOMMU allows to be up to 24 bits wide. The IOMMU walks a device directory table indexed by slices of that ID, 7, 9 and 8 bits in the three-level base format, to reach the device context that holds the device's translation pointers and flags ([the IOMMU](/dma-attacks-and-iommus#iommu), [the RISC-V IOMMU](/dma-attacks-and-iommus#riscv-iommu)).
> 2. Two stages, like the hart's own two-stage translation: the first stage maps the guest virtual or I/O virtual address to a guest physical address under the guest's tables, and the second maps that to a supervisor physical address under the hypervisor's tables. Each stage has its own page-table format and its own invalidation command, and the IOTLB caches the combined result ([two-stage translation](/two-stage-translation#three-addresses)).
> 3. The directory pointer's mode field: Off refuses every inbound transaction, Bare passes every transaction through without translation or protection, and the remaining modes select a one-, two- or three-level directory. A system that boots with the mode left at Bare has an IOMMU and no protection, and an IOMMU left unused was what the Thunderclap survey found to be the default on most operating systems of its time.

### Question 25. Worlds on the bus {#worldguard}

An SoC tags every bus transaction with a World ID. A firmware world (WID 0) owns the key store, an OS world (WID 1) owns its own memory, and a DMA engine is programmed by the OS. (a) Who assigns the WID of a hart's transactions, and of the DMA engine's? (b) A WID-aware unit at the memory decides four transfers: firmware reads a key, the OS reads the key store, the DMA engine writes the key store, the DMA engine writes OS memory. Give the verdicts. (c) True or false: World IDs replace PMP. (d) A published implementation reports a fixed two-cycle access latency for the world unit against three cycles best case for an IOPMP. Why is "fixed" the important word?

The program below models this World-ID unit and the IOPMP of Question 26 together; the T lines are the IOPMP and the W lines are the world unit.

```python id="bus-core"
    def check(self, rrid, op, addr, size):
        if rrid >= len(self.srcmd):
            return self.fail(6, rrid, op, addr, None)
        for i, (a, cfg) in enumerate(self.entries):              # priority order: lowest index first
            if not (self.srcmd[rrid] >> self.md_of(i)) & 1:
                continue                                         # entry not in one of the RRID's MDs
            lo, hi = napot(a)
            if lo < addr + size and addr < hi:
                if not (lo <= addr and addr + size <= hi):
                    return self.fail(4, rrid, op, addr, i)
                need = R | W if op == 'amo' else {'r': R, 'w': W, 'x': X}[op]
                if cfg & need == need:
                    return f'allowed by entry {i}'
                return self.fail({'r': 1, 'w': 2, 'amo': 2, 'x': 3}[op], rrid, op, addr, i)
        return self.fail(5, rrid, op, addr, None)
```

<details><summary>Full program</summary>

```python id="bus-full"
"""Two bus-side checkers as small models: an IOPMP in the baseline format (RRIDs, memory domains,
entries, error record) checking eight transactions, and a world checker with one permission pair per
world ID checking four. Field names follow the IOPMP specification; the SoC and its numbers are invented."""
NAPOT, R, W, X = 3, 1, 2, 4
ETYPE = {1: 'illegal read', 2: 'illegal write', 3: 'illegal fetch', 4: 'partial hit on a priority rule',
         5: 'not hit any rule', 6: 'unknown RRID'}


def napot(addr):
    ones = 0
    while (addr >> ones) & 1:
        ones += 1
    lo = (addr >> (ones + 1)) << (ones + 3)
    return lo, lo + (1 << (ones + 3))


class IOPMP:
    def __init__(self, srcmd, mdcfg, entries):
        self.srcmd, self.mdcfg, self.entries = srcmd, mdcfg, entries   # SRCMD_EN(s).md, MDCFG(m).t, ENTRY_*
        self.err = None                                               # ERR_INFO/ERR_REQID/ERR_REQADDR

    def md_of(self, i):
        """MDCFG(m).t is the exclusive top of MD m's entries; the lowest m whose range holds i wins."""
        lo = 0
        for m, t in enumerate(self.mdcfg):
            if lo <= i < t:
                return m
            lo = t
        return None

    def check(self, rrid, op, addr, size):
        if rrid >= len(self.srcmd):
            return self.fail(6, rrid, op, addr, None)
        for i, (a, cfg) in enumerate(self.entries):              # priority order: lowest index first
            if not (self.srcmd[rrid] >> self.md_of(i)) & 1:
                continue                                         # entry not in one of the RRID's MDs
            lo, hi = napot(a)
            if lo < addr + size and addr < hi:
                if not (lo <= addr and addr + size <= hi):
                    return self.fail(4, rrid, op, addr, i)
                need = R | W if op == 'amo' else {'r': R, 'w': W, 'x': X}[op]
                if cfg & need == need:
                    return f'allowed by entry {i}'
                return self.fail({'r': 1, 'w': 2, 'amo': 2, 'x': 3}[op], rrid, op, addr, i)
        return self.fail(5, rrid, op, addr, None)

    def fail(self, etype, rrid, op, addr, eid):
        if self.err is None:                                     # the record holds the first error until cleared
            self.err = dict(v=1, ttype={'r': 1, 'w': 2, 'amo': 2, 'x': 3}[op], etype=etype,
                            rrid=rrid, eid=eid if eid is not None else 0xFFFF, addr=addr)
        return f'denied, etype {etype:#04x} ({ETYPE[etype]})'


class WorldChecker:
    """Each slot: a NAPOT range and a read/write pair per world ID; any granting slot allows."""
    def __init__(self, slots):
        self.slots = slots

    def check(self, wid, op, addr):
        for a, perms in self.slots:
            lo, hi = napot(a)
            if lo <= addr < hi and op in perms.get(wid, ''):
                return 'allowed'
        return 'denied'


if __name__ == '__main__':
    iopmp = IOPMP(srcmd=[0b101, 0b110],                 # RRID 0 -> MD0, MD2; RRID 1 -> MD1, MD2
                  mdcfg=[2, 3, 4],                      # MD0 = entries 0-1, MD1 = entry 2, MD2 = entry 3
                  entries=[((0x200000 >> 2) | 0x1FFF, NAPOT << 3 | R | W),   # 64 KiB of network buffers
                           ((0x210000 >> 2) | 0x1FF, NAPOT << 3 | R),        # 4 KiB descriptor ring, read-only
                           ((0x300000 >> 2) | 0x1FF, NAPOT << 3 | R | W),    # 4 KiB key store
                           ((0x310000 >> 2) | 0x7F, NAPOT << 3 | R | W)])    # 1 KiB mailbox shared by both
    tx = [(0, 'r', 0x200100, 4), (0, 'w', 0x210010, 4), (0, 'r', 0x300000, 4), (1, 'w', 0x300040, 4),
          (0, 'r', 0x210FFC, 8), (1, 'w', 0x310000, 4), (2, 'r', 0x200000, 4), (1, 'x', 0x300000, 4)]
    for n, (rrid, op, addr, size) in enumerate(tx, 1):
        print(f'T{n} RRID {rrid} {op:3} {addr:#x} size {size}: {iopmp.check(rrid, op, addr, size)}')
    e = iopmp.err
    print(f"error record: v={e['v']} ttype={e['ttype']} etype={e['etype']:#04x} rrid={e['rrid']} "
          f"eid={e['eid']} addr={e['addr']:#x}")
    best, md = 3, 8
    print(f'IOPMP latency model: best case +{best} cycles; a hit in MD {md} costs +{best + md - 1} cycles')
    wc = WorldChecker([((0x200000 >> 2) | 0x1FFF, {0: 'rw'}),              # firmware memory: world 0 only
                       ((0x300000 >> 2) | 0x1FF, {0: 'rw'}),                # key store: world 0 only
                       ((0x400000 >> 2) | 0x1FFFF, {0: 'rw', 1: 'rw'})])    # 512 KiB OS memory: both
    dma_wid = 1                                        # the DMA engine inherits the WID of the world that programmed it
    for n, (wid, op, addr, what) in enumerate([(0, 'r', 0x300010, 'firmware reads a key'),
                                               (1, 'r', 0x300010, 'OS reads the key store'),
                                               (dma_wid, 'w', 0x300020, 'DMA set up by the OS writes a key'),
                                               (dma_wid, 'w', 0x400100, 'the same DMA writes OS memory')], 1):
        print(f'W{n} WID {wid} {op} {addr:#x}: {wc.check(wid, op, addr):7} ({what})')
```

</details>

```text id="bus-out" output-of="bus_q"
T1 RRID 0 r   0x200100 size 4: allowed by entry 0
T2 RRID 0 w   0x210010 size 4: denied, etype 0x02 (illegal write)
T3 RRID 0 r   0x300000 size 4: denied, etype 0x05 (not hit any rule)
T4 RRID 1 w   0x300040 size 4: allowed by entry 2
T5 RRID 0 r   0x210ffc size 8: denied, etype 0x04 (partial hit on a priority rule)
T6 RRID 1 w   0x310000 size 4: allowed by entry 3
T7 RRID 2 r   0x200000 size 4: denied, etype 0x06 (unknown RRID)
T8 RRID 1 x   0x300000 size 4: denied, etype 0x03 (illegal fetch)
error record: v=1 ttype=2 etype=0x02 rrid=0 eid=1 addr=0x210010
IOPMP latency model: best case +3 cycles; a hit in MD 8 costs +10 cycles
W1 WID 0 r 0x300010: allowed (firmware reads a key)
W2 WID 1 r 0x300010: denied  (OS reads the key store)
W3 WID 1 w 0x300020: denied  (DMA set up by the OS writes a key)
W4 WID 1 w 0x400100: allowed (the same DMA writes OS memory)
```

> [!SOLUTION] Show solution
>
> 1. A hart's WID is set by M-mode: machine mode runs with a fixed WID, and privileged CSRs (`mlwid`, and `slwid` once a WID is delegated) name the WID that S-mode and U-mode transactions carry, so the OS cannot choose its own. A DMA engine has no mode of its own; a marker on its port supplies its WID, and in the bounded-delegation prototype it is tagged with the WID of the world that programmed it, so a transfer the OS sets up is checked as the OS ([worlds and WIDs on a hart](/worldguard-and-world-ids#hart-wids)).
> 2. The unit holds slots, each a range with a read and a write bit per WID ([the generic guard](/worldguard-and-world-ids#slots)). Firmware reading a key is allowed by the key-store slot's WID 0 bits. The OS reading the key store is denied: the slot has no bits for WID 1. The DMA engine writing the key store is denied for the same reason, since it carries WID 1, and the same engine writing OS memory is allowed. The OS cannot launder its access through a device ([six transactions through the guard](/worldguard-and-world-ids#six-transactions)).
> 3. False. World IDs separate worlds at the bus; inside a world, the hart's own PMP still separates the monitor from the OS and the OS from user tasks. The two compose: PMP decides whether the access leaves the hart, the world unit decides whether the world may reach the target; the tag says nothing about the issuing privilege mode ([who assigns a World ID](/worldguard-and-world-ids#hart-wids)).
> 4. Cunha and colleagues' 2026 comparison of a world unit against an IOPMP on a CVA6 SoC reports two added cycles per transaction for the world unit in every configuration, against three cycles best case for the IOPMP and one more for each memory domain the lookup has to pass, so a hit in the eighth domain costs ten. A fixed latency is what a real-time designer can bound; a configuration-dependent one must be bounded by its worst case, which grows with the table. The price of the world approach is a permission bit pair per WID per slot, which early proposals cap at 32 worlds, and a coarser notion of identity than per-device RRIDs ([what the hardware costs](/worldguard-and-world-ids#costs), [a checklist for reading these papers](/worldguard-and-world-ids#checklist)).

### Question 26. One transaction through the IOPMP {#iopmp}

An IOPMP in the baseline format has two requesters, RRID 0 (a network DMA engine) and RRID 1 (a crypto engine), three memory domains and four entries, as in the program above: MD0 holds entries 0 and 1 (64 KiB of buffers, read-write, and a 4 KiB read-only descriptor ring), MD1 holds entry 2 (a 4 KiB key store) and MD2 holds entry 3 (a 1 KiB mailbox). RRID 0 may use MD0 and MD2; RRID 1 may use MD1 and MD2. (a) Walk the check for an 8-byte read by RRID 0 at 0x210FFC and name the error type. (b) Why does RRID 0 reading the key store report "no rule hit" rather than "illegal read"? (c) Which table does a designer remove to get the "isolation" configuration, and what does it give up? (d) After the eight transactions, what does the error record hold?

> [!SOLUTION] Show solution
>
> 1. The IOPMP looks up the requester's domains in the SRCMD table: RRID 0 maps to MD0 and MD2. The MDCFG table gives each domain's entry range through cumulative top indices, 2, 3 and 4, so MD0 owns entries 0 and 1 and MD2 owns entry 3. The entries are then matched in index order, skipping entries outside the requester's domains ([the three tables](/iopmp-protection-for-bus-initiators#tables)).
> 2. The read at 0x210FFC of 8 bytes ends at 0x211003 inclusive. Entry 1 covers 0x210000 to 0x210FFF and matches the first four bytes only. The matching entry must cover every byte, so the transaction is illegal with error type 0x04, a partial hit on a priority rule, the IOPMP's name for the PMP rule of Question 3 ([checking one transaction](/iopmp-protection-for-bus-initiators#check)).
> 3. Entry 2 belongs to MD1, which RRID 0 may not use, so the entry is never considered for it. No entry matches, and the error type is 0x05, no rule hit, rather than 0x01, illegal read. An illegal read would mean an entry of the requester's own domain matched and lacked the permission, as the write to the read-only ring did with type 0x02 above. The distinction tells the firmware whether a region was misconfigured or a requester reached for memory it has no business with ([reporting a violation](/iopmp-protection-for-bus-initiators#errors)).
> 4. The isolation configuration removes the SRCMD table and maps RRID $i$ to MD $i$ one to one, saving the lookup and its storage and bounding the design to 63 requesters; it gives up sharing, since the mailbox would now need an entry in each requester's domain. The compact configuration also fixes the number of entries per domain and drops MDCFG, which is what makes the lookup latency independent of the domain index ([table formats and implementation models](/iopmp-protection-for-bus-initiators#models)); with the SRCMD table kept, as in the Rapid-k model, a match in a later domain still costs [one cycle more per domain searched](/iopmp-protection-for-bus-initiators#cost).
> 5. The record captures the first illegal transaction and holds it until software clears the valid bit: here transaction 2, a write (transaction type 2), error type 0x02, RRID 0, entry 1, address 0x210010 as the request address. The later errors of transactions 3, 5, 7 and 8 are not recorded, which is why the multi-faults record (`ERR_MFR`) exists ([reporting a violation](/iopmp-protection-for-bus-initiators#errors)).

![Three tables side by side with arrows between them. SRCMD: RRID 0 maps to MD0 and MD2, RRID 1 to MD1 and MD2. MDCFG: tops 2, 3 and 4, so MD0 is entries 0-1, MD1 is entry 2, MD2 is entry 3. The entry array lists the four regions with their rights. A transaction from RRID 0 at 0x210FFC of 8 bytes follows the arrows to entry 1 and is marked partial hit with error type 0x04 and denied.](figures/iopmp-tables.svg)

*Figure 5. The IOPMP check in the baseline format: requester to domains, domains to entries, entries in priority order.*

<Quiz id="q8" />

## A whiteboard question {#whiteboard}

### Question 27. Isolate a small SoC {#soc-design}

Design the memory isolation for a microcontroller SoC with one RV32 hart running a security monitor in M-mode and an RTOS with four tasks in U-mode, a DMA engine that the RTOS programs, a crypto accelerator that holds a device key, and 1 MiB of SRAM. The hart has 16 PMP entries with Smepmp. State what protects what, where each mechanism is blind, and the costs you would put on a slide.

> [!SOLUTION] Show solution
>
> 1. Hart side. The monitor owns the lowest-numbered PMP entries, locked: its code as a locked executable region, its data as a locked read-write region, and, with MML and MMWP set, machine mode can touch nothing it has not listed, so a bug in the RTOS cannot make the monitor fetch or read task memory ([the boot order](/smepmp-machine-mode-lockdown#boot-order)). The ordering rule of Question 4 applies: nothing with L clear below the locked entries.
> 2. Tasks. Each task needs about three entries (code, data, a peripheral), so four tasks need twelve, and with the monitor's entries the budget of 16 is spent. Either the monitor keeps the current task's entries programmed and rewrites them on each switch, paying about 20 instructions for 8 entries on RV32 inside a window a fault could exploit, or it toggles preset entries for two tasks at a time, or it accepts coarser isolation. The slide says: 16 entries, three per task, switch cost and window ([entry budgets](/pmp-in-practice-reconfiguration-and-limits#entry-budget)).
> 3. The DMA engine. PMP cannot see it. Either an IOPMP in front of the SRAM with one RRID for the engine and entries that mirror the programming task's regions, in which case the monitor, as the IOPMP's programmer, must validate every descriptor the RTOS submits, or a WID-tagged bus in which the engine inherits the RTOS world's ID and the key store slot has no bits for it. The crypto accelerator's key register gets no entry for any requester but the monitor ([the IOPMP's three tables](/iopmp-protection-for-bus-initiators#tables), [a DMA engine's WID](/worldguard-and-world-ids#hart-wids), [DMA on microcontrollers](/dma-attacks-and-iommus#mcu)).
> 4. Blind spots. PMP and the IOPMP check addresses, so aliases in the SRAM decoder must be excluded by design and checked at boot (Question 15). Neither sees timing, power or faults; a fault during the PMP rewrite is the window of Question 11, and a snapshot engine or parity over the table is the remedy. Within a task, buffer overflows are invisible; CHERIoT would see them at the price of Question 22.
> 5. Costs for the slide, with sources: 16 PMP entries with Smepmp add about 42% to a small core; a software PMP rewrite of 16 entries is 40 instructions and about 283 cycles on the measured core, against 12 with a snapshot engine; a world unit adds a fixed two cycles per access and an IOPMP three plus one per domain traversed ([what an implementation costs](/iopmp-protection-for-bus-initiators#cost)); CHERIoT would cost about 11% more core than PMP and a toolchain change. Numbers from other people's syntheses are relative, and your library and frequency will move them.

## What comes next {#next}

Every mechanism in this part decides on an address and an identity: the hart's privilege mode, a capability's bounds, a requester's RRID or WID. Part VI builds on them. A trusted execution environment needs isolation of this kind and three things more: a way to prove to a remote party what code is running, a way to keep secrets across reboots, and a way to boot into a known state. [Trusted execution environments](/trusted-execution-environments-concepts#requirements) opens that part with the requirements and [five ways to build one](/trusted-execution-environments-concepts#five-ways), several of which are the PMP monitors and world separations you have just priced.
