---
title: "A User Address Space: Layout, uvmalloc, uvmcopy and Lazy sbrk"
slug: "xv6-user-address-space"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 lays out a process's memory from address 0 up to the trampoline, and the functions that build, grow, shrink, copy and free it, ending with sbrk's eager and lazy paths and the page fault that fills in a lazy page."
tags: [xv6, risc-v, virtual-memory, page-tables, sbrk, fork, lazy-allocation, guard-page, kernel]
series: "xv6"
series_order: 7
teaches: [xv6-user-layout, xv6-uvmcreate-uvmalloc, xv6-uvmdealloc-uvmfree, xv6-uvmcopy-eager, xv6-user-stack-guard, xv6-sbrk-eager-lazy, xv6-vmfault, xv6-page-table-bugs]
mentions: [demand-paging, page-fault-handling-steps, copy-on-write, page-protection-bits, page-fault-causes, demand-fault-handler-bare]
prerequisites: [xv6-kernel-page-table, demand-paging-and-copy-on-write, processes]
merged_from: []
---

The kernel page table of [the previous chapter](/xv6-kernel-page-table) is built once at boot and shared by every hart. Each process also needs a page table of its own, one that maps its code, its data and its stack at small addresses and keeps everything else out of reach. xv6 builds such a table for every process, grows and shrinks it on request, copies it in `fork`, and frees it when the process is gone.

This chapter reads that code in `kernel/vm.c`, together with the parts of `exec`, `fork` and `sbrk` that call it. It ends with lazy allocation: growing a process without giving it any memory yet, and filling in each page on its first touch.

