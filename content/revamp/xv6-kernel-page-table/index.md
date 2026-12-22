---
title: "The Kernel Page Table: walk, mappages, kvmmake and Turning Paging On"
slug: "xv6-kernel-page-table"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 builds the page table its kernel runs on: walk() and mappages() line by line, the direct map that kvmmake() lays over devices and RAM, kernel stacks with guard pages, the trampoline at the top, and the moment paging comes on."
tags: [xv6, risc-v, sv39, page-table, virtual-memory, kernel, guard-page, trampoline]
series: "xv6"
series_order: 6
teaches: [xv6-pagetable-types, xv6-px-pa2pte-macros, xv6-walk, xv6-mappages, xv6-kvmmake-direct-map, xv6-kernel-stacks-guard-pages, xv6-trampoline-mapping]
mentions: [sv39-va-split, sv39-pte-format, sv39-walk, rwx-combinations, satp-format, tlb-and-sfence-vma, page-table-lookup, multi-level-paging-x86-64, qemu-virt-memory-map]
prerequisites: [xv6-kalloc, riscv-sv39-page-tables, riscv-satp-tlb-and-page-faults, page-table-structures-and-sharing]
merged_from: []
---

The [previous chapter](/xv6-kalloc) gave xv6 a supply of free 4096-byte pages. This chapter follows the first of them into the kernel's own page table. Three functions in [vm.c](xv6:kernel/vm.c) do the work. `walk()` finds the page-table entry for one virtual address and creates missing tables on the way. `mappages()` fills in the entries for a whole range of addresses. `kvmmake()` calls them for every region the kernel needs: the device registers, its own code and data, all of RAM, one kernel stack per process slot with an unmapped guard page under each, and the trampoline page at the top of the address space. Then `kvminithart()` loads the table into `satp`, and from the next instruction on every address the kernel uses is translated.

The hardware side, the Sv39 address split, the PTE format and the three-level walk, belongs to [Sv39 page tables](/riscv-sv39-page-tables). Here the same walk is done by about twenty lines of C.

