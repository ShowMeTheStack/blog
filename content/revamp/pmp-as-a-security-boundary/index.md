---
title: "PMP as a Security Boundary: Priority, Partial Matches, Locking, Grain and WARL"
slug: "pmp-as-a-security-boundary"
date: "2026-12-23"
updated: "2026-12-23"
description: "Physical memory protection is only a boundary if every rule of the check is applied exactly. This chapter works through the rules that decide security: which entry wins, why an access that is only partly inside an entry fails, what the lock bit freezes and what it leaves open, how the grain shows up in read-back values, how MPRV changes the mode of a check, and where PMP sits relative to paging."
tags: [hardware-security, risc-v, pmp, memory-isolation, locking, warl, mprv, firmware-security]
series: "Hardware Security"
series_order: 29
teaches: [hws-pmp-partial-match-rule, hws-pmp-lock-semantics-tor, hws-pmp-grain-and-warl, hws-pmp-and-mprv, hws-pmp-and-paging-order, hws-pmp-pitfall-catalogue]
mentions: [pmpcfg-pmpaddr, tor-na4-napot, pmp-check-order, pmp-lock-bit, pmp-default-for-s-and-u, mprv-and-tsr]
prerequisites: [isolation-primitives-mpu-pmp-mmu]
merged_from: []
---

A RISC-V hart with physical memory protection (PMP) decides every load, store and instruction fetch against a short table of regions, and firmware, enclave monitors and real-time kernels use that table as their security boundary. Its rules are few but precise, and most PMP bugs are a rule applied loosely: an entry expected to win that did not, an access half inside a region, a lock that froze less than the programmer thought.