**Prerequisites:** the kernel page table chapter for [`walk()`](/xv6-kernel-page-table#walk) and [`mappages()`](/xv6-kernel-page-table#mappages), [Sv39 page tables](/riscv-sv39-page-tables#pte) for the bits of a PTE, especially U, and [demand paging](/demand-paging-and-copy-on-write#demand-paging) for the idea behind lazy allocation.

## The layout from address 0 {#layout}

Every user page table in xv6 has the same shape. The trap code, `exec`, `fork` and `sbrk` all depend on it, so it is worth fixing in mind first. A comment in `kernel/memlayout.h` lists it from the bottom up:

```c id="memlayout-up"
// User memory layout.
// Address zero first:
//   text
//   original data and bss
//   fixed-size stack
//   expandable heap
//   ...
//   TRAPFRAME (p->trapframe, used by the trampoline)
//   TRAMPOLINE (the same page as in the kernel)
#define TRAPFRAME (TRAMPOLINE - PGSIZE)
```

Full definition: [the user layout in `kernel/memlayout.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L54-L63).

Take a small program whose code and read-only data fill 2 pages and whose initialised and zeroed data fill 1 page. Pages are 4096 bytes, 0x1000 in hex. `exec` places the regions like this:

| Region | Addresses | Flags |
|---|---|---|
| text, read-only data | 0x0000 to 0x1fff | `R X U` |
| data and bss | 0x2000 to 0x2fff | `R W U` |
| guard page | 0x3000 to 0x3fff | `R W` |
| user stack | 0x4000 to 0x4fff | `R W U` |
| heap | from 0x5000 up | `R W U` |
| trapframe | MAXVA − 8192 | `R W` |
| trampoline | MAXVA − 4096 | `R X` |

The pages with U belong to the program. Nobody uses the guard page, and only the kernel uses the top two pages, during a trap.

The process records one number about its memory: `p->sz`, the size of the region that starts at address 0. Here `p->sz` is 0x5000 after `exec`, which is 5 pages. Everything below `p->sz` belongs to the process. Above it, at most the rest of the last page is mapped, and nothing else up to the trapframe. The heap is the part of that region above the stack, and growing the heap means moving `p->sz` upward. The top of the region is often called the program break.

`MAXVA` is $2^{38}$ bytes, 256 GiB. Sv39 could translate $2^{39}$ bytes, but addresses at or above $2^{38}$ would need all their upper bits set, as [the Sv39 chapter](/riscv-sv39-page-tables#va-split) explains, and xv6 avoids that by stopping one bit short. The trampoline holds the code that switches between user and kernel mode, and the trapframe holds the user registers while the process is in the kernel. Both are mapped without `PTE_U`, so user code that touches them takes a page fault. The trampoline is [the same physical page](/xv6-kernel-page-table#trampoline) in every process and in the kernel; each process has its own trapframe page, at the same virtual address in all of them.

![The user address space of a process drawn as a vertical strip, address 0 at the bottom. From the bottom: text at 0x0000 with flags R X U, data and bss at 0x2000 with R W U, the guard page at 0x3000 with R W and no U, the user stack at 0x4000 with R W U and an arrow showing that it grows down, then the heap from p->sz at 0x5000 with R W U and an arrow showing that it grows up. A wide unmapped gap leads to the trapframe at MAXVA − 8192 with R W and the trampoline at MAXVA − 4096 with R X, and MAXVA, 0x4000000000, at the very top.](figures/layout.svg)

*Figure 1. The address space of the small example program right after exec. Only the pages with U can be used by the program itself.*

Two features differ from the classic picture of [a Unix process](/processes#layout). The heap sits above the stack, because `exec` lays the stack down first and the heap then grows from wherever `p->sz` ends. And the stack has a fixed size of one page (`USERSTACK` in `kernel/param.h`), with the guard page below it, so it cannot grow. The site's tour of [a user address space](https://xv6.jyotiprakash.org/tours/25-a-user-address-space.html) shows the same picture with the code beside it.

<Quiz id="q1" />

## An empty page table: uvmcreate and proc_pagetable {#uvmcreate}

A new page table starts as one zeroed page:

```c id="uvmcreate-up"
pagetable_t
uvmcreate()
{
  pagetable_t pagetable;
  pagetable = (pagetable_t)kalloc();
  if (pagetable == 0)
    return 0;
  memset(pagetable, 0, PGSIZE);
  return pagetable;
}
```

Full function: [`uvmcreate()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L179-L188).

A zeroed page holds 512 PTEs whose valid bit is clear, so the table maps nothing. `kalloc()` returns a physical address, and the kernel can write through it directly because [its own page table maps all of RAM](/xv6-kernel-page-table#kvmmake) at the same addresses.

Every process gets the two kernel pages at the top before anything else. `proc_pagetable()` maps them, both for a new process in `allocproc()` and for the new image in `exec`:

```c id="proc-pagetable-up"
pagetable_t
proc_pagetable(struct proc *p)
{
  pagetable_t pagetable;

  // An empty page table.
  pagetable = uvmcreate();
  if (pagetable == 0)
    return 0;

  // ...
  if (mappages(pagetable, TRAMPOLINE, PGSIZE, (uint64)trampoline,
               PTE_R | PTE_X) < 0) {
    uvmfree(pagetable, 0);
    return 0;
  }

  // map the trapframe page just below the trampoline page, for
  // trampoline.S.
  if (mappages(pagetable, TRAPFRAME, PGSIZE, (uint64)(p->trapframe),
               PTE_R | PTE_W) < 0) {
    uvmunmap(pagetable, TRAMPOLINE, 1, 0);
    uvmfree(pagetable, 0);
    return 0;
  }

  return pagetable;
}
```

Full function: [`proc_pagetable()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L175-L205).

The trampoline mapping points at `trampoline`, the kernel's own code page, with `PTE_R | PTE_X` and no `PTE_U`, because only the supervisor runs that code, as [the kernel page table chapter](/xv6-kernel-page-table#trampoline) explains. The trapframe mapping points at `p->trapframe`, a page that `allocproc()` took from `kalloc()`. If the second mapping fails, the function removes the trampoline mapping with `do_free` equal to 0 before freeing the table: the trampoline page belongs to the kernel and must never reach `kfree()`.

These two mappings already cost memory beyond the root. `mappages()` calls `walk()` with `alloc` set, and `walk()` creates the missing tables on the way down: a middle table under root entry 255 and a leaf table under its entry 511. (xv6's comments call the three levels 2, 1 and 0; this chapter calls them the root, the middle and the leaf.) The trapframe sits in the next slot of the same leaf table, so after `proc_pagetable()` the table holds 3 pages. The first user mapping at address 0 will add a second middle table and a second leaf table, under root entry 0.

![A tree of page-table pages. The root page has two valid entries, 0 and 255. Entry 255 leads to a middle page whose entry 511 leads to a leaf page holding the trapframe in entry 510 and the trampoline in entry 511; these three pages are made by proc_pagetable. Entry 0 leads to a middle page whose entry 0 leads to a leaf page mapping the five user pages in entries 0 to 4: text, text, data, guard and stack; these two pages are added by the first user mapping. A note says 5 page-table pages while the process stays below 2 MiB.](figures/pt-pages.svg)

*Figure 2. The page-table pages of the example process. A leaf table covers 2 MiB, so a small process needs one on each side of the address space.*

## Following one user address through the tables {#follow}

The functions in the rest of this chapter all reach a user PTE the same way, so it helps to trace one lookup by hand first. [The Sv39 chapter](/riscv-sv39-page-tables#walk) explains the walk in general; here it is with [xv6's macros](/xv6-kernel-page-table#types) and a user address.

Take a process whose heap has grown past 4 MiB, and the address 0x401a28 in it. `PX(level, va)` shifts the address right by 12 + 9 × level bits and keeps 9 bits:

| Field | Bits | Value |
|---|---|---|
| `PX(2, va)`, root index | 38 to 30 | 0 |
| `PX(1, va)`, middle index | 29 to 21 | 2 |
| `PX(0, va)`, leaf index | 20 to 12 | 1 |
| offset in the page | 11 to 0 | 0xa28 |

A PTE holds a physical page number in its upper bits and ten flag bits below it, so each entry below is given as a page number and its flags. Suppose `satp` names physical page 0x87f10 as the root table. The walk then reads three PTEs:

1. Root entry 0 holds page 0x87f20 with flags 0x01: V is set and R, W and X are clear, so the entry points to another table, and page 0x87f20 holds the middle table. `PTE2PA()` turns the entry into that table's address by dropping the 10 flag bits and shifting the page number up by 12.
2. Entry 2 of the middle table holds page 0x87f30 with flags 0x01, again a pointer, here to the leaf table.
3. Entry 1 of the leaf table holds page 0x87f40 with flags 0x17, which is V, R, W and U. It is a leaf for a readable and writable user page.

The physical address is byte 0xa28 of page 0x87f40: the page number shifted up by 12, plus the offset.

![Three tables and a data page, one below the other. Above them, the virtual address 0x401a28 is split into the root index 0, the middle index 2, the leaf index 1 and the offset 0xa28; the root table in page 0x87f10 holds page 0x87f20 with flags 0x01 in entry 0, a pointer to the middle table. Its entry 2 holds page 0x87f30 with flags 0x01, a pointer to the leaf table. Its entry 1 holds page 0x87f40 with flags 0x17, which is V R W U, a leaf for the data page 0x87f40, in which the offset 0xa28 picks the byte.](figures/walk.svg)

*Figure 3. One user address followed through the three levels. Each index chooses an entry, and each pointer entry names the next table.*

When the program itself loads from 0x401a28, the hardware does this walk and also checks that the leaf has U set, because the hart is in user mode. When the kernel calls `walk()` on a user table, it does the same descent in software and returns a pointer to the leaf PTE, here entry 1 of the leaf table, and the caller tests the bits it cares about. Once the program uses the page, the hardware also sets the PTE's A bit, and its D bit after a store, because xv6 turns on hardware updating of those two bits at boot.

The middle index 2 shows a cost that grows with size. Each leaf table covers 2 MiB, so a process whose memory runs past 4 MiB uses three leaf tables under root entry 0, one for each 2 MiB piece.

<Quiz id="q2" />

## Growing: uvmalloc {#uvmalloc}

`uvmalloc()` grows a process from `oldsz` to `newsz` bytes. `exec` calls it for each program segment and for the stack, and `sbrk` calls it to grow the heap.

```c id="uvmalloc-up"
uint64
uvmalloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz, int xperm)
{
  char *mem;
  uint64 a;

  if (newsz < oldsz)
    return oldsz;

  oldsz = PGROUNDUP(oldsz);
  for (a = oldsz; a < newsz; a += PGSIZE) {
    mem = kalloc();
    if (mem == 0) {
      uvmdealloc(pagetable, a, oldsz);
      return 0;
    }
    memset(mem, 0, PGSIZE);
    if (mappages(pagetable, a, PGSIZE, (uint64)mem, PTE_R | PTE_U | xperm) !=
        0) {
      kfree(mem);
      uvmdealloc(pagetable, a, oldsz);
      return 0;
    }
  }
  return newsz;
}
```

Full function: [`uvmalloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L217-L242).

A smaller `newsz` is not an error: the function returns `oldsz` unchanged. Otherwise it rounds `oldsz` up to a page boundary, because the page that holds the old end is already mapped even if the process uses only part of it. For each new page it takes a physical page from `kalloc()`, fills it with zeros and maps it with `PTE_R | PTE_U | xperm`. It returns `newsz`, which need not be a multiple of the page size.

Suppose `p->sz` is 0x5000 and the process grows by 0x2800 bytes. The loop maps 0x5000, 0x6000 and 0x7000, three pages, and returns 0x7800 as the new size. The page at 0x7000 is mapped in full although the process owns only its first half, so a later growth of up to 0x800 bytes maps nothing new.

The zero fill gives the program what C promises it. The bss part of a segment, its zero-initialised globals, is not stored in the ELF file: `exec` reads only the bytes the file holds and relies on the rest being zero. New heap memory reads as zero for the same reason. [`kalloc()` fills every page it hands out](/xv6-kalloc#kalloc) with junk, so without the `memset()` a program would find junk in its bss. Zeroing also means a page never shows a process the data another process left in it.

The caller supplies part of the permissions through `xperm`. `exec` passes `PTE_X` for a code segment and `PTE_W` for a data segment, and the stack and the heap get `PTE_W`.

If `kalloc()` runs out of pages, or `mappages()` cannot allocate a page-table page, `uvmalloc()` undoes its own work. `uvmdealloc(pagetable, a, oldsz)` treats the address `a` where the loop stopped as the current size and shrinks back to the rounded `oldsz`, which frees exactly the pages this call mapped. When `mappages()` failed, the page in `mem` was never mapped, so it is freed separately first. The function returns 0, and the caller leaves the process size as it was.

![Three rows, each showing the pages at 0x5000, 0x6000 and 0x7000 in turn. Row 1, before: p->sz = 0x5000 and all three are unmapped. Row 2, during uvmalloc(pt, 0x5000, 0x8000, PTE_W): 0x5000 and 0x6000 get new zeroed pages, and at 0x7000 kalloc() returns 0. Row 3, after uvmdealloc(pt, 0x7000, 0x5000): the pages at 0x5000 and 0x6000 are freed and nothing is mapped; uvmalloc() returns 0 and p->sz stays 0x5000 throughout.](figures/uvmalloc-fail.svg)

*Figure 4. A failed uvmalloc() hands back every page it took. The caller sees either the whole growth or none of it.*

**Problem.** A process runs `exec` on the small program of [the layout section](#layout): 2 pages of text at address 0 and 1 page of data above it. How many physical pages does the new image take, counting user pages and page-table pages? Leave out the trapframe, which the process already has.

> [!SOLUTION] Show solution
>
> 1. `proc_pagetable()` allocates the root and, for the trampoline and trapframe, a middle and a leaf table: 3 pages.
> 2. The first segment maps address 0, so `walk()` creates a middle and a leaf table under root entry 0: 2 more pages. Every later user page lies below 2 MiB and uses that same leaf table.
> 3. The segments take 2 + 1 = 3 pages, and the stack takes 2 more, the guard page and the stack page.
> 4. In total
>
>    $$
>    \begin{aligned}
>    \text{tables} &= 3 + 2 = 5,\\
>    \text{user pages} &= 3 + 2 = 5,\\
>    \text{total} &= 5 + 5 = 10.
>    \end{aligned}
>    $$
>
>    The old image is freed only after the new one is complete, so for a moment the process holds both.

<Quiz id="q3" />

## Shrinking and freeing: uvmdealloc, uvmunmap and uvmfree {#uvmdealloc}

Shrinking works in whole pages too:

```c id="uvmdealloc-up"
uint64
uvmdealloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz)
{
  if (newsz >= oldsz)
    return oldsz;

  if (PGROUNDUP(newsz) < PGROUNDUP(oldsz)) {
    int npages = (PGROUNDUP(oldsz) - PGROUNDUP(newsz)) / PGSIZE;
    uvmunmap(pagetable, PGROUNDUP(newsz), npages, 1);
  }

  return newsz;
}
```

Full function: [`uvmdealloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L248-L260).

It compares the two sizes rounded up to a page boundary, because a page stays mapped as long as any byte of it belongs to the process. With `p->sz` at 0x7800, shrinking by 0x400 bytes gives 0x7400; both sizes round up to 0x8000, so no page is freed and only the size changes. Shrinking by 0x1000 bytes gives 0x6800, which rounds up to 0x7000, and the page at 0x7000 is unmapped and freed.

The work is done by `uvmunmap()`:

```c id="uvmunmap-up"
void
uvmunmap(pagetable_t pagetable, uint64 va, uint64 npages, int do_free)
{
  uint64 a;
  pte_t *pte;

  if ((va % PGSIZE) != 0)
    panic("uvmunmap: not aligned");

  for (a = va; a < va + npages * PGSIZE; a += PGSIZE) {
    if ((pte = walk(pagetable, a, 0)) == 0) // leaf page table entry allocated?
      continue;
    if ((*pte & PTE_V) == 0) // has physical page been allocated?
      continue;
    if (do_free) {
      uint64 pa = PTE2PA(*pte);
      kfree((void *)pa);
    }
    *pte = 0;
  }
}
```

Full function: [`uvmunmap()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L193-L213).

For each page it finds the leaf PTE with `walk()` and `alloc` equal to 0. If the leaf table does not exist, or the PTE is not valid, it moves on. That tolerance is what makes lazy allocation work later in this chapter, since a lazily grown region has holes that were never mapped. With `do_free` set it returns the physical page to `kfree()`, and in every case it clears the PTE.

`uvmunmap()` frees leaf pages only. The page-table pages stay in the tree until the whole address space goes, and then [`freewalk()`](xv6:kernel/vm.c#freewalk) removes them. It visits the 512 entries of a table; a valid entry with none of R, W and X set points to a lower table, so it recurses into that table and clears the entry. A valid entry with any of them set is a leaf that some caller forgot to unmap, and `freewalk()` panics with "freewalk: leaf" instead of freeing a table that still maps a page.

The full teardown is [`uvmfree()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L284-L290): it unmaps and frees every page below `PGROUNDUP(sz)` and then calls `freewalk()` on the root. The two top pages lie above `sz`, so [`proc_freepagetable()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L209-L215) first unmaps them with `do_free` equal to 0. The trampoline belongs to the kernel, and `freeproc()` frees the trapframe page separately. `exec` calls the same function on the old image, and only after it has stored the new table in `p->pagetable` at its [commit point](/xv6-exec#commit); a failed `exec` frees the half-built new table instead and leaves the old image running.

<Quiz id="q4" />

## The user stack and its guard page {#guard}

`exec` builds the stack after it has loaded the program's segments:

```c id="exec-stack-up"
  // Allocate some pages at the next page boundary.
  // Make the first inaccessible as a stack guard.
  // Use the rest as the user stack.
  sz = PGROUNDUP(sz);
  uint64 sz1;
  if ((sz1 = uvmalloc(pagetable, sz, sz + (USERSTACK + 1) * PGSIZE, PTE_W)) ==
      0)
    goto bad;
  sz = sz1;
  uvmclear(pagetable, sz - (USERSTACK + 1) * PGSIZE);
  sp = sz;
  stackbase = sp - USERSTACK * PGSIZE;
```

These are [lines 86 to 97 of `kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L86-L97), the stack setup in the middle of [`kexec()`](xv6:kernel/exec.c#kexec).

It rounds `sz` up to the next page, maps `USERSTACK + 1` pages, which is 2, writable, and then calls `uvmclear()` on the lower one. The stack pointer starts at the new `sz`, the top of the upper page, and the stack grows down from there. How `exec` then copies the arguments onto that page belongs to [the exec chapter](/xv6-exec#stack).

```c id="uvmclear-up"
void
uvmclear(pagetable_t pagetable, uint64 va)
{
  pte_t *pte;

  pte = walk(pagetable, va, 0);
  if (pte == 0)
    panic("uvmclear");
  *pte &= ~PTE_U;
}
```

Full function: [`uvmclear()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L330-L339).

A common misconception is that the guard page is an unmapped hole. It is a real physical page, mapped with V, R and W, and `uvmclear()` clears only its U bit. Code running in user mode may use only pages whose PTE has U set, so every load or store by the program into the guard page raises a page fault. The page costs 4 KiB of RAM per process, and it lies inside the range from 0 to `p->sz`, so `fork` copies it and `uvmfree()` frees it with the rest. The kernel does not use it either, because [its copy routines](/xv6-copyin-and-copyout#walkaddr) also refuse pages without U.

The guard sits below the stack because the stack grows toward lower addresses, so an overflow runs into it first and the program stops at once instead of corrupting its data. A program that recurses too deeply moves its stack pointer below the stack page, and its next store into the new frame lands in the guard page. The hardware raises a store page fault, scause 15. The fault handler, which the [vmfault section](#vmfault) reads, finds the page already mapped and declines, so `usertrap()` reports an unexpected trap and kills the process.

The program below recurses `n` levels deep, with a 512-byte local array in each frame, and prints where its stack and guard page are. It shares its name with the `overflow` of [the previous chapter](/xv6-kernel-page-table#kstacks) but is a different program: that one overflows a kernel stack, and this one the user stack. With no heap yet, `sbrk(0)` returns the top of the stack. The first lines of the file, not shown, are the two `#include` lines every xv6 user program starts with and `#define PAGE 4096`.

```c title="overflow.c"
int
down(int n)
{
  volatile char buf[512];
  buf[0] = n;
  if (n == 0)
    return 0;
  return down(n - 1) + buf[0];
}

int
main(int argc, char *argv[])
{
  uint64 top = (uint64)sbrk(0); // no heap yet: the top of the stack
  printf("stack 0x%lx-0x%lx, guard 0x%lx-0x%lx\n", top - PAGE, top,
         top - 2 * PAGE, top - PAGE);
  down(atoi(argv[1]));
  printf("returned normally\n");
  exit(0);
}
```

> [!REALRUN] On a real machine
> The kernel under QEMU with one hart, with `overflow` added to the file system. Three levels fit on the page, and twenty do not:
>
> ```text id="overflow-out"
> $ overflow 3
> stack 0x3000-0x4000, guard 0x2000-0x3000
> returned normally
> $ overflow 20
> stack 0x3000-0x4000, guard 0x2000-0x3000
> usertrap(): unexpected scause 0xf pid=4
>             sepc=0x12 stval=0x2f10
> ```
>
> The addresses depend on the compiler, because they follow from the size of the program. `stval` is the faulting address, inside the guard page, and `sepc` is the store to `buf[0]` in `down`. The shell's prompt follows on the next line, since only the child was killed.

The guard has limits that interview questions like to probe. It is one page. A function whose frame is larger than 4096 bytes can move the stack pointer past the guard page in one step and write into the data page below it, which is writable, so the corruption goes unnoticed. Nothing guards the top of the stack either: the page above it is the start of the heap.

<Quiz id="q5" />

## fork: uvmcopy copies every page {#uvmcopy}

`kfork()` gives the child a fresh page table from `allocproc()`, then calls `uvmcopy()` with the parent's table, the child's table and the parent's `p->sz`, and finally sets the child's size to the same value. The rest of `fork` belongs to [the fork chapter](/xv6-fork-exit-wait-kill#kfork).

```c id="uvmcopy-up"
int
uvmcopy(pagetable_t old, pagetable_t new, uint64 sz)
{
  // ...

  for (i = 0; i < sz; i += PGSIZE) {
    if ((pte = walk(old, i, 0)) == 0)
      continue; // page table entry hasn't been allocated
    if ((*pte & PTE_V) == 0)
      continue; // physical page hasn't been allocated
    pa = PTE2PA(*pte);
    flags = PTE_FLAGS(*pte);
    if ((mem = kalloc()) == 0)
      goto err;
    memmove(mem, (char *)pa, PGSIZE);
    if (mappages(new, i, PGSIZE, (uint64)mem, flags) != 0) {
      kfree(mem);
      goto err;
    }
  }
  return 0;

err:
  uvmunmap(new, 0, i / PGSIZE, 1);
  return -1;
}
```

Full function: [`uvmcopy()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L298-L326).

For each page below `sz` it looks up the parent's PTE. A missing table or an invalid PTE means the page was never allocated, which happens in a lazily grown heap, and the child does not get that page either. Otherwise it allocates a page, copies the 4096 bytes and maps the copy at the same virtual address with the parent's flags. Copying the flags keeps the text read-only and executable in the child, and it keeps the guard page without U. If an allocation fails, `uvmcopy()` frees the pages it has copied so far, and `kfork()` frees the rest of the child and returns -1.

![Two page tables side by side, the parent on the left and the child on the right, each a column of virtual pages from the top: trampoline, trapframe, a gap, three heap pages of which the middle one was never touched, the stack, the guard page, data and two text pages. Each allocated page of the parent is copied into a new page of the child with kalloc and memmove, keeping its flags, so the guard page stays without U. The untouched heap page has no PTE and is skipped. The two trapframes are separate pages; both trampoline entries point to one shared page.](figures/uvmcopy.svg)

*Figure 5. fork copies every allocated page below p->sz. Only the trampoline is shared, and pages that were never allocated stay unallocated in the child.*

The cost of `fork` grows with the parent. For the 5-page example process, `fork` takes 1 page for the trapframe, 3 for the table pages of `proc_pagetable()`, 2 more table pages when `uvmcopy()` maps address 0, and 5 copied pages: 11 pages in all. A child that then calls `exec` throws 10 of them away at once. That waste is what [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write) avoids: parent and child share the pages read-only, and a page is copied only when one of them writes to it.

xv6 has no copy-on-write, and it does not need it to be correct. Copy-on-write is an optimisation with the same visible result: after `fork`, each process sees its own private memory. The eager copy gives exactly that, at a higher price in time and memory. [The virtual memory labs](/xv6-labs-virtual-memory#cow-plan) add copy-on-write to xv6, with a [`uvmcopy()` that shares pages](/xv6-labs-virtual-memory#uvmcopy) instead of copying them.

<Quiz id="q6" />

## sbrk: eager and lazy growth {#sbrk}

A user program grows its heap with `sbrk(n)`, and `malloc()` calls it when its free list runs dry. There are two user functions, both in `user/ulib.c`: `sbrk(n)` makes the system call with `SBRK_EAGER` as its second argument, and `sbrklazy(n)` makes it with `SBRK_LAZY`. The constants are in `kernel/vm.h`:

```c id="vmh-up"
#define SBRK_EAGER 1
#define SBRK_LAZY  2
```

Full file: [`kernel/vm.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.h#L1-L2).

The kernel side reads both arguments and picks a path:

```c id="sys-sbrk-up"
uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if (t == SBRK_EAGER || n < 0) {
    if (growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if (addr + n < addr)
      return -1;
    if (addr + n > TRAPFRAME)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}
```

Full function: [`sys_sbrk()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysproc.c#L39-L65).

The return value is the old size `addr`, which is the start of the new region, or -1 on failure. The amount `n` is an `int`, so one call can grow the heap by at most $2^{31} - 1$ bytes. A negative `n` always takes the eager path, whatever the second argument says, because shrinking has to free pages at once. The test also means that any second argument other than `SBRK_EAGER` takes the lazy path when `n` is not negative.

The eager path is `growproc()`:

```c id="growproc-up"
int
growproc(int n)
{
  uint64 sz;
  struct proc *p = myproc();

  sz = p->sz;
  if (n > 0) {
    if (sz + n > TRAPFRAME) {
      return -1;
    }
    if ((sz = uvmalloc(p->pagetable, sz, sz + n, PTE_W)) == 0) {
      return -1;
    }
  } else if (n < 0) {
    sz = uvmdealloc(p->pagetable, sz, sz + n);
  }
  p->sz = sz;
  return 0;
}
```

Full function: [`growproc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L235-L254).

Growing refuses any size that would reach past `TRAPFRAME` and otherwise calls `uvmalloc()` with `PTE_W`, so every page of the new region is allocated, zeroed and mapped before `sbrk` returns. Shrinking calls `uvmdealloc()`, which frees the whole pages above the new size.

The lazy path allocates nothing. It checks that `addr + n` neither wraps around nor passes `TRAPFRAME`, adds `n` to `p->sz` and returns. The new addresses belong to the process from now on, but no PTE exists for them yet; the pages arrive one at a time, when the program first touches them.

Lazy growth is cheap for programs that reserve a large region and use only part of it. It also changes when running out of memory shows up. `sbrklazy()` succeeds even when far fewer free pages exist than it promised, and the shortage appears later, when a touch finds `kalloc()` empty and the process is killed at whatever instruction made the touch. Linux makes the same trade by default: it overcommits memory and, when it cannot keep the promise, its out-of-memory killer ends a process. The site's tour of [sbrk and page faults](https://xv6.jyotiprakash.org/tours/26-sbrk-and-page-faults.html) follows both paths through [`sys_sbrk()`](xv6:kernel/sysproc.c#sys_sbrk).

## The first touch: vmfault {#vmfault}

When a program loads from or stores to a page that has no valid PTE, the hardware raises a load page fault (scause 13) or a store page fault (scause 15) and puts the faulting address in `stval`. `usertrap()` gives those two causes one chance before treating them as errors:

```c id="usertrap-fault-up"
  } else if ((which_dev = devintr()) != 0) {
    // ok
  } else if ((r_scause() == 15 || r_scause() == 13) &&
             vmfault(p->pagetable, p->sz, r_stval(),
                     (r_scause() == 13) ? 1 : 0) != 0) {
    // page fault on lazily-allocated page
  } else {
    printk("usertrap(): unexpected scause 0x%lx pid=%d\n", r_scause(), p->pid);
    printk("            sepc=0x%lx stval=0x%lx\n", r_sepc(), r_stval());
    setkilled(p);
  }
```

These are [lines 69 to 79 of `kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L69-L79), from the middle of [`usertrap()`](xv6:kernel/trap.c#usertrap), which [the usertrap chapter](/xv6-usertrap-and-return#dispatch) reads in full. The chance is `vmfault()`:

```c id="vmfault-up"
uint64
vmfault(pagetable_t pagetable, uint64 psz, uint64 va, int read)
{
  uint64 mem;

  if (va >= psz)
    return 0;
  va = PGROUNDDOWN(va);
  if (ismapped(pagetable, va)) {
    return 0;
  }
  mem = (uint64)kalloc();
  if (mem == 0)
    return 0;
  memset((void *)mem, 0, PGSIZE);
  if (mappages(pagetable, va, PGSIZE, mem, PTE_W | PTE_U | PTE_R) != 0) {
    kfree((void *)mem);
    return 0;
  }
  return mem;
}
```

Full function: [`vmfault()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L458-L478).

It handles a fault only if three things hold:

- The address lies below the process size `psz`. An address above the break was never promised to the process, so the fault is an error.
- The page is not mapped yet. A mapped page that faults has a permission problem: the guard page, a store into read-only text, or a kernel page without U. Allocating something would be wrong, so `vmfault()` returns 0 and `usertrap()` kills the process.
- A free page exists.

Then it rounds the address down to its page, allocates a page, zeroes it and maps it with `PTE_R | PTE_W | PTE_U`, the permissions of a heap page. The `read` argument is not used: loads and stores get the same page. `usertrap()` saved the faulting pc at entry and does not advance it for a fault, so the return to user space runs the faulting instruction again, and this time the page is there. Figure 6 follows one such fault in a heap that `sbrklazy()` grew by three pages.

![Before and after one fault. Before: sbrklazy(0x3000) has moved p->sz from 0x5000 to 0x8000, and the pages at 0x5000, 0x6000 and 0x7000 have no PTE. Then four steps: 1. a store to 0x6010 raises a store page fault, scause 15; 2. usertrap() calls vmfault(pt, 0x8000, 0x6010, 0); 3. vmfault() takes a page from kalloc(), zeroes it and maps 0x6000 with R W U; 4. sret runs the same store again, and it succeeds. After: 0x6000 has a valid PTE with R W U, and 0x5000 and 0x7000 still have none.](figures/lazy-fault.svg)

*Figure 6. A lazy page is created by its first access. The store that faulted runs again after the kernel maps the page.*

Two details are easy to miss. An instruction page fault (scause 12) does not reach `vmfault()`, and lazy pages have no `PTE_X` anyway, so a program can never run code from its lazy heap. And `vmfault()` takes the page table and the size as arguments instead of reading them from `myproc()`, which lets the copy routines call it. When a system call such as `write(fd, p, 10)` receives a pointer into a lazy page, `copyin()` finds no mapping, calls `vmfault()` with the process's table and size, and copies from the new zeroed page. [The next chapter](/xv6-copyin-and-copyout#copyin) reads those routines.

To watch the difference, the run below adds a small system call, `freemem`, that returns the length of the kernel's free list, counted under the allocator's lock. Adding a system call is the lab of [the system calls chapter](/xv6-system-calls#lab).

<details><summary>The freemem system call</summary>

```diff id="freemem-diff"
--- a/kernel/defs.h
+++ b/kernel/defs.h
@@ -59,6 +59,7 @@
 // kalloc.c
 void*           kalloc(void);
 void            kfree(void *);
+int             kfreepages(void);
 void            kinit(void);
 
 // log.c
--- a/kernel/kalloc.c
+++ b/kernel/kalloc.c
@@ -80,3 +80,17 @@
     memset((char *)r, 5, PGSIZE); // fill with junk
   return (void *)r;
 }
+
+// Count the pages on the free list.
+int
+kfreepages(void)
+{
+  struct run *r;
+  int n = 0;
+
+  acquire(&kmem.lock);
+  for (r = kmem.freelist; r; r = r->next)
+    n++;
+  release(&kmem.lock);
+  return n;
+}
--- a/kernel/syscall.c
+++ b/kernel/syscall.c
@@ -103,6 +103,7 @@
 extern uint64 sys_mkdir(void);
 extern uint64 sys_close(void);
 extern uint64 sys_sync(void);
+extern uint64 sys_freemem(void);
 
 // An array mapping syscall numbers from syscall.h
 // to the function that handles the system call.
@@ -130,6 +131,7 @@
   [SYS_mkdir]   = sys_mkdir,
   [SYS_close]   = sys_close,
   [SYS_sync]    = sys_sync,
+  [SYS_freemem] = sys_freemem,
   // clang-format on
 };
 
--- a/kernel/syscall.h
+++ b/kernel/syscall.h
@@ -21,3 +21,4 @@
 #define SYS_mkdir  20
 #define SYS_close  21
 #define SYS_sync   22
+#define SYS_freemem 23
--- a/kernel/sysproc.c
+++ b/kernel/sysproc.c
@@ -110,3 +110,10 @@
   release(&tickslock);
   return xticks;
 }
+
+// return the number of free physical pages.
+uint64
+sys_freemem(void)
+{
+  return kfreepages();
+}
--- a/user/user.h
+++ b/user/user.h
@@ -24,6 +24,7 @@
 char *sys_sbrk(int, int);
 int pause(int);
 int uptime(void);
+int freemem(void);
 int sync(void);
 
 // ulib.c
--- a/user/usys.pl
+++ b/user/usys.pl
@@ -43,3 +43,4 @@
 entry("pause");
 entry("uptime");
 entry("sync");
+entry("freemem");
```

</details>

The program measures what each step costs. It also measures what `fork` costs before and after the heap grows, which shows `uvmcopy()` at work:

```c title="lazy.c"
int
main(void)
{
  int fork0 = forkcost();
  int free0 = freemem();
  sbrk(MiB);
  printf("sbrk(1 MiB) used %d pages\n", free0 - freemem());
  int free1 = freemem();
  char *p = sbrklazy(MiB);
  printf("sbrklazy(1 MiB) used %d pages\n", free1 - freemem());
  for (int i = 0; i < 3; i++)
    p[i * PAGE] = 1;
  printf("touching 3 of them used %d pages\n", free1 - freemem());
  printf("fork now copies %d more pages\n", forkcost() - fork0);
  exit(0);
}
```

<details><summary>Full program</summary>

```c id="lazy-full"
#include "kernel/types.h"
#include "user/user.h"

#define PAGE 4096
#define MiB (1024 * 1024)

// How many pages a fork takes. A child that has exited keeps
// its memory until the parent calls wait().
int
forkcost(void)
{
  int before = freemem();
  if (fork() == 0)
    exit(0);
  int used = before - freemem();
  wait(0);
  return used;
}

int
main(void)
{
  int fork0 = forkcost();
  int free0 = freemem();
  sbrk(MiB);
  printf("sbrk(1 MiB) used %d pages\n", free0 - freemem());
  int free1 = freemem();
  char *p = sbrklazy(MiB);
  printf("sbrklazy(1 MiB) used %d pages\n", free1 - freemem());
  for (int i = 0; i < 3; i++)
    p[i * PAGE] = 1;
  printf("touching 3 of them used %d pages\n", free1 - freemem());
  printf("fork now copies %d more pages\n", forkcost() - fork0);
  exit(0);
}
```

</details>

Booted on one hart with the patched kernel:

```text id="lazy-out"
$ lazy
sbrk(1 MiB) used 256 pages
sbrklazy(1 MiB) used 0 pages
touching 3 of them used 3 pages
fork now copies 259 more pages
```

The eager call allocated all $2^{20} / 4096 = 256$ pages at once. The lazy call moved `p->sz` and allocated nothing, and the three stores cost one page each. Every address touched lies below 2 MiB, inside the leaf table that already exists, so no page-table page was added. The last line is the fork measured twice: after the growth, `uvmcopy()` copies $256 + 3 = 259$ more pages than before, the eager megabyte and the three touched lazy pages. The 253 lazy pages that were never touched have no PTE, and `uvmcopy()` skips them.

<Quiz id="q7" />

## Common page-table bugs {#bugs}

Page-table code fails in a few typical ways, and xv6's code is shaped to avoid each of them. Knowing them helps when you change this code in the labs, such as [the copy-on-write lab](/xv6-labs-virtual-memory#cow-plan), which changes PTEs of a live table and must [handle `copyout()` into a shared page](/xv6-labs-virtual-memory#copyout), and they are favourite interview material.

**A missing TLB flush.** The TLB caches translations, and the hardware need not notice a PTE changed in memory, so a changed mapping must be followed by `sfence.vma` before anything relies on it. Yet none of the functions in this chapter executes `sfence.vma`, and none needs to. They run in the kernel, with the kernel's page table in `satp`, while the process's own table is inactive. A process has one thread, so its table is installed on at most one hart, and only while it runs user code. The way back to user code goes through [`userret`](/xv6-usertrap-and-return#userret) in `kernel/trampoline.S`, which executes `sfence.vma` before and after it writes the user table into `satp`, and [`uservec`](/xv6-trampoline-and-uservec#satp-switch) does the same on the way in. No hart can therefore keep a stale translation of a page that `uvmalloc()` or `vmfault()` added or `uvmdealloc()` removed. A kernel that changed the table of a running multi-threaded process would have to flush the TLB of every hart that runs it; [the RISC-V course](/riscv-satp-tlb-and-page-faults#sfence-forms) covers the forms of `sfence.vma` such a kernel uses.

**A PTE without V.** A PTE with the right address and permissions but without `PTE_V` is invalid, and every access faults. `mappages()` ORs `PTE_V` into every entry it writes, so callers pass only R, W, X and U.

**Mapping an address twice.** If a mapped address is mapped again, the old physical page is lost and the process silently sees a different page. `mappages()` refuses: it panics with "mappages: remap" when the PTE is already valid. A caller can trigger it by passing `uvmalloc()` an `oldsz` smaller than the real size, so that the loop starts on a page that is already mapped.

**Freeing in the wrong order or not at all.** `exec` frees the old image only after the new one is complete and installed. Freeing it earlier would leave nothing to return to if loading failed, and forgetting it would leak every page of the old image on each `exec`. `freewalk()` catches the related mistake of a size that does not cover every mapping: a leaf left above `sz` reaches it, and it panics instead of leaking the page.

<Quiz id="q8" />

> [!DEEPER] Going deeper
> **What a failed growth leaves behind.** When `uvmalloc()` fails, `uvmdealloc()` gives back the pages it mapped, but any leaf or middle table that `walk()` created during the attempt stays in the tree, empty, until `freewalk()` runs at exit. A process that asks `sbrk` for more memory than the machine has (xv6 uses 128 MiB of RAM) maps pages until `kalloc()` fails and then gives them back, keeping about one leaf table for every 512 pages it mapped. The next growth reuses those tables, so nothing leaks for good, but free-page counts taken before and after the failed call differ by that amount.
>
> **A shrink that does nothing.** In `growproc()`, `sz + n` adds a negative `int` to a `uint64`. When `-n` is larger than the size, the sum wraps around to a huge number, `uvmdealloc()` sees a "new size" above the old one and returns the old size, and `sbrk` reports success without shrinking anything.
>
> **The book's tree.** In the older xv6 that the RISC-V book describes, `vmfault(pagetable, va, read)` found the process with `myproc()` and compared `va` with its `p->sz`. Passing the size in, as the pinned code does, lets `copyin()`, `copyout()` and `copyinstr()` fault pages in for any page table they are given.

## Lab: watching lazy pages arrive {#lab}

This lab runs on your checkout of xv6. It needs the `freemem` system call and the `lazy` program from the [vmfault section](#vmfault).

**Read.** [`vmfault()`](xv6:kernel/vm.c#vmfault) and [the page-fault branch](xv6:kernel/trap.c#L71) of `usertrap()`. The site's concept page on [demand paging](xv6:concept/demand-paging) collects them. Predict how many times `vmfault()` will allocate a page while `lazy` runs, and at which addresses relative to each other.

**Run.** Apply the `freemem` patch, save the program as `user/lazy.c`, add `$U/_lazy` to `UPROGS` in the Makefile, build and boot with `make qemu CPUS=1`, and run `lazy`.

**Observe.** You should see the four lines of the run above.

**Change.** Make `vmfault()` report every page it creates:

```diff id="lab-diff"
--- a/kernel/vm.c
+++ b/kernel/vm.c
@@ -474,6 +474,7 @@
     kfree((void *)mem);
     return 0;
   }
+  printk("vmfault: new page at 0x%lx\n", va);
   return mem;
 }
 
```

**Check.** Rebuild, boot and run `lazy` again.

> [!REALRUN] On a real machine
> The patched kernel under QEMU with one hart:
>
> ```text id="lab-out"
> $ lazy
> sbrk(1 MiB) used 256 pages
> sbrklazy(1 MiB) used 0 pages
> vmfault: new page at 0x104000
> vmfault: new page at 0x105000
> vmfault: new page at 0x106000
> touching 3 of them used 3 pages
> fork now copies 259 more pages
> ```
>
> Your addresses may differ, since they depend on how large the compiler made `lazy`.

There are three new pages, 4096 bytes apart, and the first is the address that `sbrklazy()` returned. Nothing else in the run faulted a page in: `fork` copied the three touched pages and skipped the rest, and the shell and `init` use only eager memory. Press `Ctrl-a x` to leave QEMU.

Then change the program once more. Touch `p[300 * PAGE]` as well and predict the outcome before you run it; then move that touch to `p[200 * PAGE]` and predict again. For a harder variation, the growstack lab on the xv6 site uses the same fault path to let the stack grow on demand, and [the virtual memory labs](/xv6-labs-virtual-memory#lazy-stack) build that extension step by step.

> [!SOLUTION] Show solution
>
> 1. In the run above `sbrklazy()` returned $p = \texttt{0x104000}$, and the break moved 1 MiB higher, so the new `p->sz` is $\texttt{0x104000} + \texttt{0x100000} = \texttt{0x204000}$.
> 2. The first touch lands at $\texttt{0x104000} + 300 \cdot 4096 = \texttt{0x230000}$, which is above the new `p->sz`. `vmfault()` refuses it, and `usertrap()` prints its message and kills the process.
> 3. The second touch lands at $\texttt{0x104000} + 200 \cdot 4096 = \texttt{0x1cc000}$. That is below the break, so `vmfault()` maps a zeroed page, and it is also below 2 MiB, inside the leaf table that already exists, so no page-table page is added. The touch costs one more page, and `fork` copies one more page as well.

[The next chapter](/xv6-copyin-and-copyout) follows the same faults when they happen inside a system call.
