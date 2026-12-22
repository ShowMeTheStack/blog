---
title: "Crossing the Boundary Safely: copyin, copyout and Fetching System-Call Arguments"
slug: "xv6-copyin-and-copyout"
date: "2026-12-22"
updated: "2026-12-22"
description: "How the xv6 kernel reads and writes memory through pointers that user programs pass to system calls: walkaddr() and its PTE_U check, copyout(), copyin() and copyinstr() page by page, either_copyout() for code that serves both sides, and the argument functions in syscall.c."
tags: [xv6, risc-v, copyin, copyout, system-calls, page-tables, kernel-security, kernel]
series: "xv6"
series_order: 8
teaches: [xv6-walkaddr-pte-u, xv6-copyout, xv6-copyin, xv6-copyinstr, xv6-either-copy, xv6-fetchaddr-fetchstr, xv6-argraw-argint]
mentions: [sum-and-mxr, syscall-mechanism, page-protection-bits]
prerequisites: [xv6-user-address-space, riscv-satp-tlb-and-page-faults, system-calls]
merged_from: []
---

A system call such as `write(fd, buf, n)` hands the kernel an address. That address means something only in the calling process's page table, and while the kernel runs, the hart uses a different page table. This chapter reads the code xv6 uses to move bytes across that boundary: `walkaddr()`, which translates one user page and refuses pages the program may not touch; `copyout()`, `copyin()` and `copyinstr()`, which copy page by page; `either_copyout()` and `either_copyin()`, which let one function serve both user and kernel buffers; and the argument functions in `kernel/syscall.c` that turn saved registers into integers, pointers and strings.

