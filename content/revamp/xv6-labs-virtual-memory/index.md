---
title: "xv6 Labs II: Lazy Allocation, Extended, and Copy-on-Write fork"
slug: "xv6-labs-virtual-memory"
date: "2026-12-22"
updated: "2026-12-22"
description: "Two virtual-memory labs on xv6: studying the lazy sbrk that ships with the kernel and extending it to a stack that fills in on first touch, then turning fork into copy-on-write with a PTE bit, per-page reference counts, a store-fault handler and a copyout() that knows about shared pages."
tags: [xv6, risc-v, virtual-memory, copy-on-write, lazy-allocation, page-faults, fork, lab, kernel]
series: "xv6"
series_order: 37
teaches: [xv6-lab-lazy-study, xv6-lab-lazy-stack-growth, xv6-lab-cow-fork, xv6-lab-page-refcounts]
mentions: [copy-on-write, demand-paging, page-fault-handling-steps, vfork]
prerequisites: [xv6-labs-system-calls-and-scheduling, xv6-user-address-space, xv6-copyin-and-copyout, demand-paging-and-copy-on-write]
merged_from: []
---

Both labs in this chapter rest on one mechanism. A user instruction touches a page in a way the page table does not allow, the hardware raises a page fault, and the kernel decides that the access was legitimate after all. It changes the page table and runs the same instruction again, and the program never notices. The operating systems series explains the two classic uses of this idea, [demand paging](/demand-paging-and-copy-on-write#demand-paging) and [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write), in general terms, together with the [steps of a page fault](/demand-paging-and-copy-on-write#page-fault-steps). Here you build them in xv6.

The first lab starts from code that already exists. xv6 grows the heap lazily when a program asks for it, so the lab is to read that code until you can explain every check, and then extend it to a second region, the user stack. The second lab is new code: a `fork` that shares the parent's pages with the child instead of copying them, and copies a page only when one of the two processes writes to it.

**Prerequisites:** [A user address space](/xv6-user-address-space) for `uvmcopy()`, lazy `sbrk` and `vmfault()`, [copyin and copyout](/xv6-copyin-and-copyout) for how the kernel writes user memory, [the physical page allocator](/xv6-kalloc) for `kalloc()` and `kfree()`, [Sv39 page tables](/riscv-sv39-page-tables#pte) for the bits of a page-table entry, and [the first labs](/xv6-labs-system-calls-and-scheduling) for the way these labs are set up and tested.

## The starting point {#starting-point}

Every change in this chapter is a patch against upstream xv6 at the series commit. The runs also use the `freemem` system call from the [lazy allocation section](/xv6-user-address-space#vmfault) of the user address space chapter. It returns the number of pages on the kernel's free list, so a program that calls it before and after an action learns how many physical pages that action cost. Every run boots with one hart, `make qemu CPUS=1`, so no second hart runs a process at the same moment; the copy-on-write test uses pipes to fix the order in which parent and child do their work.

Three pieces of upstream code matter for both labs:

- `sys_sbrk()` has a lazy path that adds to `p->sz` and maps nothing.
- `usertrap()` sends load and store page faults to `vmfault()`, which maps a fresh zeroed page if the address lies below `p->sz` and has no PTE yet.
- `uvmcopy()`, called by `fork`, allocates a page for the child and copies every mapped page of the parent.

The first two make the heap lazy. The third is what copy-on-write replaces.

## Part A: how the shipped lazy sbrk works {#lazy-sbrk}

The user address space chapter read this path once, in [the first touch](/xv6-user-address-space#vmfault). The lab asks you to study it first and to explain it exactly. Here is the branch of `usertrap()` that gives page faults their chance:

```c id="usertrap-fault-up"
  } else if ((r_scause() == 15 || r_scause() == 13) &&
             vmfault(p->pagetable, p->sz, r_stval(),
                     (r_scause() == 13) ? 1 : 0) != 0) {
    // page fault on lazily-allocated page
```

These are [lines 71-74 of `kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L71-L74), inside [`usertrap()`](xv6:kernel/trap.c#usertrap).

Cause 13 is a load page fault and cause 15 a store page fault; `stval` holds the faulting address. The last argument, `read`, is 1 for a load and 0 for a store. If `vmfault()` returns 0, `usertrap()` prints a message and kills the process. An instruction page fault, cause 12, never reaches `vmfault()` at all. The function itself is short:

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

It never looks at `read`; the copy-on-write lab will. Figure 1 shows its four callers and its three ways of saying no.

![Four boxes at the top: usertrap() for scause 13 or 15, copyin() with read 1, copyinstr() with read 1 and copyout() with read 0, all calling vmfault(pagetable, psz, va, read). Below, three questions in a column: va at or above psz, page already mapped, kalloc() fails. Each yes leads right to return 0, labelled never promised, permission broken and out of memory. The last no leads to a green box: zero a new page, map it R W U, return its physical address.](figures/vmfault-callers.svg)

*Figure 1. Who calls vmfault(), and the order of its checks.*

A good written explanation of the shipped code answers four questions.

1. **What does `vmfault()` refuse?** An address at or above `psz`, which the process was never promised, and an address whose page is already mapped. A fault on a mapped page means the access broke the page's permissions: a store into read-only text, or any access to the stack's guard page, which has no `PTE_U`. Filling in a page there would be wrong.
2. **Why does the faulting instruction run again?** `usertrap()` saved `sepc` on entry and adds 4 only for a system call. For a fault the saved `epc` still points at the load or store, so the return to user space repeats it, and this time the PTE exists.
3. **Why must `uvmunmap()` and `uvmcopy()` skip missing PTEs?** A lazily grown region has holes, pages below `p->sz` that were never touched. Both functions walk every page below the size and [`continue`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L203-L206) past a hole instead of panicking.
4. **What if a system call is the first to touch a lazy page?** The kernel reads and writes user memory with `copyin()` and `copyout()`, which translate addresses in software, so no page fault happens. They call `vmfault()` themselves when [`walkaddr()`](xv6:kernel/vm.c#walkaddr) finds no mapping.

The fourth answer is the one students most often miss. Any mechanism that defers work to a page fault has to handle the kernel's own accesses as well, because the kernel never takes that fault. The same issue returns in the copy-on-write lab.

The lab also allows a harder route: switch the lazy path off and build it again yourself. That means making `sys_sbrk()` always allocate eagerly, deleting the page-fault branch of `usertrap()` and the `vmfault()` calls in the three copy functions, checking that a lazy program now dies, and then putting each piece back while explaining why it is needed.

> [!DEEPER] Going deeper
> **Why the skips matter.** Releases of xv6 from before lazy `sbrk` was added panicked on a missing PTE in both places, with "uvmunmap: not mapped" and "uvmcopy: page not present". That was correct while every page below `p->sz` was mapped, and it is the first thing a from-scratch lazy allocator has to change. The site's tour of [sbrk and page faults](https://xv6.jyotiprakash.org/tours/26-sbrk-and-page-faults.html) follows the shipped path line by line, and [demand paging](xv6:concept/demand-paging) collects the xv6 lines that implement the idea.

<Quiz id="q1" />

## Extending it: a stack that fills in on first touch {#lazy-stack}

The lab suggests two extensions. The first is lazy growth of the user stack. In stock xv6 the stack is a single page, `USERSTACK` is 1 in `kernel/param.h`, and a recursion that needs more than 4096 bytes runs into the [guard page](/xv6-user-address-space#guard) and is killed.

A stack that grows downward on demand, the way Linux grows it, does not fit xv6's layout. Directly below the stack sit the guard page and the program's data, and directly above it the heap begins. So the extension reserves room instead. `exec` sets aside `USERSTACK` pages for the stack, maps only the guard page below them, and leaves the stack pages without PTEs. The process size `p->sz` ends above the reserved pages, so each stack page is an unmapped page below `p->sz`, which is exactly what `vmfault()` already fills in. The fault handler needs no change.

The change is in `kexec()`. The upstream code allocates `USERSTACK + 1` pages with `uvmalloc()` and then clears `PTE_U` on the lowest one. The lab version allocates only the guard page:

```diff id="lazystack-diff"
@@ -83,16 +83,16 @@
   p = myproc();
   uint64 oldsz = p->sz;
 
-  // Allocate some pages at the next page boundary.
-  // Make the first inaccessible as a stack guard.
-  // Use the rest as the user stack.
+  // Map one page at the next page boundary and make it
+  // inaccessible as a stack guard. Reserve USERSTACK pages
+  // above it for the stack, but map none of them:
+  // vmfault() maps each one when it is first touched.
   sz = PGROUNDUP(sz);
   uint64 sz1;
-  if ((sz1 = uvmalloc(pagetable, sz, sz + (USERSTACK + 1) * PGSIZE, PTE_W)) ==
-      0)
+  if ((sz1 = uvmalloc(pagetable, sz, sz + PGSIZE, PTE_W)) == 0)
     goto bad;
-  sz = sz1;
-  uvmclear(pagetable, sz - (USERSTACK + 1) * PGSIZE);
+  uvmclear(pagetable, sz);
+  sz = sz1 + USERSTACK * PGSIZE;
   sp = sz;
   stackbase = sp - USERSTACK * PGSIZE;
 
```

The upstream lines are [86-97 of `kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L86-L97). The other half of the patch raises `USERSTACK` from 1 to 8 in [`kernel/param.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/param.h#L14), which reserves 32 KiB.

The top stack page still gets mapped during `exec`, by a path you already know. [`kexec()` copies the argument strings](/xv6-exec#stack) onto the new stack with `copyout(pagetable, sz, ...)`, passing the new image's size, so `copyout()` finds no PTE and calls `vmfault()`. Figure 2 shows the result: a guard page, a top page holding `argv`, and seven pages that cost nothing until a deeper call reaches them.

![Two address strips with low addresses at the bottom. Left, stock xv6 with USERSTACK 1: text and data, one guard page, one mapped stack page, and the heap above. Right, the lab with USERSTACK 8: text and data, the guard page, then eight reserved stack pages, of which the top one holding argv and the two below it that a deeper call touched have PTEs and the other five do not. The heap starts above the eighth page.](figures/lazy-stack.svg)

*Figure 2. The stack region of a new process, stock and with the lazy stack. Only touched pages have PTEs.*

A few consequences are worth checking against the code. The guard page keeps working because it is mapped: `vmfault()` sees a mapped page and refuses it, so a recursion that runs past all eight pages dies there exactly as before. If `exec` left the guard page unmapped as well, it would become one more page below `p->sz` without a PTE, `vmfault()` would hand it out, and an overflowing stack would run on silently into the program's data. `fork` costs no more, since `uvmcopy()` skips the stack pages that were never touched. The cost of a larger reservation is only address space, so the same design with 256 pages, a whole megabyte, would still cost one page for a program with a shallow stack.

The program below recurses to a depth given on the command line, with 512 bytes of local array per call, and reports how many free pages the recursion used.

<details><summary>Full program</summary>

```c id="stack-full"
#include "kernel/types.h"
#include "user/user.h"

// Each call puts 512 bytes of buf, a return address and a
// frame pointer on the user stack.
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
  int before = freemem();
  down(atoi(argv[1]));
  printf("depth %s used %d new stack pages\n", argv[1], before - freemem());
  exit(0);
}
```

</details>

> [!REALRUN] On a real machine
> The patched kernel, booted on one hart, with the test from `usertests` that reads below the stack:
>
> ```text id="stack-out"
> $ stack 20
> depth 20 used 2 new stack pages
> $ stack 50
> depth 50 used 6 new stack pages
> $ stack 100
> usertrap(): unexpected scause 0xf pid=5
>             sepc=0x12 stval=0x2fb0
> $ usertests stacktest
> usertests starting
> test stacktest: usertrap(): unexpected scause 0xd pid=8
>             sepc=0x1c2e stval=0x10e80
> OK
> ALL TESTS PASSED
> ```
>
> Each call takes a little more than 512 bytes, and the top page already holds `argv` and the frame of `main`, so a depth of 20 adds 2 pages and a depth of 50 adds 6. A depth of 100 needs more than the 8 reserved pages. Its store lands in the guard page, `stval` is 0x2fb0, below the reserved stack that starts at 0x3000, and the process is killed with cause 0xf, a store page fault. The `usertests` case loads from 8 pages below the stack pointer, takes a load page fault, cause 0xd, in the guard page, and passes because the kernel killed the child. The page counts depend on how large the compiler makes each frame.

<Quiz id="q2" />

## Another extension: an mmap-like region {#mmap-region}

The second extension is a region that a program reserves with a system call and that fills in lazily, a small version of `mmap`. It shows where the shipped design stops working. `vmfault()` decides whether an address is legitimate with one comparison, `va >= psz`, and `uvmcopy()` and `uvmfree()` walk only the pages below `p->sz`. A region placed high in the address space, say just below the trapframe, fails all three.

A workable design records the region in `struct proc` as a start address, a length and the permissions it allows. Then five places change. `vmfault()` accepts an address inside the region and maps it with the region's permissions. `uvmcopy()` also walks the region, so a child inherits the pages that were touched. `proc_freepagetable()` frees the region's pages before `freewalk()` runs, because `freewalk()` panics on any leaf it finds. `kfork()` copies the region's start, length and permissions into the child, next to `np->sz = p->sz`, and `kexec()` clears them for the new image, after it has freed the old region's pages with the old page table. `copyin()` and `copyout()` need nothing new, because they call `vmfault()`. A real `mmap` adds files, sharing and unmapping; the lab version is the anonymous, private case.

> [!DEEPER] Going deeper
> **One size or a list of areas.** xv6 describes a process's memory with a single number, `p->sz`, and every check in this chapter compares against it. Larger kernels keep a list of areas instead, each with a start, an end, permissions and a backing (a file, or zeroes). The fault handler looks up the area that contains the address and fills the page according to that area, and a stack area may be marked to grow downward. Heap, stack and mapped files are then one mechanism with different settings, and xv6's `va >= psz` test is the special case of a single area from 0 to `p->sz`.

## Part B: the plan for copy-on-write fork {#cow-plan}

xv6 has no copy-on-write: `fork` copies the parent's memory page by page, as [uvmcopy](/xv6-user-address-space#uvmcopy) showed. The [same chapter's lazy-page run](/xv6-user-address-space#vmfault) measured it: after the heap grew by an eager megabyte and three touched lazy pages, every later `fork` copied 259 more pages. Most of that copying is wasted when the child calls `exec` at once, as the shell's children do, because `exec` throws the copy away. Some systems offer [`vfork`](/demand-paging-and-copy-on-write#vfork) for that case, a child that borrows the parent's memory until it calls `exec`; copy-on-write makes plain `fork` cheap instead, without the rules `vfork` imposes on the child.

Copy-on-write postpones the copy. The child's page table points at the parent's physical pages, both processes see those pages as read-only, and a store by either one triggers a fault that gives the writer its own copy of that one page. In xv6 it takes five changes:

1. A bit in the PTE that marks a page as shared and copy-on-write.
2. A reference count for every physical page, so a shared page is freed only when its last mapping goes away.
3. `uvmcopy()` that maps the parent's pages into the child and turns write permission into the copy-on-write bit in both.
4. A handler for store page faults on such pages that copies the page, or keeps it if no one else shares it any more.
5. A `copyout()` that does the same before the kernel writes into a shared page.

Figure 3 shows one page through the most important step.

![Top, after fork: the parent and the child both map virtual page 0x6000 to frame A with R, U and COW set and W clear, and frame A has reference count 2. Bottom, after the child stores to 0x6010: the child maps 0x6000 to a new frame B, a copy of A, with R, W and U; the parent still maps frame A with R, U and COW; each frame has reference count 1.](figures/cow-store.svg)

*Figure 3. A store by the child gives the child its own copy. The parent's PTE is not touched.*

The site's page on [copy-on-write in xv6](xv6:concept/copy-on-write) starts from the upstream [`uvmcopy()`](xv6:kernel/vm.c#uvmcopy) that this lab replaces, and its tour of [fork](https://xv6.jyotiprakash.org/tours/20-fork.html) shows where `kfork()` calls it.

## A PTE bit that marks shared pages {#cow-bit}

The fault handler has to tell two kinds of read-only page apart. A store into the program's text is a bug, and the process must die. A store into a page that is read-only only because `fork` shared it is legitimate, and the kernel must copy the page. Clearing `PTE_W` alone cannot record the difference, so the lab needs one more bit.

An Sv39 PTE has two bits set aside for exactly this. Bits 8 and 9 form the RSW field, reserved for supervisor software: the hardware ignores them, and the kernel may store anything there. Bits 10 and up hold the physical page number. xv6 defines the low bits like this:

```c id="pte-bits-up"
#define PTE_V (1L << 0) // valid
#define PTE_R (1L << 1)
#define PTE_W (1L << 2)
#define PTE_X (1L << 3)
#define PTE_U (1L << 4) // user can access

// shift a physical address to the right place for a PTE.
#define PA2PTE(pa) ((((uint64)pa) >> 12) << 10)

#define PTE2PA(pte) (((pte) >> 10) << 12)

#define PTE_FLAGS(pte) ((pte) & 0x3FF)
```

These are [lines 395-406 of `kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L395-L406).

The lab adds one line after `PTE_U`: `#define PTE_COW (1L << 8)`. Notice the mask in `PTE_FLAGS()`. `0x3FF` keeps the low 10 bits, which include RSW, so when `uvmcopy()` reads a parent's flags with `PTE_FLAGS()` and passes them to `mappages()`, the copy-on-write bit travels into the child's PTE without any extra code.

A page is copy-on-write when `PTE_COW` is set and `PTE_W` is clear. The two always change together: `uvmcopy()` clears W and sets COW, and the fault handler sets W and clears COW.

The same mask also copies the accessed and dirty bits, A and D, which `start()` lets the hardware set by itself (the `MENVCFG_ADUE` bit). That needs no code in the lab. The hardware checks the permission bits before it updates A or D, so a store to a PTE without W raises the fault and leaves D alone, and a child that inherits a set A or D bit loses nothing, because xv6 never reads them. The RISC-V course explains [both bits](/riscv-sv39-page-tables#a-d-bits), and [the board chapter](/xv6-on-real-hardware#ad-bits) shows what a hart without Svadu asks of the kernel.

<Quiz id="q3" />

## Reference counts for physical pages {#refcounts}

Once two page tables can map the same physical page, `kfree()` can no longer free a page whenever one process lets go of it. If the child exits first, its call to `uvmfree()` would put a page on the free list that the parent still uses, and the next `kalloc()` would hand it to someone else. Each physical page therefore needs a count of the page tables that map it.

xv6's allocator manages the RAM from the end of the kernel to `PHYSTOP`, which is 128 MiB above `KERNBASE` at `0x80000000`. A count for every page in that range fits in an array indexed by page number, $(pa - \text{KERNBASE}) / 4096$. There are

$$
\frac{128 \times 2^{20}}{4096} = 32768
$$

pages, so the array has 32768 entries. With an `int` per entry it takes 131072 bytes, 32 pages of kernel memory, a little more than needed since the pages that hold the kernel itself are never counted. A page can be mapped at most once by each process, and xv6 has at most `NPROC` = 64 processes, so a single byte per page would be enough.

The array, `kmem.ref`, lives in `kmem` next to the free list, and `kmem.lock` protects it. A macro `PA2REF(pa)` turns a physical address into its index in that array. The rules are simple to state:

- `kalloc()` sets the count of the page it returns to 1.
- A new function, `kref`, adds 1 when a second page table starts to map a page.
- A second new function, `krefcount`, returns a page's count, read under the lock; the fault handler uses it.
- `kfree()` subtracts 1 and puts the page on the free list only when the count reaches 0.
- `freerange()` sets each count to 1 before it calls `kfree()` at boot, so that the first `kfree()` takes it to 0.

Here is the change to `kfree()`:

```diff id="kfree-diff"
@@ -50,6 +55,16 @@
 
   if (((uint64)pa % PGSIZE) != 0 || (char *)pa < end || (uint64)pa >= PHYSTOP)
     panic("kfree");
+
+  acquire(&kmem.lock);
+  if (kmem.ref[PA2REF(pa)] < 1)
+    panic("kfree: ref");
+  if (--kmem.ref[PA2REF(pa)] > 0) {
+    // another page table still maps it.
+    release(&kmem.lock);
+    return;
+  }
+  release(&kmem.lock);
 
   // Fill with junk to catch dangling refs.
   memset(pa, 1, PGSIZE);
```

The upstream function is [`kfree()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kalloc.c#L46-L63), and [`kalloc()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/kalloc.c#L68-L82) gains one line under its lock. Two details in the change prevent real bugs. The decrement comes before the junk fill. A version that fills the page with ones first, and then notices that another process still maps it, corrupts that process's memory, and the symptom shows up much later in a different program. And the decrement and the test happen under the lock, because two harts can drop their mappings of the same page at the same moment, for example a parent and a child exiting together. If the decrement ran without the lock, both harts could read 2 and write 1, and the page would never be freed; or both could see 0 and push it on the free list twice.

The panic for a count below 1 catches a [double free](/xv6-kalloc#double-free), which the stock `kfree()` cannot detect. Figure 4 follows the counts of two frames through a fork, two writes and an exit.

![A table with one row per event. The parent touches the page: ref of A is 1 and the parent maps A with R W U. fork: ref A is 2 and both map A with R U COW. The child writes: ref A is 1, ref B is 1, the child maps B with R W U. The parent writes: the count of A is 1, so the parent keeps A and gets R W U back. The child is freed by wait: ref B is 0 and B returns to the free list; ref A stays 1.](figures/refcounts.svg)

*Figure 4. Counts and PTEs for one page. The parent's write in row four costs nothing, because no one else maps frame A any more.*

<Quiz id="q4" />

## uvmcopy shares instead of copying {#uvmcopy}

With the bit and the counts in place, [`uvmcopy()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L298-L326) no longer allocates anything for the child's memory:

```diff id="uvmcopy-diff"
@@ -301,22 +301,19 @@
   pte_t *pte;
   uint64 pa, i;
   uint flags;
-  char *mem;
 
   for (i = 0; i < sz; i += PGSIZE) {
     if ((pte = walk(old, i, 0)) == 0)
       continue; // page table entry hasn't been allocated
     if ((*pte & PTE_V) == 0)
       continue; // physical page hasn't been allocated
+    if (*pte & PTE_W)
+      *pte = (*pte & ~PTE_W) | PTE_COW;
     pa = PTE2PA(*pte);
     flags = PTE_FLAGS(*pte);
-    if ((mem = kalloc()) == 0)
+    if (mappages(new, i, PGSIZE, pa, flags) != 0)
       goto err;
-    memmove(mem, (char *)pa, PGSIZE);
-    if (mappages(new, i, PGSIZE, (uint64)mem, flags) != 0) {
-      kfree(mem);
-      goto err;
-    }
+    kref((void *)pa);
   }
   return 0;
 
```

For each mapped page, a writable PTE in the parent loses W and gains COW. The flags are read after that change, so the child's PTE gets the same read-only, copy-on-write flags, and both point at the same frame, whose count goes up by one. A page that was read-only to begin with, such as the program's text, is shared without the bit, and a store into it still kills the process.

The guard page below the stack is writable in the parent and has no `PTE_U`, so it becomes copy-on-write too. That is harmless, because the fault handler below accepts only user pages.

The error path needs no new code. If `mappages()` fails, `uvmunmap(new, 0, i / PGSIZE, 1)` calls `kfree()` on every page mapped into the child so far, which now lowers each count by the `kref` it received. The parent's PTEs that already lost W stay copy-on-write, and the parent's next store to one of them finds a count of 1 and simply gets W back.

There is one more question an interviewer will ask: the parent's PTEs changed, so must `uvmcopy()` flush the parent's TLB? It need not. While the kernel runs, `satp` holds the kernel's page table. The parent goes back to user space through `userret` in `kernel/trampoline.S`, which executes `sfence.vma` around its write to `satp`, so no stale writable entry survives the return. No other hart can be running the parent at the same time, because an xv6 process has one thread, and any hart that runs it later flushes on the same path. The [multicore chapter](/xv6-multicore#shootdown) explains why xv6 never needs a TLB shootdown.

<Quiz id="q5" />

## The store fault: cowfault() {#cowfault}

A store to a copy-on-write page raises a store page fault, cause 15, and `usertrap()` calls `vmfault()` with `read` equal to 0. The stock `vmfault()` sees that the page is mapped and returns 0, which kills the process. The lab gives a mapped page one more chance when the fault came from a store:

```diff id="vmfault-diff"
@@ -464,6 +461,8 @@
     return 0;
   va = PGROUNDDOWN(va);
   if (ismapped(pagetable, va)) {
+    if (read == 0)
+      return cowfault(pagetable, va); // a store to a shared page?
     return 0;
   }
   mem = (uint64)kalloc();
```

The new function does the copy. It returns the physical address of the page the process may now write, or 0 for anything that is not a copy-on-write user page:

```diff id="cowfault-diff"
+uint64
+cowfault(pagetable_t pagetable, uint64 va)
+{
+  pte_t *pte;
+  uint64 pa;
+  char *mem;
+
+  if (va >= MAXVA || (pte = walk(pagetable, va, 0)) == 0)
+    return 0;
+  if ((*pte & (PTE_V | PTE_U | PTE_COW)) != (PTE_V | PTE_U | PTE_COW))
+    return 0;
+  pa = PTE2PA(*pte);
+  if (krefcount((void *)pa) == 1) {
+    // the other sharers are gone: keep the page.
+    *pte = (*pte & ~PTE_COW) | PTE_W;
+    return pa;
+  }
+  if ((mem = kalloc()) == 0)
+    return 0;
+  memmove(mem, (char *)pa, PGSIZE);
+  *pte = PA2PTE(mem) | (PTE_FLAGS(*pte) & ~PTE_COW) | PTE_W;
+  kfree((void *)pa);
+  return (uint64)mem;
+}
```

Figure 5 shows the decisions in order, together with the second path into `cowfault`, which the next section adds.

![Left path: user code stores to a shared page, the store raises a store page fault with scause 15, and usertrap() calls vmfault() with read equal to 0, which calls cowfault() because the page is mapped. Right path: a system call such as read() makes copyout() write the page; copyout() finds no W in the PTE and calls cowfault(). cowfault() checks that V, U and COW are all set; if not it returns 0 and the process is killed or the system call returns -1. If they are set it looks at the reference count: with count 1 it sets W and clears COW in place; with a larger count it allocates a page, copies, installs the copy with W and calls kfree() on the old page, which lowers its count.](figures/cow-paths.svg)

*Figure 5. Two ways into cowfault(), and its three outcomes.*

The checks come first. The PTE must be valid, a user page, and marked copy-on-write; the `PTE_U` test is what keeps the guard page fatal. Then the count decides:

- **Count 1.** Every other process that shared the page has written its own copy or exited. Copying would waste a page, so the handler sets W, clears COW and keeps the frame.
- **Count 2 or more.** The handler allocates a page, copies 4096 bytes, and installs the new frame with the old flags, W set and COW clear. Then it calls `kfree()` on the old frame, which only lowers its count, since another process still maps it.

If `kalloc()` fails, `cowfault` returns 0 and the process is killed. xv6 has no swap space to fall back on, so copy-on-write moves the out-of-memory failure from `fork` to a later store, much as lazy `sbrk` moves it from `sbrk` to the first touch.

The count-1 shortcut is safe on several harts. Suppose a parent and a child, sharing frame A with count 2, store to it at the same moment on two harts. If both read the count as 2, both copy A and both call `kfree()` on it; the second call takes the count to 0 and frees A, and each process ends up with its own copy. If one hart has already finished, it copied A before its `kfree()` lowered the count, so the other hart sees 1 and keeps A without disturbing anyone. A count of 1 can only be read when exactly one page table still maps the frame, and that page table belongs to the process now handling the fault.

<Quiz id="q6" />

## copyout writes user pages too {#copyout}

The kernel writes into user memory through [`copyout()`](/xv6-copyin-and-copyout#copyout), which translates the address in software and stores to the physical page through the kernel's direct map. The MMU never checks the user PTE, so a store to a copy-on-write page from inside the kernel raises no fault, and `cowfault` would never run. Upstream `copyout()` does check the PTE itself:

```c id="copyout-w-up"
    pte = walk(pagetable, va0, 0);
    // forbid copyout over read-only user text pages.
    if ((*pte & PTE_W) == 0)
      return -1;
```

These are [lines 362-365 of `kernel/vm.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L362-L365), inside [`copyout()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L344-L377).

That check turns a missing piece of the lab into a visible failure. With the first four changes and no change here, a system call that writes into a shared page fails. The test program of the next section has a child call `read()` from a pipe into one of its shared heap pages. On the kernel without the `copyout()` change it prints:

```text id="nocopyout-out"
$ cowtest
fork used 7 pages
child: read returned -1, used 3 pages
parent still reads p
after wait, 3 parent writes used 0 pages
```

The `read()` returned -1, since [`piperead()`](xv6:kernel/pipe.c#piperead) returns -1 when `copyout()` fails before the first byte. In a kernel without the `PTE_W` test, the same call would have written the byte into the frame that the parent still maps, and the parent would have seen its memory change.

The fix calls `cowfault` when the PTE lacks W, and uses the physical address it returns:

```diff id="copyout-diff"
     pte = walk(pagetable, va0, 0);
-    // forbid copyout over read-only user text pages.
-    if ((*pte & PTE_W) == 0)
-      return -1;
+    // a copy-on-write page gets its own copy first;
+    // copyout over read-only user text pages is forbidden.
+    if ((*pte & PTE_W) == 0) {
+      if ((pa0 = cowfault(pagetable, va0)) == 0)
+        return -1;
+    }
```

Writing to read-only text from the kernel still fails, because a text page has no COW bit and `cowfault` returns 0. For a missing PTE, `copyout()` still calls `vmfault()` first. When that address is the guard page, `vmfault()` now passes it to `cowfault`, which refuses it for lack of `PTE_U`. `copyin()` and `copyinstr()` need no change, because reading a shared page is allowed.

`copyout()` is called in some places with a spinlock held. [`piperead()`](/xv6-pipes#piperead), for one, holds the pipe's lock while it copies each byte out. `cowfault` may therefore run with a lock held and must not sleep. It does not: `kalloc()` and `kfree()` only spin briefly on `kmem.lock` and never sleep.

<Quiz id="q7" />

## Testing the lab {#testing}

A test for copy-on-write has to show three things: that `fork` stopped copying, that a write gives the writer a private copy, and that nothing leaks. The program `cowtest` grows its heap by 64 pages with the eager `sbrk` and writes to each of them. Then it forks. The child waits on a pipe, reads one byte into a shared heap page, writes to three heap pages and reports back. The parent measures the free list at each step, checks that its own memory is unchanged, waits for the child, and finally writes to three pages again.

<details><summary>Full program</summary>

```c id="cowtest-full"
#include "kernel/types.h"
#include "user/user.h"

#define PAGE 4096
#define N 64

int
main(void)
{
  int go[2], done[2], n;
  char *p = sbrk(N * PAGE);
  for (int i = 0; i < N; i++)
    p[i * PAGE] = 'p';
  pipe(go);
  pipe(done);

  int free0 = freemem();
  if (fork() == 0) {
    n = read(go[0], p + 10 * PAGE, 1); // the kernel writes a shared page
    for (int i = 0; i < 3; i++)
      p[i * PAGE] = 'c';
    write(done[1], &n, sizeof(n));
    exit(0);
  }
  printf("fork used %d pages\n", free0 - freemem());
  int free1 = freemem();
  write(go[1], "x", 1);
  read(done[0], &n, sizeof(n));
  printf("child: read returned %d, used %d pages\n", n, free1 - freemem());
  printf("parent still reads %c\n", p[0]);
  wait(0);
  int free2 = freemem();
  for (int i = 0; i < 3; i++)
    p[i * PAGE] = 'q';
  printf("after wait, 3 parent writes used %d pages\n", free2 - freemem());
  exit(0);
}
```

</details>

On the complete copy-on-write kernel:

```text id="cow-out"
$ cowtest
fork used 7 pages
child: read returned 1, used 4 pages
parent still reads p
after wait, 3 parent writes used 0 pages
```

Line by line:

- `fork` used 7 pages. Six are the [fixed cost of any child](/xv6-fork-exit-wait-kill#kfork): its trapframe, its root page table, the two tables on the path to the trampoline and trapframe, and the two tables that map its low addresses. The seventh is already a copy-on-write fault: the compiled `main` stores a saved register on its stack right after `fork` returns, so the parent's first user instruction after `fork` writes its shared stack page and copies it. That page depends on the compiled code: a build that placed no store there would print 6 on this line, and the parent would copy its stack page a moment later, in the prologue of `printf()`; the other lines would not change. Stock xv6 would also have copied every mapped user page, the 64 heap pages included.
- The child used 4 pages: 1 when `copyout()` gave it its own copy of the heap page that `read()` filled, and 3 for its stores. The `read()` returned 1, one byte. The child's stack page cost nothing, because the parent had already taken a copy, so the child's first store there found count 1 and kept the frame.
- The parent's first heap page still holds `p`, so the child's stores never reached it.
- After `wait`, the child's mappings are gone and every page the parent shared with the child has count 1 again. The parent's three stores fault, find count 1 and get W back, which costs 0 pages.

The leak test comes from `usertests`, which counts the free pages before and after each run and fails if any are missing. A subset of its tests exercises the paths this lab changed: forking under memory pressure, writing to read-only text, copying out to bad addresses and to lazy pages.

<details><summary>The usertests subset</summary>

```text id="usertests-out"
$ usertests copyout
usertests starting
test copyout: OK
ALL TESTS PASSED
$ usertests forkfork
usertests starting
test forkfork: OK
ALL TESTS PASSED
$ usertests forkforkfork
usertests starting
test forkforkfork: OK
ALL TESTS PASSED
$ usertests sbrkfail
usertests starting
test sbrkfail: OK
ALL TESTS PASSED
$ usertests mem
usertests starting
test mem: OK
ALL TESTS PASSED
$ usertests lazy_copy
usertests starting
test lazy_copy: OK
ALL TESTS PASSED
$ usertests pgbug
usertests starting
test pgbug: OK
ALL TESTS PASSED
$ usertests sbrkmuch
usertests starting
test sbrkmuch: OK
ALL TESTS PASSED
```

The subset also runs `nowrite`, which stores on purpose to text at address 0, to a kernel address, to the trapframe and trampoline pages and above the largest user address. The kernel refuses each store with a `usertrap()` message like the ones in the stack run and kills the child, and the test passes.

</details>

<Quiz id="q8" />

## Further exercises {#exercises}

These go beyond the reference solution. Predict each result before you run it.

1. Delete the count-1 shortcut from `cowfault`, so that every copy-on-write fault copies, and predict the last line of `cowtest`.
2. Shrink the reference array to one byte per page. Argue from `NPROC` that no count can overflow, then compute how much kernel memory the change saves.
3. Combine both labs. With the lazy stack and copy-on-write `fork`, how many pages does `fork` of a process with two touched stack pages cost, and when does the first one get copied?
4. Count copy-on-write faults per process and print the count in `procdump()`, so that Ctrl-P shows which processes write to memory after a `fork`. The shell and its children should show only a few, because each child calls `exec` soon after `fork`.

> [!SOLUTION] Show solution
>
> 1. The last line does not change: each of the parent's 3 stores allocates a copy and then frees the original frame, whose count drops from 1 to 0, so the free count ends where it started. What the shortcut saves is a 4096-byte copy and a trip through the allocator for each fault, which a count of free pages cannot show; add a counter of copies to `cowfault` to see it.

The last exercise ties back to the reason copy-on-write exists: most children of `fork` never write to their parent's pages before `exec` replaces them. The next chapter, [xv6 on real hardware](/xv6-on-real-hardware), leaves QEMU behind and looks at what changes when the same kernel boots on a board.
