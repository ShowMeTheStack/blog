---
title: "System Calls End to End: usys.pl, syscall() and Adding Your Own"
slug: "xv6-system-calls"
date: "2026-12-22"
updated: "2026-12-22"
description: "How a C call such as write(1, buf, 6) becomes a system call in xv6: the stubs that usys.pl generates, the 22 system call numbers, the syscalls[] table and syscall(), the sys_ handlers, one write traced through every function, and a new system call added in five files."
tags: [xv6, risc-v, system-calls, ecall, syscall-table, usys, kernel]
series: "xv6"
series_order: 11
teaches: [xv6-usys-pl-stubs, xv6-syscall-numbers, xv6-syscall-table-dispatch, xv6-sys-handlers, xv6-write-call-chain, xv6-adding-a-syscall, xv6-syscall-reference]
mentions: [syscall-mechanism, syscall-table, libc-wrappers, system-call-idea, ecall-ladder, riscv-lp64-calling-convention]
prerequisites: [xv6-usertrap-and-return, system-calls]
merged_from: []
---

A user program in xv6 calls `write(1, "hello\n", 6)` as if `write` were an ordinary C function. The two previous chapters followed the trap that this call causes: [the trampoline](/xv6-trampoline-and-uservec) saves the user registers and switches page tables, and [usertrap()](/xv6-usertrap-and-return#syscall-branch) recognises a system call and later returns through `userret`. This chapter covers the two ends of that path. At the top, a generated assembly stub puts a number in register `a7` and executes `ecall`. At the bottom, the kernel's `syscall()` uses that number as an index into a table of function pointers, calls a handler such as `sys_write()`, and stores the handler's result where the program will find it. With both ends in place, we follow one `write` through every function it reaches, watch real programs make their calls, list all of xv6's system calls, and add a new one.

The general mechanism, how a library wrapper traps into the kernel and why a system call costs more than a function call, is the subject of [one system call up close](/system-calls#up-close) in the operating systems series. Here the subject is xv6's own code.

**Prerequisites:** [usertrap, prepare_return and userret](/xv6-usertrap-and-return) for the path between `ecall` and `sret`, [fetching system-call arguments](/xv6-copyin-and-copyout#arguments) for `argraw()` and its wrappers, and [the calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention) for the argument registers.

## The stubs that usys.pl generates {#usys}

A C compiler does not emit `ecall` for a function call, so for each system call some code has to load the call's number and trap. xv6 does not write that code by hand. A short Perl script, `user/usys.pl`, prints it:

```perl id="usys-pl"
sub entry {
    my $prefix = "sys_";
    my $name = shift;
    if ($name eq "sbrk") {
	print ".global $prefix$name\n";
	print "$prefix$name:\n";
    } else {
	print ".global $name\n";
	print "$name:\n";
    }
    print " li a7, SYS_${name}\n";
    print " ecall\n";
    print " ret\n";
}
	
entry("fork");
entry("exit");
# ...
entry("sync");
```

Source: [`user/usys.pl`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/usys.pl#L9-L45).

The subroutine `entry` prints one stub, and the script calls it once per system call. The build runs `perl user/usys.pl > user/usys.S`, assembles the result into `user/usys.o`, and links that object into every user program along with the rest of the small user library. For `write`, the generated file contains these lines:

```asm id="usys-write"
.global write
write:
 li a7, SYS_write
 ecall
 ret
```

Near the top of its output the script prints `#include "kernel/syscall.h"`, and a file whose name ends in a capital `.S` goes through the C preprocessor before the assembler sees it, so `SYS_write` has become the number 16 by then. On the site, [usys.pl](xv6:user/usys.pl) can be read beside its output, [usys.S](xv6:user/usys.S).

The stub moves no arguments. The RISC-V calling convention passes the first eight integer arguments of a C call in registers `a0` to `a7`, so when the caller reaches the stub, `a0` already holds the file descriptor, `a1` the buffer address and `a2` the byte count. The stub only adds the call's number in `a7`. No xv6 system call takes more than six arguments, so `a7` is always free for the number. After the `ecall`, the kernel resumes the program at the `ret` with every register restored except `a0`, which now holds the result. The `ret` returns to the caller, which reads the result from `a0` as it would read any C function's return value.

![At the top, the C call write(1, "hello\n", 6) in a user program, with the string at address 0x1000; below it, the registers at the moment ecall executes: a0 holds 1, the file descriptor; a1 holds 0x1000, the buffer address; a2 holds 6, the byte count; these three were set by the compiler. a3 to a6 are not used by this call. a7 holds 16, the number SYS_write, loaded by the stub. At the bottom, after the system call, a0 holds 6, the number of bytes written, and the other registers are unchanged.](figures/ecall-registers.svg)

*Figure 1. The registers at the `ecall` of `write(1, "hello\n", 6)`. The compiler fills the argument registers, the stub fills `a7`, and the kernel replaces `a0` with the result.*

The script has one special case. For `sbrk` it names the stub `sys_sbrk`, because the kernel's `sys_sbrk()` takes two arguments, a byte count and a mode, and the user library wraps the stub in two C functions. `sbrk(n)` passes `SBRK_EAGER`, which allocates the memory at once, and `sbrklazy(n)` passes `SBRK_LAZY`, which only raises the process size and lets page faults bring in the pages later ([lazy allocation](/xv6-user-address-space#sbrk)). The user stub and the kernel function share the name without a clash, because user programs and the kernel are linked separately.

The other half of the user side is `user/user.h`, which declares a C prototype for each stub, such as `int write(int, const void *, int);`. The prototype tells the compiler how to pass the arguments and how to read the result. The stub itself knows nothing about types.

## Twenty-two numbers {#numbers}

The stubs and the kernel must agree on one number per call, so both include the same header:

```c id="syscall-h"
// System call numbers
#define SYS_fork   1
#define SYS_exit   2
#define SYS_wait   3
#define SYS_pipe   4
#define SYS_read   5
#define SYS_kill   6
#define SYS_exec   7
#define SYS_fstat  8
#define SYS_chdir  9
#define SYS_dup    10
#define SYS_getpid 11
#define SYS_sbrk   12
#define SYS_pause  13
#define SYS_uptime 14
#define SYS_open   15
#define SYS_write  16
#define SYS_mknod  17
#define SYS_unlink 18
#define SYS_link   19
#define SYS_mkdir  20
#define SYS_close  21
#define SYS_sync   22
```

Source: [`kernel/syscall.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/syscall.h#L1-L23).

Three properties of the numbers matter for the kernel code in the next section. They start at 1, so 0 is not a valid call. They have no gaps. And they follow no grouping by subject: `read` is 5 and `write` is 16. The newest call, `sync`, waits until the file-system log has committed every operation that was in progress, so its handler [sys_sync()](xv6:kernel/log.c#sys_sync) lives in `kernel/log.c` beside the log it waits for, and the user program [sync](xv6:user/sync.c) does nothing but call it. [The logging chapter](/xv6-logging#sync) explains what it waits for.

The numbers belong to xv6. Linux on RISC-V gives `write` the number 64 and `getpid` the number 172, so a program built for one kernel makes the wrong calls on the other, even on the same processor. Fixing these numbers is one of the things [an ABI](/system-calls#abi) does.

<Quiz id="q1" />

## The syscalls[] table and syscall() {#dispatch}

In the kernel, the number has to select a C function. xv6 keeps the handlers in an array of function pointers indexed by the number:

```c id="syscall-table"
// An array mapping syscall numbers from syscall.h
// to the function that handles the system call.
static uint64 (*syscalls[])(void) = {
  // clang-format off
  [SYS_fork]    = sys_fork,
  [SYS_exit]    = sys_exit,
  // ...
  [SYS_write]   = sys_write,
  // ...
  [SYS_sync]    = sys_sync,
  // clang-format on
};
```

Source: [`kernel/syscall.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/syscall.c#L107-L134). The site marks [the table](xv6:concept/syscall-table) as a concept of its own.

The declaration `static uint64 (*syscalls[])(void)` reads from the name outwards: `syscalls` is an array of pointers to functions that take no arguments and return a `uint64`. Each line inside the braces is a designated initializer. `[SYS_write] = sys_write` stores the address of `sys_write()` at index 16, whatever the position of the line in the list. The array's size is written nowhere. The compiler makes it one more than the largest index, so the array has 23 elements, and element 0, which no line names, is a null pointer. Just above the table, a list of `extern` declarations tells the compiler that each `sys_` function is defined in some other file.

![At the top, the value 16 read from trapframe->a7 enters three checks: 16 > 0, 16 < 23 and syscalls[16] not null. Below, the array syscalls with slots 0 to 22 drawn as a column: slot 0 is empty (null), slots 1, 2 and 3 point to sys_fork, sys_exit and sys_wait, slot 16 points to sys_write and slot 22 points to sys_sync, with the slots between left out. An arrow from the checks selects slot 16, and sys_write is called. At the bottom, a second input, 23, fails the check 23 < 23 and goes to the else branch, which prints unknown sys call and stores -1 in trapframe->a0.](figures/dispatch-table.svg)

*Figure 2. Dispatch through the table. A valid number selects a slot; a number outside 1 to 22 takes the error branch.*

The dispatcher itself is short:

```c id="syscall-fn"
void
syscall(void)
{
  int num;
  struct proc *p = myproc();

  num = p->trapframe->a7;
  if (num > 0 && num < NELEM(syscalls) && syscalls[num]) {
    // Use num to lookup the system call function for num, call it,
    // and store its return value in p->trapframe->a0
    p->trapframe->a0 = syscalls[num]();
  } else {
    printk("%d %s: unknown sys call %d\n", p->pid, p->name, num);
    p->trapframe->a0 = -1;
  }
}
```

Full function: [`syscall()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/syscall.c#L136-L151).

`syscall()` reads the number from the trapframe, where `uservec` saved the user's `a7` along with every other user register, at byte offset 168 ([the trapframe layout](/xv6-trampoline-and-uservec#trapframe)). Before it calls through the table, it checks three things: the number is positive, it is less than `NELEM(syscalls)`, which is 23, and the slot is not null. The first two keep the index inside the array. The third would catch a number with no handler, if the numbering ever had a gap. These checks are what protect the kernel. The number comes from user code, and a program can put any value in `a7`. Without the checks, a program could make the kernel load a function pointer from beyond the array and jump to it.

If the checks pass, `syscalls[num]()` calls the handler and its result goes into `p->trapframe->a0`. The result has to go into that slot, because the CPU register `a0` does not survive until the return. Between here and the return to user mode the kernel runs a good deal of C code that uses `a0` freely, and on the way out `userret` loads every user register, `a0` included, from the trapframe. Whatever `syscall()` stores in the slot is what the program finds in `a0` after its `ecall`. The store also overwrites something: the slot held the call's first argument, so once `write(1, ...)` has returned, the saved 1 is gone and the slot holds the byte count.

If a check fails, `syscall()` prints the pid, the process name and the bad number on the console, and stores -1. The process is not killed. It sees -1, the same value as any failed call.

Every handler returns a `uint64`, because one table holds them all. A handler that fails returns -1, which as a 64-bit unsigned value is the pattern of all ones. The caller's prototype says `int`, and the RISC-V calling convention keeps a 32-bit `int` sign-extended in a 64-bit register, so the caller reads that pattern as -1. Only `sys_sbrk()` returns a full 64-bit value, an address, which its prototype declares as a pointer; its failure value reaches the program as `(char *)-1`, which `user/user.h` names `SBRK_ERROR`.

> [!REALRUN] On a real machine
> **Odd numbers in a7.** The program below makes raw system calls with any number it likes. It loads the number into `a7` through a GCC register variable and executes `ecall` itself, bypassing the stubs.
>
> ```c title="nosys.c"
> #include "kernel/types.h"
> #include "user/user.h"
>
> // make a system call with any number in a7
> long
> rawcall(long num)
> {
>   register long a0 asm("a0");
>   register long a7 asm("a7") = num;
>   asm volatile("ecall" : "=r"(a0) : "r"(a7) : "memory");
>   return a0;
> }
>
> int
> main(void)
> {
>   printf("a7 = 99 returns %ld\n", rawcall(99));
>   printf("a7 = 0 returns %ld\n", rawcall(0));
>   printf("a7 = 2^32 + 11 returns %ld\n", rawcall((1L << 32) + 11));
>   exit(0);
> }
> ```
>
> Built with GCC and run on the unmodified kernel on one hart, it prints:
>
> ```text id="nosys-out"
> $ nosys
> 3 nosys: unknown sys call 99
> a7 = 99 returns -1
> 3 nosys: unknown sys call 0
> a7 = 0 returns -1
> a7 = 2^32 + 11 returns 3
> ```
>
> The lines without "returns" come from the `printk` in `syscall()`. The number 99 fails `num < NELEM(syscalls)`, and 0 fails `num > 0`. Each message appears before the program's own line because the kernel prints it before the call returns.

> [!DEEPER] Going deeper
> **Truncation of the number.** In the run above, the third call put $2^{32} + 11$ in `a7` and got 3, the program's pid. `num` is an `int`, and the trapframe's `a7` is a `uint64`. When C converts an unsigned value to a signed type that cannot hold it, the result is implementation-defined, and GCC reduces the value modulo $2^{32}$, so the number becomes 11, which is `getpid`. This does no harm, since the program could have asked for 11 directly, and the checks test `num` after the conversion. A check made on one value and an index taken from another would be the dangerous kind.
>
> **Linux.** Linux on RISC-V also takes the number from `a7` and indexes a table after a bounds check, and an unknown number returns `-ENOSYS`, which the C library turns into -1 with `errno` set. Linux's x86-64 entry code also passes the checked index through `array_index_nospec()`, so that a mispredicted bounds check cannot make the CPU speculatively load a pointer from beyond the table (the Spectre bounds-check bypass).
>
> **Older xv6.** Before the tree was reformatted, the table used GNU C's obsolete initializer form `[SYS_fork] sys_fork,` without the `=`, and the kernel printed with `printf` from `kernel/printf.c`. The function is now `printk`, in `kernel/printk.c`.

<Quiz id="q2" />

<Quiz id="q3" />

## The sys_ handlers and their arguments {#handlers}

Every handler in the table has the same type, `uint64 (void)`, although `write` takes three arguments and `getpid` none. The arguments do not arrive as C parameters. They are in the trapframe, saved there by `uservec` with the rest of the user registers, and each handler fetches the ones it needs by position. Two handlers from `kernel/sysproc.c`:

```c id="sysproc-exit-getpid"
uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0; // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}
```

Source: [`kernel/sysproc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysproc.c#L10-L23).

`sys_getpid()` has nothing to fetch and returns the pid from the process structure. `sys_exit()` fetches argument 0, the exit status, with `argint()` and calls `kexit()`, which does not return. The `return 0` is there only because the function is declared to return a value. The other process handlers are as thin: `sys_fork()` returns what `kfork()` returns, `sys_wait()` passes a user address to `kwait()`, and `sys_kill()` passes a pid to `kkill()`. The kernel functions that do the work are named `kfork()`, `kexit()`, `kwait()`, `kkill()` and `kexec()`; the names a program calls stay `fork`, `exit`, `wait`, `kill` and `exec`.

The fetch functions were read line by line in [the copyin chapter](/xv6-copyin-and-copyout#arguments). In short, `argraw(n)` returns the saved `a0` to `a5` for `n` from 0 to 5, so a call can have at most six arguments. `argint()` and `argaddr()` store that raw value as an `int` or a `uint64`, cannot fail and check nothing: a count may be negative and an address may point anywhere. `argstr()` treats the value as a user address and copies a string from there with `copyinstr()`, which fails for an address the process does not own. The handler, or the code it calls, has to check every value it uses. Addresses are checked when the kernel finally copies through them with `copyin()` or `copyout()`.

`sys_write()` in `kernel/sysfile.c` shows the pattern with three arguments:

```c id="sys-write"
uint64
sys_write(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if (argfd(0, 0, &f) < 0)
    return -1;

  return filewrite(f, p, n);
}
```

Full function: [`sys_write()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L82-L95).

It fetches the buffer address and the count, then uses [argfd()](xv6:kernel/sysfile.c#argfd) to turn argument 0 into an open file. `argfd()` rejects a descriptor that is negative, at least `NOFILE` (16), or not open in this process. The count is checked one level down: [filewrite()](xv6:kernel/file.c#filewrite) returns -1 when `n` is negative, and `fileread()` makes the same test, so `read` and `write` treat a negative count the same way.

The handler with the most fetching to do is [sys_exec()](xv6:kernel/sysfile.c#sys_exec). Its first argument is a path, fetched with `argstr()`. Its second is the address of an array of user pointers, one per argument string, ended by a null pointer. The handler walks that array with `fetchaddr()`, one 8-byte pointer at a time, and copies each string with `fetchstr()` into a fresh page from `kalloc()`. Its own array has `MAXARG` (32) entries, and one of them must hold the terminating null pointer, so a program can pass at most 31 strings. Any failure on the way, a bad pointer, a missing terminator or no free page, frees the pages copied so far and returns -1.

The handlers are grouped by subject: process calls in `kernel/sysproc.c`, file calls in `kernel/sysfile.c`, and `sys_sync()` in `kernel/log.c`. Most of them do little beyond fetching and checking arguments before they call the function that does the work, such as `kfork()` or `filewrite()`. That split keeps the code that deals with untrusted user values in one thin layer.

**Problem.** A program calls `write(7, buf, -1)`, and descriptor 7 is not open. Which check rejects the call, and what does the program see? What changes if descriptor 7 is open for writing?

> [!SOLUTION] Show solution
>
> 1. `sys_write()` first runs `argaddr(1, &p)` and `argint(2, &n)`. Neither checks anything, so `p` holds the buffer address and `n` holds -1.
> 2. `argfd(0, 0, &f)` reads 7. The value is not negative and is less than `NOFILE`, which is 16, but `ofile[7]` is null, so `argfd()` returns -1 and `sys_write()` returns -1 at once. `filewrite()` never runs, and the negative count is never looked at.
> 3. If descriptor 7 is open for writing, `argfd()` succeeds and `filewrite()` runs. Its first test, `f->writable == 0 || n < 0`, is true because $n = -1$, so it returns -1.
> 4. The program sees -1 in both cases. xv6 has no `errno`, so the program cannot tell which check failed.

<Quiz id="q4" />

## One write from start to finish {#write-chain}

Now follow `write(1, "hello\n", 6)` through every function it reaches. File descriptor 1 is the console, as it is for every program the shell starts without a redirection. Take the string to be at user address 0x1000 in the process's memory.

1. **The stub.** The compiler has put 1 in `a0`, 0x1000 in `a1` and 6 in `a2`, and called `write`. The stub loads 16 into `a7` and executes `ecall`.
2. **The hardware.** An `ecall` from user mode is exception 8. The hart saves the address of the `ecall` in `sepc`, sets `scause` to 8, records user mode in `sstatus.SPP`, turns interrupts off, enters supervisor mode and jumps to the address in `stvec`, which is `uservec` in the trampoline ([trap entry](/riscv-trap-entry-and-return#entry-stack)).
3. **uservec.** It [saves the 31 user registers](/xv6-trampoline-and-uservec#save) in the trapframe, so the slot for `a0` holds 1 and the slot for `a7` holds 16, loads the kernel's stack pointer and page table, and jumps to `usertrap()`.
4. **usertrap().** It sees `scause` 8, checks whether the process has been killed, adds 4 to the saved user pc in `p->trapframe->epc` so that the return lands on the `ret` after the 4-byte `ecall`, turns interrupts on and calls `syscall()` ([the system-call branch](/xv6-usertrap-and-return#syscall-branch)).
5. **syscall().** It reads 16 and calls `syscalls[16]`, which is `sys_write()`.
6. **sys_write().** It fetches 0x1000 and 6, and `argfd()` turns descriptor 1 into the process's console file, a `struct file` of type `FD_DEVICE` whose major device number is `CONSOLE`, 1.
7. **filewrite().** It checks that the file is writable and that the count is not negative, and calls the device's write function through the table `devsw`. For the console that function is `consolewrite()`.
8. **consolewrite().** It copies the bytes from user memory into a 32-byte buffer on the kernel stack, one batch at a time, and hands each batch to `uartwrite()`. Here a single batch of 6 bytes does it.
9. **uartwrite().** It puts the bytes one at a time into the UART's transmit register, whose physical address is 0x10000000; when the UART is still busy with the previous byte, the process sleeps until the UART's interrupt says it is ready.
10. **The way back.** `uartwrite()` returns. `consolewrite()`, `filewrite()` and `sys_write()` each return 6, and `syscall()` stores 6 in `p->trapframe->a0`.
11. **Return to user space.** `usertrap()` calls [`prepare_return()`](/xv6-usertrap-and-return#prepare-return), which points `stvec` back at `uservec` and puts the saved pc, the `ecall`'s address plus 4, into `sepc`. `userret` switches to the user page table, loads every register from the trapframe, `a0` now being 6, and executes `sret`.
12. **Back in the stub.** The hart continues at the `ret`, which returns to the caller with 6 in `a0`.

![Twelve boxes stacked from top to bottom, colored and indented by where each step runs: user mode, the trampoline or the kernel. Going down: the write stub loads a7 = 16 and executes ecall; uservec in the trampoline saves the registers and switches satp to the kernel page table; in the kernel, usertrap adds 4 to epc and turns interrupts on, syscall calls syscalls[16], sys_write fetches fd 1, the buffer 0x1000 and the count 6, filewrite calls devsw[CONSOLE].write, consolewrite copies the 6 bytes into its 32-byte buffer, and uartwrite puts them into the UART transmit register at 0x10000000; coming back, syscall stores 6 in trapframe->a0, prepare_return sets stvec and sepc, userret switches satp to the user page table and executes sret, and the stub's ret returns 6 to the caller.](figures/write-chain.svg)

*Figure 3. The whole chain of `write(1, "hello\n", 6)`. The page table changes twice, in `uservec` and in `userret`; everything in the kernel boxes runs on the kernel page table.*

The function that does the copying is short:

```c id="consolewrite"
int
consolewrite(int user_src, uint64 src, int n)
{
  char buf[32]; // move batches from user space to uart.
  int i = 0;

  while (i < n) {
    int nn = sizeof(buf);
    if (nn > n - i)
      nn = n - i;
    if (either_copyin(buf, user_src, src + i, nn) == -1)
      break;
    uartwrite(buf, nn);
    i += nn;
  }

  return i;
}
```

Full function: [`consolewrite()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/console.c#L62-L79).

Its first argument says whether `src` is a user or a kernel address, and `either_copyin()` uses `copyin()` for a user address and a plain copy otherwise. The kernel cannot simply read the string at 0x1000, because while it runs the kernel page table is installed, and in that page table 0x1000 does not map the process's memory. `consolewrite()` returns the number of bytes it moved, so if a copy fails part way, `write` reports only the bytes written before the failure. The UART side, [uartwrite()](xv6:kernel/uart.c#uartwrite), belongs to [the console chapter](/xv6-console-and-uart#uartwrite).

Two details of the chain come up often in interviews. Interrupts are on during most of the system call: `usertrap()` turns them on before it calls `syscall()`, so a timer interrupt can [preempt the process](/xv6-device-interrupts-and-kerneltrap#kerneltrap) in the middle of `sys_write()`, and `uartwrite()` may sleep. And `satp` changes exactly twice, once on the way in and once on the way out. Every step from 2 to 11 is work that a plain function call does not do, which is why [a system call costs](/system-calls#cost) far more than a call. The site's tour of [the life of a system call](https://xv6.jyotiprakash.org/tours/05-life-of-a-system-call.html) walks the same path one line at a time.

A system call is only one of the traps that enter the kernel, and the others share its entry and exit code. Every trap from user mode enters through `uservec` and `usertrap()` and leaves through `prepare_return()` and `userret`; every trap taken in the kernel enters through `kernelvec` and `kerneltrap()` and ends with an `sret` to the interrupted kernel code. In between, the kinds part ways, and [the next chapter](/xv6-device-interrupts-and-kerneltrap#timer-path) follows the interrupt branches and sums them up in a table of what each kind of trap does in each place.

<Quiz id="q5" />

## Watching the calls with printk {#trace}

A three-line change to `syscall()` makes the kernel report every system call as it returns. It prints the pid, the number and the result for every process except init (pid 1) and the shell (pid 2), which keeps the shell's own calls, such as its reads from the keyboard, out of the picture:

```diff id="trace-diff"
--- a/kernel/syscall.c
+++ b/kernel/syscall.c
@@ -144,6 +144,9 @@
     // Use num to lookup the system call function for num, call it,
     // and store its return value in p->trapframe->a0
     p->trapframe->a0 = syscalls[num]();
+    if (p->pid > 2)
+      printk("pid %d: syscall %d -> %ld\n",
+             p->pid, num, (long)p->trapframe->a0);
   } else {
     printk("%d %s: unknown sys call %d\n", p->pid, p->name, num);
     p->trapframe->a0 = -1;
```

Booted on one hart, the patched kernel runs two commands. `echo hi > out` writes a file, and `cat out` reads it back:

```text id="trace-out"
$ echo hi > out
pid 3: syscall 12 -> ...
pid 3: syscall 21 -> 0
pid 3: syscall 15 -> 1
pid 3: syscall 7 -> 2
pid 3: syscall 16 -> 2
pid 3: syscall 16 -> 1
$ cat out
pid 4: syscall 12 -> ...
pid 4: syscall 7 -> 2
pid 4: syscall 15 -> 3
pid 4: syscall 5 -> 3
hi
pid 4: syscall 16 -> 3
pid 4: syscall 5 -> 0
pid 4: syscall 21 -> 0
```

Pid 3 is the shell's child for the first command. The shell parses the command line in the child, and the parser builds its command tree with `malloc()`. The child's heap, copied from a shell that has never allocated anything, is empty, so `malloc()` asks the kernel for memory with `sbrk` (12). Its result is the old size of the process, which depends on how large the compiled shell is, so it is elided here. Next the child sets up the redirection itself: `close(1)` (21) returns 0, and `open("out", ...)` (15) returns 1, because `open` always returns the lowest free descriptor and 1 has just been freed. Then `exec` (7) returns 2. `exec` does not return to the program that called it, yet the kernel still stores a result: `kexec()` returns `argc`, here 2 for the strings `echo` and `hi`, and the value lands in `a0`, which is exactly where the new program's `main(argc, argv)` looks for its first argument. `echo` then writes `hi` (16, 2 bytes) and the newline (16, 1 byte) into the file as two calls. Its last call, `exit` (2), does not return, so the trace has no line for it.

Pid 4 runs `cat`. After the same `sbrk` and `exec`, it opens the file and gets descriptor 3, reads 3 bytes, writes them to the console, which is why `hi` appears just before the line for that write, reads again and gets 0 for end of file, and closes the descriptor.

The same trace would expose a cost that is easy to miss. xv6's user `printf()` sends each character with its own `write` call ([putc()](xv6:user/printf.c#putc)), so printing a 20-character line costs 20 system calls. A C library on Linux collects the characters in a buffer and writes them with one call, as [the stdio buffer](/system-calls#stdio-buffer) explains. A well-known exercise, the trace lab of MIT's operating systems course, turns this patch into a proper tool: a new `trace(mask)` call stores a bit mask in the process, `kfork()` copies it to children, and `syscall()` prints a line only for the calls whose bits are set.

<Quiz id="q6" />

## The system-call reference {#reference}

The prototypes in `user/user.h` are the whole system-call interface a program sees:

```c id="user-h"
// system calls
int fork(void);
int exit(int) __attribute__((noreturn));
int wait(int *);
int pipe(int *);
int write(int, const void *, int);
int read(int, void *, int);
int close(int);
int kill(int);
int exec(const char *, char **);
int open(const char *, int);
int mknod(const char *, short, short);
int unlink(const char *);
int fstat(int fd, struct stat *);
int link(const char *, const char *);
int mkdir(const char *);
int chdir(const char *);
int dup(int);
int getpid(void);
char *sys_sbrk(int, int);
int pause(int);
int uptime(void);
int sync(void);
```

Source: [`user/user.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/user.h#L5-L27).

The table sorts them by number and gives what a successful call returns. Handlers 1, 2, 3, 6 and 11 to 14 are in `sysproc.c`, `sync`'s is in `log.c`, and the rest are in `sysfile.c`.

| # | Call | Returns on success |
|---|---|---|
| 1 | `fork()` | the child's pid in the parent, 0 in the child |
| 2 | `exit(status)` | does not return |
| 3 | `wait(&status)` | the pid of the child that exited |
| 4 | `pipe(fds)` | 0, with the two new descriptors in `fds` |
| 5 | `read(fd, buf, n)` | bytes read, 0 at end of file |
| 6 | `kill(pid)` | 0 |
| 7 | `exec(path, argv)` | does not return to the old program |
| 8 | `fstat(fd, &st)` | 0, with the file's metadata in `st` |
| 9 | `chdir(path)` | 0 |
| 10 | `dup(fd)` | the new descriptor |
| 11 | `getpid()` | the caller's pid |
| 12 | `sys_sbrk(n, mode)` | the old end of the process |
| 13 | `pause(ticks)` | 0 |
| 14 | `uptime()` | timer ticks since boot |
| 15 | `open(path, flags)` | a new descriptor |
| 16 | `write(fd, buf, n)` | bytes written |
| 17 | `mknod(path, major, minor)` | 0 |
| 18 | `unlink(path)` | 0 |
| 19 | `link(old, new)` | 0 |
| 20 | `mkdir(path)` | 0 |
| 21 | `close(fd)` | 0 |
| 22 | `sync()` | 0 |

A call that fails returns -1. xv6 has no `errno`, so -1 is all a program learns about the failure. Four calls cannot fail: `exit` does not return at all, and `getpid`, `uptime` and `sync` always succeed. The prototype of `exit` carries `__attribute__((noreturn))`, which tells the compiler that no code after the call needs to run, so `main()` can end with `exit(0)` and no `return`. Some failures are worth knowing by name. `wait` fails when the caller has no children, `kill` when no process has that pid (and always for pid 0), and `pause` when the caller is killed while it waits. A negative count passed to `pause` is treated as 0.

A register carries one number back, so a call that returns more uses memory. `pipe` writes its two descriptors into the caller's array with `copyout()`, and `fstat` copies a whole structure:

```c id="stat-h"
#define T_DIR    1 // Directory
#define T_FILE   2 // File
#define T_DEVICE 3 // Device

struct stat {
  int dev;     // File system's disk device
  uint ino;    // Inode number
  short type;  // Type of file
  short nlink; // Number of links to file
  uint64 size; // Size of file in bytes
};
```

Source: [`kernel/stat.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/stat.h#L1-L11).

`sys_fstat()` fetches the descriptor and the address of the caller's `struct stat`, and [filestat()](xv6:kernel/file.c#filestat) fills a copy on the kernel stack from the file's inode and copies it out. Figure 4 shows the layout the compiler gives the structure: `dev` and `ino` take 4 bytes each, `type` and `nlink` 2 bytes each, and the 8-byte `size` must start at a multiple of 8, so 4 bytes of padding come before it and the structure has 24 bytes. The user program's `stat()` in `user/ulib.c` is a library function rather than a system call: it opens the path, calls `fstat`, and closes the descriptor.

![The 24 bytes of struct stat drawn as three rows of 8 bytes, with offsets 0, 8 and 16 at the left. Bytes 0 to 3 hold dev, an int; bytes 4 to 7 hold ino, a uint; bytes 8 and 9 hold type, a short; bytes 10 and 11 hold nlink, a short; bytes 12 to 15 are padding, shaded grey; bytes 16 to 23 hold size, a uint64.](figures/stat-layout.svg)

*Figure 4. The 24 bytes of `struct stat` that `fstat` copies out. The padding keeps `size` on an 8-byte boundary.*

<Quiz id="q7" />

## Lab: adding getppid {#lab}

Adding a call touches each piece of this chapter once. The example is `getppid`, which returns the pid of the caller's parent. Work on your own checkout of the series' commit.

**Read.** Find the five places where `sync`, the newest call, appears: its number in [syscall.h](xv6:kernel/syscall.h), its stub line in [usys.pl](xv6:user/usys.pl), its prototype in [user.h](xv6:user/user.h), its `extern` declaration and table line in [syscall.c](xv6:kernel/syscall.c), and its handler in `kernel/log.c`.

**Change.** Make the same five edits for the new call:

1. `kernel/syscall.h` gets the number: `#define SYS_getppid 23`. The number 22 belongs to `sync`, so 23 is the next free one, and the table grows by one element.
2. `user/usys.pl` gets the line `entry("getppid");`, so the build generates the stub.
3. `user/user.h` gets the prototype `int getppid(void);`.
4. `kernel/syscall.c` gets the declaration `extern uint64 sys_getppid(void);` and the table line `[SYS_getppid] = sys_getppid,`.
5. `kernel/sysproc.c` gets the handler.

The handler is the only part that needs thought:

```diff id="getppid-handler"
@@ -110,3 +112,20 @@
   release(&tickslock);
   return xticks;
 }
+
+// return the pid of the caller's parent, or 0 if it has none.
+uint64
+sys_getppid(void)
+{
+  struct proc *p = myproc();
+  int ppid = 0;
+
+  acquire(&wait_lock);
+  if (p->parent) {
+    acquire(&p->parent->lock);
+    ppid = p->parent->pid;
+    release(&p->parent->lock);
+  }
+  release(&wait_lock);
+  return ppid;
+}
```

`p->parent` changes when a parent exits and its children are [handed to init](/xv6-fork-exit-wait-kill#reparent), and `kexit()` makes that change while it holds `wait_lock`. Holding `wait_lock` therefore keeps the parent pointer valid while the handler reads it. The parent's pid is read under the parent's own `p->lock`, taken after `wait_lock`, which is the order [`kwait()`](/xv6-fork-exit-wait-kill#wait-lock) uses. `wait_lock` is a global variable in `kernel/proc.c` that no header declares, so the patch also adds `extern struct spinlock wait_lock;` near the top of `sysproc.c`. Init has no parent, and for it the handler returns 0, as Linux does for its first process.

The handler hunk above goes at the end of `kernel/sysproc.c`; the block below holds the other edits, including the `extern` line for `wait_lock`.

<details><summary>The other edits of the patch</summary>

```diff id="getppid-full"
--- a/kernel/syscall.h
+++ b/kernel/syscall.h
@@ -21,3 +21,4 @@
 #define SYS_mkdir  20
 #define SYS_close  21
 #define SYS_sync   22
+#define SYS_getppid 23
--- a/kernel/syscall.c
+++ b/kernel/syscall.c
@@ -103,6 +103,7 @@
 extern uint64 sys_mkdir(void);
 extern uint64 sys_close(void);
 extern uint64 sys_sync(void);
+extern uint64 sys_getppid(void);
 
 // An array mapping syscall numbers from syscall.h
 // to the function that handles the system call.
@@ -130,6 +131,7 @@
   [SYS_mkdir]   = sys_mkdir,
   [SYS_close]   = sys_close,
   [SYS_sync]    = sys_sync,
+  [SYS_getppid] = sys_getppid,
   // clang-format on
 };
 
--- a/user/usys.pl
+++ b/user/usys.pl
@@ -43,3 +43,4 @@
 entry("pause");
 entry("uptime");
 entry("sync");
+entry("getppid");
--- a/user/user.h
+++ b/user/user.h
@@ -25,6 +25,7 @@
 int pause(int);
 int uptime(void);
 int sync(void);
+int getppid(void);
 
 // ulib.c
 int stat(const char *, struct stat *);
--- a/kernel/sysproc.c
+++ b/kernel/sysproc.c
@@ -7,6 +7,8 @@
 #include "proc.h"
 #include "vm.h"
 
+extern struct spinlock wait_lock;
+
 uint64
 sys_exit(void)
 {
```

</details>

**Run.** Save a test program as `user/ppid.c`, add `$U/_ppid\` to `UPROGS` in the `Makefile`, and boot with `make qemu`:

```c title="ppid.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  printf("pid %d, parent %d\n", getpid(), getppid());
  if (fork() == 0) {
    printf("child: pid %d, parent %d\n", getpid(), getppid());
    exit(0);
  }
  wait(0);
  exit(0);
}
```

**Observe.** On one hart, the patched kernel prints:

```text id="ppid-out"
$ ppid
pid 3, parent 2
child: pid 4, parent 3
```

The shell, pid 2, forked pid 3 to run the program, and the program's own child, pid 4, reports 3 as its parent.

![Five boxes for the five files that change: user/user.h with the prototype int getppid(void), user/usys.pl with entry("getppid"), kernel/syscall.h with SYS_getppid 23, kernel/syscall.c with the extern declaration and the table line, and kernel/sysproc.c with sys_getppid(). Under each box, what happens if that edit is missing: without the prototype the test program does not compile; without the stub it does not link; without the number the kernel does not compile; without the table line everything builds, and the call prints unknown sys call 23 and returns -1; without the handler the kernel does not link.](figures/add-syscall-files.svg)

*Figure 5. The five edits and what the absence of each one does. Only the missing table line gets past the build.*

Each of the five edits fails in its own way when it is missing (Figure 5). Without the number, `syscall.c` uses an undeclared name and the kernel does not compile. Without the handler, the kernel does not link. Without the stub, the test program does not link, and without the prototype it does not compile, because xv6 builds with `-Werror` and a call to an undeclared function draws a warning.

**Check.** Undo only the table line in `kernel/syscall.c`, keep the `extern` declaration, rebuild and run `ppid` again. Predict what happens before you try it.

> [!SOLUTION] Show solution
>
> 1. Everything still builds. The `extern` declaration names a function that `sysproc.c` defines, and an unused declaration draws no warning.
> 2. The largest index in the table is again 22, so the array has 23 elements, slots 0 to 22.
> 3. `getppid` loads 23 into `a7`. In `syscall()`, the test `num < NELEM(syscalls)` is $23 < 23$, which fails, so the call takes the error branch.
> 4. The kernel prints its message for each `getppid` call, and each call returns -1. The process is not killed, so the program goes on and prints its lines with -1 as the parent:
>
> ```text id="notable-out"
> $ ppid
> 3 ppid: unknown sys call 23
> pid 3, parent -1
> 4 ppid: unknown sys call 23
> child: pid 4, parent -1
> ```

The next chapter, [interrupts in xv6](/xv6-device-interrupts-and-kerneltrap), takes the other branches of `usertrap()`, the ones for device and timer interrupts, and the traps that arrive while the kernel itself is running. A larger version of this lab, a `getreadcount` call with a counter shared by all processes, is in [the system-call and scheduling labs](/xv6-labs-system-calls-and-scheduling#readcount-spec).

<Quiz id="q8" />
