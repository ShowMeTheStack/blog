---
title: "OS Services and System Calls Up Close: Cost, ELF, Loaders and Boot"
slug: "system-calls"
date: "2024-01-08T16:13:36.127Z"
updated: "2026-12-13"
description: "What an operating system offers programs and how a program asks for it: system calls counted with strace, the x86-64 Linux path into the kernel and back, what a call costs and how the vDSO avoids it, then ELF files, loaders, the ABI, OS design, booting and debugging."
tags: [operating-systems, system-calls, strace, libc, errno, vdso, elf, linker, loader, abi, boot]
series: "Operating Systems"
series_order: 58
teaches: [os-services, syscall-mechanism, syscall-table, libc-wrappers, syscall-cost, vdso, elf-format, loaders-linkers, boot-process]
mentions: [dual-mode, privileged-instructions, mode-switch-vs-context-switch, stdio-buffering, errno, meltdown, kpti, mechanism-vs-policy, abi, core-dump, page-fault, io-uring, readv, mmap]
prerequisites: [why-os, a-brief-on-kinds-of-os-kernels, processes-creating-processes]
merged_from: [system-calls]
---

A program on its own can only compute. Reading a file, printing a line, starting another program or asking the time all need the operating system, and the way to ask is a **system call**: like a child asking a parent to reach the high shelf, the program asks and the kernel checks the request before acting, as [What an Operating System Does](/why-os#system-calls) showed. This chapter looks at system calls closely on one real system, Linux on x86-64: how many a program makes, the path of one call through the processor and the kernel, what a call costs, and how the files that the kernel loads are built and started.

**Prerequisites:** user mode, kernel mode and the trap from [What an Operating System Does](/why-os#dual-mode); the cost of crossing into the kernel from [How a Kernel Is Built](/a-brief-on-kinds-of-os-kernels#crossing); `fork`, `exec` and file descriptors from [fork, exec, wait and Shell Plumbing](/processes-creating-processes).

## What an operating system provides {#services}

Users reach the system through a shell, a graphical interface or a touch screen, and programs through system calls. Four services serve the user's programs:

- **Program execution:** load, run and end a program, normally or with an error.
- **I/O and file systems:** read, write, create, delete and search files, set permissions, use devices.
- **Communication** between processes, on one machine or across a network.
- **Error detection** in the CPU, memory, devices or the program.

Three keep a shared machine under control: **resource allocation** (the CPU scheduler is one example), **accounting** of who used what, and **protection and security**.

The shell is an ordinary program with a few builtin commands; most commands are separate programs. `cd` must be a builtin because it changes the current directory of its own process; a separate `cd` program would change its own directory and exit, leaving the shell where it was.

## Counting the system calls of a copy {#counting-calls}

To a C program a system call looks like a function call. The copy program from Silberschatz's textbook uses nothing but system-call wrappers: it opens its input, creates its output, copies in a loop and closes both files.

```c title="mycp.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: mycp from to\n");
        return 1;
    }
    int in = open(argv[1], O_RDONLY);
    int out = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (in < 0 || out < 0) {
        perror("open");
        return 1;
    }
    char buf[4096];
    ssize_t n;
    while ((n = read(in, buf, sizeof buf)) > 0)
        if (write(out, buf, (size_t)n) != n)
            return 1;
    close(in);
    close(out);
    return 0;
}
```

`O_CREAT | O_TRUNC` creates or empties the output; mode 0644 (octal) lets the owner read and write and others read. `read` returns how many bytes it delivered.

**Problem.** `mycp` copies a 10000-byte file. How many `open`, `read`, `write` and `close` calls does it make?

> [!SOLUTION] Show solution
>
> 1. The first two reads deliver 4096 bytes each, 8192 in total, and the third delivers $10000 - 8192 = 1808$.
> 2. The program does not yet know that the file has ended, so it reads once more and gets 0, the end-of-file signal: $3 + 1 = 4$ reads.
> 3. Only the reads that returned data are followed by a write: 3 writes.
> 4. With 2 opens and 2 closes the total is $2 + 4 + 3 + 2 = 11$.
>
> The common mistake is to count 3 reads. A program learns about the end of a file only from a read that returns 0, and that read is a system call too.

`strace` runs a program and prints every system call with its arguments and result. On a statically linked `mycp` (which avoids the library-loading calls), with the trace limited to these four calls, it shows exactly these 11. The C function `open` is implemented with the system call `openat`, and the first file gets descriptor 3 because 0, 1 and 2 are stdin, stdout and stderr.

<details><summary>The trace of mycp copying 10000 bytes</summary>

```text
$ strace -e trace=openat,read,write,close -s 0 ./mycp.st in.bin out.bin
openat(AT_FDCWD, "in.bin", O_RDONLY)    = 3
openat(AT_FDCWD, "out.bin", O_WRONLY|O_CREAT|O_TRUNC, 0644) = 4
read(3, ""..., 4096)                    = 4096
write(4, ""..., 4096)                   = 4096
read(3, ""..., 4096)                    = 4096
write(4, ""..., 4096)                   = 4096
read(3, ""..., 4096)                    = 1808
write(4, ""..., 1808)                   = 1808
read(3, "", 4096)                       = 0
close(3)                                = 0
close(4)                                = 0
+++ exited with 0 +++
```

</details>

The dynamically linked `mycp` makes 41 calls (`strace -c`), 30 of them to start the program: `execve`, then the loader bringing in the C library with `openat`, `read`, `mmap` and `mprotect`. The real `cp` uses two calls of `copy_file_range`, which asks the kernel to copy the bytes itself; they return 10000 and then 0.

<Quiz id="q1" />

## Library functions and system calls {#libc-wrappers}

A call to `open` passes through the C library (glibc on most Linux systems). The functions, parameters and return values the programmer uses form an **API**, such as POSIX or the Windows API; below the library lies the **system-call interface**. The API keeps source portable and hides the assembly needed to enter the kernel.

Every system call has a number. On x86-64 Linux `read` is 0, `write` 1, `getpid` 39 and `kill` 62, and the kernel keeps a table whose entry $n$ is the function for call $n$. The numbers belong to one kernel on one kind of CPU, so a program that hard-codes them is tied to x86-64 Linux, while the name `write` works everywhere.

Not every library function is a system call. `strlen` counts bytes in the program's memory and makes 0 calls; `write` is a thin wrapper and makes exactly 1; `printf` collects output in a buffer and may make 0, 1 or several. The manual separates them: section 2 (`man 2 write`) holds system calls and section 3 (`man 3 printf`) the library.

### Inside printf: the stdio buffer {#stdio-buffer}

The C library keeps a 4096-byte buffer for stdout in the process's own memory. This program prints three short lines, or as many as its argument asks for.

```c title="lines.c"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    int n = argc > 1 ? atoi(argv[1]) : 3;
    for (int i = 1; i <= n; i++)
        printf("line %d\n", i);
    return 0;
}
```

The first `printf` asks the kernel with `fstat` what descriptor 1 is. For a file the library chooses **full buffering** and gets the buffer's memory with `brk`; each `printf` then copies its 7 bytes into the buffer without a system call, and at exit one `write` hands over all 21 bytes. On a terminal it chooses **line buffering** and flushes at each newline: three writes of 7 bytes.

![The process's memory at the top: three printf calls copy 7 bytes each into a 4096-byte buffer, at offsets 0, 7 and 14, leaving 4075 bytes free and no system call made. The library picks the buffering; below the line to the kernel, two cases: when stdout is a file the buffer is flushed once at exit with one write of 21 bytes; when stdout is a terminal it is flushed at each newline, giving three writes of 7 bytes.](figures/stdio-buffer.svg)

*Figure 1. Three `printf` calls fill the stdio buffer. Whether the kernel sees one write or three depends on where stdout goes.*

`strace` confirms both cases, and `ltrace -S` shows the `fstat` and `brk` calls inside the first [`printf`](/basic-inputoutput-channels) only. The same buffer explains why [fork can print a line twice](/processes-creating-processes#buffering).

Proses's version adds a `printf` without a newline and a direct `write`; run it to a terminal and into a pipe.

<ProsesReplay input="verify/proses/stdio-pipe.json" label="Replay the buffered output in Proses" />

**Problem.** `lines 1000` prints `line 1` to `line 1000`. How many `write` calls does it make when stdout is a file, and when it is a terminal?

> [!SOLUTION] Show solution
>
> 1. Each line is `line` (4 bytes), a space, the digits and a newline:
>
>    $$
>    \begin{aligned}
>    9 \times 7 &= 63 &&\text{lines 1 to 9},\\
>    90 \times 8 &= 720 &&\text{lines 10 to 99},\\
>    900 \times 9 &= 8100 &&\text{lines 100 to 999},\\
>    1 \times 10 &= 10 &&\text{line 1000}.
>    \end{aligned}
>    $$
>
> 2. The total is $63 + 720 + 8100 + 10 = 8893$ bytes.
> 3. To a file the buffer is flushed when full and at exit. $8893 / 4096 \approx 2.17$, so there are 3 writes: 4096, 4096 and $8893 - 8192 = 701$ bytes.
> 4. To a terminal every newline flushes: 1000 writes.
>
> On Linux the file run made exactly these 3 writes in each of three runs and the terminal run made 1000. The mistake is to give one answer for both: the count depends on where stdout goes.

<Quiz id="q2" />

> [!PROSES] Practice in Proses
> - [Which lines of a C program call the kernel](proses:topic/p01-sysc) has three more programs: a row of numbers, `fflush` before a long wait, and a file read and written.
> - [Who sets errno?](proses:exercise/os-x-wrapper) checks where the wrapper ends and the kernel begins.

## Passing parameters to the kernel {#parameters}

Arguments reach the kernel in **registers** (fastest, but few), in a **block** in memory whose address goes in a register, or on the **stack**, pushed by the program and popped by the kernel; the last two have no size limit. Linux uses registers, and blocks for anything larger.

On x86-64 Linux the call's number goes in `rax` and up to six arguments in `rdi`, `rsi`, `rdx`, `r10`, `r8` and `r9`; the result comes back in `rax` (`man 2 syscall`). For `write(4, buf, 4096)`: `rax` = 1, `rdi` = 4, `rsi` = the *address* of the buffer, `rdx` = 4096. None of the data travels in a register; the kernel copies the 4096 bytes from the process's memory.

A structure travels as a block. `sleep 1.5` builds a 16-byte `struct timespec` with `tv_sec` = 1 and `tv_nsec` = 500000000 and passes its address to `clock_nanosleep`; `strace` prints the block as `{tv_sec=1, tv_nsec=500000000}`. `uname` uses a block in the other direction: it passes the address of an empty structure of six 65-byte fields, and the kernel fills it in.

### Six kinds of system calls {#categories}

| Kind | Unix and Linux | Windows |
|:--|:--|:--|
| Process control | `fork`, `execve`, `exit`, `wait`, `kill`, `brk`, `mmap` | `CreateProcess`, `ExitProcess`, `WaitForSingleObject` |
| File management | `open`, `read`, `write`, `close`, `lseek`, `stat`, `unlink` | `CreateFile`, `ReadFile`, `WriteFile`, `CloseHandle` |
| Device management | `ioctl`, `read`, `write` | `SetConsoleMode`, `ReadConsole`, `WriteConsole` |
| Information maintenance | `getpid`, `alarm`, `nanosleep`, `uname` | `GetCurrentProcessId`, `SetTimer`, `Sleep` |
| Communication | `pipe`, `shm_open`, `mmap`, `socket`, `connect` | `CreatePipe`, `CreateFileMapping`, `MapViewOfFile` |
| Protection | `chmod`, `umask`, `chown`, `setuid` | `SetFileSecurity`, `InitializeSecurityDescriptor` |

Process control also covers waiting for events and locks. Unix treats devices as special files, so `read` and `write` work on them and `ioctl` covers the rest. Communication comes in two models, message passing and shared memory, the subject of [Interprocess Communication](/interprocess-communication#two-models).

These are the C library's names, and the kernel's own set can differ. On x86-64 there is no `send`, `recv` or `wait` system call: the library uses `sendto`, `recvfrom` and `wait4`. On 64-bit ARM and RISC-V the kernel has no `open`, `fork` or `time`, and the library uses `openat`, `clone` and the [vDSO](#vdso).

## Errors come back through errno {#errno}

The kernel reports an error as a negative number, for example $-2$. The wrapper stores 2 in `errno` and returns $-1$, so the program sees $-1$ with `errno` = 2 (`ENOENT`, no such file). On x86-64 Linux a raw result from $-4095$ to $-1$ means "minus an error number"; any other value is a success.

<details><summary>A program with three failing calls, and its output</summary>

```c title="errs.c"
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void show(const char *what, long r) {
    int e = errno;
    printf("%-20s returned %ld, errno %d (%s)\n", what, r, e, strerror(e));
}

int main(void) {
    long r = open("no_such_file", O_RDONLY);
    show("open(no_such_file)", r);
    getpid();                          /* succeeds: errno is left alone */
    printf("after getpid, errno is still %d\n", errno);
    r = kill(1, 0);                    /* may we signal init? */
    show("kill(1, 0)", r);
    int fd = open("errs.c", O_RDONLY);
    r = write(fd, "x", 1);             /* write on a read-only fd */
    show("write(read-only fd)", r);
    return 0;
}
```

```text
open(no_such_file)   returned -1, errno 2 (No such file or directory)
after getpid, errno is still 2
kill(1, 0)           returned -1, errno 1 (Operation not permitted)
write(read-only fd)  returned -1, errno 9 (Bad file descriptor)
```

</details>

In that program, `kill(1, 0)` asks only whether the caller may signal process 1, which belongs to root, and the protection check answers `EPERM`; writing to a read-only descriptor gives `EBADF`. Its second output line carries the rule: after the failed `open`, a successful `getpid` leaves `errno` at 2. A successful call never sets `errno` to 0 and may even change it, so check the return value first and read `errno` only after a $-1$. `strace -Z` (failed calls only) reveals one more when stdout is `/dev/null`, a device: an `ioctl` on descriptor 1 failing with `ENOTTY`, the library asking whether that device is a terminal to choose its buffering.

<Quiz id="q3" />

## One system call up close {#up-close}

Figure 2 shows the whole path of one call, `getpid`, on x86-64 Linux.

![A vertical flow. In user mode: pid = getpid(); then the C library wrapper puts 39 in rax and executes the syscall instruction; the syscall instruction itself saves the return address in rcx and the flags in r11, switches to privilege 0 and jumps to the kernel entry point. In kernel mode: entry_SYSCALL_64 runs swapgs, switches to the kernel stack and saves registers as pt_regs; do_syscall_64 checks the number and x64_sys_call picks entry 39; the getpid function does the work and its result goes into the saved rax; exit work delivers a signal or switches threads, restores registers and runs swapgs. Back in user mode: sysretq loads rip from rcx and the flags from r11 at privilege 3, and the wrapper returns the pid, or -1 and errno.](figures/syscall-path.svg)

*Figure 2. One system call from the program into the kernel and back.*

<ProsesReplay input="verify/proses/getpid-path.json" label="Replay the path of getpid in Proses" />

A program can make a system call without the C library. `raw3` below is GCC inline assembly with one instruction, `syscall`; the constraint letters put the variables in registers (`a` is `rax`, `D` `rdi`, `S` `rsi`, `d` `rdx`), and the last line tells the compiler that `rcx`, `r11` and memory change.

```c title="raw.c"
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>

static long raw3(long nr, long a, long b, long c) {
    long ret;
    __asm__ volatile ("syscall"
                      : "=a"(ret)
                      : "a"(nr), "D"(a), "S"(b), "d"(c)
                      : "rcx", "r11", "memory");
    return ret;
}

int main(void) {
    long r = raw3(1, 1, (long)"hi from asm\n", 12);
    printf("raw write returned %ld\n", r);
    printf("raw getpid    = %ld\n", raw3(39, 0, 0, 0));
    printf("libc getpid() = %ld\n", (long)getpid());
    printf("raw write(99) = %ld\n", raw3(1, 99, (long)"x", 1));
    printf("raw call 999  = %ld\n", raw3(999, 0, 0, 0));
    errno = 0;
    r = syscall(SYS_write, 99, "x", 1);
    printf("syscall(SYS_write, 99) = %ld, errno = %d\n", r, errno);
    return 0;
}
```

```text output-of="raw.c"
hi from asm
raw write returned 12
raw getpid    = 2
libc getpid() = 2
raw write(99) = -9
raw call 999  = -38
syscall(SYS_write, 99) = -1, errno = 9
```

The text is printed without `printf`, and the raw and library `getpid` agree. The last lines show the kernel's raw answers: a write to the unopened descriptor 99 gives $-9$ (`EBADF`), number 999 is no call at all and gives $-38$ (`ENOSYS`), and the same bad write through the library's `syscall` function gives $-1$ with `errno` 9. Under `strace` the two `getpid` calls look identical, because the kernel sees only registers.

### The syscall instruction and the entry code {#entry}

The `syscall` instruction is carried out by the CPU alone, using values the kernel wrote at boot into privileged model-specific registers (MSRs). It saves the return address in `rcx` and the flags in `r11`, clears the flag bits listed in `IA32_FMASK` (on Linux including the interrupt flag), switches to privilege level 0, and jumps to the address in `IA32_LSTAR`, the kernel's entry code `entry_SYSCALL_64`. It leaves the stack pointer alone, so the kernel's first job is to leave the untrusted user stack.

The entry code runs `swapgs`, so that the `gs` register points at this CPU's kernel data, switches to the current thread's kernel stack, and saves the user registers there as `struct pt_regs`. Then `do_syscall_64` checks the number: in range, `x64_sys_call` runs the function for it; out of range, the result is $-38$.

> [!DEEPER] Going deeper: the five steps of syscall, struct pt_regs, and xv6
>
> **The instruction.** (1) `rcx` receives `rip`, the address of the next instruction. (2) `r11` receives the flags register. (3) The flag bits in `IA32_FMASK` are cleared, so interrupts are off for the first instructions. (4) `cs` and `ss` receive the kernel's selectors from `IA32_STAR`; the low two bits of `cs` are the privilege level, now 0. (5) `rip` receives `IA32_LSTAR`. Writing these MSRs is privileged, so no user program can move the entry point.
>
> **The saved registers.** `swapgs` exchanges the user's GS base with the kernel's, kept in an MSR. Pushing downward from the top of the thread's kernel stack, the entry code first stores the five values needed to return: the user's `ss` and `rsp`, the flags (from `r11`), `cs`, and `rip` (from `rcx`). Then `orig_ax`, the call's number, in its own slot so that it survives when `rax` receives the result. Then the general registers, so the six arguments now sit in memory, and the `rax` slot starts at $-38$, the answer if no function runs. The 21 slots of 8 bytes form `struct pt_regs`; `do_syscall_64` reads the number and arguments from it and writes the result into its `rax` slot. The names `entry_SYSCALL_64`, `do_syscall_64`, `x64_sys_call` and `sys_call_table` are real symbols of a running kernel, listed in `/proc/kallsyms`.
>
> **xv6.** The teaching kernel xv6 on RISC-V follows the same plan. A user program puts the number in `a7` and executes `ecall`. [uservec](xv6:kernel/trampoline.S#uservec) saves the user registers into the trapframe, switches to the kernel's page table and jumps to [usertrap()](xv6:kernel/trap.c#usertrap), which recognises a system call and calls [syscall()](xv6:kernel/syscall.c#syscall). That function reads the number from the saved `a7`, calls the matching entry of the [syscalls table](xv6:kernel/syscall.c#L109), an array of function pointers, and stores the result in the saved `a0`. xv6 switches page tables on every trap, which Linux does only with the Meltdown defence described [below](#meltdown).

### The table and the way back {#table-and-return}

The kernel's system-call table is generated from a list of numbers and functions: 0 `read`, 1 `write`, 39 `getpid`, 228 `clock_gettime`, 257 `openat`. A number never changes its meaning once assigned, so old programs keep running on new kernels; the numbers are part of the **ABI**, the binary contract between compiled programs and the kernel.

On the way back the result goes into the saved `rax`. Before leaving, the kernel delivers any pending signal and, if the scheduler wants another thread to run, switches here; every return is therefore a chance for a [context switch](/process-states-pcb-and-context-switch#mode-vs-context), although the call itself is only a mode switch. Then the registers are restored, `swapgs` runs again, and `sysretq` loads `rip` from `rcx`, the flags from `r11`, and returns to privilege level 3.

A function call on x86-64 passes its fourth argument in `rcx`. The `syscall` instruction overwrites `rcx` with the return address, so system calls pass the fourth argument in `r10` instead.

### Reading a call from its registers {#registers-example}

**Problem.** A program stopped at its `syscall` instruction shows `rax` = 257, `rdi` = $-100$, `rsi` = the address of `"ro/log.txt"`, `rdx` = 65, `r10` = 420 and `rcx` = 4198710. `O_WRONLY` is 1 and `O_CREAT` is 64. Which call is this? If the kernel returns $-13$, what does the C program see?

> [!SOLUTION] Show solution
>
> 1. `rax` names the call: 257 is `openat`. Read `rdi`, `rsi`, `rdx`, `r10` as its arguments.
> 2. `rdi` = $-100$ is `AT_FDCWD`: a relative path starts at the current directory. `rsi` is the path.
> 3. `rdx` = 65 = 64 + 1 = $2^6 + 2^0$: bit 6 (`O_CREAT`) and bit 0 (`O_WRONLY`).
> 4. `r10` = 420 is the mode. Each octal digit is 3 bits, and $6 \times 64 + 4 \times 8 + 4 = 420$, so 420 is octal 644.
> 5. `rcx` is a leftover; the system call does not read it. Reading the fourth argument from `rcx`, as in a function call, would give a mode of 4198710.
> 6. The call is `openat` of `ro/log.txt` relative to the current directory, write-only, created if missing, mode 0644. The result $-13$ lies in $[-4095, -1]$, so it is error 13, `EACCES` (permission denied). The wrapper stores 13 in `errno` and returns $-1$; the program never sees $-13$.
>
> On Linux, with `ro` a directory of mode 555 (no write permission, so no file can be created in it), `strace -P ro/log.txt` shows exactly this call returning `-1 EACCES`, and the program prints `fd = -1, errno = 13`.

Proses calls it `open`, not `openat`; the error path is the same.

<ProsesReplay input="verify/proses/open-eacces.json" label="Replay a refused open in Proses" />

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [The system-call path](proses:topic/p01-syscall) runs a call of your choice, `read`, `open` or a missing number, through the wrapper, the table and back.
> - [The stack pointer through a trap](proses:exercise/os-x-trap-frame) asks which stack is in use at each step of the entry.
> - [The system-call path](proses:lesson/os-syscall) is an eight-minute lesson on the same path.

## What a system call costs {#cost}

A small program runs each operation 10 million times and divides: a call to an ordinary function that is not inlined, the library's `getpid`, a raw `syscall` 39, `clock_gettime` through the library, and `clock_gettime` forced through a real system call.

> [!REALRUN] On a real machine
>
> Pinned to one core of an Intel desktop processor; three runs printed the same values to within 0.1 ns. This is the third:
>
> ```text
> function call             0.4 ns
> getpid()                 54.6 ns
> raw syscall 39           53.8 ns
> clock_gettime vDSO        9.6 ns
> clock_gettime syscall    74.4 ns
> ```

<details><summary>Full program</summary>

```c title="cost.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>

#define N 10000000

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

static long raw0(long nr) {
    long ret;
    __asm__ volatile ("syscall" : "=a"(ret) : "a"(nr) : "rcx", "r11", "memory");
    return ret;
}

__attribute__((noinline)) static long plain(long x) {
    __asm__ volatile ("");
    return x + 1;
}

int main(void) {
    struct timespec ts;
    volatile long sink = 0;
    double t0;

    t0 = now();
    for (int i = 0; i < N; i++) sink += plain(i);
    printf("function call          %6.1f ns\n", (now() - t0) / N);
    t0 = now();
    for (int i = 0; i < N; i++) sink += getpid();
    printf("getpid()               %6.1f ns\n", (now() - t0) / N);
    t0 = now();
    for (int i = 0; i < N; i++) sink += raw0(39);
    printf("raw syscall 39         %6.1f ns\n", (now() - t0) / N);
    t0 = now();
    for (int i = 0; i < N; i++) { clock_gettime(CLOCK_MONOTONIC, &ts); sink += ts.tv_nsec; }
    printf("clock_gettime vDSO     %6.1f ns\n", (now() - t0) / N);
    t0 = now();
    for (int i = 0; i < N; i++) { syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &ts); sink += ts.tv_nsec; }
    printf("clock_gettime syscall  %6.1f ns\n", (now() - t0) / N);
    return 0;
}
```

</details>

A system call took about 55 ns, more than a hundred times a function call. `getpid` does almost nothing, so nearly all of it is the trip in and out. `clock_gettime` as a system call took 74 ns, because the kernel also reads the clock and copies the result out; through the library it took under 10 ns, because it never entered the kernel. Later sections use these values; they depend on the processor.

**Problem.** A logger writes 2000000 events and calls `getpid` and `clock_gettime` for each. (a) How long do the calls take? (b) How long if `clock_gettime` were a real system call? (c) How long if `getpid` were called once and remembered?

> [!SOLUTION] Show solution
>
> 1. (a) Each event costs $55 + 9.6 = 64.6$ ns: $2\,000\,000 \times 64.6\ \text{ns} = 129.2$ ms.
> 2. (b) Each event costs $55 + 74 = 129$ ns: $258.0$ ms, twice as much.
> 3. (c) 55 ns once, then $2\,000\,000 \times 9.6\ \text{ns} = 19.2$ ms.
>
> Both savings come from entering the kernel less often. Library calls are not equally expensive (9.6 ns against 55 ns), so count traps rather than calls.

<Quiz id="q5" />

### The hidden part of the cost: Meltdown and Spectre {#meltdown}

Part of those 55 ns guards the border. Processors use **speculative execution**, running later instructions before knowing whether earlier ones were allowed, and the 2018 attacks Meltdown and Spectre showed that discarded speculative work leaves traces in the cache. On affected processors the defences run on every crossing: **KPTI** (kernel page-table isolation) unmaps the kernel while user code runs, at the price of a page-table switch per crossing, softened by PCIDs, the x86 form of the [ASIDs](/paging-and-the-tlb#asid) that tag TLB entries; Spectre defences restrict branch prediction, and defences against the related MDS leaks of 2019 clear CPU buffers before returning to user mode.

> [!DEEPER] Going deeper: how Meltdown reads kernel memory
>
> User code reads one byte of kernel memory. The permission check fails, but on an affected processor the byte reaches the next instructions before the fault is raised, and they use it as an index: they read page $v$ of an array `probe`, say page 5. The fault then discards the speculative results, but page 5 of `probe` stays in the cache. The program times one read of every page of `probe`; only page 5 is fast, so the byte was 5. Byte by byte, kernel memory leaks out. With KPTI the user page table does not map the kernel, so there is nothing to read speculatively.
>
> **Spectre** trains the branch predictor so that the processor speculatively runs code at a place the attacker chooses. The kernel's defences restrict the prediction of indirect jumps (jumps to an address held in a register), place barriers after `swapgs` in the entry code and clear the general registers on entry; the separate MDS defences clear CPU buffers with `VERW` before returning to user mode. On the processor measured above the kernel reports a hardware Spectre defence (enhanced IBRS) and uses `VERW` to clear the register file of its smaller cores against RFDS, a member of the MDS family. The processor measured above is not affected by Meltdown, so KPTI is off there and its 55 ns contain no page-table switch. The kernel picks at boot the defences a given processor needs; how much of the 55 ns they take could only be measured by rebooting without them.

## The vDSO: some calls without a trap {#vdso}

Every Linux process contains a small library that nobody linked: the **vDSO** (virtual dynamic shared object), mapped by the kernel itself, next to the **vvar** pages, read-only data that the kernel keeps up to date. For `clock_gettime` the C library calls the vDSO's version, which reads the clock data in vvar and the processor's **time-stamp counter** (a 64-bit counter that `rdtsc` can read in user mode) and computes the time without leaving user mode.

![Left, one process's address space from top to bottom: stack, [vdso] (readable and executable, with clock_gettime, time, gettimeofday, getcpu and getrandom), [vvar] (read-only clock data), the C library and the program. Right, clock_gettime() runs vDSO code that reads vvar and the time counter and returns in about 10 ns with no trap, while getpid() crosses into the kernel, about 55 ns for the round trip. At the bottom the kernel writes the clock data into vvar.](figures/vdso.svg)

*Figure 3. `clock_gettime` stays in user mode; `getpid` has to enter the kernel.*

The kernel passes the vDSO's address in the **auxiliary vector** (entry `AT_SYSINFO_EHDR`) on the new process's stack. Copied to a file, its 8192 bytes are an ordinary [ELF](#elf) shared library, and `nm -D` lists `clock_gettime`, `clock_getres`, `gettimeofday`, `time`, `getcpu` and `getrandom`, but no `getpid`.

```c title="vt.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

int main(void) {
    struct timespec ts;
    struct timeval tv;
    for (int i = 0; i < 3; i++) {
        clock_gettime(CLOCK_REALTIME, &ts);
        gettimeofday(&tv, NULL);
        getpid();
    }
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    printf("3 rounds done\n");
    return 0;
}
```

The loop makes 9 library calls but only 3 trips, one per `getpid`; `strace` prints three `getpid()` lines and no clock call from the loop. The tempting wrong answers are 9 (counting library calls) and 1 (assuming `getpid` is cached, as some older C libraries did). After the loop, `CLOCK_PROCESS_CPUTIME_ID` does appear as a real `clock_gettime`: the vDSO can only read what the kernel has published, and a process's CPU time must be computed by the kernel. If the clock source cannot be read in user mode, as in some [virtual machines](/protection-virtual-everything#cpu-steal), the vDSO falls back to the system call.

<Quiz id="q6" />

## System programs and daemons {#system-programs}

Above the system calls lie the **system programs** shipped with the operating system: file management (`cp`, `ls`), status information (`date`, `df`), file modification (`vim`, `grep`), language support and loading (`gcc`, `gdb`, `ld.so`), communications (`ssh`), and background services. A background service is a **daemon**: `cron` runs timed jobs and `cups` handles printers. On one Ubuntu desktop 43 services were running, all started at boot by `systemd`.

## From source file to running process {#linkers-loaders}

The compiler turns `main.c` into a **relocatable object file** `main.o` whose addresses are not final. The **linker** combines object files and libraries into an **executable**, doing **relocation**: giving every function and variable its final address and fixing every reference to it. The **loader** brings the executable into memory as a process, and shared libraries are linked at load time. A statically linked small program, with the library code copied in, came to 816888 bytes; a dynamically linked one, which names the C library for `ld.so` to link at start-up, came to 16048 bytes ([static versus dynamic](/what-is-the-c-library#static-vs-dynamic)).

### Inside an ELF file {#elf}

Linux stores object files, executables, shared libraries and core dumps in **ELF**, the Executable and Linkable Format. This program has one variable of each kind.

```c title="elf.c"
#include <stdio.h>

int count = 7;               /* initialised global: .data */
char buf[100000];            /* zero global: .bss, no bytes in the file */
const char msg[] = "hello";  /* read only: .rodata */

int main(void) {
    buf[0] = 'x';
    printf("%s %d %c\n", msg, count, buf[0]);
    return 0;
}
```

The compiled file is 16048 bytes. Its 64-byte **ELF header** (`readelf -h`) names the class ELF64, the type DYN (a position-independent executable), the machine x86-64 and the entry point 0x1060, where `_start` runs before `main`. At offset 0x40 the **program header table** lists the **segments**, which the loader reads; at the end the **section header table** lists the **sections**, which the linker and `gdb` read. A segment groups sections that need the same permissions.

```text
$ readelf -S -W elf      (four of the 31 sections)
  [Nr] Name   Type     Address          Off    Size   ES Flg Lk Inf Al
  [14] .text  PROGBITS 0000000000001060 001060 00012b 00  AX  0   0 16
  [16] .rodata PROGBITS 0000000000002000 002000 000014 00   A  0   0  4
  [25] .data  PROGBITS 0000000000004000 003000 000014 00  WA  0   0  8
  [26] .bss   NOBITS   0000000000004020 003014 0186c0 00  WA  0   0 32
$ readelf -l -W elf      (the four LOAD segments)
  Type   Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
  LOAD   0x000000 0x0000000000000000 0x0000000000000000 0x000608 0x000608 R   0x1000
  LOAD   0x001000 0x0000000000001000 0x0000000000001000 0x000199 0x000199 R E 0x1000
  LOAD   0x002000 0x0000000000002000 0x0000000000002000 0x000148 0x000148 R   0x1000
  LOAD   0x002db8 0x0000000000003db8 0x0000000000003db8 0x00025c 0x018928 RW  0x1000
```

`.text` (flags A, X: loaded, executable) holds the code, `.rodata` (A) holds `msg`, `.data` (W: writable) holds `count` and its 7, and `.bss` is `NOBITS`: a size, 0x186c0, and no bytes in the file. Each LOAD segment has one set of permissions, and where MemSiz exceeds FileSiz the loader fills the rest with zeros, which is how `.bss` gets memory.

![Two columns. Left, the file elf, 16048 bytes, by offset: ELF header at 0x0, program headers at 0x40, dynamic-link tables at 0x350, .text at 0x1060, .rodata at 0x2000, RELRO tables at 0x2db8, .data at 0x3000, .bss with no bytes at 0x3014, section headers at 0x36f0. Right, memory from the load address: LOAD R at 0x0, LOAD R E at 0x1000, LOAD R at 0x2000, LOAD RW at 0x3db8, and a dashed zero-filled region from 0x4014 to 0x1c6e0 of 100044 bytes holding .bss with buf. Arrows lead from the file regions to the segments. Below: the RW segment has FileSiz 0x25c = 604 bytes and MemSiz 0x18928 = 100648 bytes; the linker reads sections, the loader reads only segments.](figures/elf-layout.svg)

*Figure 4. The sections of `elf` in the file and the four LOAD segments in memory.*

> [!DEEPER] Going deeper: reading every column
>
> **Sections.** Address is the section's place in memory from the load address, Off its offset in the file, Size its size, and Al its alignment, of which the address must be a multiple. `PROGBITS` means the bytes are in the file. `.data` starts at 0x4000 with 0x14 = 20 bytes (4 for `count`, the rest startup data) and ends at 0x4014. `.bss` needs alignment 0x20 = 32; 0x4014 is not a multiple of 0x20, so `.bss` starts at the next one, 0x4020, and 12 bytes stay unused.
>
> **Segments.** Offset is where the bytes start in the file, VirtAddr where they go in memory (from the load address, since this is a PIE), and PhysAddr is unused for programs. In the code segment FileSiz and MemSiz are both 0x199 = 409 bytes, so the loader maps that file range onto that memory range. Align 0x1000 = 4096 is the page size, because mappings come in whole pages. The full output has two more important lines: INTERP names the dynamic loader `/lib64/ld-linux-x86-64.so.2`, and GNU_STACK asks for a non-executable stack.

**Problem.** The file is 16048 bytes but holds a 100000-byte array. Its last LOAD has Offset 0x2db8, FileSiz 0x25c and MemSiz 0x18928. How many bytes does the loader create in memory that are not in the file, and what are they?

> [!SOLUTION] Show solution
>
> 1. Convert: 0x25c $= 2 \times 256 + 5 \times 16 + 12 = 604$, and 0x18928 $= 100648$.
> 2. $100648 - 604 = 100044$ bytes are not in the file; the loader fills them with zeros.
> 3. Check against the sections. `.bss` is 0x186c0 = 100032 bytes. `nm` puts `buf` at 0x4040, so `.bss` begins at 0x4020 with 32 bytes of startup data and alignment, then the 100000 bytes of `buf`.
> 4. The other $100044 - 100032 = 12$ bytes are the gap from 0x4014 to 0x4020.
> 5. So 604 bytes come from the file and 100044 are zero-filled, up to 0x3db8 + 0x18928 = 0x1c6e0.
>
> A big array does not make a big file. Give `buf` one nonzero initial value and it moves to `.data`, and the file grows by 100000 bytes.

<Quiz id="q7" />

### What the loader does {#loader}

When the shell calls `execve` on `elf`, the kernel reads the ELF header and the program headers and maps the four LOAD segments. It copies nothing: pages arrive when first touched, by [demand paging](/demand-paging-and-copy-on-write#demand-paging). Seeing INTERP, it also maps `ld-linux-x86-64.so.2` (the file of the dynamic loader `ld.so`) and starts it. In user mode, `ld.so` finds the C library, maps it, fixes the addresses that refer to it, and jumps to the entry 0x1060, `_start`, which [calls `main` and then `exit` with its return value](/structure-of-a-c-program#main).

`strace` shows the order: `execve`, an `openat` of `/etc/ld.so.cache` (the loader's index of libraries), an `openat` of `libc.so.6`, then `main`'s `write`. There is no `openat` for `ld-linux`, because the kernel mapped it. A static executable has no INTERP, and the kernel jumps straight to its entry point.

> [!DEEPER] Going deeper: a loader on one page, xv6's exec
>
> xv6 has no dynamic linking, so its [kexec](xv6:kernel/exec.c#kexec) is a complete loader. It checks the ELF magic number, builds a fresh page table, and for every LOAD program header allocates pages and copies the segment's bytes from the file with [loadseg](xv6:kernel/exec.c#loadseg); memory beyond FileSiz stays zero because new pages are zeroed. It then builds the user stack with the argument strings, sets the saved program counter to the ELF entry point, and replaces the old page table. Linux maps file pages instead of copying them, and starts `ld.so` when the file names an interpreter.

## The ABI: why a Linux binary will not run on Windows {#abi}

A compiled Linux program fails on Windows for three reasons: other system calls and numbers; another binary format (ELF on Linux, PE on Windows, Mach-O on macOS); and another **ABI**, the machine-level rules for argument registers, type sizes and system calls. Even Linux's `write` is 1 for 64-bit programs and 4 for 32-bit ones. Portable programs are interpreted (Python), run on a virtual machine (the JVM), or are written to a standard API such as POSIX and recompiled.

The x86-64 Linux function-call ABI (System V) passes the first six integer arguments in `rdi`, `rsi`, `rdx`, `rcx`, `r8` and `r9`, the rest on the stack, and returns in `rax`. For `f(1, 2, 3, 4, 5, 6, 7, 8)` with eight `long` parameters, unoptimised `main` contains:

```text
$ objdump -d -M intel --no-show-raw-insn abi    (part of main)
    11ac:	push   0x8
    11ae:	push   0x7
    11b0:	mov    r9d,0x6
    11b6:	mov    r8d,0x5
    11bc:	mov    ecx,0x4
    11c1:	mov    edx,0x3
    11c6:	mov    esi,0x2
    11cb:	mov    edi,0x1
    11d0:	call   1149 <f>
    11d5:	add    rsp,0x10
```

Arguments 1 to 6 go in the six registers; 7 and 8 are pushed right to left (8 first), so that 7 lies nearest the top, and `add rsp,0x10` removes both after the return. A common mistake is to push 7 first; another is to expect the same rules everywhere, while the Windows x64 ABI passes only four arguments in registers.

> [!DEEPER] Going deeper: the stack at the call
>
> In Intel syntax the destination comes first. `r9d` and `edi` are the low 32 bits of `r9` and `rdi`, and writing a 32-bit register clears the upper half, so `rdi` holds a full 1. `rsp` points at the top of the stack, which grows downward: `push 0x8` moves `rsp` down 8 bytes and stores 8, then `push 0x7` stores 7 below it. `call` pushes the return address 0x11d5 and jumps to `f`, so inside `f` argument 7 is at `rsp + 8` and argument 8 at `rsp + 16`, whatever the number of arguments. `add rsp,0x10` drops the 16 bytes after the return.

<details><summary>Full program</summary>

```c title="abi.c"
#include <stdio.h>

long f(long a, long b, long c, long d, long e, long g, long h, long i) {
    return a + b + c + d + e + g + h + i;
}

int main(void) {
    long r = f(1, 2, 3, 4, 5, 6, 7, 8);
    printf("f returned %ld\n", r);
    return 0;
}
```

```text output-of="abi.c"
f returned 36
```

</details>

## Design goals, mechanism and policy {#design}

Users want a convenient, reliable, safe and fast system; builders want one that is easy to maintain, flexible and efficient. The goals conflict, and the kind of system (batch, time-sharing, real-time, phone) sets their weights.

A **mechanism** says *how* something is done, such as a timer interrupt; a **policy** says *what* is done, such as how long a process may run. Kept apart, a new time slice changes a parameter and the mechanism stays. Microkernels keep only mechanisms in the kernel; Windows and macOS build much policy in, for the same look everywhere; Linux has one scheduling mechanism and several classes chosen per process. Disk scheduling is a clean example: the block layer, between file systems and drivers, queues requests (mechanism), and the order is a policy chosen among `none`, `mq-deadline`, `bfq` and `kyber`, changed on a running system by writing the name into a small per-disk file, with no rebuild and no reboot.

> [!DEEPER] Going deeper: what operating systems are written in
>
> Early systems were written in assembly, Burroughs' MCP in ALGOL and MULTICS in PL/I; Linux and Windows are mostly C with some assembly, Linux also accepts Rust drivers, and Android adds C++ libraries and Java frameworks. A high-level language is quicker to write, debug and port, at a small cost in speed; the big gains come from good data structures and algorithms, so find the bottleneck first.

**Problem.** Mark each item M (mechanism) or P (policy): (1) the page-fault trap; (2) `vm.swappiness = 60`; (3) the [out-of-memory killer's](/virtual-memory-in-real-systems#oom-killer) choice of victim; (4) the system call `sched_setscheduler`, which sets how a process is scheduled; (5) the rule of `SCHED_FIFO`, under which the highest-priority ready thread runs until it blocks or yields; (6) the context-switch code; (7) a file mode of 640; (8) the permission check in `open`.

> [!SOLUTION] Show solution
>
> Ask of each item: does it decide, or does it carry out a decision?
>
> 1. M: the trap says how a missing page is caught; which page to bring in is decided elsewhere.
> 2. P: how eagerly to swap is a choice, written as a number.
> 3. P: the killer lives in the kernel, but which process dies is a decision (it picks the highest score the kernel keeps per process).
> 4. M: users call it, but it is the tool with which a user selects a policy (the command `chrt` uses it).
> 5. P: it lives in the kernel and decides who runs next; Linux itself calls it a scheduling policy, and `chrt -p` prints a process's policy, such as `SCHED_OTHER`. [Real-Time CPU Scheduling](/real-time-scheduling#fifo-rr) treats it fully.
> 6. M: it switches to whichever thread was chosen.
> 7. P: who may read the file is the owner's decision.
> 8. M: it applies whatever mode is set.
>
> Mechanisms: 1, 4, 6, 8. Policies: 2, 3, 5, 7. Items 3, 4 and 5 break the tempting rule "in the kernel means mechanism, set by the user means policy".

<Quiz id="q8" />

## Building and booting the kernel {#boot}

Building a kernel means configuring, compiling the image and modules, and installing. Each option is `y` (built in), `m` (a loadable module) or off; one Ubuntu kernel had 3347 options built in and 6707 as modules, a compressed image `vmlinuz` of about 17 MB and an `initrd.img` of about 92 MB.

1. At power-on the **firmware** runs: BIOS, or its successor UEFI.
2. It starts the **boot loader** GRUB from the EFI system partition.
3. GRUB loads the kernel and the **initramfs** into RAM and passes a command line, for example `root=UUID=...` for the root file system, `ro` to mount it read-only at first, and `crashkernel=...` to reserve memory for a crash kernel.
4. The kernel runs the initramfs programs, which hold the drivers for the real disk.
5. The real root file system is mounted.
6. Process 1, `systemd` on most distributions, starts the services.

> [!DEEPER] Going deeper: how xv6 boots
>
> The RISC-V firmware jumps to [_entry](xv6:kernel/entry.S#_entry), which gives each hardware thread a stack and calls [start()](xv6:kernel/start.c#start). `start` runs in machine mode: it sets up the timer, delegates interrupts and exceptions to supervisor mode, and drops into supervisor mode at [main()](xv6:kernel/main.c#main). `main` initialises the memory allocator, page tables, process table, traps, interrupt controller and file system, and creates the first user process, which runs `init`, which starts a shell. There is no boot loader, no initramfs and no service manager.

> [!PROSES] Practice in Proses
> - [Booting, from firmware to init](proses:topic/p01-boot) lets you change the boot order and devices and watch which loader runs.
> - [From power-on to the first process](proses:lesson/os-boot) is a six-minute lesson on the same steps.
> - [Which pid?](proses:exercise/os-x-boot-pid) asks for the process ID of the first process.

## Debugging and performance tuning {#debugging}

Logs (`journalctl`) come first. A crashed process can leave a **core dump**; a crashed kernel leaves a **crash dump**, written by a second kernel (kdump) that Linux keeps in reserved memory and boots with `kexec`, because a crashed kernel cannot trust its own file-system code. The program in the box below sums a list of 1, 2 and 3 but tests the node's value where it should test for NULL. Given the program and its core, `gdb`'s backtrace shows `SIGSEGV` in `sum` at line 10 with `n` equal to 0x0, called from `main` at line 21, and `s` equal to 6: the loop ran past the last node. No rerun was needed ([gdb basics](/simple-debugging-with-gdb)).

<details><summary>Full program</summary>

```c title="crash.c"
#include <stdio.h>

struct node {
    int value;
    struct node *next;
};

int sum(struct node *n) {
    int s = 0;
    while (n->value != 0) {      /* bug: should test n != NULL */
        s += n->value;
        n = n->next;
    }
    return s;
}

int main(void) {
    struct node c = {3, NULL};
    struct node b = {2, &c};
    struct node a = {1, &b};
    printf("sum = %d\n", sum(&a));
    return 0;
}
```

</details>

Performance tools either keep **counters** (`ps`, `top`, `vmstat`, `/proc`) or **trace** events (`strace`, `gdb`, `perf`, `tcpdump`); many distributions keep `perf`'s hardware counters from ordinary users.

> [!DEEPER] Going deeper: BPF, and Kernighan's rule
>
> BPF (from Berkeley Packet Filter, its first use) loads a small user program into the kernel and attaches it to an event such as a system call or a disk request. A verifier first checks that it has no unbounded loop and no bad memory access, so a faulty probe cannot crash the kernel. `bpftrace` and BCC (the BPF Compiler Collection) build on it; it needs root, and its strength is tracing a running production system. And Kernighan's rule: debugging is twice as hard as writing the code, so code written as cleverly as possible is, by definition, too clever to debug.

### Predicting a counter: page faults {#fault-count}

Counters are most useful when predicted. `work.c` (in the box below) allocates 64 MiB and touches every 4096-byte page with `memset`, then reports its fault counts. With [transparent huge pages](/virtual-memory-in-real-systems#huge-pages) set to `madvise`, Ubuntu's default, the first touch of each page is one **minor fault** (a zeroed frame, no disk); with `always`, 2 MiB pages cut the count to a few dozen. With an argument of 0 it touches nothing and reports 74 minor faults, the cost of starting.

<details><summary>Full program</summary>

```c title="work.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>

int main(int argc, char *argv[]) {
    size_t mib = argc > 1 ? strtoul(argv[1], NULL, 10) : 64;
    size_t size = mib * 1024 * 1024;
    if (size > 0) {
        char *p = malloc(size);
        if (p == NULL)
            return 1;
        memset(p, 1, size);                 /* touch every page once */
        printf("touched %zu MiB, last byte %d\n", mib, p[size - 1]);
        free(p);
    }
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    printf("minor faults %ld, major faults %ld\n", u.ru_minflt, u.ru_majflt);
    printf("sys time %.1f ms\n",
           u.ru_stime.tv_sec * 1e3 + u.ru_stime.tv_usec / 1e3);
    return 0;
}
```

</details>

**Problem.** Predict the minor faults for 64 MiB, and explain why the time goes mostly to the kernel.

> [!SOLUTION] Show solution
>
> 1. $64 \times 1024 \times 1024 = 67\,108\,864$ bytes, divided by 4096, is 16384 pages, one fault each.
> 2. With the start-up cost: $16384 + 74 = 16458$.
> 3. Three runs reported 16467, 16468 and 16465 minor faults and 0 major; the few extra are `malloc` setting itself up on first use.
> 4. Each fault makes the kernel find and zero a frame, so the time is system time: 17.4 to 19.9 ms, about 1.1 µs per fault.
>
> Faults come when a page is first touched, once per page, and none at the `malloc`; none is major because nothing came from disk.

## Practice: counting traps and reading registers {#practice}

**Problem 1.** `mix.c` (in the box) alternates a `printf` and a `write` of one line three times, then prints `e` to stderr. With stdout sent to a file, list the `write` system calls in order and the file's contents. How many writes happen on a terminal?

<details><summary>The program</summary>

```c title="mix.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>

int main(void) {
    for (int i = 1; i <= 3; i++) {
        printf("p%d\n", i);
        if (write(1, "w\n", 2) != 2)
            return 1;
    }
    fprintf(stderr, "e\n");
    return 0;
}
```

</details>

> [!SOLUTION] Show solution
>
> 1. Each `printf` only copies into the buffer; each `write` is an immediate system call. So the loop makes three writes of `w`, while the buffer collects `p1 p2 p3` (9 bytes).
> 2. `fprintf(stderr, ...)` writes `e` at once on descriptor 2, which is not the file.
> 3. `exit` flushes the buffer: a fifth write of the 9 bytes.
> 4. The file holds `w w w p1 p2 p3`, one per line: the order of system calls decides the order of bytes.
> 5. On a terminal each `printf` flushes at its newline: 6 writes on descriptor 1 and 1 on descriptor 2, 7 in all, in code order.
>
> `strace` showed exactly this. The traps: expecting `p1 w p2 w ...` in the file, and counting 7 library calls as 7 system calls.

**Problem 2.** Count the system calls of the lines in the box, in a program that has not used the heap before. glibc's `malloc` serves requests of 128 KiB or more with `mmap` and smaller ones from the heap.

<details><summary>The lines of main</summary>

```text
char *a = malloc(100);
char *b = malloc(400000);
size_t n = strlen("hello");
time_t t = time(NULL);
pid_t pp = getppid();
free(b);
free(a);
```

</details>

> [!SOLUTION] Show solution
>
> The heap ends at the **program break**; the system call `brk` moves it, and `brk(NULL)` only reports it. `malloc` hands out heap pieces without system calls while there is room, and `free` usually keeps a piece on `malloc`'s own free list. Large blocks bypass the heap: `mmap` to get them, `munmap` to return them.
>
> 1. `malloc(100)`, the heap's first use: `brk(NULL)`, then `brk` to grow it. 2 calls.
> 2. `malloc(400000)`, above 128 KiB: 1 `mmap`.
> 3. `strlen`: 0. `time`: 0 (vDSO).
> 4. `getppid`: only the kernel knows the parent. 1 call.
> 5. `free(b)`: `munmap`, 1 call. `free(a)`: back on the free list, 0.
>
> Total $2 + 1 + 0 + 0 + 1 + 1 + 0 = 5$ system calls for 7 library calls. Compiled without optimisation, `strace` showed exactly `brk`, `brk`, `mmap`, `getppid`, `munmap`. The heap grew by 132 KiB for 100 bytes, so later small requests need no call, and the `mmap` received 401408 bytes: 400000 plus a 16-byte header, rounded up to $98 \times 4096$. With `-O2`, gcc removed both `malloc`/`free` pairs, because the memory was never used, and only `getppid` remained.

**Problem 3.** A program is stopped at `syscall` with `rax` = 9 (`mmap`), `rdi` = 0, `rsi` = 20480, `rdx` = 3, `r10` = 34, `r8` = 0xffffffffffffffff, `r9` = 0. `PROT_READ` is 1, `PROT_WRITE` 2, `MAP_PRIVATE` 2, `MAP_ANONYMOUS` 32. (a) Decode the call. (b) If `rax` returns 0xfffffffffffffff4, what happened? (c) After success the program writes one byte; how many pages get a frame?

> [!SOLUTION] Show solution
>
> 1. (a) `mmap` takes `addr`, `length`, `prot`, `flags`, `fd`, `offset` from `rdi`, `rsi`, `rdx`, `r10`, `r8`, `r9`. `addr` = NULL (the kernel chooses), `length` = 20480 = 5 pages, `prot` = 3 = 1 + 2 (read and write), `flags` = 34 = 32 + 2 (anonymous, private). `r8` has all 64 bits set: adding 1 gives 0 with a carry out, so it is $-1$, the "no file" descriptor of an anonymous mapping. `offset` = 0. All six argument registers are used.
> 2. (b) 0xfffffffffffffff4 is $-12$ as a signed number, inside $[-4095, -1]$: error 12, `ENOMEM`. The wrapper sets `errno` and returns `MAP_FAILED`, which equals $-1$; NULL would be 0. A large positive address would be success.
> 3. (c) `mmap` only reserved address space. The write faults on the first page, and only that page gets a frame; touching all five would cost five faults, about 5.5 µs at the [measured](#fault-count) rate.
>
> On Linux `strace` showed this `mmap` with `PROT_READ|PROT_WRITE` and `MAP_PRIVATE|MAP_ANONYMOUS` returning the address the program then printed. Traps: reading `r8` as a huge number, and testing `mmap`'s result against NULL.

**Problem 4.** A program built with `-no-pie` executes the old 32-bit entry `int 0x80` with `eax` = 4, `ebx` = 1, `ecx` = the address of `"hi\n"`, `edx` = 3, and then `syscall` with `rax` = 4, `rdi` = 1, `rsi` = the same address, `rdx` = 3. In the 32-bit table 4 is `write`; in the 64-bit table 4 is `stat`. What does each return?

> [!SOLUTION] Show solution
>
> `int 0x80` takes the number in `eax` and arguments in `ebx`, `ecx`, `edx`, `esi`, `edi`, `ebp`, the low 32-bit halves of the registers, so a pointer passed to it must lie below 4 GiB; `-no-pie` puts the program's data at fixed low addresses.
>
> 1. `int 0x80` uses the 32-bit table: `write(1, msg, 3)` prints `hi` and returns 3.
> 2. `syscall` uses the 64-bit table: `stat(path, buf)` with the path at address 1, where nothing is mapped, so it returns $-14$, `EFAULT`.
>
> The program printed `hi` and then reported the returns 3 and $-14$, and `strace` reported a switch to 32-bit mode for the `write` and back for the `stat`. A number is only an index into a table, and the way in picks the table; that is part of the ABI, and why 32-bit programs still run.

**Problem 5.** Pipe `a` has read end 3 and write end 4; pipe `b` has read end 5 and holds one byte. A program calls `poll(f, 3, 2500)` (number 7) on three `struct pollfd` entries (`int fd`, `short events`, `short revents`): 3 and 5 for reading, 4 for writing. What travels in registers, what in a block, and what does `poll` return, and when?

> [!SOLUTION] Show solution
>
> 1. Registers: `rax` = 7, `rdi` = the address of `f`, `rsi` = 3, `rdx` = 2500. The block is $3 \times (4 + 2 + 2) = 24$ bytes, copied in by the kernel.
> 2. Descriptor 3 (empty pipe) is not ready; 5 holds a byte and is readable; 4 has room and is writable.
> 3. The kernel writes `revents` back into the same block (0, `POLLIN`, `POLLOUT`) and returns 2 immediately; the 2500 ms timeout is only a limit.
>
> `strace` showed the return value 2 with `fd=5` `POLLIN` and `fd=4` `POLLOUT`, and `sizeof f` was 24. Traps: answering 1, waiting 2500 ms, and thinking a block only carries input.

**Problem 6.** A core serves 80000 requests per second; each makes 6 system calls (55 ns) and 2 vDSO clock reads (9.6 ns). (a) What fraction of the core goes to them? (b) At most how many system calls per request keep this below 2 %?

> [!SOLUTION] Show solution
>
> 1. (a) Per request $6 \times 55 + 2 \times 9.6 = 349.2$ ns; per second $80\,000 \times 349.2$ ns $= 27.936$ ms, about 2.79 %.
> 2. (b) 2 % is 20 ms per second, 250 ns per request. Minus the clocks' 19.2 ns leaves 230.8 ns, and $230.8 / 55 \approx 4.2$: round down to 4.
> 3. Check: 4 calls give 19.14 ms (1.91 %), 5 give 23.54 ms (2.35 %).
>
> Traps: charging the clock reads 55 ns (8 × 55 ns gives 35.2 ms), and rounding 4.2 up.

**Problem 7.** A static `st` (no INTERP, type EXEC, entry 0x401760) has LOAD segments at 0x400000 (R, MemSiz 0x4e0), 0x401000 (R E, 0x84b4d), 0x486000 (R, 0x25d88) and 0x4ac108 (RW, FileSiz 0x5940, MemSiz 0xd1a0). `nm` puts the `const` array `msg` at 0x4881b0, `count` (initialised) at 0x4b00d0 and the uninitialised `table` at 0x4b1ac0. What runs first after `execve`? For each symbol: segment, writable or not, file or zero-filled?

> [!SOLUTION] Show solution
>
> 1. No INTERP, so no `ld.so`: the kernel maps the segments and jumps to 0x401760, inside the R E segment (0x401000 to 0x485b4d).
> 2. `msg` lies in 0x486000 to 0x4abd88: read-only, from the file.
> 3. The RW segment's file part ends at 0x4ac108 + 0x5940 = 0x4b1a48. `count` at 0x4b00d0 is below it: writable, from the file.
> 4. `table` at 0x4b1ac0 is above it: writable, zero-filled.
>
> `nm` agrees (R, D, B). The file is 816888 bytes because the needed library code was copied in. Traps: assuming `ld.so` always runs, treating `const` data as writable, and matching addresses against Offset instead of VirtAddr.

**Problem 8.** Pick a [kernel design](/a-brief-on-kinds-of-os-kernels#comparison) (monolithic, layered, microkernel, modules, exokernel) for: (1) a pump whose crashed driver must restart while control continues; (2) 500 servers needing a new driver without reboot; (3) students testing level by level; (4) a database managing its own blocks and cache; (5) millions of cheap system calls at 55 ns per crossing.

> [!SOLUTION] Show solution
>
> 1. Microkernel: the driver is a user process that crashes alone and restarts (QNX, MINIX 3).
> 2. Loadable modules: loaded into the running kernel.
> 3. Layered: each level uses only the one below.
> 4. Exokernel: the kernel protects and allocates; the application manages.
> 5. Monolithic: one crossing per call. A microkernel `read` needs [at least four messages](/a-brief-on-kinds-of-os-kernels#microkernel-read) (to the file server, to the driver, two replies): $4 \times 55 = 220$ ns against 55 ns.
>
> Modules do not make Linux as safe as a microkernel: a loaded module runs in kernel mode and can crash it, so they are the wrong answer for the pump.

## Design problem: millions of small reads {#design-problem}

A server keeps a day of events in a file of 4194304 records of 64 bytes (256 MiB): a 16-byte header and a 48-byte body each. The file is in the page cache, so only system calls, copies and the program's own work cost time. The exercise assumes three jobs: a **scan** of the whole file in 25 ms of one core (5.96 ns per record), 4000000 random **lookups** per second on half a core (125 ns each), and a "seen at" **time stamp** per record, at most 10 µs off. A trip into the kernel costs 55 ns.

> [!REALRUN] On a real machine
>
> The same Intel processor, one core. Each line gives total time, time per record or lookup, minor faults, and a checksum equal for all options. Three runs agreed to within a few per cent, except `r64kc` (37.5, 29.4 and 29.5 ms); this is the third:
>
> ```text
> $ ./scan ev.bin warm r64 fread r4k r64k
> r64       555.3 ms 132.39 ns/rec      0 faults  sum 3fa00000dac00000
> fread      43.0 ms  10.25 ns/rec      1 faults  sum 3fa00000dac00000
> r4k        24.1 ms   5.75 ns/rec      0 faults  sum 3fa00000dac00000
> r64k       20.3 ms   4.84 ns/rec      0 faults  sum 3fa00000dac00000
> $ ./scan ev.bin warm rv2 rv128 r64kc r64k
> rv2       717.7 ms 171.10 ns/rec      0 faults  sum 3fa00000dac00000
> rv128     122.9 ms  29.31 ns/rec      2 faults  sum 3fa00000dac00000
> r64kc      29.5 ms   7.04 ns/rec     13 faults  sum 3fa00000dac00000
> r64k       20.5 ms   4.88 ns/rec      0 faults  sum 3fa00000dac00000
> $ ./scan ev.bin warm r64k mmap mmpop
> r64k       20.6 ms   4.91 ns/rec      0 faults  sum 3fa00000dac00000
> mmap       17.4 ms   4.14 ns/rec   4097 faults  sum 3fa00000dac00000
> mmpop      16.3 ms   3.89 ns/rec   4097 faults  sum 3fa00000dac00000
> $ ./look ev.bin 1048576 warm pread uring mmap
> pread     260.5 ms  248.5 ns/lookup      2 faults  sum cfe556f2965efa06
> uring     397.0 ms  378.6 ns/lookup      0 faults  sum cfe556f2965efa06
> mmap       14.6 ms   14.0 ns/lookup   4097 faults  sum cfe556f2965efa06
> ```
>
> The options: `r64`, `r4k` and `r64k` read 64 bytes, 4 KiB or 64 KiB per call; `fread` reads 64 bytes through stdio; `rv2` and `rv128` use `readv` with 2 or 128 pieces; `r64kc` reads 64 KiB and copies headers and bodies into arrays; `mmap` and `mmpop` map the file, the second with `MAP_POPULATE`; `pread`, `uring` and the last `mmap` do the lookups. `strace -c` counted 4194305 reads for `r64`, 65537 for `fread` and `r4k`, 4097 for `r64k` and `r64kc`, 4194305 and 65537 `readv` calls for `rv2` and `rv128`, one `mmap` for the mappings, 1048576 `pread64` calls, and 16384 `io_uring_enter` calls.

**Decision 1.** How many bytes should one `read` fetch?

> [!SOLUTION] Show solution
>
> 1. 64 bytes means $268435456 / 64 = 4194304$ reads plus the final 0: the trips alone cost $4194304 \times 55$ ns $\approx 231$ ms, nine times the budget. Measured: 555.3 ms, so `read`'s own work is about $132.4 - 55 \approx 77$ ns per call.
> 2. `fread` needs only 65537 calls, since stdio refills its 4096-byte buffer, but takes 43.0 ms: a library call per record costs $10.25 - 5.75 = 4.50$ ns.
> 3. Only `r4k` (24.1 ms) and `r64k` (20.3 ms) fit. From 4 KiB to 64 KiB, 61440 fewer calls saved 3.8 ms, about 62 ns per call; the 4097 calls left cost about 0.25 ms, near 1 % of the scan, so a larger buffer cannot gain more.
>
> Answer: a 64 KiB read into the program's buffer, parsing records in place. 4097 calls, 20.3 ms, 27 times faster than one record per read.

**Decision 2.** The parser wants headers in one array and bodies in another. [`readv`](/the-kernel-io-subsystem#vectored-io) fills many buffers in one call. Should it?

> [!SOLUTION] Show solution
>
> 1. `rv2` (one call per record) took 717.7 ms: 171.1 ns per call, 38.7 ns more than a 64-byte read.
> 2. `rv128` makes as many calls as `r4k` yet took 122.9 ms, 5.1 times as long: the kernel checks and copies every piece separately, and the 98.8 ms extra over $65536 \times 128 = 8388608$ pieces is about 11.8 ns per piece.
> 3. Copying in user space (`r64kc`) took 29.5 ms (37.5 ms in another run), also over budget.
>
> Answer: no `readv` for 64-byte pieces. Read 64 KiB and let the filter read each header where it lies; copy only when a later step needs arrays. `readv` pays off for few, large pieces, such as a header plus a payload.

**Decision 3.** Would [`mmap`](/memory-mapped-files-and-kernel-memory#read-vs-mmap) make the scan faster, since it needs no read calls?

> [!SOLUTION] Show solution
>
> 1. The calls of `r64k` cost only about 0.25 ms, so a mapping can save mainly the copy. Measured: 17.4 ms against 20.6 ms (16 % less), and 16.3 ms with `MAP_POPULATE`, which fills the page table inside the `mmap` call.
> 2. Both made 4097 page faults. The file has 65536 pages, and on a fault Linux also maps neighbours already in the page cache (**fault-around**), 16 pages per fault. So the trips did not disappear; they became faults.
> 3. Errors change form too. A program that maps an 8192-byte file and reads it after another process truncates the file to 0 gets `SIGBUS`, with no error code to check, where `read` would return 0 or an error.
>
> Answer: both fit the budget; keep `read` for the scan and its error codes, and map only files that nobody truncates.

**Decision 4.** How often should the scan ask for the time?

> [!SOLUTION] Show solution
>
> 1. One stamp per record costs $4194304 \times 9.6$ ns $\approx 40.3$ ms, twice the whole scan (each stamp costs twice a record's other work, 4.84 ns). As system calls they would cost 312.1 ms.
> 2. One stamp per 64 KiB chunk of 1024 records: 4096 stamps, $4096 \times 9.6$ ns $= 39.3$ µs per scan.
> 3. A chunk takes $1024 \times 4.84$ ns $= 4.96$ µs, within 10 µs.
> 4. If the vDSO fell back to the system call: $4096 \times 74.4$ ns $\approx 305$ µs, still small.
>
> Answer: one vDSO stamp per 1024 records; the scan takes about 20.34 ms with its stamps and survives a slow clock.

**Decision 5.** For the lookups, `pread` (one call each), [io_uring](/the-kernel-io-subsystem#io-uring) (64 reads per system call, $1048576 / 64 = 16384$ trips), or loads from a mapping?

> [!SOLUTION] Show solution
>
> 1. `pread`: 248.5 ns per lookup, about 194 ns beyond the trip (finding the page, copying 64 bytes).
> 2. io_uring: 378.6 ns despite 64 times fewer trips. It batches trips, and the work of each read stays, plus the rings' own bookkeeping. Here the event file lived in a RAM-backed file system on which io_uring could not finish a read on the spot, so it handed each read to a kernel worker thread (one appeared as `iou-wrk` in the thread list); on file systems with non-blocking buffered reads the batch does somewhat better, but each read's work remains. io_uring pays off when requests wait, on disks and sockets.
> 3. The mapping: 14.0 ns after 4097 faults. Each lookup is a load, the kernel is not involved, and independent loads overlap in the processor.
> 4. At 4000000 lookups per second: `pread` uses 99.4 % of a core, io_uring 151 %, the mapping 5.6 %.
>
> Answer: look up from a mapping of the finished day's file, about 18 times faster than `pread`.

The final design reads 64 KiB at a time, skips `readv`, stamps once per 1024 records and maps the file for lookups: the scan's trips fell from 4194305 to 4097, and each lookup's from 1 to 0. Count the trips first, then the work each trip still does. [Interprocess Communication](/interprocess-communication) puts these calls to work between processes.

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, *Operating System Concepts*, chapter 2.
- Linux man pages `syscall(2)`, `intro(2)`, `errno(3)`, `vdso(7)`, `elf(5)`, `mmap(2)`, `poll(2)`, `mallopt(3)`.
- Intel 64 and IA-32 Architectures Software Developer's Manual, vol. 2 (SYSCALL, SYSRET); System V AMD64 ABI.
- M. Lipp et al., "Meltdown", USENIX Security 2018; P. Kocher et al., "Spectre Attacks", IEEE S&P 2019.
- B. W. Kernighan and P. J. Plauger, *The Elements of Programming Style*, 1978.