[System calls](/system-calls#parameters) explains how a call passes its parameters in registers. Here we follow the pointer parameters into xv6's memory system and see every check the kernel makes before it trusts one.

**Prerequisites:** [A user address space](/xv6-user-address-space) for the user layout, `PTE_U`, the stack guard page and the lazy heap pages that `vmfault()` fills in; [the kernel page table](/xv6-kernel-page-table) for `walk()` and the direct map of RAM; and [satp, the TLB and page faults](/riscv-satp-tlb-and-page-faults#sum-mxr) for the SUM bit of `sstatus`.

## Two page tables, one pointer {#two-page-tables}

Suppose a program calls `read(fd, buf, 512)` with `buf` at virtual address 0x3000 in its own address space. The process's page table maps the page at 0x3000 to some physical frame, say the one at 0x87000000 in RAM. When the program executes `ecall`, the trap code switches `satp` to the kernel page table before any C code runs, as [the trampoline chapter](/xv6-trampoline-and-uservec#satp-switch) shows. From then on every load and store the kernel makes is translated by the kernel page table.

[The kernel page table](/xv6-kernel-page-table#kvmmake) maps the PLIC at 0x0c000000, the UART and the virtio disk at 0x10000000 and just above, and all of RAM from 0x80000000 at the same virtual and physical address. Nothing is mapped at 0x3000 in the kernel page table. If `sys_read()` simply stored the file's bytes through `buf`, the store would cause a page fault in supervisor mode, and [`kerneltrap()`](/xv6-device-interrupts-and-kerneltrap#kerneltrap) panics on any exception.

A pointer that does translate in the kernel page table is worse. A program could pass 0x87f00000, which in the kernel page table is RAM: perhaps another process's page, or a page-table page. A kernel that followed that pointer would write the file's bytes over whatever lives there. Every address a program supplies is a number chosen by the program, and the kernel must treat it as one.

Switching `satp` to the user's page table for the copy would not work either. That table maps none of the kernel's code, data or stacks, only the trampoline and the trapframe, so the kernel's next instruction fetch would fault. Even in a page table that mapped both, a supervisor-mode load or store to a page whose PTE has `PTE_U` set faults unless the [SUM bit](/riscv-satp-tlb-and-page-faults#sum-mxr) of `sstatus` is set, and xv6 never sets it.

xv6 therefore translates user addresses in software:

1. Walk the process's page table, as the MMU would, to find the physical frame behind the user page, and check that the program is allowed to use that page.
2. Add the offset within the page to get a physical address.
3. Use that physical address as a kernel pointer. This works because the kernel page table maps all RAM at virtual address equal to physical address, so in the kernel the address 0x87000000 refers to the frame at 0x87000000 itself.

![At the top, the user pointer buf = 0x3000 and, below it, the process page table: page 0x3000 maps to the frame at 0x87000000 with flags R, W and U. Below that, the kernel page table: 0x3000 has no mapping, and the direct map sends 0x87000000 to 0x87000000 itself. At the bottom, the physical frame at 0x87000000 in RAM. A blue arrow labelled "software walk finds the frame" runs from the process page table to the frame, and a green arrow labelled "memmove through the direct map" runs from the kernel page table to the same frame. A note says that a direct store to 0x3000 in the kernel would fault](figures/two-tables.svg)

*Figure 1. The user's pointer is translated with the process page table; the kernel then reaches the same frame through its own direct map.*

<Quiz id="q1" />

## walkaddr: translating one user page {#walkaddr}

Every copy function translates pages with `walkaddr()`:

```c id="walkaddr-up"
uint64
walkaddr(pagetable_t pagetable, uint64 va)
{
  pte_t *pte;
  uint64 pa;

  if (va >= MAXVA)
    return 0;

  pte = walk(pagetable, va, 0);
  if (pte == 0)
    return 0;
  if ((*pte & PTE_V) == 0)
    return 0;
  if ((*pte & PTE_U) == 0)
    return 0;
  pa = PTE2PA(*pte);
  return pa;
}
```

Full function: [`walkaddr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L121-L139).

The function returns the physical address of the page that contains `va`, or `0` when the program may not use that page. Zero is a safe failure value because RAM starts at 0x80000000, so no user page ever lives at physical address zero. Each test has a reason:

- **`va >= MAXVA`.** `MAXVA` is $2^{38}$, the first address above the virtual addresses xv6 uses; it is [one bit less than Sv39 allows](/xv6-kernel-page-table#types), which spares xv6 the sign-extended upper half of the address space. A program can pass any 64-bit number, and `walk()` panics on addresses at or above `MAXVA`, so the test must come before the call.
- **`walk(pagetable, va, 0)`.** The last argument is `alloc`. A lookup must never build page-table pages, so with `alloc` zero, `walk()` returns `0` when an intermediate level is missing.
- **`PTE_V` clear.** The leaf entry exists but maps nothing.
- **`PTE_U` clear.** The page is mapped, but the hardware would refuse a user-mode access to it. This test keeps the kernel's own pages in the user page table out of the program's reach. A user page table holds three kinds of mapped pages without `PTE_U`: the trampoline at the top, the trapframe just below it, where the trap code saves the program's registers and keeps the kernel's own `satp`, stack pointer and trap handler address, and [the stack guard page](/xv6-user-address-space#guard), whose `PTE_U` was cleared by `uvmclear()`.

The result is the start of the page. Callers pass a page-aligned address and add the offset themselves. The comment above the function says it can only be used to look up user pages, and that is the only way xv6 uses it.

Figure 2 shows where each kind of address stops. The kernel's own addresses fail early: the user page table has no page-table page for the region at 0x80000000, so `walk()` returns `0`. The trapframe and the guard page pass `PTE_V` and fail on `PTE_U`. A heap page that `sbrklazy()` promised has no PTE yet, so `walkaddr()` refuses it too, and the copy functions then ask `vmfault()` to fill it in, as the next section shows.

![A vertical chain of tests that a user address goes through. First walkaddr: va at or above MAXVA, then is there a page-table path, then PTE_V, then PTE_U. Each test has a side exit labelled with an example that stops there: an address at or above MAXVA at the first test; KERNBASE at the second (no page-table page); a lazily grown heap page at the PTE_V test, with a note that vmfault maps it if it lies below the process size; the trapframe and the guard page at the PTE_U test. Below walkaddr, copyout adds one more test, PTE_W, where a page of program text stops. At the bottom, an address that passes every test reaches memmove.](figures/gates.svg)

*Figure 2. The tests a user address must pass, with an example of an address that stops at each.*

<Quiz id="q2" />

## copyout: from the kernel to the user, page by page {#copyout}

`copyout()` copies `len` bytes from the kernel address `src` to the user address `dstva`. Its first half finds the physical page for the current position and checks it:

```c id="copyout-top-up"
int
copyout(pagetable_t pagetable, uint64 psz, uint64 dstva, char *src, uint64 len)
{
  uint64 n, va0, pa0;
  pte_t *pte;

  while (len > 0) {
    va0 = PGROUNDDOWN(dstva);
    if (va0 >= MAXVA)
      return -1;

    pa0 = walkaddr(pagetable, va0);
    if (pa0 == 0) {
      if ((pa0 = vmfault(pagetable, psz, va0, 0)) == 0) {
        return -1;
      }
    }

    pte = walk(pagetable, va0, 0);
    // forbid copyout over read-only user text pages.
    if ((*pte & PTE_W) == 0)
      return -1;
```

This is the first half of [copyout in kernel/vm.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L344-L365).

Each pass of the loop handles one user page. `va0` is the start of the page that holds `dstva`. The explicit `MAXVA` test is redundant at this commit: `walkaddr()` refuses such an address and `vmfault()` then refuses it too, because it lies above `psz`, so the loop returns `-1` before it reaches the `walk()` below, which would panic on it. The test is a cheap guard that keeps that `walk()` safe even if the code above it changes.

When `walkaddr()` refuses, `copyout()` gives the address one more chance through `vmfault()`, the function that also handles [a user page fault on a lazily grown heap page](/xv6-user-address-space#vmfault). `vmfault()` returns `0` unless `va0` lies below `psz`, the process size, and has no mapping at all; in that case it allocates a zeroed frame, maps it with `PTE_R`, `PTE_W` and `PTE_U`, and returns its physical address. The trapframe lies above `psz`, and the guard page is mapped, so both are still refused. A program that grew its heap with `sbrklazy()` can therefore pass a fresh heap buffer to `read()`, and the kernel allocates the page as it copies.

The `PTE_W` test refuses pages the program may read but not write. Program text is mapped with `PTE_R`, `PTE_X` and `PTE_U` only, and a user store to it would fault. Because `copyout()` stores through the direct map, the hardware cannot apply the user's permissions, so the function applies them itself. Without the test, `read(fd, main, 512)` would overwrite the program's own instructions.

The second half copies what fits in this page and moves on:

```c id="copyout-bottom-up"
    n = PGSIZE - (dstva - va0);
    if (n > len)
      n = len;
    memmove((void *)(pa0 + (dstva - va0)), src, n);

    len -= n;
    src += n;
    dstva = va0 + PGSIZE;
  }
  return 0;
}
```

This is the second half of [copyout in kernel/vm.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L367-L377).

`dstva - va0` is the offset of the current position in its page, so `n` is the number of bytes from there to the end of the page, cut down to `len` on the last page. After the copy, `dstva` moves to the start of the next page, and every later pass starts at offset zero.

The copy must stop at page boundaries because pages that are neighbours in the user's virtual space are usually not neighbours in physical memory. Take a 1024-byte copy to `dstva` = 0x4FA0, which lies 4000 bytes into the page at 0x4000, since 0xFA0 is 4000 in decimal. The first pass copies $4096 - 4000 = 96$ bytes to the end of that page. The second pass starts at 0x5000, whose frame can be anywhere, and copies the remaining $1024 - 96 = 928$ bytes.

![Top: user virtual memory with two adjacent pages, at 0x4000 and at 0x5000, and a 1024-byte buffer that starts 4000 bytes into the first page: 96 bytes lie in the first page and 928 bytes in the second. Bottom: physical memory, where the first page maps to the frame at 0x87000000 and the second to the frame at 0x86500000, far apart and in the opposite order. Two arrows: the first pass copies 96 bytes to offset 4000 of the first frame, and the second pass copies 928 bytes to the start of the second frame.](figures/chunks.svg)

*Figure 3. One copy, two passes: each page is translated on its own because the frames are not adjacent.*

The same split is visible on a running kernel. The patch below makes `copyout()` print each pass that starts with more than 512 bytes still to copy, which keeps the shell's one-byte reads quiet:

```diff id="chunks-diff"
--- a/kernel/vm.c
+++ b/kernel/vm.c
@@ -367,6 +367,8 @@
     n = PGSIZE - (dstva - va0);
     if (n > len)
       n = len;
+    if (len > 512)
+      printk("copyout: page offset %lu, %lu bytes\n", dstva - va0, n);
     memmove((void *)(pa0 + (dstva - va0)), src, n);
 
     len -= n;
```

A short user program, `straddle`, grows its heap by two pages with `sbrk()` and reads 1024 bytes of the file `README` into a buffer 4000 bytes into the first new page. The read starts at the beginning of the file, and the file system reads in blocks of 1024 bytes, so `readi()` makes a single `copyout()` call for the whole request. The patched kernel prints:

```text id="chunks-out"
$ straddle
copyout: page offset 4000, 96 bytes
copyout: page offset 0, 928 bytes
read returned 1024
```

<details><summary>Full program</summary>

```c title="straddle.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(void)
{
  char *page = sbrk(2 * 4096);   // two new pages; page is page-aligned
  char *buf = page + 4000;       // 96 bytes before the second page
  int fd = open("README", O_RDONLY);
  printf("read returned %d\n", read(fd, buf, 1024));
  exit(0);
}
```

</details>

**Why `copyout()` takes the page table and the size.** The first two arguments describe the address space being written, and they need not belong to the running process. `kexec()` builds a new page table for the new program and [copies the argument strings onto its stack](/xv6-exec#stack) with `copyout(pagetable, sz, ...)` while the process still runs the old program; `myproc()->sz` at that moment is the old program's size. Passing `psz` lets `vmfault()` judge the address against the address space that is actually being filled. Every other caller passes `p->pagetable` and `p->sz`. The site shows [copyout()](xv6:kernel/vm.c#copyout) with a note on each line.

**Problem.** A kernel routine calls `copyout()` with a 9000-byte buffer and a `dstva` that lies 3900 bytes into its page. How many times does the loop run, how many bytes does each pass copy, and how many calls to `walkaddr()` and to `walk()` does `copyout()` make if every page is mapped and writable?

> [!SOLUTION] Show solution
>
> 1. The first pass copies to the end of the first page: $4096 - 3900 = 196$ bytes, leaving $9000 - 196 = 8804$.
> 2. The next passes start at offset zero. Each full page takes 4096 bytes: $8804 - 4096 = 4708$, then $4708 - 4096 = 612$.
> 3. The last pass copies the remaining 612 bytes, so the passes copy 196, 4096, 4096 and 612 bytes, four passes in all.
> 4. In general, a copy of $\ell$ bytes that starts at offset $o$ touches
>
>    $$
>    \begin{aligned}
>    &\left\lfloor \frac{o + \ell - 1}{4096} \right\rfloor + 1\\
>    &= \left\lfloor \frac{12899}{4096} \right\rfloor + 1 = 4
>    \end{aligned}
>    $$
>
>    pages.
> 5. Each pass calls `walkaddr()` once and `walk()` once for the `PTE_W` test, so `copyout()` makes 4 calls to each. Each of these lookups follows the three levels of the Sv39 page table, so the copy reads 24 page-table entries in software.

<Quiz id="q3" />

<Quiz id="q4" />

## copyin and copyinstr: from the user to the kernel {#copyin}

`copyin()` is the mirror image of `copyout()`:

```c id="copyin-up"
int
copyin(pagetable_t pagetable, uint64 psz, char *dst, uint64 srcva, uint64 len)
{
  uint64 n, va0, pa0;

  while (len > 0) {
    va0 = PGROUNDDOWN(srcva);
    pa0 = walkaddr(pagetable, va0);
    if (pa0 == 0) {
      if ((pa0 = vmfault(pagetable, psz, va0, 1)) == 0) {
        return -1;
      }
    }
    n = PGSIZE - (srcva - va0);
    if (n > len)
      n = len;
    memmove(dst, (void *)(pa0 + (srcva - va0)), n);

    len -= n;
    dst += n;
    srcva = va0 + PGSIZE;
  }
  return 0;
}
```

Full function: [`copyin()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L382-L405).

Three differences from `copyout()` are worth noticing. There is no `PTE_W` test, because reading a page needs only that the program may read it; `write(fd, main, 8)` legally copies eight bytes of machine code into a file. There is no `MAXVA` test of its own, because `walkaddr()` refuses such an address and `vmfault()` then refuses it as well, since it lies above `psz`. And the last argument of `vmfault()` is `1`, which marks the access as a read. At this commit `vmfault()` does not look at that argument; it maps a lazily grown page in the same way for reads and writes. Reading from a heap page that was never touched yields zeros, as it would for the program itself.

**Strings.** A path such as the argument of `open()` has no length; it ends at the first zero byte. `copyinstr()` copies until it has copied that byte, and gives up after `max` bytes:

```c id="copyinstr-up"
int
copyinstr(pagetable_t pagetable, uint64 psz, char *dst, uint64 srcva,
          uint64 max)
{
  // ...
  while (got_null == 0 && max > 0) {
  // ...
    char *p = (char *)(pa0 + (srcva - va0));
    while (n > 0) {
      if (*p == '\0') {
        *dst = '\0';
        got_null = 1;
        break;
      } else {
        *dst = *p;
      }
      --n;
      --max;
      p++;
      dst++;
    }

    srcva = va0 + PGSIZE;
  }
  // ...
}
```

Full function: [`copyinstr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L411-L452). The first elided lines translate the page exactly as `copyin()` does, `vmfault()` included, and compute `n` as the bytes left in the page, cut down to `max`. The last ones return `0` if a zero byte was copied and `-1` otherwise.

The outer loop walks pages and the inner loop copies bytes, so a string may cross any number of page boundaries. Each character copied uses up one unit of `max`, and the zero byte can be found only while some of `max` is left, so the zero byte must lie within the first `max` bytes: a buffer of `max` bytes holds a string of at most `max - 1` characters. When `max` runs out before a zero byte appears, the function returns `-1`, and the bytes already copied into `dst` are not terminated. Callers treat `-1` as "no string".

The limit is what makes the function safe. The kernel copies into a fixed buffer, usually on its kernel stack of one page; `sys_open()` declares `char path[MAXPATH]`, which is 128 bytes. Without a limit, a program could pass a pointer to a megabyte of nonzero bytes and the kernel would write far past the end of `path`. The limit also bounds how long the kernel works for one string.

A program can see the limit directly. `sys_chdir()` copies its argument with `argstr(0, path, MAXPATH)`, and a path made only of slashes names the root directory, however many slashes it has. The program `longpath` calls `chdir()` with 127 slashes and then with 128:

```text id="longpath-out"
$ longpath
127 slashes: chdir returns 0
128 slashes: chdir returns -1
```

With 127 slashes the string and its zero byte fill the 128-byte buffer exactly. With 128 slashes the zero byte would be byte 129, so `copyinstr()` runs out of room and the call fails before the path is ever looked up.

<details><summary>Full program</summary>

```c title="longpath.c"
#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

char path[MAXPATH + 1];

int
main(void)
{
  memset(path, '/', MAXPATH - 1);
  printf("%d slashes: chdir returns %d\n", strlen(path), chdir(path));
  path[MAXPATH - 1] = '/';
  printf("%d slashes: chdir returns %d\n", strlen(path), chdir(path));
  exit(0);
}
```

</details>

![Two rows of cells numbered 0 to 127, the kernel buffer path that copyinstr() fills with max = 128. In the top row, 127 slashes: cells 0 to 126 hold slashes and cell 127 holds the zero byte, so copyinstr() returns 0. In the bottom row, 128 slashes: cells 0 to 127 all hold slashes, and the zero byte would need cell 128, drawn dashed outside the buffer, so copyinstr() runs out of max and returns -1.](figures/limit.svg)

*Figure 4. The limit counts the zero byte: a 128-byte buffer holds at most 127 characters.*

The site's [tour of the boundary in memory](https://xv6.jyotiprakash.org/tours/28-copyin-and-copyout.html) follows `ls README` through `open()` and `fstat()`, one call into the kernel with [copyinstr()](xv6:kernel/vm.c#copyinstr) and one out with `copyout()`.

<Quiz id="q5" />

## Fetching system-call arguments {#arguments}

A user program calls a stub as it would call any C function, so the calling convention has already placed the arguments in registers `a0` to `a5`; [the stub](/xv6-system-calls#usys) only loads the system-call number into `a7` and executes `ecall`, and [`syscall()`](/xv6-system-calls#dispatch) later reads `a7` to pick the handler. On the way into the kernel, `uservec` saves every user register into the process's trapframe, `p->trapframe`, which is a page the kernel reaches through the direct map ([the trapframe layout](/xv6-trampoline-and-uservec#trapframe) comes in the next chapter). A system call's arguments are therefore fields of a structure in kernel memory, and reading them needs no copy at all:

```c id="argraw-up"
static uint64
argraw(int n)
{
  struct proc *p = myproc();
  switch (n) {
  case 0:
    return p->trapframe->a0;
  case 1:
    return p->trapframe->a1;
  case 2:
    return p->trapframe->a2;
  case 3:
    return p->trapframe->a3;
  case 4:
    return p->trapframe->a4;
  case 5:
    return p->trapframe->a5;
  }
  panic("argraw");
  return -1;
}
```

Full function: [`argraw()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/syscall.c#L34-L54).

xv6 passes at most six arguments, in `a0` to `a5`, so kernel code that asks for argument number 6 or above has a bug, and `argraw()` panics. The typed wrappers `argint()` and `argaddr()` are a single line each, `*ip = argraw(n);`, and return nothing. They cannot fail and they check nothing. `argint()` keeps the low 32 bits of the register. `argaddr()` returns the user's pointer unchanged; the comment above it says it doesn't check for legality, since `copyin()` and `copyout()` will do that.

Checking is the caller's job, and each caller checks what it knows about. `sys_write()` runs `argaddr(1, &p)`, `argint(2, &n)` and `argfd(0, 0, &f)`. `argfd()` rejects a descriptor outside the range from zero to `NOFILE - 1` or one that is not open; `filewrite()` rejects a negative `n`; and the pointer `p` is not checked until `writei()`, `pipewrite()` or `consolewrite()` copy from it. Figure 5 follows `write(3, 0x3000, 512)` along that path.

![The path of the arguments of write(3, 0x3000, 512). At the top, the trapframe of the process with a0 = 3, a1 = 0x3000, a2 = 512 and a7 = the number of write. syscall() reads a7 and calls sys_write(). sys_write() calls argaddr(1), argint(2) and argfd(0), each reading the trapframe through argraw(). argfd checks that 3 is an open descriptor. sys_write() calls filewrite(f, 0x3000, 512), which checks that 512 is not negative and calls writei(ip, 1, 0x3000, off, 512) for a file. writei() calls either_copyin(), which calls copyin(p->pagetable, p->sz, ...), where walkaddr() checks the pointer, page by page.](figures/argpath.svg)

*Figure 5. The three arguments of a `write` call, from the trapframe to the checks that use them. The pointer is the last thing checked, inside `copyin()`.*

**Arguments that point to more arguments.** `exec(path, argv)` passes a pointer to an array of pointers, each to a string. Two helpers read such data:

```c id="fetch-up"
int
fetchaddr(uint64 addr, uint64 *ip)
{
  struct proc *p = myproc();
  if (addr >= p->sz ||
      addr + sizeof(uint64) > p->sz) // both tests needed, in case of overflow
    return -1;
  if (copyin(p->pagetable, p->sz, (char *)ip, addr, sizeof(*ip)) != 0)
    return -1;
  return 0;
}

// Fetch the nul-terminated string at addr from the current process.
// Returns length of string, not including nul, or -1 for error.
int
fetchstr(uint64 addr, char *buf, int max)
{
  struct proc *p = myproc();
  if (copyinstr(p->pagetable, p->sz, buf, addr, max) < 0)
    return -1;
  return strlen(buf);
}
```

Both functions: `fetchaddr()` and `fetchstr()` in [kernel/syscall.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/syscall.c#L11-L32).

`fetchaddr()` reads one 8-byte word. Its two tests together say that all 8 bytes lie below `p->sz`. With a process of 12288 bytes, an `addr` of 12284 passes the first test but fails the second, because $12284 + 8 = 12292$ is beyond the end. The first test alone is not enough, and neither is the second, because `addr + 8` is computed modulo $2^{64}$. For `addr` equal to $2^{64} - 4$, the sum wraps around to 4, which is below `p->sz`, so only the first test catches it.

`fetchstr()` copies a string with `copyinstr()` and returns its length. `argstr(n, buf, max)` combines `argaddr()` and `fetchstr()`: it fetches argument `n` as an address and copies the string it points to.

`sys_exec()` uses all of them. It copies the path with `argstr(0, path, MAXPATH)`, takes the array address with `argaddr(1, &uargv)`, and then for each `i` reads the pointer at `uargv + 8*i` with `fetchaddr()`, stops at a null pointer, allocates a page for the string and copies it with `fetchstr(uarg, argv[i], PGSIZE)`. The kernel's array has `MAXARG` slots, 32, and one of them must hold the null pointer, so a program can pass at most 31 arguments; a longer list makes the call fail.

The site shows [argraw()](xv6:kernel/syscall.c#argraw) and its neighbours in `kernel/syscall.c` with a note on each line.

<Quiz id="q6" />

## either_copyout and either_copyin {#either-copy}

Some kernel functions copy data for both sides. [`readi()`](/xv6-inodes#readi-writei) reads bytes from a file's blocks; `read()` asks it to put them in a user buffer, while the kernel itself uses it to read directory entries and ELF headers into kernel variables. The console's read and write functions take the same kind of flag, because every driver in the device table has that interface. These functions call one of two helpers:

```c id="either-up"
int
either_copyout(int user_dst, uint64 dst, void *src, uint64 len)
{
  struct proc *p = myproc();
  if (user_dst) {
    return copyout(p->pagetable, p->sz, dst, src, len);
  } else {
    memmove((char *)dst, src, len);
    return 0;
  }
}
```

Full function: [`either_copyout()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L646-L656). [`either_copyin()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L661-L671) is the same with `copyin()`.

With the flag set, `dst` is a user virtual address of the current process and goes through `copyout()`. With the flag clear, `dst` is a kernel address and a plain `memmove()` does the job. `fileread()` and `filewrite()` always pass 1; `dirlookup()` and `kexec()` pass 0 when they call `readi()`.

The flag must never come from the user. A program that could make the kernel take the kernel branch with its own `dst` would get exactly the unchecked write of the first section.

**Return values differ by file type.** The copy functions report failure with `-1`, but each caller turns that into its own result:

- `readi()` returns `-1`, so `read()` on a file returns `-1`. `writei()` returns the bytes written before the failure, and `filewrite()` turns any short write into `-1`.
- [`consolewrite()`](/xv6-console-and-uart#output-paths) copies 32 bytes at a time and, when a copy fails, stops and returns how many bytes it had already sent, so `write(1, bad, 8)` to the console returns 0.
- [`pipewrite()`](/xv6-pipes#pipewrite) and [`piperead()`](/xv6-pipes#piperead) copy one byte at a time. When a copy fails, they return `-1` if it was the first byte and otherwise the count copied so far.

A program that checks only for `-1` after writing a bad pointer to the console will miss the failure.

**A copy that cannot use copyout.** [`loadseg()`](/xv6-exec#loadseg) in `kernel/exec.c` loads program text into the new page table. Text pages lack `PTE_W`, so `copyout()` would refuse them. `loadseg()` therefore calls `walkaddr()` itself for each page and passes the physical address to `readi()` with the flag clear, reading straight into the frame through the direct map.

## Bad pointers on a real kernel {#bad-pointers}

The program below passes a series of bad and unusual pointers to `read()` and `write()` and prints what each call returns. `KERNBASE` and `TRAPFRAME` come from `kernel/memlayout.h`; `guard` is the page below the stack, computed from the address of a local variable; and `lazy` is a heap page that `sbrklazy()` promised without mapping it.

```c title="badptr.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "kernel/riscv.h"
#include "kernel/memlayout.h"
#include "user/user.h"

int
main(void)
{
  int in = open("README", O_RDONLY);
  int out = open("junk", O_CREATE | O_WRONLY);
  char *guard = (char *)(PGROUNDDOWN((uint64)&in) - PGSIZE);
  char *lazy = sbrklazy(PGSIZE);
  printf("read into KERNBASE:      %d\n", read(in, (char *)KERNBASE, 8));
  printf("read into TRAPFRAME:     %d\n", read(in, (char *)TRAPFRAME, 8));
  printf("read into guard page:    %d\n", read(in, guard, 8));
  printf("read into main's code:   %d\n", read(in, (char *)main, 8));
  printf("write from KERNBASE:     %d\n", write(out, (char *)KERNBASE, 8));
  printf("write from TRAPFRAME:    %d\n", write(out, (char *)TRAPFRAME, 8));
  printf("write from main's code:  %d\n", write(out, (char *)main, 8));
  printf("console from KERNBASE:   %d\n", write(1, (char *)KERNBASE, 8));
  printf("read into lazy page:     %d\n", read(in, lazy, 8));
  printf("the lazy page now holds: %s\n", lazy);
  exit(0);
}
```

> [!REALRUN] On a real machine
> The unpatched kernel at the series' commit, booted under QEMU with one hart and `badptr` added to the file system:
>
> ```text id="badptr-out"
> $ badptr
> read into KERNBASE:      -1
> read into TRAPFRAME:     -1
> read into guard page:    -1
> read into main's code:   -1
> write from KERNBASE:     -1
> write from TRAPFRAME:    -1
> write from main's code:  8
> console from KERNBASE:   0
> read into lazy page:     8
> the lazy page now holds: xv6 is a
> ```

Each line matches a test from Figure 2:

- `KERNBASE` fails in `walkaddr()` because the user page table has no path to it, and `vmfault()` refuses it because it lies above `p->sz`.
- `TRAPFRAME` passes `PTE_V`, fails on `PTE_U`, and lies above `p->sz` as well.
- The guard page fails on `PTE_U`. It lies below `p->sz`, but `vmfault()` sees that it is already mapped and refuses to map it again.
- `main`'s page passes `walkaddr()`, so reading from it works and writing into it fails the `PTE_W` test.
- The console write fails in `copyin()` like the others, and `consolewrite()` reports the 0 bytes it sent.
- The lazy page has no PTE yet, so `walkaddr()` refuses it, but it lies below `p->sz` and is unmapped, so `vmfault()` maps a zeroed page and the copy goes ahead. The failed reads before it did not move the file offset, so it receives the first 8 bytes of `README`.

## What each check protects {#security}

The tests are easy to read one at a time. It helps to ask what a hostile program could do if each one were missing.

- **Without `walkaddr()` at all**, so that the kernel stored through user pointers, any `read()` into a kernel address would overwrite kernel memory with file contents of the program's choosing. That is the classic route to taking over a kernel.
- **Without the `PTE_U` test**, a program could read the trapframe through `write()`, and with it the kernel's `satp`, the address of its own kernel stack and the address of `usertrap()`; the [lab](#lab) does exactly that. Kernels that place their code and data at random addresses treat such values as secrets. The program could also write the trapframe through `read()`. In xv6 that does little harm, because [`prepare_return()`](/xv6-usertrap-and-return#prepare-return) rewrites the four kernel fields before every return to user space and the other fields are the program's own registers, but the kernel would be doing for the program something the hardware forbids it, and any later code that trusted a trapframe field would become a hole.
- **Without the `PTE_W` test**, `read()` could change a program's text. In xv6 every process has its own copy of its text, so a program could only damage itself; in a kernel that shares text pages between processes, as most kernels do, one program could change the code another one runs.
- **Without the limit in `copyinstr()`**, a long string would overflow a kernel stack buffer.

**Read user data once.** A kernel must read each piece of user data once, into kernel memory, and then check and use only that copy. If it checked a value in user memory and later read it again, another thread of the same program could change the value in between. This time-of-check-to-time-of-use race is called a double fetch when the two reads are of user memory. xv6 follows the rule: `sys_exec()` reads each `argv` pointer once with `fetchaddr()` and uses the copy, and every path is copied into `path` before `namei()` looks at it. In xv6 the race could not happen anyway, because a process has one thread and no other process can map its pages, but kernels with threads have had real bugs of this kind.

The same property explains why `copyout()` may hold `pa0` across the `memmove()`. Only the process itself changes its page table, through `sbrk()`, `exec()` or a fault on a lazy page, and while it is inside this system call it frees none of its pages, so the frame cannot be freed in the middle of the copy.

**What SUM would change.** Setting SUM alone would change nothing in xv6, because the page table that is loaded while the kernel runs has no user pages to reach. SUM helps a kernel that runs on a page table mapping both itself and the current program, as Linux does. Such a kernel can set SUM and load and store through user pointers directly, and the MMU applies the PTE checks itself. The copy is faster, but SUM grants access without confining it: the kernel must still check that each pointer lies in user space, because the MMU translates kernel addresses just as readily, and one forgotten check reopens the first hole in this list. The kernel must also recover from a page fault in the middle of a copy instead of panicking. In xv6, kernel code that forgot `copyin()` and used a user address directly would fault at once, so the mistake shows up the first time the code runs. The site's [concept page on copying across the boundary](xv6:concept/copyin-copyout) links a lab that rebuilds xv6's copies the other way and measures whether the change pays off.

<Quiz id="q7" />

> [!DEEPER] Going deeper
> **How Linux does it.** Linux's `copy_from_user()` and `copy_to_user()` first check with `access_ok()` that the whole range lies in the user half of the address space, then copy with ordinary loads and stores on the current page table, which maps both user and kernel. On RISC-V the copy routine sets SUM just for the copy and clears it afterwards; on x86 the same job is done by the SMAP feature with the `stac` and `clac` instructions. A bad user address is not looked up in software. It causes a page fault, and the fault handler finds the faulting instruction in an exception table and resumes at a fix-up that returns an error. The trade-off is speed (no software walk per page) against a larger and subtler mechanism.
>
> **The older signatures.** In the slightly older xv6 that the RISC-V xv6 book describes, `copyout(pagetable, dstva, src, len)`, `copyin()` and `copyinstr()` take no size argument, and `vmfault(pagetable, va, read)` compares the address with `myproc()->sz` and maps the new page into `myproc()->pagetable`. That is wrong for `kexec()`, which copies into a page table that is not yet the process's. The current code passes the page table and its size explicitly, and it also lets `copyinstr()` fill lazily grown pages, which the older one refused.

## Lab: removing the PTE_U test {#lab}

This lab runs on your own checkout of upstream xv6 at the series' commit. It removes the one test that separates the trapframe from the program, reads a kernel value through `write()`, and writes into the trapframe through `read()`.

**Read.** [`walkaddr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/vm.c#L121-L139) and [the lines of prepare_return](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L116-L119) that fill in the kernel fields of the trapframe before every return to user space. The first of these fields, at offset zero, is `kernel_satp`.

**Run.** Save this program as `user/leak.c`, add `$U/_leak\` to `UPROGS` in the `Makefile`, and boot with `make qemu`:

```c title="leak.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "kernel/riscv.h"
#include "kernel/memlayout.h"
#include "user/user.h"

int
main(void)
{
  uint64 word = 0;
  int fd = open("satp", O_CREATE | O_WRONLY);
  int n = write(fd, (char *)TRAPFRAME, 8);
  close(fd);
  fd = open("satp", O_RDONLY);
  read(fd, &word, 8);
  printf("write from TRAPFRAME: %d, first word 0x%lx\n", n, word);
  fd = open("README", O_RDONLY);
  printf("read into TRAPFRAME: %d\n", read(fd, (char *)TRAPFRAME, 8));
  exit(0);
}
```

**Observe.** Both calls are refused, and the file stays empty:

```text id="leak-out"
$ leak
write from TRAPFRAME: -1, first word 0x0
read into TRAPFRAME: -1
```

**Change.** Delete the `PTE_U` test from `walkaddr()`:

```diff id="nouser-diff"
--- a/kernel/vm.c
+++ b/kernel/vm.c
@@ -132,8 +132,6 @@
     return 0;
   if ((*pte & PTE_V) == 0)
     return 0;
-  if ((*pte & PTE_U) == 0)
-    return 0;
   pa = PTE2PA(*pte);
   return pa;
 }
```

**Check.** Rebuild, boot and run `leak` again. The kernel now copies the first word of the trapframe into the file:

> [!REALRUN] On a real machine
> The patched kernel under QEMU with one hart:
>
> ```text id="leak-patched-out"
> $ leak
> write from TRAPFRAME: 8, first word 0x8000000000087FFF
> read into TRAPFRAME: 8
> ```
>
> The top four bits, 8, select Sv39, and the low bits are the physical page number of the kernel's root page table, 0x87fff, so the table sits at 0x87fff000, the highest page of the 128 MiB of RAM. `kvmmake()` allocates it first, and `kalloc()` hands out the highest free page first.

The first line is [the kernel's `satp`](/xv6-kernel-page-table#paging-on), read by an ordinary user program. The second line shows that the program can also write the trapframe: eight bytes of `README` landed on `kernel_satp`. The program still runs, because `prepare_return()` writes the four kernel fields again before every return to user space, so `uservec` never sees the damage. Put the test back when you are done.

The trapframe that this lab reaches into is the subject of the next chapter, [The trampoline and uservec](/xv6-trampoline-and-uservec), which shows how the trap code saves the registers that `argraw()` reads and loads the kernel values that the leak exposed.

<Quiz id="q8" />
