---
title: "Physical Memory Protection"
slug: "riscv-pmp"
date: "2026-12-22"
updated: "2026-12-22"
description: "How a RISC-V hart checks every physical address that S-mode and U-mode touch: the pmpcfg and pmpaddr registers, the TOR, NA4 and NAPOT matching modes, the rule that the lowest-numbered match decides, the lock bit, and a bare-metal program on QEMU that shows each rule at work."
tags: [risc-v, pmp, physical-memory-protection, pmpcfg, pmpaddr, napot, machine-mode, privileged-architecture]
series: "RISC-V"
series_order: 27
teaches: [pmpcfg-pmpaddr, tor-na4-napot, pmp-check-order, pmp-lock-bit, pmp-default-for-s-and-u, smepmp-note]
mentions: [principle-of-least-privilege, page-fault-causes]
prerequisites: [riscv-plic]
merged_from: []
---

A page table decides what a process may touch, but the kernel writes the page tables, and machine mode does not use them at all. Something has to sit underneath both: a check on the physical address itself, set up by the most privileged software and binding on everything above it. On RISC-V this check is **Physical Memory Protection (PMP)**. This chapter reads its registers bit by bit, works out which addresses an entry covers, follows the order in which the hardware consults the entries, and then runs a small bare-metal program on QEMU in which every rule decides a real access.

**Prerequisites:** [Privilege levels](/riscv-privilege-levels) for M, S and U mode, [Traps I](/riscv-trap-causes) for the cause codes and `mtval`, [Traps II](/riscv-trap-entry-and-return) for `mret`, and [Sv39](/riscv-sv39-page-tables) with [satp and page faults](/riscv-satp-tlb-and-page-faults) for translation, page faults and `sfence.vma`.

## Protection below the page table {#why-pmp}

Virtual memory protects processes from each other, and the kernel from processes, because every user access goes through a page table the kernel controls. It cannot protect anything from the kernel, since the kernel can map any physical page it likes. It also does nothing for machine mode, which runs with translation off. On a typical RISC-V system M-mode holds firmware that S-mode should not read or overwrite, and that firmware has no way to stop a kernel that builds a mapping to its memory. Small microcontrollers make the gap wider still: many implement only M-mode and U-mode, have no page tables at all, and still want to keep a user task out of the memory of the code that runs it.