**Prerequisites:** [the Sv39 address split](/riscv-sv39-page-tables#va-split) into 9 + 9 + 9 + 12 bits and [the PTE format](/riscv-sv39-page-tables#pte), [satp](/riscv-satp-tlb-and-page-faults#satp) and [sfence.vma](/riscv-satp-tlb-and-page-faults#sfence-forms), [multi-level page tables](/page-table-structures-and-sharing#two-level-paging) in general, and [the physical page allocator](/xv6-kalloc) for `kalloc()`.

## Two types and a handful of macros {#types}

An Sv39 page-table page is an array of 512 entries of 8 bytes each, which fills one 4096-byte page exactly. xv6 gives the two things a name in `kernel/riscv.h`:

```c id="types-up"
typedef uint64 pte_t;
typedef uint64 *pagetable_t; // 512 PTEs
```

Source: [`kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L384-L385).

A `pte_t` is one entry. A `pagetable_t` points at the first of the 512 entries of one page-table page, so `pagetable[i]` is entry `i`. The same type serves at all three levels, because the root page and the pages below it have the same format. The macros that work on these types come a few lines later:

```c id="riscv-vm-up"
#define PGSIZE  4096 // bytes per page
#define PGSHIFT 12   // bits of offset within a page

#define PGROUNDUP(sz)  (((sz) + PGSIZE - 1) & ~(PGSIZE - 1))
#define PGROUNDDOWN(a) (((a)) & ~(PGSIZE - 1))

#define PTE_V (1L << 0) // valid
#define PTE_R (1L << 1)
#define PTE_W (1L << 2)
#define PTE_X (1L << 3)
#define PTE_U (1L << 4) // user can access

// shift a physical address to the right place for a PTE.
#define PA2PTE(pa) ((((uint64)pa) >> 12) << 10)

#define PTE2PA(pte) (((pte) >> 10) << 12)

#define PTE_FLAGS(pte) ((pte) & 0x3FF)

// extract the three 9-bit page table indices from a virtual address.
#define PXMASK         0x1FF // 9 bits
#define PXSHIFT(level) (PGSHIFT + (9 * (level)))
#define PX(level, va)  ((((uint64)(va)) >> PXSHIFT(level)) & PXMASK)

// one beyond the highest possible virtual address.
// MAXVA is actually one bit less than the max allowed by
// Sv39, to avoid having to sign-extend virtual addresses
// that have the high bit set.
#define MAXVA (1L << (9 + 9 + 9 + 12 - 1))
```

Source: [`kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L389-L417).

They fall into three groups.

- **Flags.** `PTE_V` marks an entry as valid. In a leaf entry, `PTE_R`, `PTE_W` and `PTE_X` allow reads, writes and instruction fetches, and `PTE_U` lets user mode use the page. A valid entry with R, W and X all clear is a pointer to the next level. Bits 6 and 7 are the [accessed (A) and dirty (D) bits](/riscv-sv39-page-tables#a-d-bits). `riscv.h` has no names for them, and xv6 never writes them: [`start()` turns on hardware updating of A and D](/xv6-boot-entry-and-start#adue), so the hart sets them itself when it uses a page.
- **Addresses in entries.** A physical address is a page number followed by a 12-bit offset. In an entry the page number starts at bit 10, above the 8 flag bits and the 2 bits (8 and 9) that Sv39 reserves for the operating system's own use. `PA2PTE` shifts right by 12 and left by 10; `PTE2PA` does the reverse. `PTE_FLAGS` keeps the low 10 bits.
- **Indices.** `PX(level, va)` shifts the address right by $12 + 9 \cdot \text{level}$ and keeps 9 bits, giving the index into the level-2 (root), level-1 or level-0 page.

A small example fixes the shifts. For the physical address `0x5000`, page number 5, `PA2PTE` gives `0x5 << 10`, which is `0x1400`. A readable and writable leaf adds R, W and V, $2 + 4 + 1 = 7$, so the entry is `0x1407`. `PTE2PA(0x1407)` drops the flags with `>> 10`, leaving 5, and `<< 12` gives back `0x5000`.

`MAXVA` is $2^{38}$, one beyond the highest address xv6 uses. Sv39 itself allows 39-bit addresses whose bits 63 to 39 are copies of bit 38. Below $2^{38}$, bit 38 is 0 and so are all the copies, so xv6 never has to sign-extend an address. The comment above `walk()` puts it plainly: bits 39 to 63 must be zero. xv6 gives up the upper half of the Sv39 range for this simplicity.

## walk(): the three-level walk in C {#walk}

Every operation on a page table, adding a mapping, removing one or translating a user pointer, starts by finding the entry for one virtual address. That is [`walk()`](xv6:kernel/vm.c#walk):

```c id="walk-up"
pte_t *
walk(pagetable_t pagetable, uint64 va, int alloc)
{
  if (va >= MAXVA)
    panic("walk");

  for (int level = 2; level > 0; level--) {
    pte_t *pte = &pagetable[PX(level, va)];
    if (*pte & PTE_V) {
      pagetable = (pagetable_t)PTE2PA(*pte);
    } else {
      if (!alloc || (pagetable = (pde_t *)kalloc()) == 0)
        return 0;
      memset(pagetable, 0, PGSIZE);
      *pte = PA2PTE(pagetable) | PTE_V;
    }
  }
  return &pagetable[PX(0, va)];
}
```

Full function: [`walk()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L98-L116).

The loop runs twice, for level 2 and level 1, the two levels that hold pointers. At each level it takes the entry selected by `PX(level, va)`.

- If the entry is valid, it points to the next level's page, and `PTE2PA` turns it back into an address that the loop follows as a C pointer.
- If it is not valid and `alloc` is 0, the table for this address does not exist, and `walk()` returns 0.
- If it is not valid and `alloc` is 1, `walk()` takes a fresh page from `kalloc()`, clears it, and stores a pointer entry to it: the page number and `PTE_V`, with R, W and X clear.

After the loop, `pagetable` is the level-0 page, and `walk()` returns the address of the entry `PX(0, va)` in it. It returns a pointer so that the caller can write the entry as well as read it. It does not look at that last entry. A non-zero result from `walk(pt, va, 0)` therefore means only that the level-0 page exists; the caller must still test `PTE_V` to know whether `va` is mapped.

The call to `memset()` is easy to overlook. [`kalloc()` fills every page it hands out](/xv6-kalloc#kalloc) with the byte 5, so an uncleared page would hold 512 copies of the entry `0x0505050505050505`, whose bit 0 is set. Every one of them would look like a valid pointer to garbage. After `memset()`, all 512 entries are 0, which means "not valid".

Following `PTE2PA(*pte)` as a C pointer is safe only because, for the kernel, a physical address can be used as a virtual one. While `kvmmake()` builds the first table, paging is still off (`start()` wrote 0 to `satp`), and every address is physical. Once paging is on, the kernel page table maps all of RAM at addresses equal to the physical ones, as the next sections show, so the same code keeps working.

Figure 1 follows the first mapping `kvmmake()` makes, for the UART's registers at `0x10000000`, which is $2^{28}$. The indices are `0x10000000 >> 30`, which is 0, at level 2; `(0x10000000 >> 21) & 511`, which is 128, at level 1; and `(0x10000000 >> 12) & 511`, which is 0, at level 0. The root is empty, so `walk(kpgtbl, UART0, 1)` allocates two pages on the way down.

![Three page-table pages stacked vertically. The root page, allocated by kvmmake, has entry 0 filled in by walk with a pointer to a new level-1 page. In the level-1 page, entry 128 is filled in with a pointer to a new level-0 page. walk returns the address of entry 0 of the level-0 page, and mappages writes the leaf there: physical page 0x10000 with R, W and V. Entry 1 of the same level-0 page later receives the virtio leaf, which needs no new pages.](figures/walk-alloc.svg)

*Figure 1. walk(kpgtbl, UART0, 1) on an empty root. The two lower pages come from kalloc(); the next mapping, one page higher, reuses both.*

The virtio disk's registers sit one page higher, at `VIRTIO0`, whose indices are 0, 128 and 1. Both lower pages already exist, so that call to `walk()` allocates nothing.

[`walkaddr()`](xv6:kernel/vm.c#walkaddr) wraps `walk(pt, va, 0)` for user addresses: it returns the physical address only when the leaf is valid and has `PTE_U` set. Its uses come in [copyin and copyout](/xv6-copyin-and-copyout#walkaddr). The site's concept page on [the software page-table walk](xv6:concept/page-table-lookup) collects `walk()` and its callers.

### Tracing walk() for the trampoline {#walk-trampoline}

The highest page xv6 maps is `TRAMPOLINE`, one page below `MAXVA`. Which three entries does `walk(kernel_pagetable, TRAMPOLINE, 0)` read, and where in the level-0 page is the entry it returns?

> [!SOLUTION] Show solution
> 1. `TRAMPOLINE` is $2^{38} - 4096$. In binary, bits 37 down to 12 are all 1, and bit 38 and the 12 offset bits are 0.
> 2. The level-2 index is bits 38 to 30. Bit 38 is 0 and the other eight are 1, so
>
>    $$
>    \texttt{PX(2, va)} = 2^{8} - 1 = 255
>    $$
>
> 3. Bits 29 to 21 and bits 20 to 12 are all 1, so the level-1 and level-0 indices are both $2^{9} - 1 = 511$.
> 4. `walk()` reads root entry 255, follows it, reads entry 511 of that level-1 page, follows it, and returns the address of entry 511 of the level-0 page: the last entry of the last page. Root entries 256 to 511 would hold addresses with bit 38 set, which xv6 never uses.

<Quiz id="q1" />

<Quiz id="q2" />

> [!DEEPER] Going deeper
> **walk() assumes 4096-byte leaves.** Sv39 allows a leaf at level 1 (a 2 MiB [superpage](/riscv-sv39-page-tables#superpages)) or level 2 (a 1 GiB superpage): any valid entry with R, W or X set ends the walk. `walk()` does not test those bits at levels 2 and 1. It treats every valid entry there as a pointer, so it would follow a superpage's physical address into the middle of ordinary memory and call it a page table. xv6 never creates superpages, so the shortcut is safe in xv6 and only there. A kernel that uses them, such as Linux, stops its software walk at the first leaf. A [problem later in this chapter](#superpages) counts what they would save in the kernel page table.

## mappages(): filling in a range {#mappages}

`walk()` handles one address. [`mappages()`](xv6:kernel/vm.c#mappages) maps `size` bytes of virtual addresses starting at `va` to the physical addresses starting at `pa`, one page at a time:

```c id="mappages-up"
int
mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm)
{
  // ...

  if ((va % PGSIZE) != 0)
    panic("mappages: va not aligned");

  if ((size % PGSIZE) != 0)
    panic("mappages: size not aligned");

  if (size == 0)
    panic("mappages: size");

  a = va;
  last = va + size - PGSIZE;
  for (;;) {
    if ((pte = walk(pagetable, a, 1)) == 0)
      return -1;
    if (*pte & PTE_V)
      panic("mappages: remap");
    *pte = PA2PTE(pa) | perm | PTE_V;
    if (a == last)
      break;
    a += PGSIZE;
    pa += PGSIZE;
  }
  return 0;
}
```

Full function: [`mappages()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L146-L175).

The three panics at the top reject a `va` or `size` that is not a multiple of `PGSIZE`, and a size of 0. Callers are expected to work in whole pages already; the panics catch a caller that does not.

The loop starts at `a = va` and stops after the page at `last`, the first address of the final page. For each page it asks `walk()` for the leaf entry, creating tables as needed, and writes `PA2PTE(pa) | perm | PTE_V` into it. Both addresses then advance by one page. Mapping 12288 bytes at `va = 0x2000` to `pa = 0x5000` with `PTE_R | PTE_W` therefore calls `walk()` three times and writes three entries: `0x2000` leads to `0x5000`, `0x3000` to `0x6000` and `0x4000` to `0x7000`. The first entry is the `0x1407` worked out above. Figure 2 shows the three steps.

![A row of three virtual pages at 0x2000, 0x3000 and 0x4000 above a row of three physical pages at 0x5000, 0x6000 and 0x7000, with an arrow from each virtual page to the physical page below it. Under the arrows are the leaf entries that mappages writes, 0x1407, 0x1807 and 0x1c07, one for each page. Labels mark a = va at the first page and last = va + size - PGSIZE at the third, where the loop stops.](figures/mappages-range.svg)

*Figure 2. mappages(pt, 0x2000, 12288, 0x5000, PTE_R | PTE_W): one walk() and one leaf per page, with va and pa moving together.*

Two cases end the loop early.

- **`walk()` returns 0** because `kalloc()` ran out of pages. `mappages()` returns -1 and leaves the entries it has already written in place. Undoing them is the caller's job. `uvmalloc()` in [the next chapter](/xv6-user-address-space#uvmalloc) does so, and `kvmmap()` below simply panics.
- **The leaf is already valid.** Two parts of the kernel want the same virtual page, which is always a bug in xv6. Overwriting the entry would silently lose the old page or share it by accident, so `mappages()` panics with `mappages: remap` instead.

During boot every mapping goes through a thin wrapper:

```c id="kvmmap-up"
void
kvmmap(pagetable_t kpgtbl, uint64 va, uint64 pa, uint64 sz, int perm)
{
  if (mappages(kpgtbl, va, sz, pa, perm) != 0)
    panic("kvmmap");
}
```

Full function: [`kvmmap()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L58-L63).

If the kernel cannot build its own page table, there is nothing sensible left to do, so a failure is a panic.

<Quiz id="q3" />

## kvmmake(): the kernel's map {#kvmmake}

[`kvmmake()`](xv6:kernel/vm.c#kvmmake) allocates the root page and describes the kernel's whole address space with seven groups of mappings:

```c id="kvmmake-up"
pagetable_t
kvmmake(void)
{
  pagetable_t kpgtbl;

  kpgtbl = (pagetable_t)kalloc();
  memset(kpgtbl, 0, PGSIZE);

  // uart registers
  kvmmap(kpgtbl, UART0, UART0, PGSIZE, PTE_R | PTE_W);

  // virtio mmio disk interface
  kvmmap(kpgtbl, VIRTIO0, VIRTIO0, PGSIZE, PTE_R | PTE_W);

  // PLIC
  kvmmap(kpgtbl, PLIC, PLIC, 0x4000000, PTE_R | PTE_W);

  // map kernel text executable and read-only.
  kvmmap(kpgtbl, KERNBASE, KERNBASE, (uint64)etext - KERNBASE, PTE_R | PTE_X);

  // map kernel data and the physical RAM we'll make use of.
  kvmmap(kpgtbl, (uint64)etext, (uint64)etext, PHYSTOP - (uint64)etext,
         PTE_R | PTE_W);

  // map the trampoline for trap entry/exit to
  // the highest virtual address in the kernel.
  kvmmap(kpgtbl, TRAMPOLINE, (uint64)trampoline, PGSIZE, PTE_R | PTE_X);

  // allocate and map a kernel stack for each process.
  proc_mapstacks(kpgtbl);

  return kpgtbl;
}
```

Full function: [`kvmmake()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L21-L53).

The constants come from [memlayout.h](xv6:kernel/memlayout.h), which records where QEMU's `virt` machine puts its devices and RAM:

| Mapping | Virtual address | Physical address | Size | Permissions |
|---|---|---|---|---|
| UART registers | `UART0` | the same | 4096 bytes | R W |
| virtio disk registers | `VIRTIO0`, one page higher | the same | 4096 bytes | R W |
| PLIC | `PLIC` | the same | 64 MiB | R W |
| kernel text | `KERNBASE` to `etext` | the same | set by the build | R X |
| kernel data and free RAM | `etext` to `PHYSTOP` | the same | the rest of 128 MiB | R W |
| trampoline | `TRAMPOLINE` | the page at `trampoline` | 4096 bytes | R X |
| kernel stacks | `KSTACK(0)` to `KSTACK(63)` | pages from `kalloc()` | 4096 bytes each | R W |

The first five rows are a **direct map**, also called an identity map: the virtual address equals the physical address. `KERNBASE` is `0x80000000`, where QEMU loads the kernel, and `PHYSTOP` is $\texttt{KERNBASE} + 128 \cdot 2^{20}$, so all 128 MiB of RAM that xv6 uses are mapped, including every free page that `kalloc()` will later give to user processes. The last two rows are the only places where the kernel's virtual addresses differ from physical ones. Figure 3 draws the result.

![The kernel virtual address space drawn as a column, low addresses at the bottom. From the bottom: the PLIC at 0x0c000000 (64 MiB), UART0 at 0x10000000 and VIRTIO0 one page above it, kernel text from KERNBASE at 0x80000000 to etext (R X), kernel data and free RAM from etext to PHYSTOP at 0x88000000 (R W). Each of these boxes is marked VA = PA, the direct map. Far above, just below MAXVA at 256 GiB: kernel stacks separated by unmapped guard pages, and the trampoline in the topmost page (R X). Arrows on the right show the high mappings landing in physical RAM: the trampoline on a page inside the kernel text, the stacks on pages near PHYSTOP.](figures/kernel-va.svg)

*Figure 3. The kernel page table. Everything below PHYSTOP is mapped at its own physical address; the stacks and the trampoline are mapped high, onto pages inside RAM.*

There are four reasons for the direct map.

1. `kalloc()` returns physical addresses, and the kernel uses them at once as pointers: `kvmmake()` clears the root page with `memset()` right after allocating it, and `walk()` follows `PTE2PA()` values. With a direct map no conversion is ever needed.
2. Device drivers use the register addresses of the machine's memory map, such as `UART0`, directly as pointers.
3. The code that builds the table runs before paging is on, at physical addresses, and the same code must keep working afterwards.
4. Paging can be switched on in the middle of running code. The instruction after the write to `satp` is fetched at the same number it would have had without paging, as [the section on turning paging on](#paging-on) explains.

The permissions follow the rule that no page is both writable and executable. Kernel code is readable and executable but cannot be written, so a stray store into it faults instead of changing the kernel's instructions. Data and free RAM can be read and written but not executed. Address 0 is not mapped at all, so a null pointer dereference in the kernel faults as well. No kernel mapping has `PTE_U`: these pages are for supervisor mode only, and supervisor mode could not even fetch instructions from a page that had the bit set.

The split at `etext` only works if `etext` falls on a page boundary, because `mappages()` panics on a size that is not a multiple of `PGSIZE`. The linker script guarantees it:

```c id="kernel-ld-up"
  .text : {
    kernel/entry.o(_entry)
    *(.text .text.*)
    . = ALIGN(0x1000);
    _trampoline = .;
    *(trampsec)
    . = ALIGN(0x1000);
    ASSERT(. - _trampoline == 0x1000, "error: trampoline larger than one page");
    PROVIDE(etext = .);
  }
```

Source: [`kernel/kernel.ld`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kernel.ld#L12-L21).

The same lines place the trampoline code (section `trampsec`) in a page of its own at the end of the text, and the assertion stops the build if it ever grows beyond one page. That page is therefore part of the direct-mapped kernel text, and `kvmmake()` maps it a second time at `TRAMPOLINE`.

Not every device of the machine is in the table: `kvmmake()` maps only the devices the kernel drives. The boot ROM at `0x1000` and the CLINT, the timer and software-interrupt controller at `0x2000000`, both listed in `memlayout.h`, are left out. `memlayout.h` still defines `CLINT_BASE`, but the kernel programs its timer through the `stimecmp` register, so no code touches the CLINT, and it needs no mapping.

### How many pages the table takes {#table-size}

The regions fall under three of the root's 512 entries, and the number of page-table pages follows from their indices.

- **Root entry 0** covers the devices. The PLIC's 64 MiB span level-1 indices 96 to 127, one level-0 page each, which is 32 pages; the UART and virtio registers share level-1 index 128, one more page. With the level-1 page, that is 34 pages.
- **Root entry 2** covers RAM from `KERNBASE` to `PHYSTOP`. Each level-0 page maps $512 \cdot 4096$ bytes, 2 MiB, so 128 MiB need 64 level-0 pages. With the level-1 page, 65.
- **Root entry 255** covers the top of the address space. The trampoline and all 64 kernel stacks lie in the last 2 MiB below `MAXVA`, level-1 index 511, so they share one level-0 page. With the level-1 page, 2.

Counting the root page as well,

$$
1 + 34 + 65 + 2 = 102
$$

pages, or 408 KiB, hold the kernel page table. Their 98 level-0 pages contain 49219 valid leaf entries.

<Quiz id="q4" />

### Superpages: what they would save {#superpages}

Suppose `walk()` and `kvmmake()` were changed to map the PLIC and RAM with 2 MiB superpages wherever the permissions allow, keeping 4096-byte pages elsewhere. The kernel text ends far less than 2 MiB above `KERNBASE`. How many page-table pages would the kernel page table need?

> [!SOLUTION] Show solution
> 1. A 2 MiB leaf sits in a level-1 entry and replaces a whole level-0 page. Its virtual and physical start must be multiples of 2 MiB.
> 2. The PLIC starts at `0x0c000000`, which is 96 times 2 MiB, and its 64 MiB are 32 superpages. All 32 of its level-0 pages go away. The UART and virtio page still needs its level-0 page.
> 3. RAM is 64 blocks of 2 MiB. The first block holds `etext`, where the permissions change from R X to R W, so it keeps its level-0 page. The other 63 blocks become superpages.
> 4. The stacks and the trampoline are single pages with gaps between them, so their level-0 page stays. The count drops by $32 + 63 = 95$ pages:
>
>    $$
>    102 - 95 = 7
>    $$

## Kernel stacks and guard pages {#kstacks}

Every process needs a stack for the time it spends in the kernel, during a system call or an interrupt. A kernel stack in xv6 is a single page, and recursion or a large local array can run off its end. `memlayout.h` places the stacks so that such an overflow is caught:

```c id="memlayout-up"
// the kernel expects there to be RAM
// for use by the kernel and user pages
// from physical address 0x80000000 to PHYSTOP.
#define KERNBASE 0x80000000L
#define PHYSTOP  (KERNBASE + 128 * 1024 * 1024)

// map the trampoline page to the highest address,
// in both user and kernel space.
#define TRAMPOLINE (MAXVA - PGSIZE)

// map kernel stacks beneath the trampoline,
// each surrounded by invalid guard pages.
#define KSTACK(p) (TRAMPOLINE - ((p) + 1) * 2 * PGSIZE)
```

Source: [`kernel/memlayout.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L40-L52).

`TRAMPOLINE` is `MAXVA - PGSIZE`, the topmost page. `KSTACK(p)` is $2(p + 1)$ pages below it. Stack 0 starts 2 pages below the trampoline, stack 1 starts 4 pages below, stack 2 starts 6 pages below, and so on. Between two consecutive stacks lies one page that is never mapped, the **guard page**, and one more unmapped page separates stack 0 from the trampoline. Figure 4 shows the top of the address space.

![The top pages of the kernel address space, one row per page, highest at the top. TRAMPOLINE, mapped R X. Below it an unmapped page. Then KSTACK(0), 2 pages below the trampoline, mapped R W to a physical page from kalloc. Then guard page 0, unmapped. Then KSTACK(1), 4 pages below, mapped to the next physical page. Then guard page 1, then KSTACK(2), 6 pages below. An arrow on stack 1 shows the stack pointer starting at the top of the page and moving down; an overflow crosses into guard page 1 and causes a page fault.](figures/kstacks.svg)

*Figure 4. Kernel stacks with guard pages. A stack grows down from the top of its page; the first byte below it lies in an unmapped page.*

The pages behind the stacks are allocated once, at boot, by [`proc_mapstacks()`](xv6:kernel/proc.c#proc_mapstacks):

```c id="mapstacks-up"
void
proc_mapstacks(pagetable_t kpgtbl)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    char *pa = kalloc();
    if (pa == 0)
      panic("kalloc");
    uint64 va = KSTACK((int)(p - proc));
    kvmmap(kpgtbl, va, (uint64)pa, PGSIZE, PTE_R | PTE_W);
  }
}
```

Full function: [`proc_mapstacks()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L32-L44).

There is one stack for each of the 64 slots of the process table (`NPROC`), whether or not a process ever uses the slot. [`procinit()`](xv6:kernel/proc.c#procinit) stores `KSTACK(p - proc)` in `p->kstack`, and a process enters the kernel with its stack pointer at `p->kstack + PGSIZE` ([`uservec` loads it](/xv6-trampoline-and-uservec#kernel-values) from the trapframe), the top of its page. Creating a process allocates no stack; the process uses the one that belongs to its slot.

A stack grows downward. When code uses more than 4096 bytes, the next store goes below `KSTACK(p)`, into the guard page. That page has no valid entry, so the hart raises a store page fault (`scause` 15) in supervisor mode, and [`kerneltrap()`](/xv6-device-interrupts-and-kerneltrap#kerneltrap) prints the cause and panics. The store that overflows never completes.

Without the gaps the failure would be silent. The physical pages behind the stacks come from consecutive `kalloc()` calls and lie next to each other in RAM. With a direct map, stack 1 would sit directly below stack 0, and an overflow of stack 0 would overwrite the oldest frames at the top of stack 1. The damage would show up much later, as a crash in a process that did nothing wrong. Mapping the stacks high, with gaps, makes the gaps cost nothing: a guard page uses no physical memory, only an empty entry.

A guard page has one weakness. It catches an overflow only if some access lands inside it. A function whose frame is larger than 4096 bytes can move the stack pointer past the whole guard page and write straight into the next stack down. For this reason kernel code keeps its frames small and avoids large local arrays.

> [!REALRUN] On a real machine
> A patched kernel makes `sys_uptime()` call a recursive function, deep, that goes 20 levels down with a 256-byte local array in each frame: 21 frames, more than 5 KiB in all. The user program `overflow` calls `uptime()`. It runs in process slot 2 (`init` has slot 0 and the shell slot 1), so its stack is `KSTACK(2)`, `0x3fffff9000`, and the guard page below it starts at `0x3fffff8000`. Booted with one hart:
>
> ```text id="overflow-out"
> $ overflow
> calling uptime()
> scause=0xf sepc=0x8000559e stval=0x3fffff8000
> panic: kerneltrap
> ```
>
> `scause` 15 is a store page fault, and `stval`, the address that faulted, is the lowest byte of the guard page. The program never prints its second line. The reported `sepc` lies inside `kernelvec`, the kernel's trap handler, and not in deep; the box below explains why.
>
> <details><summary>Full patch and program</summary>
>
> ```diff id="overflow-diff"
> --- a/kernel/sysproc.c
> +++ b/kernel/sysproc.c
> @@ -98,6 +98,17 @@
>    return kkill(pid);
>  }
>  
> +// recurse 20 levels deep, 256 bytes of locals each.
> +static int
> +deep(int n)
> +{
> +  volatile char buf[256];
> +  buf[0] = n;
> +  if (n >= 20)
> +    return 0;
> +  return deep(n + 1) + buf[0];
> +}
> +
>  // return how many clock tick interrupts have occurred
>  // since start.
>  uint64
> @@ -105,6 +116,7 @@
>  {
>    uint xticks;
>  
> +  deep(0);
>    acquire(&tickslock);
>    xticks = ticks;
>    release(&tickslock);
> ```
>
> ```c id="overflow-c"
> #include "kernel/types.h"
> #include "user/user.h"
>
> int
> main(void)
> {
>   printf("calling uptime()\n");
>   uptime();
>   printf("back from uptime()\n");
>   exit(0);
> }
> ```
>
> </details>

> [!DEEPER] Going deeper
> **Why the report names kernelvec.** The fault in `deep()` traps to [kernelvec](xv6:kernel/kernelvec.S#kernelvec), which first moves `sp` down by 256 bytes and stores the registers there. `sp` still points into the guard page, so those stores fault as well, and every nested trap moves `sp` down by another 256 bytes. Once `sp` has left the guard page, the stores land in the page below it, which is mapped: it is the top of the stack of slot 3, unused in this run. Now `kerneltrap()` can run, and it reports the last of the nested faults, a store by `kernelvec` at the bottom of the guard page. The handler survived only by writing over another stack. A kernel that must report stack overflows reliably moves its trap handler to a separate stack when it detects one; Linux on RISC-V keeps a small per-CPU overflow stack for exactly this.

### A larger process table {#more-stacks}

Suppose `NPROC` were raised from 64 to 300 and nothing else changed. Which indices does `walk()` use for `KSTACK(5)`, and how many page-table pages would the kernel page table need?

> [!SOLUTION] Show solution
> 1. `TRAMPOLINE` is 1 page below `MAXVA`, and `KSTACK(p)` is $2(p + 1)$ pages below `TRAMPOLINE`, so stack $p$ starts $2p + 3$ pages below `MAXVA`. For $p = 5$ that is 13 pages.
> 2. The last 2 MiB below `MAXVA`, 512 pages, are level-1 index 511 under root entry 255. A page 13 pages below `MAXVA` is entry $512 - 13 = 499$ of that level-0 page. The indices are 255, 511 and 499.
> 3. Stack $p$ stays in that level-0 page while $2p + 3 \le 512$, which holds up to $p = 254$. Stacks 255 to 299 start 513 to 601 pages below `MAXVA`, in the 2 MiB below: level-1 index 510, which needs one more level-0 page.
> 4. Every other region is unchanged, so the table needs
>
>    $$
>    102 + 1 = 103
>    $$
>
>    pages, and the stacks themselves take 300 pages of RAM.

<Quiz id="q5" />

## The trampoline at the top {#trampoline}

The last page below `MAXVA` holds the trampoline: the assembly routines `uservec` and `userret` that switch between a user process and the kernel. When a user program traps, the hart jumps to the address in `stvec` but keeps the user's page table, so the code there must be mapped in the user page table. That code then writes the kernel's page table into `satp` and goes on to the next instruction, which is now fetched through the kernel page table. The instruction after the switch has the same virtual address as the one before it, so the trampoline must sit at the same virtual address in both tables.

xv6 meets that condition by mapping the trampoline at `TRAMPOLINE` in every page table. `kvmmake()` does it for the kernel, and [`proc_pagetable()`](xv6:kernel/proc.c#proc_pagetable) does it for each process:

```c id="procpt-up"
  // map the trampoline code (for system call return)
  // at the highest user virtual address.
  // only the supervisor uses it, on the way
  // to/from user space, so not PTE_U.
  if (mappages(pagetable, TRAMPOLINE, PGSIZE, (uint64)trampoline,
               PTE_R | PTE_X) < 0) {
    uvmfree(pagetable, 0);
    return 0;
  }
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L185-L193).

Three details of this mapping need explaining.

- **Why the top.** A user address space grows up from address 0, so the top page is one that no program's code, data or heap uses. The heap can never reach it: [`growproc()`](xv6:kernel/proc.c#growproc) refuses to [grow a process](/xv6-user-address-space#sbrk) past `TRAPFRAME`, the page right below the trampoline, which [user page tables](/xv6-user-address-space#layout) use for the saved registers. In the kernel page table that page is left unmapped.
- **Why no `PTE_U`.** Only the supervisor runs this code, during the switch. Without `PTE_U` a user program cannot read or jump into the page. RISC-V also never lets supervisor mode execute from a page that has `PTE_U` set, so the bit has to be clear for the trampoline to work at all.
- **One physical page, several virtual addresses.** The page is mapped at `TRAMPOLINE` in every page table and, in the kernel table, also at its own physical address inside the kernel text. All these entries point at the same physical page. Figure 5 shows them.

![One physical page in the middle, the trampoline page inside the kernel text. Four arrows point at it. From above, two from the kernel page table: one from the page's own physical address, inside the direct-mapped text (R X), and one from TRAMPOLINE (R X). From below, one from the page table of each of two processes, also from TRAMPOLINE (R X, no U).](figures/trampoline-twice.svg)

*Figure 5. One physical trampoline page, mapped twice in the kernel page table and once in every process's page table.*

How `uservec` uses this page, and the trapframe page mapped just below it in user page tables, is the subject of [the trampoline chapter](/xv6-trampoline-and-uservec#trampoline-page), which also shows `uservec` [switching `satp`](/xv6-trampoline-and-uservec#satp-switch) while it runs from this page.

<Quiz id="q6" />

## Turning paging on {#paging-on}

[The boot chapter](/xv6-main-and-the-other-harts#hart0) places these calls in `main()`: hart 0 runs `kinit()` first, because building the table needs `kalloc()`, then `kvminit()`, which stores the result of `kvmmake()` in `kernel_pagetable`, and then `kvminithart()`. The other harts call only `kvminithart()`, once hart 0 has finished, so all harts share the one table. Since `kvmmap()` is used only during boot, the kernel mappings never change afterwards.

```c id="kvminithart-up"
void
kvminithart()
{
  // wait for any previous writes to the page table memory to finish.
  sfence_vma();

  w_satp(MAKE_SATP(kernel_pagetable));

  // flush stale entries from the TLB.
  sfence_vma();
}
```

Full function: [`kvminithart()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L74-L84).

The value written to `satp` comes from the macro `MAKE_SATP`, which [the boot chapter takes apart field by field](/xv6-main-and-the-other-harts#paging-on): the mode 8, for Sv39, in the top four bits, and the root's physical page number in the low 44 bits. The root was the first page `kalloc()` handed out after `kinit()`, the page just below `PHYSTOP`, page number `0x87fff`, so the value written is $8 \cdot 2^{60} + \texttt{0x87fff}$.

The two `sfence.vma` instructions around the write do different jobs.

1. **Before the write**, the fence orders the ordinary stores that built the page table before any later page-table walk by the hardware. Without it, the hart's walker could read an entry from memory before the store that wrote it has taken effect.
2. **After the write**, the fence discards any translations the hart may have cached. With operands `zero, zero`, it covers every address and every address space.

The write to `satp` itself takes effect at once: the next instruction fetch is translated. That instruction is the next one in `kvminithart()`, in the kernel text a little above `KERNBASE`. Because the text is direct-mapped, translation turns its address into the same physical address, and execution continues as if nothing had happened. Had the kernel been mapped anywhere else, the hart would fault on that very fetch. The site's tour of [the kernel page table and paging on](https://xv6.jyotiprakash.org/tours/24-kernel-page-table-and-paging-on.html) walks through the same steps with every line shown.

<Quiz id="q7" />

> [!DEEPER] Going deeper
> **Why not a kernel in the upper half, as Linux does?** Linux on RISC-V maps the kernel into the high, sign-extended half of every process's address space and keeps a direct map of all physical memory at a fixed offset there. A trap from user mode then needs no change of `satp`. xv6 instead gives the kernel a page table of its own and switches `satp` on every trap from user mode and on every return to it, with a full `sfence.vma` each time. That costs TLB entries on every system call, but it keeps user and kernel mappings completely apart, lets the kernel use physical addresses as pointers, and leaves every user address below `TRAPFRAME` to the program. A direct map at `KERNBASE` inside each process's page table would cut that range in two. Using only addresses below $2^{38}$ also keeps sign extension out of the picture.
>
> **Reading the code online.** xv6, line by line, has a concept page on [turning on the MMU](xv6:concept/mmu).

## Lab: walking the kernel page table yourself {#lab}

This lab runs on your own checkout of xv6 at the commit this series follows, as set up in [getting the source](/xv6-getting-the-source#checkout). It has two parts. First you ask `walk()` what the kernel page table holds at the addresses of this chapter; then you take the guard pages away and watch an overflow go unnoticed.

**Read.** Read `walk()`, `KSTACK` and `kvmmake()` again and write down a prediction for each of these addresses: `TRAMPOLINE`, the page below it, `KSTACK(0)`, the page below that, `KSTACK(1)`, `KERNBASE` and `UART0`. For each, is it mapped, and if so, with which flags?

**Change.** Add two helpers to `kernel/main.c` and call them right after `kvminithart()`. `show` looks an address up with `walk(kernel_pagetable, va, 0)` and prints the leaf's physical address and flags; `ptpages` counts the page-table pages reachable from the root by following valid entries at levels 2 and 1. The full patch is in the box below.

**Run.** Build and boot with one hart, `make qemu CPUS=1`, and quit with `Ctrl-a x` once the shell prompt appears.

> [!REALRUN] On a real machine
> Built with the RISC-V GCC cross-compiler and booted under QEMU, the patched kernel prints these lines before the first process starts:
>
> ```text id="kvmdump-out"
> trampoline 0x3ffffff000 -> 0x80006000 flags 0xb
> guard 0x3fffffe000: not mapped
> kstack0 0x3fffffd000 -> 0x87f99000 flags 0x7
> guard0 0x3fffffc000: not mapped
> kstack1 0x3fffffb000 -> 0x87f98000 flags 0x7
> text 0x80000000 -> 0x80000000 flags 0x4b
> uart 0x10000000 -> 0x10000000 flags 0xc7
> satp 0x8000000000087fff, 102 page-table pages
> ```
>
> Where the trampoline page lands depends on the size of the kernel code, which differs between compilers; every other number is fixed by the source. Stack 0's page is `0x87f99000`, the 103rd page below `PHYSTOP`, because the 102 table pages were allocated first.
>
> <details><summary>Full patch</summary>
>
> ```diff id="kvmdump-diff"
> --- a/kernel/main.c
> +++ b/kernel/main.c
> @@ -6,6 +6,31 @@
>  
>  volatile static int started = 0;
>  
> +extern pagetable_t kernel_pagetable;
> +
> +// count the page-table pages reachable from pt.
> +static int
> +ptpages(pagetable_t pt, int level)
> +{
> +  int n = 1;
> +  for (int i = 0; i < 512; i++)
> +    if (level > 0 && (pt[i] & PTE_V))
> +      n += ptpages((pagetable_t)PTE2PA(pt[i]), level - 1);
> +  return n;
> +}
> +
> +// print where va leads in the kernel page table.
> +static void
> +show(char *name, uint64 va)
> +{
> +  pte_t *pte = walk(kernel_pagetable, va, 0);
> +  if (pte == 0 || (*pte & PTE_V) == 0)
> +    printk("%s 0x%lx: not mapped\n", name, va);
> +  else
> +    printk("%s 0x%lx -> 0x%lx flags 0x%lx\n", name, va,
> +           PTE2PA(*pte), PTE_FLAGS(*pte));
> +}
> +
>  // start() jumps here in supervisor mode on all CPUs.
>  void
>  main()
> @@ -19,6 +44,15 @@
>      kinit();            // physical page allocator
>      kvminit();          // create kernel page table
>      kvminithart();      // turn on paging
> +    show("trampoline", TRAMPOLINE);
> +    show("guard", TRAMPOLINE - PGSIZE);
> +    show("kstack0", KSTACK(0));
> +    show("guard0", KSTACK(0) - PGSIZE);
> +    show("kstack1", KSTACK(1));
> +    show("text", KERNBASE);
> +    show("uart", UART0);
> +    printk("satp 0x%lx, %d page-table pages\n", r_satp(),
> +           ptpages(kernel_pagetable, 2));
>      procinit();         // process table
>      trapinit();         // trap vectors
>      trapinithart();     // install kernel trap vector
> ```
>
> </details>

**Observe.** Compare the lines with your predictions. The flags read as in `riscv.h`: `0xb` is R, X and V, and `0x7` is R, W and V. The text and UART pages also carry A (`0x40`), and the UART page D (`0x80`), because the hart used them after paging came on and set the bits itself; the trampoline and the stacks have not been touched yet. The page below the trampoline is not mapped in the kernel table, and neither is the guard page below stack 0. The count is the 102 pages worked out above, and the root's page number `0x87fff` sits in the low bits of `satp`.

**Change again.** Now remove the guard pages. In `memlayout.h`, drop the factor 2 from `KSTACK`, so that the stacks lie one page apart with nothing between them, apply the `sys_uptime()` patch from [the stack section](#kstacks), save the `overflow` program as `user/overflow.c`, and add the line `$U/_overflow\` to the `UPROGS` list in the `Makefile`, so that the build puts it into the file system:

```diff id="noguard-diff"
--- a/kernel/memlayout.h
+++ b/kernel/memlayout.h
@@ -49,7 +49,7 @@
 
 // map kernel stacks beneath the trampoline,
 // each surrounded by invalid guard pages.
-#define KSTACK(p) (TRAMPOLINE - ((p) + 1) * 2 * PGSIZE)
+#define KSTACK(p) (TRAMPOLINE - ((p) + 1) * PGSIZE)
 
 // User memory layout.
 // Address zero first:
```

**Check.** Boot again and run the program:

```text id="noguard-out"
$ overflow
calling uptime()
back from uptime()
```

The kernel no longer panics, and the program finishes as if nothing had happened. The same frames that ran into the guard page before now ran off the bottom of slot 2's stack into the page directly below, which is the stack of slot 3. No process uses slot 3 in this run, so nothing visible breaks. Had a process in slot 3 been asleep inside the kernel, its saved return addresses would now be garbage, and it would crash later, when it woke up, in code that has no bug of its own. Put the factor 2 back and the same program stops the kernel at the first store into the gap.

<Quiz id="q8" />

The kernel page table is the same for every process and never changes after boot. The [next chapter](/xv6-user-address-space) builds the other kind: a page table for one process, which starts nearly empty and grows and shrinks with the program.
