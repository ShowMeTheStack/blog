---
title: "The Physical Page Allocator: kinit, kfree and kalloc"
slug: "xv6-kalloc"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 hands out physical memory one 4096-byte page at a time: a free list stored inside the free pages, kinit() filling it from the end of the kernel to PHYSTOP, kfree() with its checks and junk fill, kalloc(), what a double free does, and the one spinlock that keeps two harts from taking the same page."
tags: [xv6, risc-v, kalloc, physical-memory, free-list, spinlock, kernel]
series: "xv6"
series_order: 5
teaches: [xv6-free-list-in-pages, xv6-kinit-freerange, xv6-kfree-checks-junk, xv6-kalloc-pop, xv6-kmem-lock, xv6-single-page-size]
mentions: [frame-table, buddy-system, slab-allocator, spinlock, race-condition, qemu-virt-memory-map]
prerequisites: [xv6-main-and-the-other-harts, memory-mapped-files-and-kernel-memory, paging-and-the-tlb]
merged_from: []
---

Before xv6 can build a page table, create a process or open a pipe, it needs physical memory that it can hand out and take back. Right after the console works, hart 0's `main()` calls `kinit()`, which sets up the physical page allocator in [kalloc.c](xv6:kernel/kalloc.c). The whole file is 82 lines long. It hands out memory only in pages of 4096 bytes, keeps the free pages on a linked list that is stored inside the free pages themselves, and protects that list with one spinlock. This chapter reads every line of it, follows the list through a few calls, breaks it with a double free on a real boot, and explains why such a small design is enough for xv6.