PMP closes this gap with a check on physical addresses. It lets each layer of software give the layer below it only the memory that layer needs, which is the [principle of least privilege](/protection-and-the-access-matrix#principles) applied to RAM and devices. Figure 1 shows where the check sits. An S-mode or U-mode access is translated first, if paging is on, and the resulting physical address then goes through the PMP check before it reaches memory. The reads of the page-table walk are physical accesses too, and PMP checks them as S-mode accesses. An M-mode access skips translation, and PMP restricts it only through a [locked](#lock) entry, or when the deciding entry covers only part of the access.

![Two paths into memory. Left: an S-mode or U-mode access has a virtual address, which the page table translates (a refusal is a page fault, cause 12, 13 or 15); the walk's own reads of PTEs go to the PMP check as S-mode accesses; the physical address goes to the PMP check (a refusal is an access fault, cause 1, 5 or 7) and then to memory. Right: an M-mode access has a physical address at once and passes the PMP check unless the first matching entry is locked (L = 1) and lacks the needed R, W or X bit, or covers only part of the access.](figures/pmp-path.svg)

*Figure 1. Translation first, then the PMP check on the physical address. The two kinds of refusal raise different exceptions.*

The two checks report failures differently. A refusal by the page table is [a page fault](/riscv-satp-tlb-and-page-faults#page-faults): cause 12 for a fetch, 13 for a load and 15 for a store. A refusal by PMP is an **access fault**: cause 1 for a fetch, 5 for a load and 7 for a store or AMO. From [`scause`](/riscv-trap-causes#cause-codes) alone a kernel can therefore tell a page-table refusal from a refusal by a check on the physical address. That check is PMP or the platform's fixed physical memory attributes (PMAs), which raise access faults too, for example for an address with no device behind it. The trap value follows the access: with paging on, `stval` or `mtval` holds the faulting virtual address even for an access fault, so a handler cannot read the physical address from it.

An access passes only if both checks allow it. Suppose the kernel maps a virtual page with W set onto physical memory that PMP marks read-only. A load through that page succeeds, and a store raises a store access fault with cause 7, even though the PTE allows the write.

Because PMP looks at the physical address after translation, S-mode cannot get around it by building a mapping. A PTE that points into protected firmware memory produces a physical address inside the protected range, and the check refuses it.

<Quiz id="q1" />

## Entries: pmpcfg and pmpaddr {#csrs}

PMP is a small table of **entries**. The specification allows up to 64, and an implementation provides 0, 16 or 64 of them, always starting from entry 0. Each entry has two parts: an 8-bit configuration and an address register. Only M-mode can read or write them.

The configuration bytes are packed into the `pmpcfg` CSRs. On RV64 each `pmpcfg` register is 64 bits wide and holds eight entries, entry 0 in the lowest byte of `pmpcfg0` and entry 7 in its highest byte. Entries 8 to 15 are in `pmpcfg2`, and so on up to `pmpcfg14`, which holds entries 56 to 63. Only the even-numbered registers exist on RV64; `pmpcfg1` and the other odd ones are illegal there. RV32 uses all sixteen, `pmpcfg0` to `pmpcfg15`, with four entries each. In general entry $i$ is byte $i \bmod 8$ of `pmpcfg` number $2\lfloor i/8 \rfloor$, so entry 10 is byte 2 of `pmpcfg2`, bits 23 to 16.

Figure 2 shows one configuration byte.

![The 8-bit PMP configuration of one entry, bit 7 on the left: L (lock), two reserved bits that read as zero, the two-bit A field (0 OFF, 1 TOR, 2 NA4, 3 NAPOT), then X, W and R. Below, the example 0x1f decoded as L = 0, A = 3 (NAPOT), X = W = R = 1. At the bottom, pmpcfg0 on RV64 as eight bytes, entry 7 in the top byte and entry 0 in the bottom byte.](figures/pmpcfg.svg)

*Figure 2. One configuration byte, and eight of them packed into `pmpcfg0`.*

- **R, W, X** (bits 0, 1, 2) permit reads, writes and instruction fetches. A clear bit denies that kind of access. The combinations with R = 0 and W = 1 are reserved.
- **A** (bits 4 and 3) is the address-matching mode: 0 is OFF (the entry matches nothing), 1 is TOR, 2 is NA4 and 3 is NAPOT. The next section explains them.
- **L** (bit 7) locks the entry and makes its permissions apply to M-mode too.
- Bits 6 and 5 are reserved.

Reading a configuration byte is a matter of splitting it into these fields. The value `0x1f` is binary 0001 1111: A = 3 and R, W, X all set, so it is a NAPOT entry that allows everything. The value `0x0f` is 0000 1111: A = 1 with R, W and X, a TOR entry that allows everything. The value `0x18` is A = 3 with no permission bits, a NAPOT entry that allows nothing. Setting bit 7 turns it into `0x98`, the same entry locked.

Each `pmpaddr` register holds a physical address shifted right by 2. On RV64 a physical address has 56 bits, and `pmpaddr` keeps its bits 55 to 2 in register bits 53 to 0, which is 54 bits; the top 10 bits of the register read as zero. To turn the address 0x80000000 into a `pmpaddr` value, shift it right by 2 to get 0x20000000, and shift left by 2 to go back. Addresses in PMP therefore have a granularity of 4 bytes at best.

All PMP fields are WARL (write any value, read a legal one), so an implementation may hard-wire some bits, and software finds out which ones exist by writing and reading back. On a hart that implements all 54 address bits with a 4-byte grain, writing all ones to `pmpaddr0` reads back as 0x3fffffffffffff; a hart with fewer physical address bits or a coarser grain reads back fewer ones, but never any of the top 10 bits. QEMU's hart keeps the top 10 bits as well: the [demonstration](#demo) below writes all ones and reads back all 64 of them.

<Quiz id="q2" />

## Matching an address: TOR, NA4 and NAPOT {#modes}

The A field decides how an entry turns its `pmpaddr` into a range of addresses. OFF matches nothing. The other three modes trade flexibility against the number of registers they use.

### TOR: top of range {#tor}

In TOR mode, entry $i$ matches every address $y$ with

$$
\texttt{pmpaddr}_{i-1} \cdot 4 \;\le\; y \;<\; \texttt{pmpaddr}_i \cdot 4 .
$$

The entry's own register is the top of the range, exclusive, and the previous entry's register is the bottom, inclusive. For entry 0 the bottom is address 0. If the bottom is not below the top, the entry matches nothing.

Suppose S-mode may only read the 8 KiB from 0x1000 up to 0x3000 (exclusive). The range starts at 0x1000, which is not a multiple of its size, so NAPOT (below) cannot describe it, but TOR can:

$$
\begin{aligned}
\texttt{pmpaddr0} &= \text{0x1000} \gg 2 = \text{0x400},\\
\texttt{pmpaddr1} &= \text{0x3000} \gg 2 = \text{0xc00}.
\end{aligned}
$$

Entry 1 gets A = 1 and R = 1, the byte 0000 1001 or `0x09`. Its byte is byte 1 of `pmpcfg0`, so the value written is `0x0900`. Entry 0 stays OFF: its address register serves only as the bottom of entry 1's range. TOR can describe any range at 4-byte granularity, at the cost of two address registers. The bottom comes from `pmpaddr` of entry $i-1$ whatever that entry's own mode is, and this rule causes one of the classic PMP bugs, shown [later in the chapter](#pitfalls).

### NA4: four bytes {#na4}

NA4 matches exactly the 4 bytes starting at $\texttt{pmpaddr}_i \cdot 4$. It is the smallest region PMP can describe and is rarely useful on its own. A platform may make PMP coarser than 4 bytes: in general the grain is $2^{G+2}$ bytes, the same for every entry, and when $G \ge 1$ NA4 cannot be selected. Software finds $G$ by writing zero to entry 0's configuration and all ones to `pmpaddr0`, then reading `pmpaddr0` back: $G$ is the position of the lowest set bit. On QEMU's hart the value read back has bit 0 set, so $G = 0$ and the grain is 4 bytes.

### NAPOT: a power of two in one register {#napot}

NAPOT (naturally aligned power of two) describes a region whose size is a power of two, at least 8 bytes, starting at a multiple of its size. One register holds both the base and the size. The trick is in the low bits: the number of **trailing ones** $k$ in `pmpaddr` gives the size,

$$
\text{size} = 2^{k+3} \text{ bytes},
$$

and the bits above the first zero hold the base. A value ending in 0 has $k = 0$ and covers 8 bytes, one ending in 01 covers 16 bytes, one ending in 011 covers 32, and so on. Figure 3 shows the pattern and one example.

![Top: NAPOT patterns of the low bits of pmpaddr. Ending in 0: 8 bytes; ending in 01: 16 bytes; ending in 011: 32 bytes; ending in a 0 followed by k ones: 2^(k+3) bytes. Bottom: the value 0x9ff in binary, 1001 1111 1111, with nine trailing ones marked; k = 9 gives 2^12 = 4096 bytes, and clearing the ones and the zero above them, then shifting left by 2, gives 0x2000 as the base.](figures/napot.svg)

*Figure 3. In NAPOT mode the trailing ones of `pmpaddr` give the size and the bits above them give the base.*

To **encode** a region of size $S = 2^n$ at base $B$ (a multiple of $S$), shift the base and fill in $n - 3$ ones:

$$
\texttt{pmpaddr} = (B \gg 2) \;\big|\; \left(\tfrac{S}{8} - 1\right).
$$

The OR never collides with base bits, because $B$ is a multiple of $S$, so $B \gg 2$ has its low $n - 2$ bits clear while the ones fill only the low $n - 3$. The bit just above the ones is therefore always a 0, and that zero is what ends the count.

To **decode** a value $V$, count its trailing ones $k$; the size is $2^{k+3}$, and the base is

$$
B = (V \gg (k+1)) \ll (k+3),
$$

which clears the ones and the zero above them and undoes the shift by 2.

Take the 4 KiB page that starts at 0x2000 as an example. Here $S = 4096 = 2^{12}$, so $n = 12$ and $k = 9$:

$$
\begin{aligned}
\texttt{pmpaddr} &= (\text{0x2000} \gg 2) \;|\; (512 - 1)\\
&= \text{0x800} \;|\; \text{0x1ff} = \text{0x9ff}.
\end{aligned}
$$

Decoding goes back the same way. In binary 0x9ff is 1001 1111 1111: nine trailing ones give $2^{12}$ bytes, and $(\text{0x9ff} \gg 10) \ll 12 = 2 \ll 12$ gives the base 0x2000 back.

When all 54 address bits are set, the count runs to the top of them: $k = 54$ gives $2^{57}$ bytes, more than the whole 56-bit physical address space, so the entry matches every address. The specification's table of NAPOT sizes continues to exactly this pattern, so it needs no special case.

This small C program encodes four regions and the all-ones case, then decodes each value again:

```c title="napot.c"
#include <inttypes.h>
#include <stdio.h>

/* pmpaddr for a NAPOT region: size a power of two, at least 8, base a multiple of size */
static uint64_t napot(uint64_t base, uint64_t size) {
    return (base >> 2) | ((size >> 3) - 1);
}

int main(void) {
    uint64_t base[] = {0x2000, 0x10000, 0x10000000, 0x80000000, 0};
    uint64_t size[] = {1u << 12, 1u << 16, 1u << 12, 1u << 27, (uint64_t)1 << 57};
    for (int i = 0; i < 5; i++) {
        uint64_t v = napot(base[i], size[i]);
        int k = 0;
        while ((v >> k) & 1)                      /* count the trailing ones */
            k++;
        uint64_t b = (v >> (k + 1)) << (k + 3);   /* decode it again */
        printf("%#11" PRIx64 " 2^%-2d -> %#16" PRIx64 "  k=%-2d -> %#" PRIx64 "\n",
               base[i], k + 3, v, k, b);
    }
    return 0;
}
```

```text output-of="napot"
     0x2000 2^12 ->            0x9ff  k=9  -> 0x2000
    0x10000 2^16 ->           0x5fff  k=13 -> 0x10000
 0x10000000 2^12 ->        0x40001ff  k=9  -> 0x10000000
 0x80000000 2^27 ->       0x20ffffff  k=24 -> 0x80000000
          0 2^57 -> 0x3fffffffffffff  k=54 -> 0
```

Each line shows the base, the size as a power of two, the encoded `pmpaddr`, the count of trailing ones and the base decoded from it. The third line is the page of QEMU's UART at 0x10000000, and the fourth is 128 MiB of RAM at 0x80000000, from there up to 0x88000000 (exclusive). The last line is the all-ones value, which reappears [below](#open-entry) as the entry that opens all of memory.

The three modes compare as follows.

| | TOR | NA4 | NAPOT |
|---|---|---|---|
| sizes | any multiple of 4 bytes | 4 bytes | a power of two, at least 8 bytes |
| alignment | 4 bytes | 4 bytes | a multiple of the size |
| address registers | 2 (its own and the previous) | 1 | 1 |

NAPOT is the usual choice, since RAM, device windows and firmware images are mostly power-of-two sized and aligned. TOR covers the rest.

**Problem.** Encode a NAPOT entry for the 16 KiB region that starts at 0xc000, and check it by decoding.

> [!SOLUTION] Show solution
> 1. The size is $2^{14}$ bytes, so $n = 14$ and the value needs $k = 11$ trailing ones. The base 0xc000 is three times 0x4000, a multiple of the size, so NAPOT can describe it.
> 2. Shift the base: $\text{0xc000} \gg 2 = \text{0x3000}$.
> 3. The ones: $2^{14}/8 - 1 = 2^{11} - 1 = \text{0x7ff}$.
> 4. OR them: $\text{0x3000} \;|\; \text{0x7ff} = \text{0x37ff}$.
> 5. Decode: 0x37ff is binary 11 0111 1111 1111, which ends in eleven ones, so the size is $2^{14}$ bytes, and $(\text{0x37ff} \gg 12) \ll 14 = 3 \ll 14 = \text{0xc000}$.

<Quiz id="q3" />

## The check: the lowest-numbered match decides {#check}

With several entries, an address can fall inside more than one of them. RISC-V settles this with a fixed priority: the hardware looks at the entries from 0 upwards, and **the lowest-numbered entry that matches any byte of the access decides** whether it succeeds. Higher entries are not consulted. Figure 4 draws the whole decision.

![A flowchart. An access of type read, write or fetch arrives in some privilege mode. For i from 0: if entry i is OFF or does not match, go to i + 1. If it matches only some bytes of the access, the access faults. If it matches all bytes: when the mode is M and L = 0, the access is allowed; otherwise the R, W or X bit matching the access type decides, allowed or access fault. If no entry matched after the last one: M-mode is allowed; S-mode and U-mode fault if at least one PMP entry is implemented.](figures/pmp-check.svg)

*Figure 4. The PMP check for one access. The first matching entry ends the search, and only the bit for this access counts (R for a load, W for a store, X for a fetch).*

The rules in full:

1. The entry that decides must cover **all** bytes of the access. If it covers only some of them, the access fails whatever its R, W, X and L bits say. An 8-byte load from 0x8 to 0xf fails when the deciding entry covers only the four bytes 0xc to 0xf, even if it allows loads.
2. If the deciding entry has L = 0 and the access comes from M-mode, it succeeds. Otherwise (L = 1, or the access is from S or U mode) the R, W or X bit for the kind of access decides.
3. If no entry matches, an M-mode access succeeds. An S-mode or U-mode access fails, provided the hart implements at least one PMP entry. On a hart with no PMP at all, nothing is checked.

Rule 3 is the one that matters most in practice. PMP *grants* rights to S and U mode, which start with none, and it can *take away* rights from M-mode, which starts with all of them. After reset every entry is OFF, so on a hart that has PMP, S-mode and U-mode can touch no memory at all until M-mode writes an entry that allows it.

Priority makes overlapping entries useful, much like rules in a firewall: the specific rule goes first. Suppose entry 0 covers the 4 KiB at 0x2000 with R only (`pmpaddr0` = 0x9ff, configuration `0x19`), and entry 1 covers the 64 KiB from 0 with R, W and X. A store from S-mode to 0x2500 lies in both. Entry 0 has the lower number and does not allow writes, so the store raises a store access fault, cause 7. Entry 1 is never consulted. A store to 0x3000 is outside entry 0 and succeeds through entry 1. The order of the entries matters and the size of the regions does not: swap the two and the store to 0x2500 succeeds, because the 64 KiB entry would then match first.

<Quiz id="q4" />

PMP also checks [the page-table walk](/riscv-sv39-page-tables#walk). The hardware walker reads PTEs from physical memory with an effective privilege of S, so the first entry that matches a page-table page must allow R. It must also allow W when the hardware sets [the A and D bits](/riscv-sv39-page-tables#a-d-bits) itself, because that update is a write to the PTE. If a configuration protects a range that happens to contain a page table, every translation through it fails with an access fault, even though the tables are correct. The fault has the type of the original access: cause 1, 5 or 7 for a fetch, a load or a store.

<Quiz id="q5" />

> [!DEEPER] Going deeper
> - **Changing PMP on a hart with virtual memory.** A hart may cache translations together with their PMP result, including the identity translations of M-mode and of Bare mode. After writing PMP CSRs, M-mode must therefore run [`sfence.vma`](/riscv-satp-tlb-and-page-faults#sfence-forms) with both operands `x0` so that later accesses see the new settings. The demonstration program does this after every change. This holds even while paging is off; only a hart without page-based virtual memory checks PMP synchronously and needs no fence.
> - **MPRV.** When M-mode sets [`mstatus.MPRV`](/riscv-trap-entry-and-return#mprv-tsr), its loads and stores are made with the privilege in `mstatus.MPP`, so if MPP is S or U they are checked by PMP like S or U accesses. Firmware uses this to read a kernel's buffer with the kernel's rights.
> - **Misaligned and multi-part accesses.** A misaligned access may be split into several memory operations, and PMP checks each one separately. Part of a misaligned store can become visible even though another part raises an access fault.

## The lock bit {#lock}

Clearing every permission bit of an entry denies S-mode and U-mode, but M-mode passes straight through it, because rule 2 lets M-mode ignore entries with L = 0. Setting **L** changes two things:

- The entry becomes read-only. Writes to its `pmpcfg` byte and its `pmpaddr` register are ignored, and if the entry is TOR, writes to the previous entry's `pmpaddr` (its bottom) are ignored too, so nobody can shrink a locked range from below. Only a reset of the hart clears L, and setting L locks the entry even when its A field is OFF.
- Its R, W and X bits bind M-mode as well.

The combinations give firmware three tools, each with its own use:

| entry | M-mode | S and U | use |
|---|---|---|---|
| L = 0, no R W X | all | none | hide firmware |
| L = 1, R and X | R, X | R, X | code nobody changes |
| L = 1, no R W X | none | none | erase secrets |

The first row is the usual way to protect firmware. Take firmware in the 128 KiB that start at 0x80000000, the beginning of RAM. Entry 0 is NAPOT over that range ($2^{17}$ bytes, so $k = 14$) with configuration `0x18`. Entry 1 is NAPOT with all 54 bits set and configuration `0x1f`, an allow-all entry behind it. The kernel can use all memory except the firmware's, and the firmware still runs its own code when the kernel calls into it, since M-mode ignores entry 0 while its L bit is clear.

The second row trades secrecy for integrity: every mode, including M-mode, can read and run the code, and none can modify it. A locked entry cannot grant M-mode something it denies to S-mode, because with L = 1 the same three bits apply to all modes.

The third row is a black hole. A firmware that kept a boot key in some region can lock an entry over it with no permissions after it has used the key. The bytes are still in DRAM, but no software on that hart can read them until reset.

Locking is irreversible, which makes it unforgiving during development: a mistake in a locked entry can only be undone by a reset. The two rows that deny everything also protect against different things. L = 0 with no permissions keeps the kernel out; only L = 1 keeps M-mode itself out.

<Quiz id="q6" />

> [!DEEPER] Going deeper
> **Smepmp.** The basic scheme cannot keep M-mode out of S-mode's memory without also locking the entry for everyone, so a bug in firmware can read or run anything a kernel or user task left in RAM. The Smepmp extension adds the `mseccfg` CSR to fix this, in the spirit of the SMEP and SMAP features of other architectures. Its MML bit (bit 0, machine-mode lockdown) changes the meaning of L: an entry with L set belongs to M-mode only and is denied to S and U mode, an entry with L clear belongs to S and U mode only and is denied to M-mode, the reserved R = 0, W = 1 combination now encodes regions shared between the two, and M-mode may execute only from its own regions and from locked shared code regions. Its MMWP bit (bit 1) makes M-mode accesses that match no entry fail, so PMP becomes an allow list for M-mode too. Both bits stay set until reset. A third bit, RLB (bit 2), lets locked entries be edited again, and is meant only for boot code and debugging. Firmware that wants these protections turns them on once, early in boot.

## The open-everything entry firmware uses {#open-entry}

Rule 3 has a consequence for every system that boots in M-mode and then runs a kernel in S-mode. Right after reset every entry is OFF, so the first instruction the kernel tries to fetch matches no entry and fails with an instruction access fault, cause 1. If M-mode has delegated that exception to S-mode, the kernel's trap handler cannot be fetched either, so the hart takes the same fault again and again and the kernel never prints a line. Some entry must therefore open memory to S-mode before the first `mret` into it.

When the M-mode code wants no protection of its own (a minimal boot stub, or a kernel that does its own machine-mode setup and leaves M-mode for good), it writes a single entry:

```asm id="open-entry"
        li   t0, 0x3fffffffffffff       # the open entry: TOR, RWX
        csrw pmpaddr0, t0
        li   t0, 0x0f
        csrw pmpcfg0, t0
        sfence.vma zero, zero
```

Decoded with the previous sections, the configuration `0x0f` is entry 0 with A = 1 (TOR), R, W and X set, and L clear. Every other byte of `pmpcfg0` is 0, so entries 1 to 7 are OFF. Entry 0 in TOR mode starts at address 0 and ends below `pmpaddr0` times 4:

$$
\begin{aligned}
\texttt{pmpaddr0} &= 2^{54} - 1\\
&= \text{0x3fffffffffffff},\\
\text{top} &= (2^{54} - 1)\cdot 4\\
&= 2^{56} - 4\\
&= \text{0xfffffffffffffc}.
\end{aligned}
$$

The entry therefore covers every physical address from 0 up to 0xfffffffffffffb, which includes every device and all of RAM on QEMU's virt machine. Only the topmost 4 bytes of the 56-bit space are left out, because a TOR top cannot be $2^{56}$ itself. Nothing exists at those addresses on virt, so the gap does not matter there. The NAPOT form, the same `pmpaddr0` with configuration `0x1f`, covers those 4 bytes too, since its $2^{57}$-byte region reaches past the end of the space.

With this entry in place S-mode may read, write and execute everywhere, and from then on the page tables alone decide what each S-mode and U-mode access may do. The kernel is trusted with all of physical memory, and M-mode keeps nothing for itself.

Firmware that stays resident does more. OpenSBI, the firmware QEMU loads unless told otherwise, sets up its default domain in the spirit of the first row of the lock table: one region covers the firmware and gives S-mode and U-mode no access, and a region behind it gives S-mode and U-mode the full address space. The [next chapter](/riscv-boot-sbi-and-device-trees#bios-none) follows a machine from reset through firmware to the kernel.

<Quiz id="q7" />

## Watching PMP decide {#demo}

The rules above can be tested directly on QEMU's virt machine with a small bare-metal program. It starts in M-mode with no firmware. For each test it writes some PMP entries, then sends one access into S, U or M mode: [`mret`](/riscv-trap-entry-and-return#xret) enters the chosen mode at a tiny routine, in a page of its own, that loads (or stores) one doubleword and then runs `ecall`. Either the `ecall` (cause 8, 9 or 11) or a fault brings the hart back to M-mode, where the trap handler prints `ok` or the cause. The page under test is the 4 KiB at 0x80200000, called `PAGE` in the program, and the assembler computes its NAPOT value with the formula of the NAPOT section.

The heart of the program is the configuration with a denying entry in front of an allow-all entry:

```asm id="demo-deny"
        li   t0, (PAGE >> 2) | 0x1ff    # NAPOT: the 4 KiB page at PAGE
        csrw pmpaddr0, t0
        li   t0, -1                     # NAPOT, all ones: every address
        csrw pmpaddr1, t0
        li   t0, 0x1f18                 # entry 1: NAPOT RWX; entry 0: NAPOT, nothing
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        probe m_s_load, 1, do_load, PAGE
        probe m_s_store, 1, do_store, PAGE
        probe m_u_load, 0, do_load, PAGE
        probe m_s_next, 1, do_load, PAGE + 0x1000
        probe m_m_load, 3, do_load, PAGE
```

The value `0x1f18` puts `0x18` in byte 0 and `0x1f` in byte 1 of `pmpcfg0`. Writing -1 sets every implemented bit of `pmpaddr1`. Each `probe` line names the label to print, the mode (0 for U, 1 for S, 3 for M), the routine and the address.

<details><summary>Full program</summary>

```asm title="pmp.S"
# PMP on QEMU's virt machine, one probe at a time.
# M mode sets up PMP entries, then sends one access in S, U or M mode
# to a small routine; the routine ends with ecall, a fault ends sooner.
# Either way the trap comes back to M mode, which prints what happened.
        .equ UART, 0x10000000
        .equ PAGE, 0x80200000           # the 4 KiB page the demo protects

        .macro probe label, mode, code, addr
        la   a0, \label
        li   a1, \mode                  # 0 = U, 1 = S, 3 = M
        la   a2, \code
        li   a3, \addr
        call run
        .endm

        .option norvc
        .section .text.init
        .globl _start
_start:                                 # M mode
        la   t0, back
        csrw mtvec, t0
        la   a0, m_grain                # write all ones to pmpaddr0 (entry 0 is OFF)
        call puts                       # and read back the bits the hart keeps
        li   t0, -1
        csrw pmpaddr0, t0
        csrr a1, pmpaddr0
        call puthex
        call newline
        probe m_none, 1, do_load, PAGE  # every entry is OFF after reset

        li   t0, 0x3fffffffffffff       # the open entry: TOR, RWX
        csrw pmpaddr0, t0
        li   t0, 0x0f
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        probe m_open, 1, do_load, PAGE

        li   t0, (PAGE >> 2) | 0x1ff    # NAPOT: the 4 KiB page at PAGE
        csrw pmpaddr0, t0
        li   t0, -1                     # NAPOT, all ones: every address
        csrw pmpaddr1, t0
        li   t0, 0x1f18                 # entry 1: NAPOT RWX; entry 0: NAPOT, nothing
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        probe m_s_load, 1, do_load, PAGE
        probe m_s_store, 1, do_store, PAGE
        probe m_u_load, 0, do_load, PAGE
        probe m_s_next, 1, do_load, PAGE + 0x1000
        probe m_m_load, 3, do_load, PAGE

        li   t0, 0x3fffffffffffff       # entry 1 as TOR: its bottom is pmpaddr0
        csrw pmpaddr1, t0
        li   t0, 0x0f18
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        probe m_tor, 1, do_load, PAGE + 0x1000

        li   t0, -1
        csrw pmpaddr1, t0
        li   t0, 0x1f98                 # entry 0 locked: L = 1
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        probe m_lock, 3, do_load, PAGE
        li   t0, 0x1f18                 # try to unlock: ignored
        csrw pmpcfg0, t0
        csrw pmpaddr0, zero             # try to move it: ignored
        la   a0, m_cfg
        call puts
        csrr a1, pmpcfg0
        call puthex
        csrr t0, pmpaddr0
        li   t1, (PAGE >> 2) | 0x1ff
        la   a0, m_same
        beq  t0, t1, 1f
        la   a0, m_moved
1:      call puts
        call newline
        j    pass

run:                                    # a0 label, a1 mode, a2 code, a3 address
        mv   s1, ra
        mv   s2, a1
        call puts
        li   t0, 3 << 11
        csrc mstatus, t0                # MPP = 0
        slli t0, s2, 11
        csrs mstatus, t0                # MPP = mode
        csrw mepc, a2
        mv   a0, a3
        mret                            # enter the mode at the routine

        .balign 4
back:                                   # M mode, after the ecall or the fault
        csrr s3, mcause
        csrr s4, mtval
        li   t0, 8                      # ecalls from U, S and M are 8, 9 and 11
        beq  s3, t0, 1f
        li   t0, 9
        beq  s3, t0, 1f
        li   t0, 11
        beq  s3, t0, 1f
        la   a0, m_fault
        call puts
        mv   a1, s3
        call puthex
        li   t0, 1                      # a fetch fault: mtval may be 0
        beq  s3, t0, 2f
        la   a0, m_mtval
        call puts
        mv   a1, s4
        call puthex
2:      call newline
        mv   ra, s1
        ret
1:      la   a0, m_ok
        call puts
        call newline
        mv   ra, s1
        ret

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

        .balign 4096                    # the routines get a page of their own
do_load:
        ld   t0, 0(a0)
        ecall
do_store:
        sd   zero, 0(a0)
        ecall

        .include "exit.S"

        .section .rodata
m_grain:   .asciz "pmpaddr0 after writing -1: 0x"
m_none:    .asciz "no entries  S load  page:      "
m_open:    .asciz "open entry  S load  page:      "
m_s_load:  .asciz "deny+all    S load  page:      "
m_s_store: .asciz "deny+all    S store page:      "
m_u_load:  .asciz "deny+all    U load  page:      "
m_s_next:  .asciz "deny+all    S load  next page: "
m_m_load:  .asciz "deny+all    M load  page:      "
m_tor:     .asciz "deny+TOR    S load  next page: "
m_lock:    .asciz "locked      M load  page:      "
m_cfg:     .asciz "after rewriting: pmpcfg0 0x"
m_same:    .asciz ", pmpaddr0 unchanged"
m_moved:   .asciz ", pmpaddr0 changed"
m_ok:      .asciz "ok"
m_fault:   .asciz "mcause "
m_mtval:   .asciz ", mtval 0x"
```

The included `exit.S` powers the virt machine off through its test device, so QEMU exits when the program ends.

</details>

Its output on QEMU's virt machine, started without firmware:

```text id="demo-out"
pmpaddr0 after writing -1: 0xffffffffffffffff
no entries  S load  page:      mcause 1
open entry  S load  page:      ok
deny+all    S load  page:      mcause 5, mtval 0x80200000
deny+all    S store page:      mcause 7, mtval 0x80200000
deny+all    U load  page:      mcause 5, mtval 0x80200000
deny+all    S load  next page: ok
deny+all    M load  page:      ok
deny+TOR    S load  next page: mcause 1
locked      M load  page:      mcause 5, mtval 0x80200000
after rewriting: pmpcfg0 0x1f98, pmpaddr0 unchanged
```

Line by line:

- **pmpaddr0 after writing -1**: bit 0 reads back as 1, so the grain is 4 bytes. QEMU also returns the top 10 bits as ones, where the specification's layout has zeros; a hart that follows the layout and implements all 54 address bits prints 0x3fffffffffffff here.
- **no entries**: right after reset every entry is OFF. The S-mode routine cannot even be fetched, so the fault is an instruction access fault, cause 1, before the load runs. This is the situation the open entry prevents.
- **open entry**: with `pmpaddr0` = 0x3fffffffffffff and `pmpcfg0` = `0x0f`, the same S-mode load succeeds.
- **deny+all**, S load and store: entry 0 matches the page first and allows nothing. The load raises cause 5 and the store cause 7, and `mtval` holds the address, which is physical here because paging is off. U-mode gets the same answer as S-mode, since PMP treats the two modes alike.
- **deny+all**, S load from the next page: one page higher, entry 0 does not match, and entry 1 allows the access.
- **deny+all**, M load: entry 0 matches, but L = 0, so M-mode ignores its permissions.
- **deny+TOR** is the first pitfall of the next section.
- **locked**: with L set (`0x98`), entry 0's empty permissions bind M-mode too, and the M-mode load now faults. The last line shows that the attempts to rewrite `pmpcfg0` and `pmpaddr0` afterwards left entry 0 as it was: its byte still reads `0x98`.

For the instruction access faults the program prints only the cause. The specification lets a platform write 0 to `mtval` on an access fault, and the address of the failed fetch is in `mepc` in any case.

## Where PMP configurations go wrong {#pitfalls}

Most PMP bugs come from a handful of mistakes, and each one follows from a rule above.

**A TOR entry after a NAPOT entry.** In the demonstration's *deny+TOR* test, entry 0 is the denied page in NAPOT mode and entry 1 is the open entry's value in TOR mode (`0x0f` in byte 1). TOR takes its bottom from `pmpaddr0` whatever entry 0's mode is, and `pmpaddr0` holds the NAPOT pattern, so entry 1 covers

$$
\begin{aligned}
4 \cdot \texttt{pmpaddr0} &= \text{0x80200000} + \text{0x7fc} \;\le\; y,\\
y &< \text{0xfffffffffffffc}.
\end{aligned}
$$

Everything below the denied page now matches no entry, including the program's own code just above 0x80000000, so the S-mode fetch faults with cause 1 although the load it was meant to test lies in an allowed page. The fix is to give the allow-all entry NAPOT mode, as the *deny+all* tests do. A TOR entry is safe only when the entry before it holds the intended bottom address, for example an OFF entry whose `pmpaddr` is there for that purpose. Figure 5 compares the two layouts.

![Two address maps, each a column from 0x80000000 at the bottom upwards. Left, deny+all: entry 0 (NAPOT, no permissions) covers the 4 KiB page at 0x80200000; entry 1 (NAPOT, all ones, RWX) covers everything, so S-mode is allowed below and above the page. Right, deny+TOR: entry 0 is the same page; entry 1 (TOR, RWX) starts 0x7fc bytes into that page, so everything below the page, including the program's code near 0x80000000, matches no entry and is denied to S-mode.](figures/tor-pitfall.svg)

*Figure 5. The same denied page with an allow-all entry in NAPOT mode (left) and in TOR mode (right).*

**A NAPOT base that is not aligned.** The encoding formula silently assumes the base is a multiple of the size. Encode "4 KiB at 0x2800" and the OR overlaps a base bit: $(\text{0x2800} \gg 2) \;|\; \text{0x1ff} = \text{0xbff}$, which has ten trailing ones and describes 8 KiB at 0x2000 instead of the intended 4 KiB at 0x2800, a mistake that decoding the value straight away catches.

**Forgetting the allow entry.** A configuration that only denies, for example a single entry protecting firmware, leaves every other address unmatched, and rule 3 denies all of them to S-mode. Every protection scheme ends with an entry that grants S-mode the rest of memory.

**Protecting page tables by accident.** If a denied range contains a page table, the walk's PTE reads (or its A and D writes) are refused and every translation through that table raises an access fault. The page tables look correct in a debugger, which makes this one hard to spot.

**Locking too early.** A locked entry with the wrong range stays wrong until reset, and a locked entry without X over M-mode's own code stops the firmware at its next instruction fetch.

**Problem.** A small board has 128 KiB of RAM at 0x20000 and one 4 KiB device page at 0x10000, and firmware occupies the first 16 KiB of RAM and must be invisible to S-mode and U-mode while M-mode keeps full use of it. S-mode needs R, W and X on the rest of the RAM, and R and W (no X) on the device page. Give each entry's `pmpaddr` and configuration byte, and the value of `pmpcfg0`, using as few entries as you can.

> [!SOLUTION] Show solution
> 1. The firmware entry must come first so that it wins where it overlaps RAM. Its size is $2^{14}$ bytes, so $k = 11$: `pmpaddr0` $= (\text{0x20000} \gg 2) \;|\; (2^{11} - 1) = \text{0x8000} \;|\; \text{0x7ff} = \text{0x87ff}$. It must hide memory from S and U while M-mode keeps using it, so it is NAPOT with no permissions and L = 0: `0x18`.
> 2. The rest of RAM, from 0x24000 to 0x40000, is 112 KiB, which is not a power of two. All of RAM, 128 KiB from 0x20000, is, and entry 0 already decides the first 16 KiB. So entry 1 is NAPOT over all of RAM: `pmpaddr1` $= \text{0x8000} \;|\; (2^{14} - 1) = \text{0xbfff}$, with R, W, X: `0x1f`. No TOR entry is needed.
> 3. The device page is NAPOT with $k = 9$: $(\text{0x10000} \gg 2) \;|\; \text{0x1ff} = \text{0x41ff}$, with R and W: binary 0001 1011, `0x1b`.
> 4. The bytes go into `pmpcfg0` in entry order, entry 0 lowest: $\texttt{pmpcfg0} = \text{0x1b1f18}$.
> 5. Three entries suffice. Any address outside these ranges matches nothing and is denied to S and U mode, and M-mode, with no locked entry, keeps full access everywhere.

<Quiz id="q8" />

## Exercise: two small changes to the demonstration {#exercise}

Take the demonstration program and make two changes, predicting each line of output before you run it.

1. Give the open entry the configuration `0x0b` instead of `0x0f`, and send the S-mode load to the page as before.
2. Then make the page under test read-only for S-mode and U-mode, while M-mode keeps full use of it. Keep the allow-all entry behind it, and probe an S-mode load, an S-mode store and an M-mode store.

> [!SOLUTION] Show solution
> 1. `0x0b` is binary 0000 1011: TOR with R and W but no X. The S-mode load never runs, because the routine that performs it cannot be fetched, so the line reads `mcause 1`, the same as with no entries at all.
> 2. A read-only NAPOT entry is A = 3 with R alone, binary 0001 1001, `0x19`. With the allow-all entry in byte 1, `pmpcfg0` becomes `0x1f19`.
> 3. The S-mode load is allowed by entry 0. The S-mode store matches entry 0 too, which lacks W, so it raises cause 7 with the page address in `mtval`. The M-mode store passes, because L is clear.
> 4. A version of the program that keeps only these two tests makes the open entry without X (the first block), then the read-only page, and adds four labels to `.rodata` (the second block). It prints:
>
> ```asm id="exercise-lines"
>         li   t0, 0x0b                   # TOR, R and W
>         csrw pmpcfg0, t0
>         sfence.vma zero, zero
>         probe m_a, 1, do_load, PAGE
> ```
>
> ```asm id="exercise-ro"
>         li   t0, 0x1f19                 # entry 1: NAPOT RWX; entry 0: NAPOT R
>         csrw pmpcfg0, t0
>         sfence.vma zero, zero
>         probe m_b_load, 1, do_load, PAGE
>         probe m_b_store, 1, do_store, PAGE
>         probe m_b_m, 3, do_store, PAGE
>
>         .section .rodata
> m_a:       .asciz "no X        S load  page:      "
> m_b_load:  .asciz "read-only   S load  page:      "
> m_b_store: .asciz "read-only   S store page:      "
> m_b_m:     .asciz "read-only   M store page:      "
> ```
>
> ```text output-of="exercise"
> no X        S load  page:      mcause 1
> read-only   S load  page:      ok
> read-only   S store page:      mcause 7, mtval 0x80200000
> read-only   M store page:      ok
> ```

The PMP lab among the [bare-metal labs](/riscv-bare-metal-labs-2#lab-pmp) builds a two-region configuration from scratch and handles the access fault in an S-mode trap handler. The [next chapter](/riscv-boot-sbi-and-device-trees) shows what changes when firmware such as OpenSBI, rather than the kernel, owns M-mode and its PMP entries.
