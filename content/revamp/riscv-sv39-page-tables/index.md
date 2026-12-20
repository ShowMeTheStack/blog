---
title: "Sv39 Page Tables: Addresses, PTEs and the Walk"
slug: "riscv-sv39-page-tables"
date: "2026-12-22"
updated: "2026-12-22"
description: "How RISC-V's Sv39 scheme turns a 39-bit virtual address into a physical one: the address split and the canonical-address rule, the page-table entry bit by bit, the three-level walk worked by hand and on QEMU, superpages, the R/W/X encodings, and the accessed and dirty bits."
tags: [risc-v, sv39, page-tables, virtual-memory, pte, superpages, svadu, svnapot, svpbmt, privileged-architecture]
series: "RISC-V"
series_order: 24
teaches: [sv39-va-split, sv39-pte-format, sv39-walk, superpages, rwx-combinations, pte-a-d-bits, svnapot-svpbmt]
mentions: [tlb, page-number-offset-split, page-table-lookup, page-protection-bits, huge-pages, page-table-size-calc]
prerequisites: [riscv-supervisor-mode, paging-and-the-tlb]
merged_from: []
---

In supervisor and user mode, every address a RISC-V hart uses for a load, a store or an instruction fetch is a virtual address. Before the access reaches memory, the hardware translates it through a tree of page tables that the operating system has built in ordinary RAM. On RV64 the smallest of these tree formats is **Sv39**. Every RV64 hart with paging supports it, because the privileged specification requires a hart that offers the larger Sv48 to offer Sv39 as well, and Sv48 and Sv57 reuse its entry format with more levels.

This chapter takes Sv39 apart: how a virtual address is split, what each bit of a page-table entry means, how the hardware walks the tree, how a walk can end early in a superpage, and how the A and D bits record that a page was used. Each step is worked by hand and then checked on QEMU by a short bare-metal program that builds real tables and lets the hardware walk them.