**Prerequisites:** [xv6 Boot II](/xv6-main-and-the-other-harts#hart0) for where `kinit()` sits in `main()`, [the linker script](/riscv-assembly-to-executable#linker-script) for how a symbol gets its address, [spinlocks](/mutexes#spinlocks) for what a lock guarantees, and [the frame table](/paging-and-the-tlb#frame-table) for the usual way an operating system tracks physical pages.

## Who needs a page {#consumers}

A kernel creates objects at run time whose number it cannot know in advance: a page table for each new process, the pages a program grows into, a buffer for each pipe. Each needs physical memory that no one else is using, and each must give it back when it is done. Fixed addresses chosen by hand stop working at the second process, because two processes would then share one page table. The allocator keeps track of which pages are free and gives each one to exactly one owner at a time.

The rest of the kernel sees three functions, declared in `kernel/defs.h`:

```c id="defs-up"
// kalloc.c
void*           kalloc(void);
void            kfree(void *);
void            kinit(void);
```

Source: [`kernel/defs.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/defs.h#L59-L62).

`kalloc()` returns the address of one free page of 4096 bytes, or 0 when none is left. `kfree()` takes a page back. Neither function has a size argument, because every request is for exactly one page. That single size is the central design decision of the allocator: since any free page can satisfy any request, it never splits, merges or searches anything.

The address `kalloc()` returns is a physical address, and the kernel uses it directly as a pointer. That works because `kinit()` runs before paging is turned on, and afterwards [the kernel page table](/xv6-kernel-page-table#kvmmake) maps all of RAM at virtual addresses equal to the physical ones.

A search of the source for `kalloc()` finds every user of the allocator:

| What needs a page | Where it is allocated | How many |
|---|---|---|
| page-table pages, kernel and user | `kvmmake()`, `walk()`, `uvmcreate()` | one per page-table page |
| kernel stacks | `proc_mapstacks()`, at boot | 64, one per process slot |
| a process's trapframe | `allocproc()` | one per process |
| user memory | `uvmalloc()`, `uvmcopy()`, `vmfault()` | one per user page |
| a pipe | `pipealloc()` | one per pipe |
| the arguments of `exec` | `sys_exec()` | one per argument, freed on return |
| the virtio disk's rings | `virtio_disk_init()` | 3, at boot |

Everything else the kernel keeps lives in fixed-size arrays compiled into its data: the process table with its 64 entries, the open-file table, the inode table and the buffer cache, whose `NBUF` buffers each hold one 1024-byte disk block. None of those come from `kalloc()`.

## A free list stored in the free pages {#free-list}

The allocator has to remember which pages are free. The obvious solution keeps a separate table, for example one bit per page. xv6 uses the free pages themselves instead. A free page holds no data that anyone needs, so its first 8 bytes can hold a pointer to the next free page:

```c id="state-up"
extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;
```

Source: [`kernel/kalloc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kalloc.c#L14-L24).

A `struct run` is nothing more than that one pointer, 8 bytes on a 64-bit machine. To put a page on the list, the allocator casts the page's address to `struct run *` and writes the link into the page. The global `kmem` is the allocator's entire state: a lock and the head of the list. Because `kmem` lives in the kernel's `.bss`, it starts as zeros, so the lock is free and the list is empty until `kinit()` fills it.

![Left, the box kmem.freelist. An arrow leads to a page drawn as a wide rectangle labelled PHYSTOP minus 1 page; its first cell is the 8-byte next field and the rest of the page is shaded as junk, 0x01 bytes. Its next field points to the page PHYSTOP minus 2 pages, which points to PHYSTOP minus 3 pages, and a dashed arrow past many more pages leads to the last page, PGROUNDUP(end), whose next field holds 0. Notes say that each page is 4096 bytes, that next is its first 8 bytes, and that after kinit the list runs from the top of RAM down.](figures/freelist.svg)

*Figure 1. The free list after `kinit()`. Each free page stores the link to the next one in its first 8 bytes.*

This design costs no memory beyond `kmem`, and the two operations the allocator needs, taking the head and pushing a new head, are a couple of pointer moves each. Its price is that nothing records which pages are in use. Once a page is handed out, its new owner overwrites the link, and the allocator forgets the page entirely. To answer the question "is page X free?" the kernel would have to walk the list, which takes time proportional to the number of free pages. A bitmap with one bit for each of the 32768 pages in xv6's 128 MiB would answer in constant time and cost $32768 / 8 = 4096$ bytes, exactly one page. xv6 never asks that question, so it does without the bitmap.

<Quiz id="q1" />

## kinit(): from end to PHYSTOP {#kinit}

`kinit()` gives the allocator every page of RAM that the kernel image does not occupy:

```c id="kinit-up"
void
kinit()
{
  initlock(&kmem.lock, "kmem");
  freerange(end, (void *)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char *)PGROUNDUP((uint64)pa_start);
  for (; p + PGSIZE <= (char *)pa_end; p += PGSIZE)
    kfree(p);
}
```

Source: [`kernel/kalloc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kalloc.c#L26-L40).

**The bottom of the range.** QEMU loads the kernel at 0x80000000, the address the kernel calls `KERNBASE` and the start of RAM on [QEMU's virt machine](/riscv-assembly-to-executable#virt-map). The kernel's linker script places text, read-only data, data and `.bss` upward from there, and [its last line](xv6:kernel/kernel.ld#L44), `PROVIDE(end = .);`, defines `end` as the first address after `.bss`. The C code declares the symbol as `extern char end[]`, an array of unknown size, so that the name `end` stands for the address itself. There is no variable stored at that address.

**The top of the range** is fixed in `kernel/memlayout.h`:

```c id="phystop-up"
#define KERNBASE 0x80000000L
#define PHYSTOP  (KERNBASE + 128 * 1024 * 1024)
```

Source: [`kernel/memlayout.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/memlayout.h#L43-L44).

That makes `PHYSTOP` equal to 0x88000000, the first byte after the 128 MiB of RAM that the Makefile asks QEMU for with [`-m 128M`](xv6:Makefile#L177). xv6 does not ask the machine how much memory it has; it assumes this amount.

![A vertical strip of physical memory with low addresses at the top; the heights do not follow the sizes. At 0x80000000, KERNBASE, the kernel text starts, with the trampoline page at its end, up to etext; then read-only data, data and bss up to end. A short dashed gap from end to PGROUNDUP(end) is labelled unused. From there to 0x88000000, PHYSTOP, the strip is divided into page cells labelled free pages, handed to kfree() by kinit(). An arrow on the right spans 128 MiB from KERNBASE to PHYSTOP.](figures/physmem.svg)

*Figure 2. Physical memory as xv6 uses it. Everything between the rounded-up `end` and `PHYSTOP` becomes free pages.*

**Rounding up.** The linker script does not align `end` to a page boundary, so `freerange()` rounds it up with a macro from `kernel/riscv.h`:

```c id="pground-up"
#define PGSIZE  4096 // bytes per page
#define PGSHIFT 12   // bits of offset within a page

#define PGROUNDUP(sz)  (((sz) + PGSIZE - 1) & ~(PGSIZE - 1))
#define PGROUNDDOWN(a) (((a)) & ~(PGSIZE - 1))
```

Source: [`kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L389-L393).

Adding 4095 and then clearing the low 12 bits moves an address that is not a multiple of 4096 up to the next multiple, and leaves a multiple alone. Suppose the kernel ended at `KERNBASE + 0x27a30`. Adding 0xfff gives `KERNBASE + 0x28a2f`, and clearing the low 12 bits gives `KERNBASE + 0x28000`. The $\texttt{0x28000} - \texttt{0x27a30} = \texttt{0x5d0} = 1488$ bytes between `end` and that boundary are too few for a page and are never used.

The loop then frees one page at a time. Its condition, `p + PGSIZE <= pa_end`, admits a page only if all of it lies below `pa_end`. `PHYSTOP` is a multiple of 4096, so the last page freed starts at `PHYSTOP - 4096`.

**How many pages.** The count is the length of the range divided by the page size:

$$
N = \frac{\texttt{PHYSTOP} - \texttt{PGROUNDUP(end)}}{4096}
$$

With the kernel ending at `KERNBASE + 0x28000`, a kernel of 160 KiB, the 128 MiB of RAM hold $128 \cdot 1024 / 4 = 32768$ pages, the kernel covers $160 / 4 = 40$ of them, and $N = 32768 - 40 = 32728$.

**Which page comes out first.** `freerange()` walks upward, and each `kfree()` puts its page at the head of the list. The page freed last, the highest one at `PHYSTOP - 4096`, therefore ends up at the head, and the list runs downward from there, as Figure 1 shows. The first `kalloc()` of the boot is the root of the kernel page table, which `kvmmake()` asks for, and it gets `PHYSTOP - 4096`. Shifted right by 12, that address is page number 0x87fff, the number that `kvminithart()` writes into `satp` when [paging is turned on](/xv6-main-and-the-other-harts#paging-on).

> [!REALRUN] On a real machine
> A patched `kinit()` walks the new list once and prints where `end` is, how many pages it counted and where the head is. Built with riscv64-unknown-elf-gcc and booted with one hart, the start of the console reads:
>
> ```text id="count-out"
> xv6 kernel is booting
>
> kinit: end 0x80020be0, 32735 free pages, head 0x87fff000
> init: starting sh
> ```
>
> This kernel ends at 0x80020be0, which rounds up to 0x80021000, so the image covers 33 pages, 132 KiB, and $32768 - 33 = 32735$ pages are free, the number the loop counted. The head is 0x87fff000, which is `PHYSTOP - 4096`, the page that the root page table will get. The value of `end`, and with it the count, changes with the compiler and its version, because they decide how large the kernel image is.
>
> <details><summary>Full patch</summary>
>
> ```diff id="count-diff"
> --- a/kernel/kalloc.c
> +++ b/kernel/kalloc.c
> @@ -28,6 +28,12 @@
>  {
>    initlock(&kmem.lock, "kmem");
>    freerange(end, (void *)PHYSTOP);
> +
> +  uint64 n = 0;
> +  for (struct run *r = kmem.freelist; r; r = r->next)
> +    n++;
> +  printk("kinit: end 0x%lx, %ld free pages, head 0x%lx\n", (uint64)end, n,
> +         (uint64)kmem.freelist);
>  }
>  
>  void
> ```
>
> </details>

<Quiz id="q2" />

## kfree(): check, fill, push {#kfree}

`kfree()` puts one page back on the list, and `freerange()` uses it to build the list in the first place:

```c id="kfree-up"
void
kfree(void *pa)
{
  struct run *r;

  if (((uint64)pa % PGSIZE) != 0 || (char *)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run *)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}
```

Full function: [`kfree()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kalloc.c#L46-L63).

**Three checks.** The `if` statement panics on any of three mistakes.

1. The address is not a multiple of 4096. Every page that `kalloc()` returns is aligned, and the page-table code relies on that when it turns a physical address into a page number. A misaligned address on the list would later come out of `kalloc()` and be mapped wrongly.
2. The address lies below `end`. That memory holds the kernel's own code and data, and putting it on the list would let the next owner overwrite kernel instructions or global variables.
3. The address is `PHYSTOP` or above. xv6 manages no RAM there.

These are the only mistakes `kfree()` catches. It cannot notice a page that is already on the list, a page that is still mapped in some page table, or an aligned address in RAM that `kalloc()` never handed out, because the allocator keeps no record of any of those facts.

**The junk fill.** Before the page goes on the list, `memset()` writes the byte 1 into all 4096 bytes. Code that keeps using a page after freeing it, through a dangling pointer, now reads junk in place of the old contents, which would still look plausible. A pointer read from the page is 0x0101010101010101, which is not even a legal Sv39 virtual address, because [bits 63 to 39 must all equal bit 38](/riscv-sv39-page-tables#va-split), so following it causes a page fault at once. A counter or a length read from the page is a huge number. Either way the bug shows itself soon and close to its cause.

The fill byte is deliberately not 0. Zeroed memory looks like valid data to much of the kernel: a page-table entry of 0 simply means "not mapped", a null pointer is a value that code checks for and handles, and a count of 0 is an ordinary count. A use after free that read zeros could therefore run for a long time without anyone noticing. The fill is a debugging aid only. The allocator would work the same with any fill byte, or none.

**The push.** The last four lines insert the page at the head: the page's link is pointed at the current head, and then the page becomes the head. Only these two statements read and write `kmem.freelist`, so only they run under the lock. The fill runs before `acquire()`, because no other hart may touch a page that its owner is in the middle of freeing. xv6's `memset()` is a plain loop over the 4096 bytes, which takes far longer than two stores, and doing it outside the lock keeps other harts from waiting for it.

> [!WARNING]
> Remove every mapping of a page before freeing it, because `kfree()` cannot look at page tables. A page freed while still mapped goes to its next owner while the old mapping still reaches it, and two unrelated parts of the system then write the same memory. xv6's own [uvmunmap()](xv6:kernel/vm.c#uvmunmap) frees each page and clears its page-table entry in the same loop.

<Quiz id="q3" />

## kalloc(): pop, then fill {#kalloc}

`kalloc()` is the mirror image of `kfree()`:

```c id="kalloc-up"
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if (r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if (r)
    memset((char *)r, 5, PGSIZE); // fill with junk
  return (void *)r;
}
```

Full function: [`kalloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kalloc.c#L68-L82).

Under the lock, it takes the head and advances the head to the next page. If the list is empty, `r` is 0, the `if` skips the advance, and the function returns 0 without touching memory. Once the lock is released, the page belongs to the caller alone, so the fill with the byte 5 again runs outside the lock. The site's annotated [kalloc()](xv6:kernel/kalloc.c#kalloc) shows the same lines with notes on each.

The two fill bytes differ on purpose. In a memory dump or a debugger, a page full of 0x01 bytes is a freed page that someone is still reading, and a page full of 0x05 bytes is an allocated page that its owner never initialised. Neither pattern is zero, so a caller that needs zeros must write them itself: `walk()` clears each new page-table page ([this line](xv6:kernel/vm.c#L111)), and `uvmalloc()` and `vmfault()` clear each new user page before mapping it, so that a process never sees the old contents of another's memory.

Callers also have to check for 0. The return value travels up until someone can report the failure.

- [`uvmalloc()`](/xv6-user-address-space#uvmalloc) frees the pages it had already allocated and returns 0, `growproc()` returns -1, and the `sbrk()` call that asked for the memory fails with -1 while the kernel keeps running.
- [`vmfault()`](/xv6-user-address-space#vmfault) returns 0, and `usertrap()` then kills the process whose lazily allocated page could not be filled.
- At boot there is no one to report to, so `proc_mapstacks()` panics with the message `kalloc` and `virtio_disk_init()` with `virtio disk kalloc`.

<Quiz id="q4" />

### Tracing a few calls {#trace}

Take a list of four free pages, A to D, where A has the lowest address. `freerange()` freed them in the order A, B, C, D, so D is at the head. Three calls to `kalloc()` return D, C and B in that order and leave only A. When the kernel then frees C, C goes to the head, in front of A, and the next `kalloc()` returns C again.

![Three rows. Top, after kinit: freelist points to D, then C, B, A and 0. Middle, after three kalloc calls: freelist points to A and then 0, while D, C and B stand apart in dashed boxes labelled in use. Bottom, after kfree(C): freelist points to C, then A, then 0, with D and B still in use.](figures/trace.svg)

*Figure 3. The list after `kinit()`, after three `kalloc()` calls and after `kfree(C)`.*

The list behaves as a stack: the page freed last is handed out first. It is not sorted by address, and nothing in xv6 needs it to be. Reusing the most recently freed page has a small side benefit, because `memset()` has just written that page and it is likely to be in the cache.

**Problem.** Continue from the bottom row of Figure 3, where the list is C, then A. The kernel calls `kfree(D)`, `kalloc()`, `kalloc()` and `kfree(B)`. What does each `kalloc()` return, and what is the list at the end?

> [!SOLUTION] Show solution
> 1. `kfree(D)` pushes D, so the list is D, C, A.
> 2. The first `kalloc()` pops the head and returns D. The list is C, A.
> 3. The second `kalloc()` returns C. The list is A.
> 4. `kfree(B)` pushes B, and the list ends as B, A.

<Quiz id="q5" />

## Freeing a page twice {#double-free}

The checks in `kfree()` do not notice when a page is freed a second time, because the page is aligned and in range both times. What happens next follows from the code. Say page P has just been allocated and the list starts at Q.

1. The first `kfree(P)` fills P with ones, sets P's link to Q and makes P the head. The list is P, Q and the rest.
2. The second `kfree(P)` fills P with ones again, which destroys the link to Q. It then sets P's link to the current head, which is P itself, and makes P the head. The list is now P, P, P and so on forever. Q and every page after it can no longer be reached, so all the remaining free memory has leaked.
3. The next `kalloc()` returns P and sets the head to P's link, which is P. Then it fills P with fives.
4. The `kalloc()` after that returns P again, so two owners now hold the same page. The new head is 0x0505050505050505, P's link as the fill left it.
5. The third `kalloc()` loads a link from 0x0505050505050505, which is not a legal address, and the kernel takes a page fault inside the allocator.

![Three stages of the free list. First, after the first kfree(P): freelist points to P, P points to Q, Q to R and more. Second, after the second kfree(P): the link in P curves back to P itself, and Q and R are grey, dashed and labelled unreachable, leaked. Third, after two more kalloc calls that both returned P: freelist holds 0x0505050505050505, the junk that kalloc wrote over the link in P, and a note says that P has two owners and the next kalloc loads a link from that junk address and faults.](figures/doublefree.svg)

*Figure 4. A double free turns the list into a loop on one page, loses the rest of the free memory and hands the page out twice.*

Here the crash comes two calls after the mistake. In a running system the two owners of P can overwrite each other's data for a long time before anything fails, and the failure then shows up far from the second `kfree()`.

> [!REALRUN] On a real machine
> A patched kernel calls a test function right after `trapinithart()` in `main()`, so that a fault reaches `kerneltrap()`. The test allocates a page, frees it twice, allocates twice and then once more. Booted with one hart:
>
> ```text id="dfree-out"
> xv6 kernel is booting
>
> p = 0x87f59000, next free 0x87f58000
> after kfree(p) twice: head 0x87f59000, head->next 0x87f59000
> a = 0x87f59000, b = 0x87f59000, head 0x505050505050505
> scause=0xd sepc=0x... stval=0x505050505050505
> panic: kerneltrap
> ```
>
> The first line shows p and the page behind it; p lies well below the top of RAM because `kvminit()` has already taken pages for the kernel page table and the kernel stacks. After the two frees, the head and its link are both p. The next two allocations return p twice and leave the junk value as the head. The third allocation faults: `kerneltrap()` prints `scause` 0xd, code 13, a load page fault, and in `stval` the address it tried to load from, then panics. `printk()` leaves out leading zeros, so the junk value appears with 15 hex digits.
>
> <details><summary>Full patch</summary>
>
> ```diff id="dfree-diff"
> --- a/kernel/kalloc.c
> +++ b/kernel/kalloc.c
> @@ -80,3 +80,21 @@
>      memset((char *)r, 5, PGSIZE); // fill with junk
>    return (void *)r;
>  }
> +
> +// free one page twice and watch the free list.
> +void
> +kdoublefree(void)
> +{
> +  char *p = kalloc();
> +  printk("p = 0x%lx, next free 0x%lx\n", (uint64)p, (uint64)kmem.freelist);
> +  kfree(p);
> +  kfree(p);
> +  printk("after kfree(p) twice: head 0x%lx, head->next 0x%lx\n",
> +         (uint64)kmem.freelist, (uint64)kmem.freelist->next);
> +  char *a = kalloc();
> +  char *b = kalloc();
> +  printk("a = 0x%lx, b = 0x%lx, head 0x%lx\n", (uint64)a, (uint64)b,
> +         (uint64)kmem.freelist);
> +  kalloc();
> +  printk("not reached\n");
> +}
> --- a/kernel/main.c
> +++ b/kernel/main.c
> @@ -6,6 +6,8 @@
>  
>  volatile static int started = 0;
>  
> +void kdoublefree(void);
> +
>  // start() jumps here in supervisor mode on all CPUs.
>  void
>  main()
> @@ -22,6 +24,7 @@
>      procinit();         // process table
>      trapinit();         // trap vectors
>      trapinithart();     // install kernel trap vector
> +    kdoublefree();
>      plicinit();         // set up interrupt controller
>      plicinithart();     // ask PLIC for device interrupts
>      binit();            // buffer cache
> ```
>
> </details>

Catching a double free needs information that the free list does not have. There are three ways to get it.

- `kfree()` could walk the list and panic if the page is already on it. That costs time proportional to the number of free pages on every call, up to 32728 steps in the example above.
- The kernel could keep one status byte per page in a separate array, 32768 bytes for xv6's RAM, and check that byte in constant time.
- `kfree()` could look for its own junk. A page still on the list holds 0x01 bytes everywhere except its first 8 bytes, which hold the link. Finding the junk pattern at offset 8 therefore means that the page is probably being freed again. The test is cheap, but it catches only a second free that comes before the page has been handed out again, and a page whose owner happened to store that pattern at offset 8 would be reported wrongly. The lab at the end of this chapter adds it.

<Quiz id="q6" />

## The kmem lock {#kmem-lock}

xv6 runs on several harts, three by default, and any of them may call `kalloc()` or `kfree()` at any time, for example when a process on hart 1 forks while a process on hart 2 grows its memory. The list head is shared. `kalloc()` reads the head, reads the link of the first page and writes the head back. That is a [read-modify-write](/synchronization#read-modify-write), and without the lock two harts can interleave its steps.

![Two lanes, hart 0 on the left and hart 1 on the right, with time running downward in six numbered steps and the free list shown after each step. Step 1, hart 0 loads the head, A. Step 2, hart 1 loads the head, also A. Step 3, hart 0 loads A's link, B. Step 4, hart 0 stores B as the head; the list is B, C. Step 5, hart 1 loads A's link, B. Step 6, hart 1 stores B as the head; the list is still B, C. At the bottom, both harts return A.](figures/race.svg)

*Figure 5. Two `kalloc()` calls without the lock on the list A, B, C. Both harts read the head before either writes it, and both return page A.*

The list looks healthy afterwards: it starts at B, and B really is free. The damage is that page A now has two owners. Hart 0 might build a page table in it while hart 1 fills it with a user's data. When both owners eventually free A, the page is freed twice, with the results of [the previous section](#double-free).

Two `kfree()` calls without the lock fail differently. Both harts read the same head H, both point their own page's link at H, and both store their page as the new head. The second store wins, so the list keeps one of the two pages and loses the other for good. The leak costs only one page, and nothing ever reports it.

The window is a few instructions wide, so the race is rare in any single call. A kernel makes many thousands of allocations, though, and a rare interleaving then happens sooner or later, usually under load and in a way that is hard to reproduce. A kernel without the lock can therefore boot and pass simple tests while still being wrong.

The lock makes each read-modify-write indivisible: once a hart holds `kmem.lock`, no other hart can read or change the head until it is released. `acquire()` also turns off interrupts on its own hart while the lock is held, for reasons that [the spinlock chapter](/xv6-spinlocks#why-interrupts-off) explains. The lock protects only the pointer moves. Each fill works on a page that one hart owns, so the fills stay outside.

**What one lock costs.** Every allocation and every free on every hart passes through the same lock, so harts that need pages at the same moment wait in line. With three harts and critical sections of a few instructions, that costs xv6 little. On a machine with dozens of cores that allocate constantly, the lock would become a bottleneck. The usual fix gives each hart its own free list with its own lock. A hart allocates from its own list and frees to it, and only when its list runs empty does it take pages from another hart's list. A hart that keeps its own lock while it takes another hart's lock holds two locks at once, and then every hart must take them in the same order, for example the lower-numbered list first, to avoid deadlock. Releasing its own lock before it steals avoids the problem. The site's page on [the free list](xv6:concept/frame-table) leads to a lab that builds exactly this.

<Quiz id="q7" />

## Why one list of pages is enough {#simplicity}

xv6's allocator has no size classes, no way to allocate several adjacent pages, no record of which pages are in use, and one lock for everything. Four properties of xv6 make that enough.

1. **One size.** Page-table pages, kernel stacks, trapframes and user memory all come in pages, and the virtio disk's three rings take a page each. Since every free page can satisfy every request, any page will do and the list never needs searching.
2. **No external fragmentation.** Free memory can never be broken into pieces too small to use, because every piece is exactly the size that every request wants.
3. **Small scale.** At most 64 processes on three harts with 128 MiB of RAM keep the lock quiet, and only the head of the list is ever touched, however long the list is.
4. **Short code.** The allocator fits on one screen, and a reader can follow every path through it.

The cost shows up elsewhere. A pipe's buffer is 512 bytes, yet each pipe takes a whole page. Small, numerous objects such as processes and open files would each waste most of a page if they came from this allocator, which is why xv6 keeps them in fixed arrays with fixed limits. Nothing could hand out 2 MiB of contiguous memory, 512 adjacent pages, for a large page or a device that needs a long buffer.

A general-purpose kernel needs all of these. Linux hands out physical memory with a [buddy allocator](/memory-mapped-files-and-kernel-memory#buddy), which serves blocks of $2^k$ adjacent pages and merges a freed block with its neighbour whenever both are free. Small kernel objects come from a [slab allocator](/memory-mapped-files-and-kernel-memory#slab), which carves pages into equal slots for one kind of object. Per-CPU page lists keep most allocations off any shared lock, and on machines with several memory nodes the kernel prefers pages close to the requesting CPU. Each of these mechanisms answers a need that xv6 does not have. The site's [tour of the physical page allocator](https://xv6.jyotiprakash.org/tours/27-physical-page-allocator.html) walks through xv6's version step by step.

<Quiz id="q8" />

> [!DEEPER] Going deeper
> **A frame table.** Most kernels keep a frame table, one record per physical page, holding whether the page is free, how many mappings share it and who owns it. xv6's free list is the minimal alternative, which stores nothing about pages in use. [Copy-on-write fork](/xv6-labs-virtual-memory#refcounts), a classic exercise for xv6, needs exactly what the list lacks: a reference count per page, kept in an array indexed by (pa − `KERNBASE`) / 4096.
>
> **Poison values elsewhere.** Filling freed memory with a pattern is an old and widespread idea. Linux's slab debugging fills a freed object with the byte 0x6b and marks its last byte with 0xa5, so a use after free shows up in a dump as a run of `k` characters. Linux does this only when such debugging options are turned on, because writing every freed object costs time. xv6 always does it.

## Lab: catch the double free {#lab}

This lab adds the cheap junk test from [the double-free section](#double-free) to `kfree()` and checks that it fires.

**Read.** Open [kfree()](xv6:kernel/kalloc.c#kfree) and find [the range check](xv6:kernel/kalloc.c#L51) and [the fill](xv6:kernel/kalloc.c#L55). The new test has to sit between them: after the address is known to be a page of RAM, and before the fill destroys the evidence.

**Run.** Apply the double-free patch from the box above to your checkout and boot with one hart, `make CPUS=1 qemu`.

**Observe.** The boot stops in `kerneltrap()` two allocations after the mistake, as the box shows. Nothing reported the second `kfree()` itself.

**Change.** Add the test to `kfree()`:

```diff id="detect-diff"
--- a/kernel/kalloc.c
+++ b/kernel/kalloc.c
@@ -51,6 +51,10 @@
   if (((uint64)pa % PGSIZE) != 0 || (char *)pa < end || (uint64)pa >= PHYSTOP)
     panic("kfree");
 
+  // A page still on the free list has junk at offset 8.
+  if (*(uint64 *)((char *)pa + 8) == 0x0101010101010101ULL)
+    panic("kfree: double free");
+
   // Fill with junk to catch dangling refs.
   memset(pa, 1, PGSIZE);
 
```

**Check.** Boot again. The kernel now stops at the second `kfree()` itself, before the list is damaged (addresses shortened):

```text id="detect-out"
p = 0x..., next free 0x...
panic: kfree: double free
```

Then remove the call to the test from `main()`, keep the new check, and run `forktest`, which forks as many processes as the process table allows and lets them all exit, so that many pages go back through `kfree()`:

```text id="detect-fork-out"
$ forktest
fork test
fork test OK
```

No page was reported as freed twice. To finish, explain why the check does not panic during `kinit()`, when `freerange()` frees pages that have never been used, and name a page that the check would report wrongly.

> [!SOLUTION] Show solution
> 1. During `kinit()`, `freerange()` frees pages that nothing has written since the machine started. QEMU starts RAM as zeros, so offset 8 of each page holds 0 and the test does not match. Each `kfree()` fills only its own page, so the next page up is still zero when its turn comes. The one other thing QEMU places in that range, a small description of the hardware near the top of RAM, does not contain the pattern either, which is why the boot in the Check step passed through `kinit()` with the test in place.
> 2. A page whose owner stored the bytes 0x01 at offsets 8 to 15 is reported wrongly. One example is a user page in which a program called `memset(buf, 1, 4096)`. When the process exits and `uvmunmap()` frees that page, `kfree()` sees the pattern and panics with `kfree: double free`, even though the page was freed only once.

Two further changes make good exercises. Keep a counter of free pages in `kmem`, raised in `kfree()` and lowered in `kalloc()` under the lock, so that the amount of free memory is known without walking the list; print it before and after a `fork()` to see what a child costs. Then record, for every allocated page, the return address of the code that asked for it, taken with `__builtin_return_address(0)` and stored in an array indexed by page number, and clear the entry in `kfree()`. Listing the entries that remain set after the system has been idle for a while shows any page that was allocated and never freed, together with the code that allocated it.

The pages handed out here have one more customer that this chapter only named: [the kernel page table](/xv6-kernel-page-table#kvmmake), whose root is the very first page `kalloc()` returns.
