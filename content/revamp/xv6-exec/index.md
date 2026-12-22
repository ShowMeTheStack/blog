---
title: "exec: Loading an ELF File and Building the User Stack"
slug: "xv6-exec"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 replaces the program a process runs: kexec() checks the ELF header, maps and fills each segment, turns ELF flags into PTE bits, lays the arguments out on a new stack, and changes the process only when nothing can fail any more."
tags: [xv6, risc-v, exec, elf, loader, user-stack, argv, kernel]
series: "xv6"
series_order: 15
teaches: [xv6-kexec, xv6-elf-headers, xv6-loadseg, xv6-flags2perm, xv6-user-stack-argv, xv6-exec-commit-point]
mentions: [exec-family, elf-format, loaders-linkers, riscv-lp64-calling-convention]
prerequisites: [xv6-fork-exit-wait-kill, system-calls]
merged_from: []
---

After [`fork()`](/xv6-fork-exit-wait-kill#kfork), the child runs the same program as its parent. To run a different program it calls `exec`, which throws away the process's user memory and builds a new address space from an executable file. The process keeps its PID, its parent, its open files and its current directory. That is what lets [the shell set up a redirection](/xv6-shell-running-commands#redirection) in the child and then start the command, which inherits it. Figure 1 shows which parts of the process change.

![A struct proc drawn as a list of fields in two groups. Kept by exec: pid, parent, state and killed, the kernel stack, the open file table ofile, the current directory cwd, and the trapframe page itself. Replaced by exec: the page table with all user memory, the size sz, the name, and four saved registers in the trapframe: epc becomes the ELF entry point, sp the new stack pointer, a1 the address of argv, and a0 the value argc, written by the system-call return.](figures/keep-replace.svg)

*Figure 1. What exec keeps and what it replaces in struct proc.*

This chapter reads the kernel side of the call, [`kexec()`](xv6:kernel/exec.c#kexec) in `kernel/exec.c`, about 120 lines, in the order it runs: the ELF header, the segments, the permission bits, the user stack with the arguments, and the commit at the end, which is the only step that changes the running process.

**Prerequisites:** [fork, exit, wait and kill](/xv6-fork-exit-wait-kill) for the process that calls `exec`; [a user address space](/xv6-user-address-space) for [`uvmalloc()`](/xv6-user-address-space#uvmalloc) and [the stack guard page](/xv6-user-address-space#guard); [struct proc](/xv6-struct-proc#proc-pagetable) for `proc_pagetable()`; [copyin and copyout](/xv6-copyin-and-copyout) for [`copyout()`](/xv6-copyin-and-copyout#copyout) and [`walkaddr()`](/xv6-copyin-and-copyout#walkaddr); and from the operating systems series, [the exec family](/processes-creating-processes#exec) and [how a loader turns a file into a process](/system-calls#linkers-loaders).

## From exec() to kexec() {#entry}

A user program calls `exec(path, argv)` with a path and an array of string pointers that ends in a null pointer, both in user memory. The handler `sys_exec()` copies all of it into the kernel before `kexec()` runs:

```c id="sys-exec-up"
uint64
sys_exec(void)
{
  char path[MAXPATH], *argv[MAXARG];
  // ...
  memset(argv, 0, sizeof(argv));
  for (i = 0;; i++) {
    if (i >= NELEM(argv)) {
      goto bad;
    }
    if (fetchaddr(uargv + sizeof(uint64) * i, (uint64 *)&uarg) < 0) {
      goto bad;
    }
    if (uarg == 0) {
      argv[i] = 0;
      break;
    }
    argv[i] = kalloc();
    if (argv[i] == 0)
      goto bad;
    if (fetchstr(uarg, argv[i], PGSIZE) < 0)
      goto bad;
  }
  // ...
}
```

Full function: [`sys_exec()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L458-L499).

The path goes into `path`, a 128-byte array on the kernel stack. The loop reads the user's pointers one at a time with `fetchaddr()` and stops at the null pointer. Each string gets a whole page of its own from `kalloc()`, filled by `fetchstr()`, so one argument may be up to 4096 bytes long, its terminating zero included. The kernel array `argv` has `MAXARG` slots, 32, and one of them must hold the final null pointer, so at most 31 arguments get through, `argv[0]` included. A 32nd argument sends `sys_exec()` to `bad` before `kexec()` is called. After `kexec()` returns, whether it succeeded or failed, `sys_exec()` frees the argument pages.

Copying first means that `kexec()` works only with kernel strings. It can measure them with `strlen()` and hand them to `copyout()`, which copies from kernel memory into any page table. Each user pointer is read once, by [functions that check it against the process size](/xv6-copyin-and-copyout#arguments), so a bad pointer makes `exec` fail before any work is done.

`kexec()` has one other caller. The first process has no program to run, and [`forkret()`](xv6:kernel/proc.c#forkret) calls `kexec()` for it with the path `/init` and a kernel array of one string; [the first process](/xv6-first-process#kexec-init) follows that path. `kexec()` itself never counts its arguments against a limit. It stores the address of each string in `ustack[MAXARG]`, a local array, and relies on its callers to pass at most 31. Both do, so the bound is enforced in `sys_exec()`.

`kexec()` works in four phases, which Figure 5 in [the commit section](#commit) draws. It opens the file and checks the header, loads the segments into a new page table, builds the user stack, and finally commits: it installs the new image and frees the old one. Everything before the commit can fail, and every failure leaves the calling program as it was.

## The ELF header {#elf-header}

An xv6 executable is an ELF file, built by the same cross compiler that builds the kernel. A file starts with a header; the header says where the table of program headers is; and each program header describes one segment, a range of the file that is to appear at some address in memory. The format also has section headers (`.text`, `.data`, `.bss` and so on), but those serve the linker and the debugger. A loader needs only the segments, and `kexec()` never reads a section header. xv6 declares the two structures it needs in `kernel/elf.h`:

```c id="elfhdr-up"
#define ELF_MAGIC 0x464C457FU // "\x7FELF" in little endian

// File header
struct elfhdr {
  uint magic; // must equal ELF_MAGIC
  uchar elf[12];
  ushort type;
  ushort machine;
  uint version;
  uint64 entry;
  uint64 phoff;
  uint64 shoff;
  uint flags;
  ushort ehsize;
  ushort phentsize;
  ushort phnum;
  ushort shentsize;
  ushort shnum;
  ushort shstrndx;
};
```

Source: [`kernel/elf.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/elf.h#L3-L22).

The fields add up to 64 bytes, the size of the header of a 64-bit ELF file. The standard calls the first 16 bytes the identification array; xv6 reads the first four of them as one `uint` called `magic` and keeps the other twelve, which give the class, the byte order and the version, as `elf[12]`. `kexec()` uses four fields: `magic` to recognise the file, `phoff` and `phnum` to find the program headers, and `entry`, the address of the first instruction.

Every ELF file starts with four bytes: 0x7F and the letters `E`, `L` and `F`, whose codes are 0x45, 0x4C and 0x46 in ASCII. RISC-V is little-endian, so when the kernel loads them as one 32-bit number, the byte at the lowest address becomes the least significant one:

$$
\begin{aligned}
\text{magic} &= \texttt{0x46}\cdot 2^{24} + \texttt{0x4C}\cdot 2^{16}\\
&\quad + \texttt{0x45}\cdot 2^{8} + \texttt{0x7F}.
\end{aligned}
$$

That sum is `ELF_MAGIC`. Written in hex, the constant shows the four bytes in the reverse of their order in the file. Here is the start of `kexec()`, which opens the file and checks it:

```c id="kexec-open-up"
  begin_op();

  // Open the executable file.
  if ((ip = namei(path)) == 0) {
    end_op();
    return -1;
  }
  ilock(ip);

  // Read the ELF header.
  if (readi(ip, 0, (uint64)&elf, 0, sizeof(elf)) != sizeof(elf))
    goto bad;

  // Is this really an ELF file?
  if (elf.magic != ELF_MAGIC)
    goto bad;

  if ((pagetable = proc_pagetable(p)) == 0)
    goto bad;
```

Source: [`kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L39-L57), the first lines of the body of [`kexec()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L27-L150).

`namei()` turns the path into an inode, and `ilock()` locks it and reads it from the disk if needed. `readi()` copies 64 bytes from offset 0 of the file into the local variable `elf`; its second argument, 0, says that the destination is a kernel address. A file shorter than a header, or one that does not start with the magic number, sends the function to `bad`. That is all the checking of the header. `kexec()` does not look at `type`, `machine` or the class byte. A 32-bit or big-endian ELF file passes this test and is then misread by the code that follows. A 64-bit file built for another processor is loaded faithfully, and the process dies on the first instruction the hart cannot decode.

The last step creates the page table of the new image. [`proc_pagetable()`](/xv6-struct-proc#proc-pagetable) returns a table that maps only the trampoline and the trapframe at the top of the address space. The trapframe mapping points at `p->trapframe`, the page the process already has, so the old table and the new one share that page.

The `begin_op()` at the top starts a file-system transaction, and every way out of the file-system part ends it with `end_op()`. `kexec()` only reads the file, but the final `iunlockput()` may drop the last reference to an inode. If the file was unlinked while `exec` had it open, dropping that reference frees the inode and its blocks on the disk, and xv6 allows disk writes only inside a transaction of [the log](/xv6-logging#callers).

<Quiz id="q1" />

## Program headers and the load loop {#segments}

The program header table is an array of `elf.phnum` entries of this form, starting at byte `elf.phoff` of the file:

```c id="proghdr-up"
struct proghdr {
  uint32 type;
  uint32 flags;
  uint64 off;
  uint64 vaddr;
  uint64 paddr;
  uint64 filesz;
  uint64 memsz;
  uint64 align;
};

// Values for Proghdr type
#define ELF_PROG_LOAD 1

// Flag bits for Proghdr flags
#define ELF_PROG_FLAG_EXEC  1
#define ELF_PROG_FLAG_WRITE 2
#define ELF_PROG_FLAG_READ  4
```

Source: [`kernel/elf.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/elf.h#L25-L42).

A header of type `ELF_PROG_LOAD` asks the loader to make `memsz` bytes of memory appear at virtual address `vaddr`, to fill the first `filesz` of them with the bytes at offset `off` of the file, and to leave the rest zero. The rest is the segment's bss, the zero-initialised variables, which take no room in the file. `flags` gives the permissions. xv6 ignores `paddr` and `align`, and it skips headers of every other type. Each entry is 56 bytes. The loop reads one header at a time and loads its segment before it reads the next:

```c id="load-loop-up"
  // Load program into memory.
  for (i = 0, off = elf.phoff; i < elf.phnum; i++, off += sizeof(ph)) {
    if (readi(ip, 0, (uint64)&ph, off, sizeof(ph)) != sizeof(ph))
      goto bad;
    if (ph.type != ELF_PROG_LOAD)
      continue;
    if (ph.memsz < ph.filesz)
      goto bad;
    if (ph.vaddr + ph.memsz < ph.vaddr)
      goto bad;
    if (ph.vaddr % PGSIZE != 0)
      goto bad;
    uint64 sz1;
    if ((sz1 = uvmalloc(pagetable, sz, ph.vaddr + ph.memsz,
                        flags2perm(ph.flags))) == 0)
      goto bad;
    sz = sz1;
    if (loadseg(pagetable, ph.vaddr, ip, ph.off, ph.filesz) < 0)
      goto bad;
  }
  iunlockput(ip);
  end_op();
  ip = 0;
```

Source: [`kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L59-L81).

The three checks before `uvmalloc()` protect the kernel from a malformed file. If `filesz` were larger than `memsz`, `loadseg()` would copy file bytes into pages that `uvmalloc()` never mapped, and it panics when it finds a missing page. If `vaddr + memsz` wrapped around past $2^{64}$, the end would look small and the same thing would happen. And `loadseg()` needs `vaddr` to start a page, for a reason [the loadseg section](#loadseg) gives. A file that fails a check makes `exec` return -1. Without the checks, any user could crash the kernel with a crafted file.

[`uvmalloc()`](/xv6-user-address-space#uvmalloc) grows the new address space from the current size `sz` up to the end of the segment, mapping zeroed pages with the permissions that `flags2perm()` computes. Because it always starts at `sz`, which begins at 0, the loop assumes that the segments come in increasing address order. A gap between two segments is mapped as well, with the permissions of the later one. The linker script for user programs, `user/user.ld`, puts the code at address 0 and the data at the next page boundary, so xv6's own programs have no gaps.

The result goes into `sz1` first and is copied to `sz` only on success. `uvmalloc()` returns 0 when it fails, after giving back the pages it took. Writing 0 into `sz` would make the cleanup at `bad` think that nothing was mapped, and the pages of the earlier segments would leak.

Take an example program with two segments. Its code segment is 0x1800 bytes at address 0, with permissions R and X. Its data segment starts at 0x2000, with 0x100 bytes of initialised data in the file and a `memsz` of 0x900, so 0x800 bytes of bss, with permissions R and W.

1. `uvmalloc(pagetable, 0, 0x1800, ...)` maps the pages at 0x0 and 0x1000 and returns 0x1800 as the new size.
2. `loadseg()` copies the 0x1800 code bytes from the file into those two pages.
3. `uvmalloc(pagetable, 0x1800, 0x2900, ...)` rounds 0x1800 up to 0x2000, maps one page there and returns 0x2900 as the new size.
4. `loadseg()` copies 0x100 bytes to the start of that page. The 0x800 bytes of bss after them are already zero.

After the loop `sz` is 0x2900, and three pages hold the program. The loop then drops the inode's lock and its reference with `iunlockput()` and ends the transaction. The rest of `kexec()` touches only memory.

![On the left, the example file as a column with offset 0 at the top: the 64-byte ELF header at 0x0, two 56-byte program headers at 0x40, the code bytes at file offset 0x1000, 0x1800 bytes long, and the data bytes at offset 0x3000, 0x100 bytes long. On the right, the new address space with address 0 at the top: the code pages at 0x0 and 0x1000 marked R X U, the data page at 0x2000 marked R W U, holding 0x100 bytes from the file followed by 0x800 bytes of bss and then unused zeros, then the guard page at 0x3000 and the stack page at 0x4000, and sz = 0x5000 at the bottom. Arrows lead from the code bytes to address 0 and from the data bytes to 0x2000; the headers are not loaded.](figures/elf-to-memory.svg)

*Figure 2. The example program in its file and in memory after exec. Only the segments are copied; the headers stay in the file.*

<Quiz id="q2" />

## flags2perm: ELF flags to PTE bits {#flags2perm}

The ELF flags and the PTE bits both describe read, write and execute permission, at different bit positions. [`flags2perm()`](xv6:kernel/exec.c#flags2perm) translates:

```c id="flags2perm-up"
int
flags2perm(int flags)
{
  int perm = 0;
  if (flags & 0x1)
    perm = PTE_X;
  if (flags & 0x2)
    perm |= PTE_W;
  return perm;
}
```

Full function: [`flags2perm()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L13-L22).

ELF's execute flag is bit 0 (value 1) and its write flag is bit 1 (value 2). In a [RISC-V page-table entry](/riscv-sv39-page-tables#pte), R is bit 1, W is bit 2, X is bit 3 and U is bit 4. The function turns ELF's X into `PTE_X` and ELF's W into `PTE_W`. It ignores ELF's R flag (value 4) because it does not need it: `uvmalloc()` adds `PTE_R | PTE_U` to whatever it is given, and `mappages()` adds `PTE_V`. A code segment with flags R and X, value 5, is therefore mapped R, X and U. A data segment with R and W, value 6, is mapped R, W and U.

![Six rows, each an ELF flag or a source on the left, an arrow labelled with the function that sets the bit, and a PTE bit on the right. ELF X = 1 goes through flags2perm() to PTE_X, bit 3. ELF W = 2 goes through flags2perm() to PTE_W, bit 2. ELF R = 4 has no arrow and is marked ignored. For any segment uvmalloc() sets PTE_R, bit 1, and PTE_U, bit 4, and for any page mappages() sets PTE_V, bit 0. Below, two worked rows: a code segment with flags 5 becomes R X U V, and a data segment with flags 6 becomes R W U V.](figures/flags2perm.svg)

*Figure 3. flags2perm() moves two flags to new bit positions; uvmalloc() and mappages() add R, U and V.*

Two consequences follow. Every user page is readable, even if the file asks for an execute-only segment. And a segment whose flags hold W and X together is mapped writable and executable at once, so the program can write instructions into it and run them. xv6 accepts such a file. Kernels that enforce a W^X policy refuse to map a page that is both.

<Quiz id="q3" />

## loadseg: copying a segment page by page {#loadseg}

The segment's pages are mapped in the new page table, which is not the one in `satp`: the kernel runs on its own page table, and the new one is not installed anywhere yet. [`loadseg()`](xv6:kernel/exec.c#loadseg) therefore copies through physical addresses:

```c id="loadseg-up"
static int
loadseg(pagetable_t pagetable, uint64 va, struct inode *ip, uint offset,
        uint sz)
{
  uint i, n;
  uint64 pa;

  for (i = 0; i < sz; i += PGSIZE) {
    pa = walkaddr(pagetable, va + i);
    if (pa == 0)
      panic("loadseg: address should exist");
    if (sz - i < PGSIZE)
      n = sz - i;
    else
      n = PGSIZE;
    if (readi(ip, 0, (uint64)pa, offset + i, n) != n)
      return -1;
  }

  return 0;
}
```

Full function: [`loadseg()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L156-L176).

For each page of the segment, `walkaddr()` looks up the physical page that `uvmalloc()` just mapped at `va + i`. The kernel maps all of RAM at the same addresses, so it can use that physical address directly as the destination of `readi()`. Every page gets 4096 bytes from the file except the last, which gets what is left. A short read means the file is shorter than its header claimed, and the function returns -1.

`walkaddr()` returns the physical address of the start of the page that holds `va + i`, without the offset inside the page. The copy is right only when `va + i` is itself the start of a page; then the 4096 bytes fill exactly that physical page. This is why `vaddr` must be page aligned. A segment that started in the middle of a page would land at the start of it instead, and a copy running on past the end of the page would write into whichever physical page came next, which is unrelated to the next virtual page. The file offset has no such limit, since `readi()` can start at any byte.

`loadseg()` reads only `filesz` bytes, and nothing in `kexec()` zeroes the bss. The zeros come from `uvmalloc()`, which clears every page it maps before the copy, so the part of a page that the copy does not reach reads as 0. The panic cannot be reached with a file that passed the checks of the load loop, because they guarantee that `uvmalloc()` mapped every page from `vaddr` to `vaddr + filesz`.

> [!REALRUN] On a real machine
> The program headers of `echo` from the series' commit, built by the RISC-V GNU toolchain, next to what `kexec()` does with them. The patch adds two `printk()` calls to `kexec()`, one per loaded segment and one for the finished stack:
>
> ```diff id="kexec-diff"
> --- a/kernel/exec.c
> +++ b/kernel/exec.c
> @@ -75,6 +75,8 @@
>      sz = sz1;
>      if (loadseg(pagetable, ph.vaddr, ip, ph.off, ph.filesz) < 0)
>        goto bad;
> +    printk("kexec: load 0x%lx filesz 0x%lx memsz 0x%lx flags %d\n",
> +           ph.vaddr, ph.filesz, ph.memsz, ph.flags);
>    }
>    iunlockput(ip);
>    end_op();
> @@ -122,6 +124,7 @@
>    // argc is returned via the system call return
>    // value, which goes in a0.
>    p->trapframe->a1 = sp;
> +  printk("kexec: sz 0x%lx sp 0x%lx argc %ld\n", sz, sp, argc);
>  
>    // Save program name for debugging.
>    for (last = s = path; *s; s++)
> ```
>
> ```text id="readelf-l-out"
> Program Headers:
>   Type           Offset             VirtAddr           PhysAddr
>                  FileSiz            MemSiz              Flags  Align
>   RISCV_ATTRIBUT 0x000000000000775e 0x0000000000000000 0x0000000000000000
>                  0x0000000000000074 0x0000000000000000  R      0x1
>   LOAD           0x0000000000001000 0x0000000000000000 0x0000000000000000
>                  0x0000000000000939 0x0000000000000939  R E    0x1000
>   LOAD           0x0000000000002000 0x0000000000001000 0x0000000000001000
>                  0x0000000000000000 0x0000000000000020  RW     0x1000
>   GNU_STACK      0x0000000000000000 0x0000000000000000 0x0000000000000000
>                  0x0000000000000000 0x0000000000000000  RW     0x10
> ```
>
> ```text id="realecho-out"
> $ echo a bc
> kexec: load 0x0 filesz 0x939 memsz 0x939 flags 5
> kexec: load 0x1000 filesz 0x0 memsz 0x20 flags 6
> kexec: sz 0x4000 sp 0x3fb0 argc 3
> a bc
> ```
>
> `kexec()` skips the two headers that are not `LOAD`. The code segment lands at address 0, as in the example. The data segment has no bytes in the file at all: its 0x20 bytes are all bss, which `uvmalloc()` has already zeroed. The stack ends at 0x4000, and `sp` is 0x3fb0, 80 bytes below it, as Figure 4 will show for a command of the same shape. The header also names the entry point, and the symbol table says what sits there:
>
> ```text id="readelf-h-out"
>   Entry point address:               0x7c
> ```
>
> ```text id="sym-out"
> 0000000000000000 main
> 000000000000007c start
> ```
>
> The program starts at `start`, and `main` is the first function in the file, at the lowest address.

<Quiz id="q4" />

## The stack and the argument strings {#stack}

When the segments are in place, `kexec()` adds the stack: two pages at the next page boundary, the lower of which becomes a guard page.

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

Source: [`kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L86-L97).

`USERSTACK` is 1, so `uvmalloc()` maps two pages, both readable, writable and user-accessible. `uvmclear()` then removes `PTE_U` from the lower one, the guard page of [the user address space chapter](/xv6-user-address-space#guard). The guard page stays mapped, but any user access to it faults, and the kernel kills the process. It sits between the stack and the program's data, so a recursion that runs off the bottom of the stack page faults there instead of overwriting the data and bss below it. One page is a thin guard: a function whose frame is larger than a page can move `sp` past it and write into the data without touching the guard at all. The heap is on the other side: `sbrk()` grows the process upwards from `sz`, the top of the stack.

For the example program, `sz` rounds up from 0x2900 to 0x3000, the next page boundary. The guard page is 0x3000 to 0x3fff, the stack page 0x4000 to 0x4fff, and `sz` ends at 0x5000, the top of the stack page. The stack pointer `sp` starts there, at the top, and `stackbase`, 0x4000, is the lowest address it may reach. Next come the argument strings:

```c id="push-strings-up"
  // Copy argument strings into new stack, remember their
  // addresses in ustack[].
  for (argc = 0; argv[argc]; argc++) {
    sp -= strlen(argv[argc]) + 1;
    sp -= sp % 16; // riscv sp must be 16-byte aligned
    if (sp < stackbase)
      goto bad;
    if (copyout(pagetable, sz, sp, argv[argc], strlen(argv[argc]) + 1) < 0)
      goto bad;
    ustack[argc] = sp;
  }
  ustack[argc] = 0;
```

Source: [`kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L99-L110).

For each string the loop moves `sp` down by the length of the string plus its terminating zero, rounds `sp` down to a multiple of 16, and checks that it is still inside the stack page. Then [`copyout()`](/xv6-copyin-and-copyout#copyout) copies the string into the new page table at `sp`. `copyout()` walks whichever page table it is given, so the new table need not be active. Its second argument, `sz`, is the size of the new image, which tells `copyout()` how far the process's memory reaches. The address of each copy is kept in `ustack[]`, and after the loop `ustack[argc]` is set to 0. Then the array itself is pushed:

```c id="push-argv-up"
  // push a copy of ustack[], the array of argv[] pointers.
  sp -= (argc + 1) * sizeof(uint64);
  sp -= sp % 16;
  if (sp < stackbase)
    goto bad;
  if (copyout(pagetable, sz, sp, (char *)ustack, (argc + 1) * sizeof(uint64)) <
      0)
    goto bad;

  // a0 and a1 contain arguments to user main(argc, argv)
  // argc is returned via the system call return
  // value, which goes in a0.
  p->trapframe->a1 = sp;
```

Source: [`kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L112-L124).

The array has `argc + 1` pointers of 8 bytes, the last one null, as C requires of `argv`. Once it is on the stack, `sp` points at `argv[0]`, and the same address goes into the saved `a1` of the trapframe.

Take the example program started with the command `prog a bc`. Then `argc` is 3, and the strings are `prog` (5 bytes with its zero), `a` (2 bytes) and `bc` (3 bytes).

1. `prog`: $\texttt{0x5000} - 5 = \texttt{0x4ffb}$, rounded down to 0x4ff0 for the string.
2. `a`: $\texttt{0x4ff0} - 2 = \texttt{0x4fee}$, rounded down to 0x4fe0 for the string.
3. `bc`: $\texttt{0x4fe0} - 3 = \texttt{0x4fdd}$, rounded down to 0x4fd0 for the string.
4. The array: $4 \times 8 = 32$ bytes, so $\texttt{0x4fd0} - 32 = \texttt{0x4fb0}$, already a multiple of 16.

The final `sp` is 0x4fb0, 80 bytes below the top. The array holds 0x4ff0, 0x4fe0, 0x4fd0 and 0, at 0x4fb0, 0x4fb8, 0x4fc0 and 0x4fc8 in that order. Figure 4 draws the result.

![The stack page of the example, high addresses at the top. At 0x5000 the top of the stack. Below it three 16-byte slots: at 0x4ff0 the string "prog" with its zero byte and 11 bytes of padding, at 0x4fe0 "a" with its zero and 14 bytes of padding, at 0x4fd0 "bc" with its zero and 13 bytes of padding. Below them the argv array of four 8-byte cells: at 0x4fc8 the null pointer argv[3], at 0x4fc0 argv[2] = 0x4fd0, at 0x4fb8 argv[1] = 0x4fe0, at 0x4fb0 argv[0] = 0x4ff0, with arrows from each pointer to its string. An arrow labelled sp and a1 points at 0x4fb0; a note says a0 = argc = 3 arrives in a register. Below, the unused rest of the stack page down to stackbase 0x4000, and under it the guard page from 0x3000 without PTE_U.](figures/stack.svg)

*Figure 4. The stack after exec for prog a bc. The strings sit at the top, each on a 16-byte boundary, and the argv array lies below them.*

The rounding comes from the [RISC-V calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention), which requires `sp` to be a multiple of 16 whenever a function is called. Only the final value has to be aligned. Rounding after every string as well wastes up to 15 bytes per argument but keeps the code simple.

Both checks against `stackbase` guard the one stack page, so all the strings and the array together must fit in 4096 bytes. That is a tighter limit than the page per string that `sys_exec()` allows.

**Problem.** A program calls `exec("echo", argv)` with `argv = {"echo", s, 0}`, where `s` is a string of $L$ characters. What is the largest $L$ for which `kexec()` succeeds?

> [!SOLUTION] Show solution
>
> 1. Let $T$ be the top of the stack, so `stackbase` is $T - 4096$. The string `echo` takes 5 bytes and lands at $T - 16$.
> 2. The string `s` takes $L + 1$ bytes. After rounding, it starts $16 + \lceil (L+1)/16 \rceil \cdot 16$ bytes below the top.
> 3. The array holds 3 pointers, 24 bytes, which round up to 32 below a 16-byte boundary. The final `sp` is
>
>    $$
>    T - 16 - \left\lceil \tfrac{L+1}{16} \right\rceil \cdot 16 - 32.
>    $$
>
> 4. It must not be below $T - 4096$, so $\lceil (L+1)/16 \rceil \cdot 16 \le 4048$, which holds exactly when $L + 1 \le 4048$.
> 5. The largest string is $L = 4047$ characters. Then `sp` ends at exactly `stackbase`, so `kexec()` succeeds, but the program has no stack left for its own first call. With $L = 4048$ the string still fits, at $T - 4080$, but the array does not, and the second check sends `kexec()` to `bad` after the strings have been copied. The limit in `sys_exec()`, 4095 characters, is larger, so the stack page is what limits a single argument.

<Quiz id="q5" />

## How argc and argv reach main {#main}

`kexec()` never writes `argc` into the new image. It returns it, and the return value of every system call goes into the saved `a0` of the trapframe, as [the system-call branch of usertrap()](/xv6-usertrap-and-return#syscall-branch) arranges. `a1` already holds the address of the array. When the process returns to user space, the trampoline loads every register from the trapframe, so the new program starts with `argc` in `a0` and `argv` in `a1`. Those are the registers that carry the first two arguments of a function in the calling convention, so the first function of the program receives `argc` and `argv` as its parameters. Nothing is pushed for `argc`, and there is no return address on the stack.

That first function is `start()` in `user/ulib.c`, which every xv6 program is linked with:

```c id="start-up"
void
start(int argc, char **argv)
{
  int r;
  extern int main(int argc, char **argv);
  r = main(argc, argv);
  exit(r);
}
```

Full function: [`start()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/ulib.c#L11-L18).

It calls `main()` and passes `main()`'s return value to `exit()`, so a program that returns from `main()` exits cleanly. The address of `start()` reaches the ELF header through the link. `user/user.ld` names no entry point, and the GNU linker then uses the address of a symbol called `start` when one exists. For `echo`, the box in [the loadseg section](#loadseg) shows that the entry point in the header and the address of `start` are the same. The one exception in the tree is `forktest`, which the Makefile links with `-e main` to keep it small, so its entry point is `main()` itself.

<Quiz id="q6" />

## The commit point {#commit}

Until now `kexec()` has changed nothing that the old program could notice. The new page table is private to the function, and the old one is still in `p->pagetable`. The last lines switch over:

```c id="commit-up"
  // Save program name for debugging.
  for (last = s = path; *s; s++)
    if (*s == '/')
      last = s + 1;
  safestrcpy(p->name, last, sizeof(p->name));

  // Commit to the user image.
  oldpagetable = p->pagetable;
  p->pagetable = pagetable;
  p->sz = sz;
  p->trapframe->epc = elf.entry; // initial program counter = ulib.c:start()
  p->trapframe->sp = sp;         // initial stack pointer
  proc_freepagetable(oldpagetable, oldsz);

  return argc; // this ends up in a0, the first argument to main(argc, argv)

bad:
  if (pagetable)
    proc_freepagetable(pagetable, sz);
  if (ip) {
    iunlockput(ip);
    end_op();
  }
  return -1;
}
```

Source: [`kernel/exec.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/exec.c#L126-L150).

The process takes the last component of the path as its name, which is what Ctrl-P prints. Then four fields change: the page table, the size, the saved program counter and the saved stack pointer. The saved `epc` held the address of the `ecall` plus 4, ready to return to the old program. Now it holds the entry point, and the return from the system call starts the new program. Finally the old image is freed with all its pages, using `oldsz`, the old size saved before the stack was built.

The point of no return lies a little earlier than the comment says. The last `goto bad` is the failed `copyout()` of the argv array. The writes to `p->trapframe->a1` and `p->name` come after it but before the swap, and they are harmless only because nothing after them can fail.

Seen from the program that called it, a successful `exec` never returns. The `return argc` goes to the new program, as the `a0` that `start()` receives. Only a failed `exec` comes back to its caller, always with the value -1, which is why code written after an `exec` call runs only when the call failed. The structure is the one a database uses for a transaction: prepare everything on the side, then make it visible in one step that cannot fail.

Freeing the old page table here is safe for three reasons. The kernel is running on the kernel page table, so the old table is not in `satp`. An xv6 process has one thread, so no other hart is using the old table. And the two pages that the trap path needs are in both tables: the trampoline is the same page in every table, and the trapframe is `p->trapframe`, mapped into the new table by `proc_pagetable()`. The new table reaches `satp` only when [`prepare_return()`](/xv6-usertrap-and-return#prepare-return) and `userret` return to user space.

![A timeline of kexec() from top to bottom in four phases. Phase 1, open: begin_op, namei and ilock, read the ELF header and check the magic number, proc_pagetable. Phase 2, load: for each program header the checks, uvmalloc and loadseg, then iunlockput and end_op. Phase 3, stack: uvmalloc of two pages and uvmclear, copyout of each string, copyout of the argv array. Every step that can fail has an arrow to a box labelled bad, which frees the new page table, releases the inode and ends the transaction if they are still held, and returns -1 to the old program, whose image is intact. A dashed line after the argv copyout marks the point of no return. Phase 4, commit: a1 and the name, then the page table, sz, epc and sp are replaced, the old image is freed, and argc is returned.](figures/commit.svg)

*Figure 5. kexec() builds the new image on the side. Every failure above the line leaves the old program running; below it, nothing can fail.*

The cleanup at `bad` handles every state the function can be in. If the new page table exists, [`proc_freepagetable()`](/xv6-struct-proc#proc-pagetable) removes its trampoline and trapframe mappings without freeing those shared pages, then frees every user page below `sz` and the table pages. `sz` is the size reached so far, and pages that were never mapped are skipped. If the inode is still held, the failure happened in the file-system phase, and the lock and the transaction are released; a failure after `ip = 0` skips that part. Then `exec` returns -1 to the program that called it, which goes on as if it had not called it.

The program below tests that promise. It asks `exec` to run a file that is not an executable, then runs `echo` in a child with the argument of 4047 characters from the problem and with one of 4048, and finally replaces itself with `echo`:

```c title="execfail.c"
int
main(void)
{
  char *notelf[] = {"README", 0};
  char *ok[] = {"echo", "still", "the", "same", "process", 0};

  printf("exec README returns %d\n", exec("README", notelf));
  printf("4047 bytes: exit status %d\n", tryexec(4047));
  printf("4048 bytes: exit status %d\n", tryexec(4048));
  exec("echo", ok);
  exit(1);
}
```

<details><summary>Full program</summary>

```c id="execfail-full"
#include "kernel/types.h"
#include "user/user.h"

char s[4096];

// Run echo with one argument of n bytes in a child whose output
// is thrown away, and return the child's exit status.
int
tryexec(int n)
{
  int status;
  memset(s, 'x', n);
  s[n] = 0;
  char *argv[] = {"echo", s, 0};
  if (fork() == 0) {
    close(1);
    exec("echo", argv);
    exit(1); // reached only if exec failed
  }
  wait(&status);
  return status;
}

int
main(void)
{
  char *notelf[] = {"README", 0};
  char *ok[] = {"echo", "still", "the", "same", "process", 0};

  printf("exec README returns %d\n", exec("README", notelf));
  printf("4047 bytes: exit status %d\n", tryexec(4047));
  printf("4048 bytes: exit status %d\n", tryexec(4048));
  exec("echo", ok);
  exit(1);
}
```

</details>

> [!REALRUN] On a real machine
> The kernel under QEMU with one hart, with `execfail` added to the file system:
>
> ```text id="execfail-out"
> $ execfail
> exec README returns -1
> usertrap(): unexpected scause 0xf pid=4
>             sepc=0x7e stval=0x2ff8
> 4047 bytes: exit status -1
> 4048 bytes: exit status 1
> still the same process
> ```
>
> The addresses in the kernel's message depend on the compiler, because they follow from the size of `echo`: its stack page starts at 0x3000, and `stval`, 0x2ff8, is 8 bytes below that, where `start()` stores its return address.

`README` fails at the magic number, before any page table exists. The 4048-byte argument fails after the new page table holds the segments, the stack and two strings, and `bad` frees all of it. In both cases the program carries on and prints its next line. The last line comes from `echo`, running in the same process that printed the lines above it.

The child with 4047 bytes shows what the answer to the problem means. Its `exec` succeeded, so its exit status is not the 1 that the helper uses for a failed `exec`. But `sp` started at exactly `stackbase`, and the first thing `start()` does is store its return address just below `sp`. That store lands in the guard page. The kernel reports a store page fault, scause 15, with the faulting address just below the stack page, and kills the process, which exits with status -1. A real program needs room for its own frames, so the practical limit is lower than the one `kexec()` enforces.

<Quiz id="q7" />

> [!DEEPER] Going deeper
> **Who bounds argc.** Nothing in `kexec()` stops it from writing past the end of `ustack[MAXARG]` if `argv` holds more than 31 strings. Its two callers never pass more: `sys_exec()` refuses a 32nd argument, and `forkret()` passes one. The xv6 tree that the RISC-V xv6 book describes had an `if(argc >= MAXARG) goto bad;` inside the string loop, and its `copyout()` took no size argument.
>
> **Narrow types.** `kexec()` keeps the file offset of the next program header in an `int`, and `loadseg()` takes the file offset and the size as `uint`, 32 bits, while `ph.off` and `ph.filesz` are 64-bit. A segment of 4 GiB or more would be truncated without a word. Memory runs out long before that on a machine with 128 MiB of RAM, because `uvmalloc()` has to map the whole segment first. For the same reason a segment at an absurd address does no harm: `uvmalloc()` maps every page from `sz` up to it, runs out of free pages, and `kexec()` fails.
>
> **What a full loader adds.** Linux maps the segments from the file and lets page faults read them in, so the `exec` of a large program costs little up front. It starts the dynamic loader named in a `PT_INTERP` header instead of the program, puts `argc`, the environment and an auxiliary vector on the stack, places a position-independent program at a random address, and runs `#!` scripts through their interpreter. The site's [exec tour](https://xv6.jyotiprakash.org/tours/22-exec.html) steps through `kexec()` line by line, and its page on [the exec family](xv6:concept/exec-family) links a lab that builds the first of these, loading pages on demand, into xv6.

<Quiz id="q8" />

## Lab: print the stack that exec builds {#lab}

This lab makes `kexec()` report the layout of every stack it builds, on your own checkout of the series' commit, and asks you to predict the layout for new commands.

**Read.** In [`kexec()`](xv6:kernel/exec.c#kexec), find the two loops that push the strings and the array, and the line that stores `sp` in the trapframe's `a1`. The [ELF concept page](xv6:concept/elf-format) and [`sys_exec()`](xv6:kernel/sysfile.c#sys_exec) are the other ends of the path.

**Change.** Add three lines after the store to `a1`. They print each string's distance below the top of the stack, which does not depend on the program's size, and the final `sp`:

```diff id="lab-diff"
--- a/kernel/exec.c
+++ b/kernel/exec.c
@@ -122,6 +122,9 @@
   // argc is returned via the system call return
   // value, which goes in a0.
   p->trapframe->a1 = sp;
+  for (int j = 0; j < argc; j++)
+    printk("exec: argv[%d] at top-%ld: %s\n", j, sz - ustack[j], argv[j]);
+  printk("exec: sp at top-%ld, argc %ld\n", sz - sp, argc);
 
   // Save program name for debugging.
   for (last = s = path; *s; s++)
```

**Run.** Rebuild and boot with `make qemu`. The boot already prints these lines for `/init` and `sh`. At the prompt, type `echo a bc`.

**Observe.** With one hart the console shows:

```text id="lab-out"
$ echo a bc
exec: argv[0] at top-16: echo
exec: argv[1] at top-32: a
exec: argv[2] at top-48: bc
exec: sp at top-80, argc 3
a bc
```

Every distance matches Figure 4, because `echo` has the same length as `prog`.

**Check.** Before you type them, predict the lines for `echo hello world` and for `echo abcdefghijklmnop`, whose argument has 16 letters. Then run both and compare.

> [!SOLUTION] Show solution
>
> 1. `echo hello world`: `echo` takes 5 bytes and lands at top-16. `hello` and `world` take 6 bytes each, and each fits one 16-byte slot, at top-32 and top-48. The array of 4 pointers takes 32 bytes, so `sp` ends at top-80, the same layout as `echo a bc`.
> 2. `echo abcdefghijklmnop`: the argument takes 17 bytes, one more than a slot. From top-16 the loop moves to top-33 and rounds down to top-48, so the string occupies two slots. The array has 3 pointers, 24 bytes: top-48 minus 24 is top-72, which rounds down to top-80.
>
> ```text id="lab-check-out"
> $ echo hello world
> exec: argv[0] at top-16: echo
> exec: argv[1] at top-32: hello
> exec: argv[2] at top-48: world
> exec: sp at top-80, argc 3
> hello world
> $ echo abcdefghijklmnop
> exec: argv[0] at top-16: echo
> exec: argv[1] at top-48: abcdefghijklmnop
> exec: sp at top-80, argc 2
> abcdefghijklmnop
> ```
>
> 3. Both commands end with `sp` 80 bytes below the top, for different reasons: in the first, three short strings and four pointers; in the second, one long string and three pointers whose 24 bytes round up to 32.

[The first process](/xv6-first-process#kexec-init) shows the one `exec` that no user program asks for: `forkret()` loads `/init` from inside the kernel, and the `a0` that `kexec()` returns there is stored by hand.