This chapter takes the rules one at a time, each with a worked example checked on QEMU; the [previous chapter](/isolation-primitives-mpu-pmp-mmu#what-a-check-decides) compares region checks with page tables.

**Prerequisites:** [`pmpcfg` and `pmpaddr`](/riscv-pmp#csrs) and the [TOR, NA4 and NAPOT modes](/riscv-pmp#modes); the M, S and U privilege modes from [RISC-V privilege levels](/riscv-privilege-levels); `mcause` and `mtval` from [trap causes](/riscv-trap-causes#cause-codes).

## The rules that decide an access {#rules}

An entry $i$ is one configuration byte `pmp`$i$`cfg`, packed with its neighbours into a `pmpcfg` register, and one address register `pmpaddr`$i$ that holds a physical address shifted right by two. The byte has the permission bits R, W and X, a two-bit A field that selects OFF, TOR, NA4 or NAPOT, and the lock bit L in bit 7. A hart implements 0, 16 or 64 entries, lowest-numbered first. The check has four rules, and security code most often gets the first two wrong.

1. **Priority.** The entries are statically prioritised. The lowest-numbered entry that matches *any byte* of the access decides the outcome; later entries are not consulted for that access.
2. **All bytes or nothing.** The deciding entry must match *every byte* of the access. If it covers only some of them, the access fails, whatever its L, R, W and X bits say.
3. **Permission.** If the deciding entry has L = 0 and the access comes from M-mode, it succeeds. Otherwise (L = 1, or the mode is S or U) it succeeds only if the bit for this kind of access is set: R for a load, W for a store or atomic, X for a fetch.
4. **No match.** An M-mode access that matches no entry succeeds. An S-mode or U-mode access that matches no entry fails, provided the hart implements at least one entry.

A failed check raises an instruction, load or store access fault, with `mcause` 1, 5 or 7 and the faulting address in `mtval`.

Figure 1 draws the specification's own example of rule 2. Entry 0 is an NA4 entry over the four bytes 0xC to 0xF, and entry 1 allows everything from 0x0 to 0xF with R, W and X. An 8-byte load from 0x8 touches bytes 0x8 to 0xF in one operation. Entry 0 matches four of those bytes, so by rule 1 it decides; by rule 2 it fails the load, because bytes 0x8 to 0xB are outside it. Entry 1 would have allowed the whole load and never gets a say. A 4-byte load from 0xC is decided by entry 0 as well, and succeeds if entry 0 has R.

![A ruler of sixteen byte cells labelled 0 to F. Above it a short bar marks entry 0 as an NA4 entry with R over cells C to F. Below it a long bar marks entry 1 with R, W and X over all sixteen cells. A bracket under the ruler spans cells 8 to F for an 8-byte load; the text says entry 0 matches only C to F, so the load fails although entry 1 would allow it.](figures/priority-partial.svg)

*Figure 1. Priority and the all-bytes rule. Entry 0 touches the 8-byte load, so it decides; it covers only half of the bytes, so the load fails.*

Small entries in front of large ones are the normal way to carve an exception such as a read-only word inside a writable page, and every access that straddles the small entry's edge fails, so the order of the entries is part of the policy.

<Quiz id="q1" />

## Worked example A: decode a locked entry, then weaken it {#example-a}

A review of a PMP table decodes each entry by hand and then asks what one changed bit would do. Take an entry 0 with configuration byte 0x99 and `pmpaddr0` = 0x1018F on a hart with a 4-byte grain.

**The configuration byte.** 0x99 is 1001 1001 in binary. Bit 7 is L = 1, bits 6 and 5 are the reserved zeros, bits 4 and 3 are A = 11, which is NAPOT, and bits 2 to 0 are X = 0, W = 0, R = 1. The entry is a locked, read-only NAPOT region that binds M-mode too.

**The address register.** 0x1018F is 1 0000 0001 1000 1111 in binary. NAPOT encodes the size in the trailing ones: bits 3 to 0 are ones and bit 4 is the first zero, so with $y = 4$ trailing ones the region is $2^{y+3} = 128$ bytes. Clearing bits 4 to 0 gives 0x10180, and shifting left by two restores the address: the region runs from 0x40600 to 0x4067F inclusive.

The entry therefore lets every mode read these 128 bytes and no mode write or execute them, until reset. Now flip one bit at a time.

| changed bit | new value | effect |
|---|---|---|
| `pmpaddr0` bit 4, 0 to 1 | 0x1019F | five trailing ones: 256 bytes, 0x40600 to 0x406FF; the neighbour above is now decided by entry 0 |
| `pmpaddr0` bit 3, 1 to 0 | 0x10187 | three trailing ones: 64 bytes, 0x40600 to 0x4063F; the 64 bytes from 0x40640 leave the entry |
| cfg bit 7 (L), 1 to 0 | 0x19 | the lock is gone: M-mode passes through by rule 3, and the entry can be rewritten |
| cfg bit 1 (W), 0 to 1 | 0x9B | still locked, but every mode may now write the region |
| cfg bit 3 (A low bit) | 0x91 | A = 10, NA4: only the 4 bytes 0x4063C to 0x4063F stay covered; 124 bytes leave |
| cfg bit 4 (A high bit) | 0x89 | A = 01, TOR from 0 up to 0x4063C: the 68 bytes from 0x4063C to 0x4067F leave, and the 263,740 bytes from 0 to 0x4063B enter a locked read-only region, so M-mode can no longer write or execute anything below 0x4063C |

The bytes that leave the entry are decided by whatever comes next: a later entry, or rule 4, under which M-mode gets everything and S and U get nothing. A review lists these neighbours for every entry, since a shrunken region exposes memory to M-mode and a grown one overrides the entries behind it by rule 1. [Later chapters on fault injection](/faults-against-pmp-and-isolation) treat such flips as glitch-induced events.

<Quiz id="q2" />

## Locking: what L freezes and what it leaves open {#lock}

The [lock bit](/riscv-pmp#lock) does two things at once: it makes the entry's R, W and X apply to M-mode as well, and it makes writes to `pmp`$i$`cfg` and `pmpaddr`$i$ ignored until the hart is reset, so a locked mistake survives until then. Setting L locks an entry even when its A field is OFF.

**TOR and the previous address register.** A TOR entry $i$ matches addresses $y$ with $\texttt{pmpaddr}_{i-1} \le y < \texttt{pmpaddr}_i$, so its lower bound lives in the previous entry's register, whatever that entry's own mode is. If locking entry $i$ froze only `pmpaddr`$i$, software could move `pmpaddr`$_{i-1}$ upward and shrink the locked region from below. The specification closes this: when entry $i$ is locked and its mode is TOR, writes to `pmpaddr`$_{i-1}$ are ignored as well.

What the lock does not freeze is the previous entry's *configuration byte*. Figure 2 shows the table of [worked example B](#example-b): entry 0 is OFF and serves only as the bottom of entry 1, a locked TOR entry that lets a task execute the code page from 0x20000 to 0x20FFF and nobody write it. `pmpaddr0` holds 0x8000, the code page's address shifted right by two, and the lock on entry 1 protects that register. `pmp0cfg` is still 0x00, and writable. Write 0x1F into it and entry 0 becomes a NAPOT entry with R, W and X: `pmpaddr0` ends in a binary 0, so the region has the smallest NAPOT size, 8 bytes beginning at 0x20000, the start of the code page. Those 8 bytes are now decided by entry 0, ahead of the locked entry, and every mode may write them.

![Two rows of registers. Entry 0 has pmp0cfg = 0x00 and pmpaddr0 = 0x8000; entry 1 has pmp1cfg = 0x8C with L set and pmpaddr1 = 0x8400 as its top. The lock on entry 1 is drawn as a shaded band covering pmp1cfg, pmpaddr1 and pmpaddr0, while pmp0cfg stays outside it. Below, the code page bar from 0x20000 to 0x20FFF has a small 8-byte block at its start marked entry 0 after writing 0x1F, RWX. A note gives the fix: write 0x80 into pmp0cfg to lock it as OFF.](figures/tor-lock.svg)

*Figure 2. A locked TOR entry freezes its own two registers and the previous address register, but the previous configuration byte stays writable.*

The first eight bytes of a region are often a vector table or a function entry. The repair is one byte: write 0x80 into `pmp0cfg`, which is L = 1 with A = OFF. Entry 0 then matches nothing, cannot be rewritten, and still serves as the frozen lower bound. A locked TOR entry needs its bottom entry locked too, and a locked OFF entry is the cheapest way.

Locking also costs in the other direction: a locked entry without X over memory that M-mode must execute stops the firmware at its next fetch, and a locked entry that later firmware needs to change can only be removed by a reset. The [Smepmp chapter](/smepmp-machine-mode-lockdown#rlb) adds a bypass bit for boot time; without it, verify first and lock last.

<Quiz id="q3" />

<Quiz id="q4" />

## Grain and WARL: asking the hardware what it supports {#grain}

The standard encoding allows regions as small as 4 bytes, but a platform may choose a coarser **grain**. With grain parameter $G$ the smallest region is $2^{G+2}$ bytes, the same for all entries. Ibex exposes this as a parameter; larger regions need fewer address bits in the comparators. The grain changes three things in the encoding:

- NA4 is not selectable when $G \ge 1$.
- In NAPOT mode with $G \ge 2$, bits $G-2$ down to 0 of `pmpaddr` read as ones.
- In OFF or TOR mode with $G \ge 1$, bits $G-1$ down to 0 read as zeros, and those bits take no part in TOR matching.

All PMP fields are **WARL**, write any value, read legal value: the hardware accepts any write and reports the legal value it kept. Software therefore discovers the grain by writing zero to `pmp0cfg`, all ones to `pmpaddr0`, and reading the latter back. If the lowest set bit of the result is bit $G$, the grain is $2^{G+2}$ bytes. On a hart with a 4 KiB grain, $G = 10$, the register reads back 0xfffffc00: bits 9 down to 0 are forced to zero in OFF mode, and the lowest set bit is bit 10.

![Two bit-field strips of a 32-bit pmpaddr0 with G = 10. In the top strip, OFF or TOR mode, bits 31 to 10 read back as written and bits 9 to 0 read as zeros, giving 0xfffffc00 after writing all ones. In the bottom strip, NAPOT mode, bits 8 to 0 read as ones and bit 9 keeps its stored value, so 0x4123 reads as 0x41ff and 0x4323 as 0x43ff in that mode.](figures/grain-warl.svg)

*Figure 3. What a 4 KiB grain does to the value read from `pmpaddr0`. The register keeps the written bits; the read-back depends on the mode.*

[QEMU lets a hart's grain be set](/lab-pmp-model-and-qemu#grain); the program below runs on a 32-bit hart whose grain is 4 KiB. It writes all ones and locates the lowest set bit, then writes 0x4123 (the 4 KiB page at 0x10000 with some low bits set) and reads it back in TOR and in NAPOT mode, repeats with bit 9 set, and finally selects TOR and asks for NA4.

```asm id="grain"
        csrw pmpcfg0, zero              # entry 0 OFF
        li   t0, -1
        csrw pmpaddr0, t0               # write all ones
        csrr s0, pmpaddr0
        la   a0, m_ones
        call puts
        mv   a1, s0
        call puthex
        call newline
        li   s1, 0                      # G = the lowest set bit
1:      srl  t0, s0, s1
        andi t0, t0, 1
        bnez t0, 2f
        addi s1, s1, 1
        j    1b
2:      la   a0, m_g
        call puts
        mv   a1, s1
        call putdec
        la   a0, m_grain
        call puts
        li   t0, 1
        addi t1, s1, 2
        sll  a1, t0, t1                 # 2^(G+2) bytes
        call putdec
```

```text id="out-grain"
all ones written, entry OFF:  pmpaddr0 reads 0xfffffc00
lowest set bit: G = 10, grain 2^(G+2) = 4096 bytes
0x4123 written, A = TOR:      pmpaddr0 reads 0x4000
same value, A = NAPOT:        pmpaddr0 reads 0x41ff
0x4323 written, A = NAPOT:    pmpaddr0 reads 0x43ff
same value, A = TOR:          pmpaddr0 reads 0x4000
same value, A = NAPOT again:  pmpaddr0 reads 0x43ff
0x08 then 0x10 (NA4) written: pmpcfg0 reads 0x8
```

<details><summary>Full program</summary>

```asm id="pmp_grain.S"
# WARL read-back of a PMP address register on an RV32 hart whose PMP grain
# is 4 KiB (G = 10), on QEMU's virt machine in M mode with no firmware.
        .equ UART, 0x10000000

        .macro readback label, cfg
        li   t0, \cfg
        csrw pmpcfg0, t0
        la   a0, \label
        call puts
        csrr a1, pmpaddr0
        call puthex
        call newline
        .endm

        .option norvc
        .section .text.init
        .globl _start
_start:
        csrw pmpcfg0, zero              # entry 0 OFF
        li   t0, -1
        csrw pmpaddr0, t0               # write all ones
        csrr s0, pmpaddr0
        la   a0, m_ones
        call puts
        mv   a1, s0
        call puthex
        call newline
        li   s1, 0                      # G = the lowest set bit
1:      srl  t0, s0, s1
        andi t0, t0, 1
        bnez t0, 2f
        addi s1, s1, 1
        j    1b
2:      la   a0, m_g
        call puts
        mv   a1, s1
        call putdec
        la   a0, m_grain
        call puts
        li   t0, 1
        addi t1, s1, 2
        sll  a1, t0, t1                 # 2^(G+2) bytes
        call putdec
        la   a0, m_bytes
        call puts
        call newline
        li   t0, 0x4123                 # a page address with low bits set
        csrw pmpaddr0, t0
        readback m_tor1, 0x08           # A = TOR
        readback m_napot1, 0x18         # A = NAPOT
        li   t0, 0x4323                 # bit 9 set as well
        csrw pmpaddr0, t0
        readback m_napot2, 0x18
        readback m_tor2, 0x08
        readback m_napot3, 0x18
        li   t0, 0x08                   # A = TOR again, then ask for NA4
        csrw pmpcfg0, t0
        li   t0, 0x10
        csrw pmpcfg0, t0
        la   a0, m_na4
        call puts
        csrr a1, pmpcfg0
        call puthex
        call newline
        j    pass

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

puthex:                                 # print a1 in hex, no leading zeros
        li   t0, UART
        li   t2, 28
        li   t3, 0
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

putdec:                                 # print a1 in decimal
        li   t0, UART
        li   t2, 1000000000
        li   t3, 0
1:      divu t1, a1, t2
        remu a1, a1, t2
        bnez t1, 2f
        bnez t3, 2f
        li   t4, 1
        beq  t2, t4, 2f
        j    3f
2:      li   t3, 1
        addi t1, t1, '0'
        sb   t1, 0(t0)
3:      li   t4, 10
        divu t2, t2, t4
        bnez t2, 1b
        ret

newline:
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
m_ones:   .asciz "all ones written, entry OFF:  pmpaddr0 reads 0x"
m_g:      .asciz "lowest set bit: G = "
m_grain:  .asciz ", grain 2^(G+2) = "
m_bytes:  .asciz " bytes"
m_tor1:   .asciz "0x4123 written, A = TOR:      pmpaddr0 reads 0x"
m_napot1: .asciz "same value, A = NAPOT:        pmpaddr0 reads 0x"
m_napot2: .asciz "0x4323 written, A = NAPOT:    pmpaddr0 reads 0x"
m_tor2:   .asciz "same value, A = TOR:          pmpaddr0 reads 0x"
m_napot3: .asciz "same value, A = NAPOT again:  pmpaddr0 reads 0x"
m_na4:    .asciz "0x08 then 0x10 (NA4) written: pmpcfg0 reads 0x"
```

</details>

In TOR mode 0x4123 reads as 0x4000, bits 9 to 0 cleared. In NAPOT mode the same stored value reads as 0x41ff, bits 8 to 0 set, a 4 KiB region at 0x10000, the smallest this hart offers. With bit 9 also set, 0x4323 reads as 0x43ff, ten trailing ones and an 8 KiB region; TOR mode hides bit 9 again, and NAPOT mode brings it back, because the register never lost it. The last line matters for portability: asking for NA4 is a write of a value the hart cannot keep. QEMU ignores the write altogether: `pmpcfg0` still reads 0x8, the TOR byte written just before it, and entry 0 stays a TOR entry. Ibex's documentation says it treats the mode as OFF, so the entry matches nothing. Both are legal WARL outcomes; one leaves a region in force and the other removes it, so a configuration routine must read `pmpcfg` back after writing it.

<Quiz id="q5" />

## MPRV: an M-mode access with another mode's rights {#mprv}

M-mode firmware constantly handles pointers from a less privileged caller: a buffer to fill, a block to copy. If it dereferences such a pointer directly, the load or store is an M-mode access checked under rule 3 with M-mode's generosity, and a caller who passes a pointer into memory it may not touch itself turns the firmware into a deputy that reads or writes on its behalf. [`mstatus.MPRV`](/riscv-trap-entry-and-return#mprv-tsr) prevents this: when MPRV is 1, loads and stores are translated and protected as if the hart were in the mode named by `mstatus.MPP`; instruction fetches are unaffected.

For PMP, the effective privilege of a data access is then the mode in MPP. The specification lists the accesses PMP always checks as those whose effective mode is S or U: fetches and data accesses in S or U mode, M-mode data accesses with MPRV = 1 and MPP holding S or U, and the implicit page-table accesses of the next section. Plain M-mode accesses join the list only through locked entries, as rule 3 says. An M-mode load with MPRV = 1 and MPP = U therefore goes through rules 1 to 4 as a U-mode load: an entry with L = 0 and no R denies it, and so does a region that matches no entry. The fetch of the load instruction itself is still an M-mode fetch, so the firmware keeps running while its data accesses are judged as the caller.

![A box for M-mode firmware with mstatus.MPRV = 1 and MPP = U. Two arrows leave it. The load and store arrow goes to a PMP check box labelled as U-mode, where the R and W bits apply with or without L and no match means a fault. The instruction fetch arrow goes to a PMP check box labelled as M-mode, where entries with L clear are ignored and no match is allowed. Both check boxes lead to memory.](figures/mprv-path.svg)

*Figure 4. With MPRV set, M-mode's loads and stores are checked in the mode held in MPP, while its fetches keep M-mode's rights.*

An `mret` that drops to a less privileged mode clears MPRV, so the bit cannot leak into S-mode or U-mode. And MPRV protects only the accesses it surrounds; a copy routine that clears it before the last store is back to rule 3. Worked example B runs exactly this case.

<Quiz id="q6" />

## PMP and paging: translation first, then the physical check {#paging}

PMP works on physical addresses. When S-mode has enabled paging, an access from S or U mode first goes through the [page-table walk](/riscv-sv39-page-tables#walk), which produces a physical address and its page permissions, and only then does PMP check that physical address in the access's own mode. The two are independent checks in series: a page may be mapped readable and writable and still fail on PMP, and the exception is then an access fault, cause 5 or 7, where a problem in the page tables would have been a page fault.

The walk itself is also checked. Each page-table entry the hardware reads is an *implicit* access to physical memory with an effective privilege of S. The first PMP entry that matches a page-table page must therefore allow R, and W as well where the hardware updates the [accessed and dirty bits](/riscv-sv39-page-tables#a-d-bits) by writing the entry back. A PMP table that denies S-mode the page holding a page table makes every translation through that table fail, with the cause of the original access: a load raises a load access fault, a fetch an instruction access fault.

![A chain of boxes from left to right: a virtual address, the page-table walk whose PTE reads are S-mode accesses checked by PMP, the resulting physical address, the PMP check in the mode of the access, and memory. A note under the walk says a denied PTE read fails with the access fault of the original access. A note under the check says that after writing PMP registers, sfence.vma with both operands x0 is required when the hart has paging.](figures/translate-then-pmp.svg)

*Figure 5. Translation first, then PMP on the physical address. The PTE reads inside the walk are checked too, as S-mode accesses.*

Worked example: a U-mode process has a page mapped read-write at virtual address 0x1000, and the PMP table is the one of the next section: U-mode may read and write the physical data page at 0x21000 and nothing else. If the page table maps 0x1000 to physical 0x21000, a load succeeds: the walk finds a valid, readable leaf, and PMP finds entry 2 with R. If it maps 0x1000 to physical 0x40000 instead, the walk still succeeds and the load fails on PMP with a load access fault, because no entry matches 0x40000 and the effective mode is U. If the page table itself lies at physical 0x22000, which no entry covers, every translation fails before reaching the leaf, with the type of the access that started the walk.

One more consequence of the order: harts with virtual memory may translate early and cache translations together with the PMP decision for the physical address, including the identity translations of M-mode and Bare mode. After M-mode writes any PMP register it must execute `sfence.vma` with both operands `x0`, or a later access may be judged by a cached decision the table no longer says. A hart without page-based virtual memory checks PMP synchronously and needs no fence. The task program of the next section fences after every change; the grain program only reads registers back and tests no access.

<Quiz id="q7" />

## Worked example B: a U-mode task behind three entries {#example-b}

A U-mode task on a small board may execute the 4 KiB page at 0x20000, read and write the 4 KiB page at 0x21000, and talk to a UART whose registers occupy 256 bytes from 0x10000000 upward. The UART needs only stores, but R = 0 with W = 1 is a reserved encoding, so its entry grants read and write. The code and data pages are adjacent, which a TOR chain expresses with one address register per boundary: entry 0 is OFF and holds the bottom of the code page, entry 1 is TOR up to the data page's start, entry 2 is TOR up to the data page's end, each `pmpaddr` holding its address shifted right by two.

| entry | A | `pmpaddr` | region | rights | cfg byte |
|---|---|---|---|---|---|
| 0 | OFF | 0x8000 | bottom of entry 1 only | none | 0x00 |
| 1 | TOR | 0x8400 | 0x20000 to 0x20FFF | X | 0x0C |
| 2 | TOR | 0x8800 | 0x21000 to 0x21FFF | RW | 0x0B |
| 3 | NAPOT | 0x400001F | 0x10000000, 256 bytes | RW | 0x1B |

For entry 3 the base shifted right by two is 0x4000000, and a 256-byte region needs $2^{y+3} = 256$, so $y = 5$ trailing ones: 0x4000000 with the low five bits set is 0x400001F, the value in the table. The four bytes pack into `pmpcfg0` with entry 0 in the lowest byte. No L bit is set, so M-mode is not restricted anywhere.

![A memory map drawn as a column, out of scale. From the bottom: the UART's 256 bytes at 0x10000000 decided by entry 3 with R and W; a gap that no entry covers, where U-mode faults; the code page 0x20000 to 0x20FFF decided by entry 1 with X; the data page 0x21000 to 0x21FFF decided by entry 2 with R and W; and above it memory that no entry covers.](figures/task-map.svg)

*Figure 6. The task's view of memory, out of scale. Everything outside the three regions matches no entry, and rule 4 denies it to U-mode.*

Six U-mode accesses, decided with the rules:

1. **A fetch at 0x20400, in the code page.** Entry 0 is OFF. Entry 1 matches, has X: the fetch succeeds.
2. **A 4-byte store at 0x20400, the same address.** Entry 1 matches, W is clear: store access fault, cause 7.
3. **A 4-byte load at 0x21FFC, the last word of the data page.** Entry 1 does not match. Entry 2 matches all four bytes and has R: the load succeeds.
4. **An 8-byte load at 0x21FFC, the same word.** Its bytes run from 0x21FFC to 0x22003, crossing into the next page. A hart that performs the load as one operation finds entry 2 matching only the first four bytes, and rule 2 fails it. A hart that splits the misaligned load checks each part: the first passes through entry 2, the second, at 0x22000, matches no entry and fails by rule 4. Either way the result is a load access fault, and `mtval` holds the address of the part that failed: 0x21FFC in the first case, 0x22000 in the second.
5. **A load at 0x40000, far from every region.** No entry matches, the mode is U: load access fault, cause 5.
6. **A byte store to the UART's scratch register, 0x10000000 + 7.** Entries 0 to 2 do not match. Entry 3 matches, has W: the store succeeds.

For M-mode, a store at 0x20404 matches entry 1, whose L is clear, so by rule 3 it succeeds although the entry lacks W, and a load at 0x20400 succeeds the same way; that load with MPRV = 1 and MPP = U is checked as U-mode and fails with a load access fault, cause 5.

The program below places the same regions on QEMU's virt machine, whose RAM begins at 0x80000000: the code page sits at RAM + 0x20000, the data page at RAM + 0x21000, and the UART at its usual place. Its first part writes the table and tries each access from the right mode: a routine makes the access and then executes `ecall`, so an environment call means success and an access fault failure; the trap handler prints `mcause` and where `mtval` points relative to the address asked for. Each `access` line in the listing is a macro call with four arguments: the label to print, the mode to try (0 for U, 3 for M), the routine that makes the access, and the address.

```asm id="table"
        li   t0, CODE >> 2              # entry 0: OFF, the bottom of entry 1
        csrw pmpaddr0, t0
        li   t0, DATA >> 2              # entry 1: TOR, the code page, X
        csrw pmpaddr1, t0
        li   t0, (DATA + 0x1000) >> 2   # entry 2: TOR, the data page, RW
        csrw pmpaddr2, t0
        li   t0, (UART >> 2) | 0x1f     # entry 3: NAPOT, 256 bytes of UART, RW
        csrw pmpaddr3, t0
        li   t0, (0x1b << 24) | (0x0b << 16) | (0x0c << 8)
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        access l_ufetch,   0, u_fetch, CODE + 0x400
        access l_usw_code, 0, u_sw,    CODE + 0x400
        access l_ulw_data, 0, u_lw,    DATA + 0xffc
        access l_uld_data, 0, u_ld,    DATA + 0xffc
        access l_ulw_spare, 0, u_lw,   SPARE
        access l_usb_uart, 0, u_sb,    UART + 7
        access l_msw_code, 3, m_sw,    CODE + 0x404
        access l_mlw_code, 3, m_lw,    CODE + 0x400
        access l_mlw_mprv, 3, m_lw_mprv, CODE + 0x400
        access l_mjump_mprv, 3, m_jump_mprv, CODE + 0x400
```

```text id="out-part1"
U fetch  code+0x400 : ok
U sw     code+0x400 : mcause 7  mtval = addr
U lw     data+0xffc : ok
U ld     data+0xffc : mcause 5  mtval = addr + 0x4
U lw     spare      : mcause 5  mtval = addr
U sb     uart+0x7   : ok
M sw     code+0x404 : ok
M lw     code+0x400 : ok
M lw     code+0x400 , MPRV=1 MPP=U : mcause 5  mtval = addr
M jump   code+0x400 , MPRV=1 MPP=U : ok
```

Every line matches the hand decision. For the misaligned 8-byte load QEMU splits the access, and `mtval` points 4 bytes past the start, at the first byte of the page that no entry covers. The last two lines are MPRV: the load that succeeded as a plain M-mode access fails when checked as U-mode, and a jump into the task's page with MPRV set still succeeds.

### Priority and partial matches on the same page {#part-two}

The second part of the program replaces the table to show rules 1 and 2 directly. Entry 0 becomes an NA4 entry with R only over the last word of the data page, at 0x21FFC; entry 1 becomes a NAPOT entry with R and W over the whole data page; entry 2 keeps the code page executable.

```asm id="part2"
        li   t0, (DATA + 0xffc) >> 2    # entry 0: NA4, the last word of the data page, R
        csrw pmpaddr0, t0
        li   t0, (DATA >> 2) | 0x1ff    # entry 1: NAPOT, the data page, RW
        csrw pmpaddr1, t0
        li   t0, (CODE >> 2) | 0x1ff    # entry 2: NAPOT, the code page, X
        csrw pmpaddr2, t0
        li   t0, (0x1b << 24) | (0x1c << 16) | (0x1b << 8) | 0x11
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        access l_ulw_data, 0, u_lw, DATA + 0xffc
        access l_usw_data, 0, u_sw, DATA + 0xffc
        access l_uld_ff8,  0, u_ld, DATA + 0xff8
        access l_uld_ff0,  0, u_ld, DATA + 0xff0
```

```text id="out-part2"
U lw     data+0xffc : ok
U sw     data+0xffc : mcause 7  mtval = addr
U ld     data+0xff8 : mcause 5  mtval = addr
U ld     data+0xff0 : ok
```

The 4-byte load of the last word is decided by entry 0 and succeeds. The store to the same word is decided by entry 0 and fails with cause 7, although entry 1 would have allowed it: rule 1. The aligned 8-byte load at 0x21FF8 covers the bytes 0x21FF8 to 0x21FFF; entry 0 matches the upper four, so it decides and fails the load by rule 2 with cause 5; `mtval` is the load's own address this time, since the operation was not split. The 8-byte load at 0x21FF0 does not touch entry 0 and is decided by entry 1.

### Locking the code entry {#part-three}

The third part restores the table of the worked example with entry 1 locked, configuration 0x8C, and carries out the attack and the repair of the [locking section](#lock).

```asm id="part3"
        li   t0, (0x1b << 24) | (0x0b << 16) | (0x8c << 8)
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        access l_msw_code, 3, m_sw, CODE + 0x404
        li   t0, DATA >> 2              # try to raise the bottom of entry 1
        csrw pmpaddr0, t0
        csrr s8, pmpaddr0
        la   a0, m_bottom
        call puts
        li   t1, CODE >> 2
        la   a0, m_same
        beq  s8, t1, 1f
        la   a0, m_moved
1:      call puts
        call newline
        li   a1, 0x1f                   # entry 0: NAPOT RWX on 8 bytes
        call setcfg0
        la   a0, m_cfg_rwx
        call puts
        call puthex
        call newline
        access l_usw_c0, 0, u_sw, CODE
        access l_usw_c8, 0, u_sw, CODE + 8
```

```text id="out-part3"
M sw     code+0x404 : mcause 7  mtval = addr
pmpaddr0 after writing the data page's address: unchanged
pmp0cfg after writing 0x1f (NAPOT RWX): 0x1f
U sw     code+0x0   : ok
U sw     code+0x8   : mcause 7  mtval = addr
pmp0cfg after writing 0x80 (L, OFF): 0x80
U sw     code+0x0   : mcause 7  mtval = addr
pmp0cfg after writing 0x1f again: 0x80
```

The M-mode store that succeeded in the first part now fails with cause 7: the lock binds M-mode. The write to `pmpaddr0` is ignored, entry 1 being a locked TOR entry. The write to `pmp0cfg` is accepted: the U-mode store to the first word of the code page succeeds while the store 8 bytes further on still faults with cause 7. After `pmp0cfg` is written with 0x80 the first word is protected again, and the final write of 0x1F is ignored: the byte still reads 0x80 afterwards.

<details><summary>Full program</summary>

```asm id="pmp_task.S"
# A U-mode task behind three PMP entries, on QEMU's virt machine in M mode
# with no firmware. RAM starts at 0x80000000. The task's code page is at
# RAM + 0x20000, its data page at RAM + 0x21000, the UART at 0x10000000.
# Part 1: the table of the worked example, the six U-mode accesses, then
# the M-mode and MPRV cases. Part 2: a 4-byte entry in front of the data
# page shows priority and the all-bytes rule. Part 3: the code entry is
# locked, the entry below it is rewritten, and then locked as well.
        .equ UART, 0x10000000
        .equ RAM, 0x80000000
        .equ CODE, RAM + 0x20000
        .equ DATA, RAM + 0x21000
        .equ SPARE, RAM + 0x40000
        .equ MPRV, 1 << 17              # mstatus.MPRV

        .macro access label, mode, start, addr
        li   a0, \addr
        li   a1, \mode                  # 3 = M, 0 = U
        la   a2, \start
        la   a3, \label
        call show
        .endm

        .option norvc
        .section .text.init
        .globl _start
_start:                                 # M mode, every PMP entry OFF
        la   t0, trap
        csrw mtvec, t0

        la   a0, h_part1
        call puts
        li   t0, CODE >> 2              # entry 0: OFF, the bottom of entry 1
        csrw pmpaddr0, t0
        li   t0, DATA >> 2              # entry 1: TOR, the code page, X
        csrw pmpaddr1, t0
        li   t0, (DATA + 0x1000) >> 2   # entry 2: TOR, the data page, RW
        csrw pmpaddr2, t0
        li   t0, (UART >> 2) | 0x1f     # entry 3: NAPOT, 256 bytes of UART, RW
        csrw pmpaddr3, t0
        li   t0, (0x1b << 24) | (0x0b << 16) | (0x0c << 8)
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        access l_ufetch,   0, u_fetch, CODE + 0x400
        access l_usw_code, 0, u_sw,    CODE + 0x400
        access l_ulw_data, 0, u_lw,    DATA + 0xffc
        access l_uld_data, 0, u_ld,    DATA + 0xffc
        access l_ulw_spare, 0, u_lw,   SPARE
        access l_usb_uart, 0, u_sb,    UART + 7
        access l_msw_code, 3, m_sw,    CODE + 0x404
        access l_mlw_code, 3, m_lw,    CODE + 0x400
        access l_mlw_mprv, 3, m_lw_mprv, CODE + 0x400
        access l_mjump_mprv, 3, m_jump_mprv, CODE + 0x400

        la   a0, h_part2
        call puts
        li   t0, (DATA + 0xffc) >> 2    # entry 0: NA4, the last word of the data page, R
        csrw pmpaddr0, t0
        li   t0, (DATA >> 2) | 0x1ff    # entry 1: NAPOT, the data page, RW
        csrw pmpaddr1, t0
        li   t0, (CODE >> 2) | 0x1ff    # entry 2: NAPOT, the code page, X
        csrw pmpaddr2, t0
        li   t0, (0x1b << 24) | (0x1c << 16) | (0x1b << 8) | 0x11
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        access l_ulw_data, 0, u_lw, DATA + 0xffc
        access l_usw_data, 0, u_sw, DATA + 0xffc
        access l_uld_ff8,  0, u_ld, DATA + 0xff8
        access l_uld_ff0,  0, u_ld, DATA + 0xff0

        la   a0, h_part3
        call puts
        li   t0, CODE >> 2              # the table of part 1 again,
        csrw pmpaddr0, t0               # with entry 1 locked: L TOR X
        li   t0, DATA >> 2
        csrw pmpaddr1, t0
        li   t0, (DATA + 0x1000) >> 2
        csrw pmpaddr2, t0
        li   t0, (0x1b << 24) | (0x0b << 16) | (0x8c << 8)
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        access l_msw_code, 3, m_sw, CODE + 0x404
        li   t0, DATA >> 2              # try to raise the bottom of entry 1
        csrw pmpaddr0, t0
        csrr s8, pmpaddr0
        la   a0, m_bottom
        call puts
        li   t1, CODE >> 2
        la   a0, m_same
        beq  s8, t1, 1f
        la   a0, m_moved
1:      call puts
        call newline
        li   a1, 0x1f                   # entry 0: NAPOT RWX on 8 bytes
        call setcfg0
        la   a0, m_cfg_rwx
        call puts
        call puthex
        call newline
        access l_usw_c0, 0, u_sw, CODE
        access l_usw_c8, 0, u_sw, CODE + 8
        li   a1, 0x80                   # the fix: lock entry 0 as OFF
        call setcfg0
        la   a0, m_cfg_lock
        call puts
        call puthex
        call newline
        access l_usw_c0, 0, u_sw, CODE
        li   a1, 0x1f                   # try to reopen it
        call setcfg0
        la   a0, m_cfg_again
        call puts
        call puthex
        call newline
        j    pass

setcfg0:                                # pmp0cfg := a1; a1 = the byte read back
        csrr t0, pmpcfg0
        andi t0, t0, -256
        or   t0, t0, a1
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        csrr t0, pmpcfg0
        andi a1, t0, 0xff
        ret

show:                                   # a0 address, a1 mode, a2 start, a3 label
        mv   s10, ra
        mv   s5, a0
        mv   s6, a1
        mv   s7, a2
        mv   a0, a3
        call puts
        mv   a0, s5
        mv   a1, s6
        mv   a2, s7
        call try                        # comes back through trap: s3 = mcause, s4 = mtval
        li   t0, 8                      # ecall from U: the access worked
        beq  s3, t0, 5f
        li   t0, 11                     # ecall from M: the access worked
        beq  s3, t0, 5f
        la   a0, m_cause
        call puts
        mv   a1, s3
        call puthex
        la   a0, m_mtval
        call puts
        sub  t0, s4, s5
        beqz t0, 3f
        bltz t0, 2f
        la   a0, m_plus
        call puts
        sub  a1, s4, s5
        call puthex
        j    6f
2:      la   a0, m_minus
        call puts
        sub  a1, s5, s4
        call puthex
        j    6f
3:      la   a0, m_addr
        call puts
        j    6f
5:      la   a0, m_ok
        call puts
6:      call newline
        mv   ra, s10
        ret

try:                                    # a0 address, a1 mode, a2 start
        mv   s1, ra
        li   t0, 3 << 11
        csrc mstatus, t0
        slli t0, a1, 11
        csrs mstatus, t0                # MPP = the mode to try
        csrw mepc, a2
        mret
        .balign 4
trap:                                   # M mode: record the cause and return to show
        li   t0, MPRV
        csrc mstatus, t0
        csrr s3, mcause
        csrr s4, mtval
        mv   ra, s1
        ret

m_sw:                                   # M-mode routines, in the image
        sw   zero, 0(a0)
        ecall
m_lw:   lw   t0, 0(a0)
        ecall
m_lw_mprv:                              # the same load with U-mode rights
        li   t0, 3 << 11
        csrc mstatus, t0                # MPP = U
        li   t0, MPRV
        csrs mstatus, t0
        lw   t0, 0(a0)
        li   t1, MPRV
        csrc mstatus, t1
        ecall
m_jump_mprv:                            # a fetch is not affected by MPRV
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, MPRV
        csrs mstatus, t0
        jr   a0

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

puthex:                                 # print a1 in hex, no leading zeros
        li   t0, UART
        li   t2, 60
        li   t3, 0
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

newline:
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .balign 0x20000                 # the task's code page, RAM + 0x20000
code_page:
        .dword 0                        # code+0x0: the 8 bytes of part 3
        .dword 0                        # code+0x8
u_lw:   lw   t0, 0(a0)                  # U-mode routines: the access, then ecall
        ecall
u_ld:   ld   t0, 0(a0)
        ecall
u_sw:   sw   zero, 0(a0)
        ecall
u_sb:   sb   zero, 0(a0)
        ecall
        .balign 1024                    # code+0x400
u_fetch:
        ecall                           # fetching this word is the fetch test
        .word 0                         # code+0x404: the M-mode store target
        .balign 4096                    # the task's data page, RAM + 0x21000
data_page:
        .skip 4096

        .include "exit.S"

        .section .rodata
h_part1:     .asciz "part 1: code X (entry 1), data RW (entry 2), UART RW (entry 3), nothing locked\n"
h_part2:     .asciz "part 2: entry 0 R on the word at data+0xffc, entry 1 RW on the data page\n"
h_part3:     .asciz "part 3: the table of part 1 with entry 1 locked\n"
l_ufetch:    .asciz "U fetch  code+0x400 : "
l_usw_code:  .asciz "U sw     code+0x400 : "
l_ulw_data:  .asciz "U lw     data+0xffc : "
l_uld_data:  .asciz "U ld     data+0xffc : "
l_ulw_spare: .asciz "U lw     spare      : "
l_usb_uart:  .asciz "U sb     uart+0x7   : "
l_msw_code:  .asciz "M sw     code+0x404 : "
l_mlw_code:  .asciz "M lw     code+0x400 : "
l_mlw_mprv:  .asciz "M lw     code+0x400 , MPRV=1 MPP=U : "
l_mjump_mprv: .asciz "M jump   code+0x400 , MPRV=1 MPP=U : "
l_usw_data:  .asciz "U sw     data+0xffc : "
l_uld_ff8:   .asciz "U ld     data+0xff8 : "
l_uld_ff0:   .asciz "U ld     data+0xff0 : "
l_usw_c0:    .asciz "U sw     code+0x0   : "
l_usw_c8:    .asciz "U sw     code+0x8   : "
m_bottom:    .asciz "pmpaddr0 after writing the data page's address: "
m_same:      .asciz "unchanged"
m_moved:     .asciz "changed"
m_cfg_rwx:   .asciz "pmp0cfg after writing 0x1f (NAPOT RWX): 0x"
m_cfg_lock:  .asciz "pmp0cfg after writing 0x80 (L, OFF): 0x"
m_cfg_again: .asciz "pmp0cfg after writing 0x1f again: 0x"
m_ok:        .asciz "ok"
m_cause:     .asciz "mcause "
m_mtval:     .asciz "  mtval = "
m_addr:      .asciz "addr"
m_plus:      .asciz "addr + 0x"
m_minus:     .asciz "addr - 0x"
```

</details>

## How a security monitor uses the table {#monitor}

In 2020, Lee, Kohlbrenner, Shinde, Asanović and Song presented Keystone at EuroSys, an open framework whose M-mode security monitor builds a trusted execution environment from nothing but PMP, in a direct use of rules 1 and 4. Entry 0 covers the monitor's own memory with no permissions for S and U, keeping the operating system and every enclave out while the monitor, in M-mode with L clear, keeps using it. The lowest-priority entry gives the operating system all of memory with full permissions; everything the earlier entries do not claim falls through to it. Each enclave receives one entry over its contiguous physical region, granting nothing while the operating system runs; when the monitor switches into the enclave, it opens that entry, closes the operating system's catch-all, and sets a second entry over the buffer the enclave shares with the host, so the enclave sees only its own region and the shared buffer.

Three properties follow. Every switch rewrites entries, so no enclave entry can be locked, and the monitor's security rests on being the only M-mode code. An enclave's private memory is one entry, so it must be physically contiguous, and the number of live enclaves is bounded by [the entry count](/pmp-in-practice-reconfiguration-and-limits#entry-budget). And the monitor trusts that the physical address it checks names the memory it believes; a [later chapter](/memory-aliasing-attacks-on-pmp) shows what happens when two physical addresses reach the same cell. PMP also checks only the hart's own accesses; a DMA engine needs a protection unit of its own, the [IOMMU or the IOPMP](/dma-attacks-and-iommus#mcu).

## The pitfall catalogue {#pitfalls}

Each row is a rule of this chapter applied carelessly, with the habit that avoids it.

| pitfall | rule behind it | what to do |
|---|---|---|
| S or U mode faults on memory that should be open | rule 4: no match denies S and U | end the table with an entry that grants the rest of memory |
| M-mode walks through a region meant to be protected | rule 3: L = 0 exempts M-mode | lock the entry, or use [Smepmp](/smepmp-machine-mode-lockdown#mseccfg) |
| a TOR entry in position 0, or after a NAPOT entry | TOR's bottom is the previous `pmpaddr` as stored: zero for entry 0, and for a NAPOT neighbour its encoded value with the trailing ones, a point inside that region rather than its top | hold the bottom in an OFF entry just before, locked when the TOR entry is |
| a later entry that allows the access is ignored | rule 1: the first matching entry decides | order entries from specific to general and check overlaps |
| an access half inside a region fails | rule 2: all bytes or nothing | align region edges to the widest access that crosses them |
| part of a misaligned store lands before the fault | checks are per memory operation | keep data away from region edges, or forbid misaligned accesses |
| a locked entry without X over firmware, or a locked range that later code must change | locks last until reset | verify the table before locking, lock last |
| the previous configuration byte under a locked TOR entry | the lock covers `pmpaddr`$_{i-1}$ only | lock entry $i-1$ as OFF |
| a PMP change is not seen by the next access | cached translations may carry the old decision | `sfence.vma` with `x0, x0` after every PMP write on a hart with paging |
| a page table inside a denied region | implicit PTE reads are S-mode accesses | keep page tables in memory the table grants S-mode |
| NA4 requested on a hart with a coarse grain | WARL: the hart keeps a legal value of its choice | read `pmpcfg` back; QEMU ignores the write and keeps the old byte, Ibex treats the mode as OFF |
| an entry written with W = 1 and R = 0, meant as write-only | the combination R = 0, W = 1 is reserved; R, W and X are one WARL field, so the hart may store another value | grant R with W (as the UART entry does) and read the byte back |
| a device with read side effects on the instruction bus | on Ibex the PMP check does not hold back the fetch request; only the fault is raised | keep such devices off the instruction-fetch bus |
| a NAPOT base that is not a multiple of the size | the encoding has no field for a misaligned base | decode every entry after writing it ([RISC-V PMP chapter](/riscv-pmp#pitfalls)) |

## Exercise: lock the data entry too {#exercise}

In the third part of the program, where entry 1 (the code page, TOR, X) is locked, lock entry 2 (the data page, TOR, R and W) as well by writing 0x8B into its configuration byte. Predict the outcome of (a) an M-mode store into the data page, (b) an M-mode fetch of an instruction placed in the data page, (c) an M-mode write to `pmpaddr1`, and (d) a U-mode load from the data page.

> [!SOLUTION] Show solution
>
> 1. 0x8B is 1000 1011 in binary: L = 1, A = 01 (TOR), X = 0, W = 1, R = 1. Entry 2 keeps its region, 0x21000 to 0x21FFF, and now binds M-mode.
> 2. (a) The M-mode store matches entry 2, L is set, so rule 3 consults W. W is set: the store succeeds.
> 3. (b) The M-mode fetch matches entry 2, L is set, X is clear: instruction access fault, cause 1. Before the lock the same fetch succeeded, because M-mode ignored the entry.
> 4. (c) `pmpaddr1` is the top of entry 1 and the bottom of entry 2. Entry 1 is locked, so writes to `pmpaddr1` are already ignored; entry 2 being a locked TOR entry ignores them for a second reason. The read-back is unchanged.
> 5. (d) Nothing changed for U-mode: entry 2 matches, R is set, the load succeeds. Locking adds M-mode to the modes the bits bind and takes nothing from S and U.

The [next chapter](/smepmp-machine-mode-lockdown) changes rule 3 itself: with the Smepmp extension, an entry with L clear can keep M-mode out without binding S and U to the same bits, and a no-match can deny M-mode too.

<Quiz id="q8" />

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, version 20250508: the physical memory protection sections (CSRs, address matching, locking, priority and matching, paging), the `mstatus` MPRV field and the `mtval` register.
- lowRISC, Ibex Reference Guide, Physical Memory Protection (the PMPGranularity parameter, NA4 treated as OFF with a non-zero grain, fetch requests not gated).
- D. Lee, D. Kohlbrenner, S. Shinde, K. Asanović and D. Song, "Keystone: An Open Framework for Architecting Trusted Execution Environments", EuroSys 2020.
- QEMU's RISC-V target, as one implementation of the specification: the `pmp-granularity` CPU property and the ignored NA4 write in the grain program, and the splitting of misaligned accesses in the task program.