**Prerequisites:** [paging and the TLB](/paging-and-the-tlb) for pages, frames, [the page-number and offset split](/paging-and-the-tlb#address-split) and [protection bits](/paging-and-the-tlb#protection-bits); [two-level paging](/page-table-structures-and-sharing#two-level-paging) for why a page table becomes a tree; and [supervisor mode](/riscv-supervisor-mode) for S-mode, U-mode and [dropping to a lower mode with `mret`](/riscv-supervisor-mode#enter-s).

## Splitting a 39-bit virtual address {#va-split}

Sv39 uses pages of 4 KiB, so the low 12 bits of an address are the offset within the page, since $2^{12} = 4096$. The bits above the offset form the virtual page number, and the hardware looks it up in a tree of tables.

The shape of the tree follows from one design decision: a page table occupies exactly one page, aligned to a page boundary. A page-table entry (PTE) is 8 bytes, so one page holds $4096 / 8 = 512$ entries, and 512 entries are indexed by $\log_2 512 = 9$ bits. Three levels of 9-bit indices plus the 12-bit offset give

$$
3 \times 9 + 12 = 39 \text{ bits},
$$

which is where the name comes from. A 39-bit address space holds $2^{39}$ bytes, which is 512 GiB.

The virtual page number splits into three fields, shown in Figure 1. **`VPN[2]`**, bits 38 to 30, indexes the root table. **`VPN[1]`**, bits 29 to 21, indexes a table one level down, and **`VPN[0]`**, bits 20 to 12, indexes the last table. The offset is bits 11 to 0. The levels are numbered from the bottom: the root is level 2 and the last table is level 0, so `VPN[i]` is the index used at level $i$.

![A 64-bit register drawn as a strip. Bits 63 to 39, 25 bits, must all equal bit 38. Then VPN[2] in bits 38 to 30, VPN[1] in bits 29 to 21 and VPN[0] in bits 20 to 12, each 9 bits wide, and the 12-bit page offset in bits 11 to 0. Below, the address 0x401A28 split into these fields: VPN[2] is 0, VPN[1] is 2, VPN[0] is 1 and the offset is 0xA28; each index is the address shifted right by 30, 21 or 12 and masked with 0x1FF.](figures/va-split.svg)

*Figure 1. The Sv39 split of a virtual address, with 0x401A28 as the example.*

Take the address 0x401A28, a global variable in a user program. Written in binary and grouped as 9, 9, 9 and 12 bits, the low 39 bits are

$$
\begin{aligned}
&\underbrace{000000000}_{\text{VPN}_2}\;\underbrace{000000010}_{\text{VPN}_1}\\
&\underbrace{000000001}_{\text{VPN}_0}\;\underbrace{101000101000}_{\text{offset}}
\end{aligned}
$$

so `VPN[2]` is 0, `VPN[1]` is 2, `VPN[0]` is 1 and the offset is 0xA28 (2600 in decimal). Without writing out the binary, the same fields come from shifts and masks: shift right by 30, 21 or 12 and keep the low 9 bits.

**Bits 63 to 39.** A register holds 64 bits, but only 39 of them take part in the translation. The specification requires bits 63 to 39 of every fetch, load and store address to be copies of bit 38, the way a sign bit is extended. An address that breaks this rule is called non-canonical, and using it causes a page fault whatever the tables contain. The valid addresses therefore form two halves of 256 GiB each: 0x0 to 0x3F_FFFF_FFFF at the bottom of the 64-bit space, and 0xFFFF_FFC0_0000_0000 to 0xFFFF_FFFF_FFFF_FFFF at the top. (Long hexadecimal numbers in this chapter are grouped in fours with an underscore, as the RISC-V manuals do.) Everything between the halves is a hole. Kernels such as Linux put themselves in the upper half and user programs in the lower half, so the top bit of an address tells at once whose it is. The specification chose sign extension over zero extension for exactly this reason.

The following program computes the three indices of an address and applies the canonical rule. It runs on any computer, since it only does arithmetic on 64-bit numbers.

```c title="split.c"
#include <stdio.h>

typedef unsigned long long u64;

// VPN[i] is the 9 bits that start at bit 12 + 9i
static unsigned vpn(u64 va, int i) { return (va >> (12 + 9 * i)) & 0x1FF; }

// bits 63 to 39 must all equal bit 38
static int canonical(u64 va)
{
    u64 top = va >> 38;                 // bits 63 to 38: 26 bits
    return top == 0 || top == (1ULL << 26) - 1;
}

int main(void)
{
    u64 va[] = {0x401A28, 0x3FFFFFFFFF, 0x4000000000, 0xFFFFFFC000000000};
    printf("%-18s VPN[2] VPN[1] VPN[0] offset\n", "va");
    for (int i = 0; i < 4; i++)
        if (canonical(va[i]))
            printf("%#-18llx %6u %6u %6u  0x%03llx\n", va[i], vpn(va[i], 2),
                   vpn(va[i], 1), vpn(va[i], 0), va[i] & 0xFFF);
        else
            printf("%#-18llx page fault: not canonical\n", va[i]);
    return 0;
}
```

```text output-of="split.c"
va                 VPN[2] VPN[1] VPN[0] offset
0x401a28                0      2      1  0xa28
0x3fffffffff          255    511    511  0xfff
0x4000000000       page fault: not canonical
0xffffffc000000000    256      0      0  0x000
```

The last address of the lower half uses root entry 255, and the first address of the upper half uses root entry 256. The lower half of the address space lives in root entries 0 to 255 and the upper half in entries 256 to 511, which lets a kernel share its upper half among all processes by copying 256 root entries. The address 0x40_0000_0000, one past the end of the lower half, has bit 38 set and bits 63 to 39 clear, so it never reaches the tables.

<Quiz id="q1" />

## The page-table entry {#pte}

A page-table entry is one 64-bit word, laid out as in Figure 2. From the top:

- Bit 63, **N**, belongs to the Svnapot extension, and bits 62 and 61, **PBMT**, to the Svpbmt extension. Both are described [after superpages](#svnapot-svpbmt). On a hart without these extensions the bits are reserved.
- Bits 60 to 54 are reserved for future standard use.
- Bits 53 to 10 hold the 44-bit **physical page number** (PPN). The walk treats it as three parts: `PPN[2]` in bits 53 to 28 (26 bits), `PPN[1]` in bits 27 to 19 and `PPN[0]` in bits 18 to 10 (9 bits each).
- Bits 9 and 8, **RSW**, are reserved for supervisor software. The hardware ignores them, so a kernel may keep two bits of its own bookkeeping there, for example a copy-on-write mark.
- Bits 7 to 0 are the flags **D**, **A**, **G**, **U**, **X**, **W**, **R** and **V**, from bit 7 down to bit 0.

Software must write every reserved bit as 0. If a walk reads an entry with a reserved bit set, the access causes a page fault, so a future extension can give those bits a meaning without old kernels misbehaving.

![A 64-bit PTE drawn as a strip: bits 63 to 54 at the left, PPN[2] in bits 53 to 28, PPN[1] in bits 27 to 19, PPN[0] in bits 18 to 10, RSW in bits 9 and 8, then one bit each for D (7), A (6), G (5), U (4), X (3), W (2), R (1) and V (0). A zoom below the strip splits bits 63 to 54 into N (bit 63), PBMT (bits 62 and 61) and reserved bits 60 to 54. At the bottom, the entry 0x2010_0017 decoded: its PPN is 0x80400, so the page is at physical address 0x80400000, and its flags 0x17 are U, W, R and V.](figures/pte.svg)

*Figure 2. The fields of an Sv39 page-table entry, with one entry decoded.*

A physical address is the PPN followed by the 12-bit offset, so Sv39 physical addresses have $44 + 12 = 56$ bits, enough for $2^{56}$ bytes or 64 PiB.

The flags mean the following.

- **V**, valid. With V = 0 the entry maps nothing and the hardware ignores every other bit, so a kernel may store anything there, such as where a swapped-out page lives on disk. An access that reaches it causes a page fault.
- **R**, **W** and **X** allow reads, writes and instruction fetches. Their combinations have more meaning than the three permissions suggest, as the [next section](#rwx) explains.
- **U** marks a page that user mode may use. Pages with U = 0 are for supervisor mode.
- **G** marks a global mapping, one that exists in every address space, as kernel mappings usually do.
- **A** and **D**, accessed and dirty, record that the page has been used and written. They have [a section of their own](#a-d-bits).

**Decoding an entry.** Take the entry 0x2010_0017. The low byte is 0x17, binary 0001 0111, so V, R, W and U are set and X, G, A and D are clear. Shifting the entry right by 10 gives the PPN 0x80400, so the page starts at physical address $\text{0x80400} \times 4096 = \text{0x80400000}$. This entry maps a readable and writable data page that user code may use and may not execute.

Going the other way, a kernel builds an entry from a page-aligned physical address by shifting it right by 12 (dropping the offset) and left by 10 (placing the PPN), then adding the flags. The program below decodes three entries in the same way, including one with W set and R clear, whose meaning the next section explains.

```c title="decode.c"
#include <stdio.h>

typedef unsigned long long u64;

static void decode(u64 pte)
{
    const char *name = "VRWXUGAD";      // bit 0 is V, bit 7 is D
    u64 ppn = (pte >> 10) & ((1ULL << 44) - 1);
    int v = pte & 1, r = (pte >> 1) & 1, w = (pte >> 2) & 1, x = (pte >> 3) & 1;
    printf("0x%04llx_%04llx: PPN %#llx, at %#llx, flags",
           pte >> 16, pte & 0xFFFF, ppn, ppn << 12);
    for (int i = 7; i >= 0; i--)
        if ((pte >> i) & 1)
            printf(" %c", name[i]);
    if (!v || (w && !r) || (pte >> 54))
        printf(": page fault\n");
    else
        printf(": %s\n", (r || x) ? "leaf" : "pointer to a table");
}

int main(void)
{
    decode((0x80200ULL << 10) | 0x01);     // V
    decode((0x80400ULL << 10) | 0x17);     // U W R V
    decode((0x80400ULL << 10) | 0x15);     // U W V
    return 0;
}
```

```text output-of="decode.c"
0x2008_0001: PPN 0x80200, at 0x80200000, flags V: pointer to a table
0x2010_0017: PPN 0x80400, at 0x80400000, flags U W R V: leaf
0x2010_0015: PPN 0x80400, at 0x80400000, flags U W V: page fault
```

<Quiz id="q2" />

## Leaves, pointers and the R/W/X encodings {#rwx}

A walk has to know, at each level, whether the entry it read ends the walk or leads to another table. Sv39 has no separate bit for this. The three permission bits decide it: a valid entry with R = W = X = 0 is a **pointer** to the next-level table, and a valid entry with R or X set is a **leaf** that maps memory. Table 1 lists all eight combinations.

| R W X | Meaning |
|---|---|
| 0 0 0 | pointer to the next-level table |
| 1 0 0 | read-only page |
| 0 0 1 | execute-only page |
| 1 0 1 | read and execute |
| 1 1 0 | read and write |
| 1 1 1 | read, write and execute |
| 0 1 0 | reserved: page fault |
| 0 1 1 | reserved: page fault |

*Table 1. The R, W and X combinations of a valid PTE.*

Four consequences follow from the table, and two more flags need explaining.

**There are no write-only pages.** An entry with W = 1 and R = 0 is reserved, and an access that reaches it causes a page fault, whatever kind of access it is. The program later in this chapter shows a store failing on such an entry although W is set.

**Execute-only pages exist.** X = 1 with R = 0 allows instruction fetches and refuses loads, which stops a program from reading its own code as data. The MXR bit, in the [next chapter](/riscv-satp-tlb-and-page-faults#sum-mxr), can relax this for loads.

**Pointer entries carry no permissions.** The permissions of a page come only from its leaf. In a pointer entry the U, A and D bits are reserved for future use and software must leave them 0.

**An atomic operation needs write permission.** An AMO or a store-conditional on a page without W causes a store page fault, and since a page without R also lacks W, an AMO on an unreadable page is a store page fault too. AMOs never cause load page faults.

**U and the privilege mode.** U-mode may use a page only if its U bit is 1. S-mode may never fetch instructions from a page with U = 1, and it may load from or store to such a page only when the [SUM bit](/riscv-satp-tlb-and-page-faults#sum-mxr) of `sstatus` is set; normally SUM is clear, so a kernel that follows a bad user pointer faults instead of reading user memory by accident. M-mode is not translated at all, unless it sets MPRV, as [the chapter on trap return](/riscv-trap-entry-and-return#mprv-tsr) shows.

**G and address spaces.** The G bit tells the TLB that a mapping is the same in every address space, so it need not keep one copy per address space or flush it on a switch. A pointer entry with G = 1 declares every mapping below it global. Forgetting G on a global mapping only costs speed. Setting G on a mapping that differs between processes is a software bug: after a switch, the hart may use either process's translation.

> [!DEEPER] Going deeper
>
> **W without R, revisited.** The ratified shadow-stack extension Zicfiss gives the encoding R = 0, W = 1, X = 0 a meaning when machine mode sets the SSE bit of `menvcfg`: a shadow-stack page, which only the shadow-stack instructions may write. (`senvcfg.SSE` only switches the shadow-stack instructions on for U-mode; it does not change what the encoding means.) An ordinary store to it causes a store access fault. A page fault would suggest a page the kernel can repair, so the different cause lets the kernel recognise a broken program at once. With the extension off, the encoding stays reserved as in Table 1.
>
> **Why the encoding works.** Because only the permission bits distinguish leaves from pointers, any level can hold a leaf, which is what makes [superpages](#superpages) possible without a separate page-size field.

<Quiz id="q3" />

## The walk, step by step {#walk}

The page-table walker is the hardware that reads the tree. It starts from the `satp` register, whose PPN field holds the physical page number of the root table. (The full format of `satp`, including the mode field that turns Sv39 on, is in [the next chapter](/riscv-satp-tlb-and-page-faults#satp).) For a virtual address `va` used in S-mode or U-mode, the walk goes as follows, and Figure 3 shows it.

1. Check that bits 63 to 39 of `va` equal bit 38. If not, raise a page fault.
2. Set the table address $a$ to $\text{satp.PPN} \times 4096$ and the level $i$ to 2.
3. Read the 8-byte PTE at $a + \text{VPN}[i] \times 8$. This is a physical memory read. If [physical memory protection](/riscv-pmp#check) or the platform forbids it, the result is an access fault.
4. If V = 0, or R = 0 and W = 1, or a reserved bit is set, raise a page fault.
5. If R = 1 or X = 1, the entry is a leaf: go to step 6. Otherwise it is a pointer. Decrease $i$ by one. If $i$ is now below 0, raise a page fault, because a pointer at level 0 has nowhere to point. Otherwise set $a$ to $\text{PTE.PPN} \times 4096$ and go back to step 3.
6. If the leaf was found above level 0, check that it is aligned, as [superpages](#superpages) explain. A misaligned leaf is a page fault.
7. Check the U bit against the current mode, and R, W or X against the access (R for a load, W for a store, X for a fetch). Any failure is a page fault.
8. If A = 0, or the access is a store and D = 0, either raise a page fault or set the bits, as [the A and D section](#a-d-bits) explains.
9. Form the physical address. For a leaf at level 0 it is $\text{PTE.PPN} \times 4096 + \text{offset}$.

![The three-level walk. The satp register supplies the root table's page number. VPN[2] of the virtual address indexes the root table, and that entry's PPN locates the level-1 table. VPN[1] indexes the level-1 table, whose entry locates the level-0 table. VPN[0] indexes the level-0 table, and that leaf entry's PPN, followed by the 12-bit offset, is the physical address.](figures/walk.svg)

*Figure 3. An Sv39 walk to a 4 KiB page: one table read per level.*

[A page fault](/riscv-satp-tlb-and-page-faults#page-faults) raised anywhere in the walk is reported with the type of the original access: an instruction page fault (cause 12) for a fetch, a load page fault (cause 13) for a load, and a store page fault (cause 15) for a store or an AMO. The faulting virtual address goes into `stval` or `mtval`; the specification allows an implementation to write 0 there instead, and QEMU writes the address.

A walk to a 4 KiB page reads three PTEs, one per level, before the access itself can happen. That would be three extra memory reads for every load or store, which is why the hart keeps recent translations in a [TLB](/paging-and-the-tlb#tlb) and walks only on a TLB miss. The TLB, and the instruction that tells it the tables have changed, are also in [the next chapter](/riscv-satp-tlb-and-page-faults#tlb).

The walk always uses physical addresses for the tables. A PTE holds a physical page number, so the walker never needs to translate an address in order to translate an address. The kernel, on the other hand, runs with translation on and must reach its tables with ordinary loads and stores in order to build them, so it also maps the memory that holds them into its own virtual address space. Many kernels map all of RAM at a fixed offset in the upper half for this purpose.

> [!DEEPER] Going deeper
>
> The specification lets a hart cache the PTEs it reads in an address-translation cache, and even walk speculatively for addresses the program has not used yet. Such cached copies are not kept coherent with memory: after changing a PTE, a kernel must execute [`sfence.vma`](/riscv-satp-tlb-and-page-faults#tlb) before it can rely on the walker seeing the change, even on a single hart. Each PTE is read as one 8-byte access, never as two halves, so a walker cannot see half of an old entry and half of a new one.

<Quiz id="q4" />

## Walking 0x401A28 by hand {#worked-walk}

Suppose `satp.PPN` is 0x80100, so the root table starts at physical address 0x80100000. The address to translate is 0x401A28, whose fields are `VPN[2]` = 0, `VPN[1]` = 2, `VPN[0]` = 1 and offset 0xA28. Figure 4 follows the walk.

**Level 2.** The entry sits at $\text{0x80100000} + 0 \times 8 = \text{0x80100000}$. It holds 0x2008_0001. The low byte is 0x01: V is set and R, W and X are clear, so this is a pointer. Its PPN is 0x2008_0001 shifted right by 10, which is 0x80200, so the level-1 table is at 0x80200000.

**Level 1.** The entry sits at $\text{0x80200000} + 2 \times 8$, which is 0x8020_0010. It holds 0x200C_0001, another pointer, with PPN 0x80300. The level-0 table is at 0x80300000.

**Level 0.** The entry sits at $\text{0x80300000} + 1 \times 8$, which is 0x8030_0008. It holds 0x2010_0017, the entry decoded earlier: a leaf with V, R, W and U set and PPN 0x80400.

**The physical address.** A user-mode load is allowed by R and U. The page starts at 0x80400000, and adding the offset gives the physical address 0x8040_0A28. The leaf's A bit is still 0, so step 8 applies: a hart that updates A and D in hardware sets A and the load goes ahead, while a hart that uses Svade raises a load page fault here, as [the A and D section](#a-d-bits) explains.

![The worked walk of virtual address 0x401A28 with satp.PPN = 0x80100. Root table at 0x80100000: entry 0 holds 0x2008_0001, a pointer to 0x80200000, and entry 2 holds 0x2000_00DF, the program's 1 GiB leaf. Level-1 table at 0x80200000: entry 2, at 0x8020_0010, holds 0x200C_0001, a pointer to 0x80300000. Level-0 table at 0x80300000: entry 1, at 0x8030_0008, holds the leaf 0x2010_0017 with flags U, W, R and V. The page at 0x80400000 plus offset 0xA28 gives physical address 0x8040_0A28.](figures/walk-example.svg)

*Figure 4. The walk of 0x401A28 through three tables.*

### The same walk on QEMU {#on-qemu}

A short bare-metal program builds exactly these tables on QEMU's `virt` machine and lets the hardware walk them. It runs in machine mode, which does not translate its own addresses, so it can write the tables at their physical addresses directly. It fills in the entries, turns on Sv39 in `satp`, and then drops to user mode for each access with `mret`; the user code makes one load or store and returns with `ecall`, and machine mode prints what happened. Root entry 2 maps the 1 GiB from virtual address 0x80000000 to the same physical addresses, which hold the program itself, so that user mode can fetch the program's instructions; such an entry is a superpage, explained in the next section. Here is the part that builds the tables:

```c id="sv39-build"
  uint64 *root = (uint64 *)0x80100000;
  uint64 *l1 = (uint64 *)0x80200000;
  uint64 *l0 = (uint64 *)0x80300000;
  uint64 page = 0x80400000, va = 0x401A28;
  for (int i = 0; i < 512; i++)
    root[i] = l1[i] = l0[i] = 0;
  // what the load should find
  *(volatile uint64 *)(page + 0xA28) = 0x1234;

  // 1 GiB: this program
  root[2] = PA2PTE(0x80000000) | PTE_V | PTE_R | PTE_W
          | PTE_X | PTE_U | PTE_A | PTE_D;
  // pointer to the level-1 table
  root[PX(2, va)] = PA2PTE(l1) | PTE_V;
  // pointer to the level-0 table
  l1[PX(1, va)] = PA2PTE(l0) | PTE_V;
  // leaf: a user data page
  l0[PX(0, va)] = PA2PTE(page) | PTE_V | PTE_R
                | PTE_W | PTE_U;
  uint64 satp = (8L << 60) | ((uint64)root >> 12);
  asm volatile("csrw satp, %0" : : "r"(satp));
  sfence();
```

`PA2PTE` is the conversion described above, a shift right by 12 and left by 10, and `PX(level, va)` extracts `VPN[level]`. The value written to `satp` puts 8, the code for Sv39, in its top four bits and the root's page number in its low bits.

<details><summary>Full program</summary>

```c id="sv39-full"
// sv39.c: build the Sv39 tables of the worked example
// on QEMU's virt machine and let the hardware walk them.
// M mode builds the tables and prints; U mode makes the
// accesses, through satp.
typedef unsigned long uint64;

#define PTE_V (1L << 0)
#define PTE_R (1L << 1)
#define PTE_W (1L << 2)
#define PTE_X (1L << 3)
#define PTE_U (1L << 4)
#define PTE_A (1L << 6)
#define PTE_D (1L << 7)
#define PA2PTE(pa) ((((uint64)(pa)) >> 12) << 10)
#define PX(level, va) \
  ((((uint64)(va)) >> (12 + 9 * (level))) & 0x1FF)

// run U-mode code until it traps; returns mcause
uint64 enter_user(void (*pc)(void), uint64 a0);
// load from a0 / store 0x5678 there; then ecall
void u_load(void), u_store(void);
// a0 of the U-mode code when it trapped
uint64 ures;

static void uart_putc(char c)
{
  *(volatile unsigned char *)0x10000000 = c;
}
static void print(const char *s)
{
  while (*s) uart_putc(*s++);
}
// 8 or more digits are grouped in fours: 0x2010_0017
static void hex(uint64 v)
{
  int i = 60;
  print("0x");
  while (i > 0 && ((v >> i) & 15) == 0) i -= 4;
  for (int n = i; i >= 0; i -= 4) {
    uart_putc("0123456789abcdef"[(v >> i) & 15]);
    if (n >= 28 && i > 0 && i % 16 == 0) uart_putc('_');
  }
}
static void show(const char *what, uint64 v)
{
  print(what);
  hex(v);
  uart_putc('\n');
}
static void sfence(void)
{
  asm volatile("sfence.vma zero, zero" ::: "memory");
}
static uint64 user(const char *what, void (*pc)(void),
                   uint64 va)
{
  uint64 cause = enter_user(pc, va), tval;
  asm volatile("csrr %0, mtval" : "=r"(tval));
  print(what);
  hex(va);
  if (cause == 8) {
    show(" -> ", ures);
  } else {
    print(" -> page fault, cause ");
    uart_putc('0' + cause / 10);
    uart_putc('0' + cause % 10);
    show(", tval ", tval);
  }
  return cause;
}

void start(void)
{
  uint64 *root = (uint64 *)0x80100000;
  uint64 *l1 = (uint64 *)0x80200000;
  uint64 *l0 = (uint64 *)0x80300000;
  uint64 page = 0x80400000, va = 0x401A28;
  for (int i = 0; i < 512; i++)
    root[i] = l1[i] = l0[i] = 0;
  // what the load should find
  *(volatile uint64 *)(page + 0xA28) = 0x1234;

  // 1 GiB: this program
  root[2] = PA2PTE(0x80000000) | PTE_V | PTE_R | PTE_W
          | PTE_X | PTE_U | PTE_A | PTE_D;
  // pointer to the level-1 table
  root[PX(2, va)] = PA2PTE(l1) | PTE_V;
  // pointer to the level-0 table
  l1[PX(1, va)] = PA2PTE(l0) | PTE_V;
  // leaf: a user data page
  l0[PX(0, va)] = PA2PTE(page) | PTE_V | PTE_R
                | PTE_W | PTE_U;
  uint64 satp = (8L << 60) | ((uint64)root >> 12);
  asm volatile("csrw satp, %0" : : "r"(satp));
  sfence();

  show("root[0] = ", root[0]);
  show("l1[2]   = ", l1[2]);
  show("l0[1]   = ", l0[1]);
  user("load  ", u_load, va);
  show("l0[1]   = ", l0[1]);
  user("store ", u_store, va);
  print("PA ");
  hex(page + 0xA28);
  show(" holds ", *(volatile uint64 *)(page + 0xA28));
  show("l0[1]   = ", l0[1]);

  // W without R: reserved
  l0[2] = PA2PTE(page + 0x1000) | PTE_V | PTE_W | PTE_U;
  sfence();
  user("load  ", u_load, 0x402000);
  user("store ", u_store, 0x402000);

  // execute-only: two instructions, li a0, 42 and ecall
  volatile unsigned *code = (unsigned *)(page + 0x2000);
  code[0] = (42 << 20) | (10 << 7) | 0x13;   // addi a0, x0, 42
  code[1] = 0x00000073;
  asm volatile("fence.i");
  l0[3] = PA2PTE(page + 0x2000) | PTE_V | PTE_X | PTE_U;
  sfence();
  user("fetch ", (void (*)(void))0x403000, 0x403000);
  user("load  ", u_load, 0x403000);

  // 2 MiB leaf at level 1, then one not 2 MiB aligned
  *(volatile uint64 *)(0x80600000 + 0xA28) = 0x77;
  l1[3] = PA2PTE(0x80600000)
        | PTE_V | PTE_R | PTE_U | PTE_A;
  sfence();
  user("load  ", u_load, 0x600A28);
  l1[3] = PA2PTE(0x80600000 + 0x1000)
        | PTE_V | PTE_R | PTE_U | PTE_A;
  sfence();
  user("load  ", u_load, 0x600A28);

  // bit 38 is 1 but bits 63 to 39 are 0: not canonical
  user("load  ", u_load, 0x4000000000);

  // menvcfg (0x30a); bit 61, ADUE: hardware updates A, D
  uint64 envcfg;
  asm volatile("csrr %0, 0x30a" : "=r"(envcfg));
  show("menvcfg.ADUE = ", (envcfg >> 61) & 1);
  asm volatile("csrc 0x30a, %0" : : "r"(1L << 61));
  l0[1] &= ~(PTE_A | PTE_D);
  sfence();
  user("load  ", u_load, va);
}

asm(".section .text.init\n"
    ".globl _start\n"
    "_start: la sp, _stack_top\n"
    // let U mode reach all of memory
    "        li t0, -1\n"
    "        csrw pmpaddr0, t0\n"
    "        li t0, 0x1f\n"
    "        csrw pmpcfg0, t0\n"
    "        call start\n"
    "        j pass\n"
    ".text\n"
    ".balign 4\n"
    "enter_user:\n"
    "        addi sp, sp, -16\n"
    "        sd ra, 0(sp)\n"
    "        csrw mscratch, sp\n"
    "        csrw mepc, a0\n"
    "        la t0, mtrap\n"
    "        csrw mtvec, t0\n"
    // MPP = U
    "        li t0, 0x1800\n"
    "        csrc mstatus, t0\n"
    "        mv a0, a1\n"
    "        mret\n"
    ".balign 4\n"
    "mtrap:  csrr sp, mscratch\n"
    "        la t0, ures\n"
    "        sd a0, 0(t0)\n"
    "        ld ra, 0(sp)\n"
    "        addi sp, sp, 16\n"
    "        csrr a0, mcause\n"
    "        ret\n"
    "u_load: ld a0, 0(a0)\n"
    "        ecall\n"
    "u_store: li t0, 0x5678\n"
    "        sd t0, 0(a0)\n"
    "        ld a0, 0(a0)\n"
    "        ecall\n"
    ".include \"exit.S\"\n");
```

</details>

The first lines of `_start` give user mode access to all of memory through a PMP entry, which [physical memory protection](/riscv-pmp#open-entry) explains; without it, the first fetch in user mode would be an access fault. The program ends by jumping to `pass`, a few lines in a file `exit.S` that store 0x5555 into QEMU's test device at 0x100000 and so power the machine off. [The chapter on assembly to executable](/riscv-assembly-to-executable#linker-script) shows that file, the link script and the command that builds such programs. The program prints the following; this section explains the first eight lines, and the later sections explain the rest.

```text id="sv39-out"
root[0] = 0x2008_0001
l1[2]   = 0x200c_0001
l0[1]   = 0x2010_0017
load  0x401a28 -> 0x1234
l0[1]   = 0x2010_0057
store 0x401a28 -> 0x5678
PA 0x8040_0a28 holds 0x5678
l0[1]   = 0x2010_00d7
load  0x402000 -> page fault, cause 13, tval 0x402000
store 0x402000 -> page fault, cause 15, tval 0x402000
fetch 0x403000 -> 0x2a
load  0x403000 -> page fault, cause 13, tval 0x403000
load  0x600a28 -> 0x77
load  0x600a28 -> page fault, cause 13, tval 0x600a28
load  0x40_0000_0000 -> page fault, cause 13, tval 0x40_0000_0000
menvcfg.ADUE = 0x1
load  0x401a28 -> page fault, cause 13, tval 0x401a28
```

The three entries are the ones computed by hand. The user-mode load from virtual address 0x401A28 returns 0x1234, the value machine mode had stored at physical address 0x8040_0A28, and the user-mode store of 0x5678 to the same virtual address lands at that physical address too. Between these lines the leaf changes from 0x2010_0017 to 0x2010_0057 and then 0x2010_00D7: the hardware set bit 6 (A) on the load and bit 7 (D) on the store. The [section on the A and D bits](#a-d-bits) explains why.

The next four lines test Table 1. The entry for 0x402000 has W and U set and R clear. Both the load and the store fault, with causes 13 and 15, although the store asks only for the permission that W grants. The entry for 0x403000 is execute-only, and its page holds two instructions, `li a0, 42` and `ecall`. User mode jumps there and returns 42 (0x2a), so the fetch succeeded, while a load from the same address is a load page fault. Near the end, the load from 0x40_0000_0000 shows the canonical rule: the address fails step 1 before any table is read.

## Superpages: leaves above level 0 {#superpages}

A walk may meet a leaf at level 1 or level 2. The leaf then maps a larger region in one entry, called a **superpage**:

- a leaf at level 1 maps a 2 MiB **megapage**, $512 \times 4$ KiB, because the 9 bits of `VPN[0]` are not used to index a table and become part of the offset;
- a leaf at level 2 maps a 1 GiB **gigapage**, $512 \times 2$ MiB, because `VPN[1]` and `VPN[0]` both become part of the offset.

The physical address is formed as for a small page, with a longer offset. For a megapage, the low 21 bits of the virtual address are copied into the physical address and the leaf supplies the bits above them. For a gigapage, the low 30 bits are copied. In terms of the fields, a megapage's physical address is `PPN[2]` and `PPN[1]` from the leaf followed by `VPN[0]` and the offset from the virtual address. Figure 5 shows a megapage.

![A walk that ends at level 1. The root entry for VPN[2] = 0 points to a level-1 table, and that table's entry 3 is a leaf with PPN 0x80600, whose low 9 bits are 0. The virtual address 0x600A28 has VPN[2] = 0 and VPN[1] = 3, and its low 21 bits, 0x000A28, are copied unchanged into the physical address. The result is 0x8060_0A28 in a 2 MiB megapage that starts at 0x80600000. A second entry with PPN 0x80601, whose low 9 bits are 1, is marked misaligned: page fault.](figures/superpage.svg)

*Figure 5. A megapage: the walk stops at level 1 and the low 21 bits pass through.*

**Alignment.** A megapage must start on a 2 MiB boundary in both virtual and physical memory, and a gigapage on a 1 GiB boundary. The virtual side holds automatically, because the low bits of the virtual address are the offset. On the physical side, `PPN[0]` must be 0 for a megapage, and `PPN[1]` and `PPN[0]` must both be 0 for a gigapage. If they are not, the leaf is a misaligned superpage and the access causes a page fault. The hardware does not round the address or ignore the extra bits.

The program shows both cases. Machine mode writes a leaf with PPN 0x80600 and flags V, R, U and A into entry 3 of the level-1 table, so it maps the 2 MiB from virtual address 0x600000. The low 9 bits of 0x80600 are 0, and the load from 0x600A28 returns 0x77, the value stored at physical address 0x8060_0A28, the megapage's base plus the 21 low bits 0xA28. Then it rewrites the leaf with PPN 0x80601, one page further, and the same load causes a load page fault, cause 13. The program's own code runs from a gigapage, root entry 2, whose PPN 0x80000 has its low 18 bits clear.

**Problem.** With `satp.PPN` = 0x80100 as in the worked walk of 0x401A28, a supervisor-mode load uses the virtual address 0x4020_1234. The root table's entry 1 holds 0x2014_0001, and the level-1 table it points to has 0x2020_00CB in its entry 1. Find the physical address, the size of the page, and whether a user-mode load may read it.

> [!SOLUTION] Show solution
>
> 1. Split the address. Shifting 0x4020_1234 right by 30 gives `VPN[2]` = 1. The remaining bits are 0x201234, and shifting them right by 21 gives `VPN[1]` = 1. The low 21 bits are 0x1234, so `VPN[0]` = 1 and the offset is 0x234.
> 2. Level 2: the entry at $\text{0x80100000} + 1 \times 8$ holds 0x2014_0001. Its flags are 0x01, a pointer, and its PPN is 0x80500, so the level-1 table is at 0x80500000.
> 3. Level 1: the entry at $\text{0x80500000} + 1 \times 8$ holds 0x2020_00CB. The flags 0xCB are binary 1100 1011: D, A, X, R and V are set. R and X make it a leaf, so the walk ends at level 1 and the page is a 2 MiB megapage.
> 4. The PPN is 0x80800. Its low 9 bits are 0, so the megapage is correctly aligned, and it starts at 0x80800000.
> 5. In a megapage the low 21 bits of the virtual address pass through unchanged:
>
>    $$
>    \begin{aligned}
>    \text{PA} &= \text{0x80800000} + \text{0x1234}\\
>    &= \text{0x8080\_1234}.
>    \end{aligned}
>    $$
>
> 6. U is 0, so this is a supervisor-only page. A user-mode load causes a load page fault; the kernel may read it and also execute it.

**Why superpages help.** One TLB entry for a megapage covers what 512 entries for 4 KiB pages would. A TLB with 64 entries reaches 256 KiB of memory with 4 KiB pages and 128 MiB with megapages, so a program that sweeps over a large array misses far less often; [TLB reach](/virtual-memory-in-real-systems#tlb-reach) treats the idea in general. A superpage also saves the lower-level tables and makes each walk one or two reads shorter. The price is coarser control, because one entry has one set of permissions and one A and D bit for the whole 2 MiB, and the need to find 2 MiB of contiguous, aligned physical memory. Operating systems offer superpages to programs as [huge pages](/virtual-memory-in-real-systems#huge-pages), and many kernels map their view of all physical memory with them.

<Quiz id="q5" />

### The top three bits: Svnapot and Svpbmt {#svnapot-svpbmt}

Two standard extensions give bits 63 to 61 of a leaf a meaning without changing the steps of the walk.

> [!DEEPER] Going deeper
>
> **Svnapot: 64 KiB pages from 4 KiB entries.** The page size jumps from 4 KiB to 2 MiB. The Svnapot extension fills part of the gap with naturally aligned power-of-two (NAPOT) regions. A leaf with N = 1 (bit 63) says that it is one of a group of contiguous entries that together map a naturally aligned region with the same bits 5 to 0 in every entry. The size is encoded in the low bits of `PPN[0]`. The only size defined so far is 64 KiB: the low four bits of `PPN[0]` read binary 1000, and the walk replaces them with the low four bits of `VPN[0]`. The kernel writes all 16 entries of the group with the same value, so the hart may consult any of them, and a hart whose TLB understands the encoding may cache the 64 KiB as a single entry. Every other encoding with N = 1 is reserved and causes a page fault. Because the hart may use any entry of the group, the A and D bits can end up set in only some of the 16 entries, and a kernel must check all of them.
>
> **Svpbmt: memory types per page.** Bits 62 and 61 of a leaf, PBMT, override the memory attributes that the platform gives the physical address: 0 keeps them, 1 (NC) makes the page non-cacheable, idempotent main memory with the weak RVWMO ordering, and 2 (IO) makes it non-cacheable, non-idempotent and strongly ordered, like I/O space. The value 3 is reserved. A driver can thus map a frame buffer as NC for write combining, or a device as IO, without changing the platform's map. Machine mode enables the field with the PBMTE bit, bit 62 of `menvcfg`. In a pointer entry, bits 62 and 61 are reserved.
>
> Without these extensions, bits 63, 62 and 61 are reserved like bits 60 to 54, and a leaf with any of them set causes a page fault.

## The accessed and dirty bits {#a-d-bits}

An operating system that pages to disk needs two facts about each page. To choose a victim it wants to know which pages were used recently, as in [the clock algorithm](/page-replacement#clock). To evict a page it wants to know whether the page was written since it was loaded, because [only a dirty page has to be written back](/page-replacement#dirty-bit). The A and D bits of a leaf record these facts:

- **A** (accessed) means the page has been read, written or fetched from since A was last cleared.
- **D** (dirty) means the page has been written since D was last cleared.

The hardware never clears them. The operating system clears them when it wants to start watching again, and then must flush the TLB's copy of the entry. A kernel that does not use the bits, for example one that never swaps, or one mapping I/O space, should set both to 1 when it creates a leaf, as the program does for its gigapage.

The specification defines two ways of keeping the bits up to date.

- **Svade**: the hardware does not change the PTE. An access to a page whose A is 0, or a store to a page whose D is 0, causes a page fault. The kernel's fault handler sets the bit in the PTE and lets the instruction run again.
- **Hardware updating**: the walker sets A, and for a store also D, in the PTE itself. The update is atomic with respect to other harts' accesses to the PTE, and the walker repeats its checks if the PTE changed in between. The A bit may be set by a speculative access that never happens architecturally, which a replacement policy can tolerate. The D bit must be exact and set in program order, because a page wrongly believed clean would lose data when it is evicted.

The Svadu extension makes the choice controllable. A hart that implements Svadu lets machine mode choose with the ADUE bit, bit 61 of the [`menvcfg` register](/riscv-timers-clint-and-sstc#enable-bits): with ADUE = 1 the hardware updates the bits, and with ADUE = 0 the hart behaves as with Svade. On a hart without Svadu, ADUE reads as 0. All harts of one system must use the same scheme.

The program's output shows both behaviours. Its leaf began as 0x2010_0017 with A and D clear. After the user-mode load it read 0x2010_0057, and 0x57 is 0x17 plus 0x40, bit 6. After the store it read 0x2010_00D7, which adds 0x80, bit 7. For the last experiment the program read `menvcfg`, found ADUE set (the line `menvcfg.ADUE = 0x1`), cleared it, cleared A and D in the leaf, and repeated the load. This time the hardware left the PTE alone and raised a load page fault, cause 13, as Svade requires. QEMU starts its harts with ADUE set, which is one allowed choice; a kernel that relies on hardware updating sets ADUE itself in machine mode, or asks its firmware to.

The page fault for a clear A bit looks the same as any other load page fault. A kernel that runs with ADUE clear has to look at the PTE to tell whether a fault is a missing page or merely a bookkeeping fault.

<Quiz id="q6" />

## How much memory the tables take {#table-size}

A page-table tree costs memory only where the address space is used, which is the point of [a tree over a flat table](/page-table-structures-and-sharing#two-level-savings). In Sv39 each level-0 table maps 512 pages, or 2 MiB of address space; each level-1 table maps 512 of those, or 1 GiB; and the root covers all 512 GiB.

Take a process that uses 16 MiB of contiguous memory starting at a 2 MiB boundary inside one gigabyte. That is 4096 pages of 4 KiB. They need $4096 / 512 = 8$ level-0 tables, one level-1 table and the root, so 10 tables of 4 KiB, or 40 KiB, which is about 0.24 % of the memory they map.

The same count for a process that uses 1 GiB, aligned to a 1 GiB boundary, gives 262144 pages, 512 level-0 tables, one level-1 table and the root: 514 tables, about 2 MiB. With megapages the 512 level-0 tables disappear, since the level-1 table holds 512 leaves, and only 2 tables remain. With one gigapage the root alone maps the whole gigabyte.

At the other extreme, a process with a single page anywhere still needs three tables, one per level, so 12 KiB of tables for 4 KiB of data. Filling the entire 512 GiB space would take $1 + 512 + 512^2 = 262657$ tables, a little over 1 GiB, about as much as a flat table with one entry for each of the $2^{27}$ virtual pages. A tree is never much worse than a flat table and is usually far better, because real address spaces are mostly empty.

<Quiz id="q7" />

## A last exercise: one more mapping {#last-exercise}

Change the program so that user mode can also read a stack page at virtual address 0x7FFF_F000. Before running it, work out which root entry and which level-1 entry the address uses, how many new tables you have to allocate, and which entries they need. Put the new tables at 0x80A00000 and 0x80B00000 and the page itself at 0x80C00000, all free on QEMU's `virt` machine, and store a value in the page from machine mode first. If the user-mode load returns that value, the tree is right.

<Quiz id="q8" />

The tables in this chapter were reached through a `satp` value that the program wrote with little explanation, and the program called `sfence.vma` after every change. [The next chapter](/riscv-satp-tlb-and-page-faults) explains both: the fields of `satp`, what the TLB caches and when it must be flushed, and the three page-fault causes with the faulting address in `stval`.
