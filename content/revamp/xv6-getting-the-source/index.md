---
title: "Getting xv6: the Exact Commit, the Build and the First Boot"
slug: "xv6-getting-the-source"
date: "2026-12-22"
updated: "2026-12-22"
description: "What xv6 is, why this series reads one exact commit of its source, how to check that commit out and confirm it, where things live in the tree, and how make qemu finds your compiler, builds the kernel and boots it to a shell."
tags: [xv6, risc-v, git, qemu, operating-systems, teaching-kernel]
series: "xv6"
series_order: 1
teaches: [xv6-what-and-why, xv6-pinned-commit, git-detached-head-checkout, xv6-source-tree-tour, xv6-github-permalinks, xv6-annotated-site, xv6-toolprefix-detection, xv6-make-qemu, xv6-first-boot-and-shell]
mentions: [riscv-cross-toolchain, quitting-qemu, qemu-system-virt-bios-none, monolithic-kernel, os-as-abstraction]
prerequisites: [riscv-toolchain-and-qemu-setup, a-brief-on-kinds-of-os-kernels, introduction-to-the-gnulinux-command-line]
merged_from: []
---

This series reads a real operating system kernel line by line. The kernel is xv6, a small Unix-like system for RISC-V written at MIT for teaching, and every excerpt, line number and link in the series refers to one exact version of its source. This chapter explains what xv6 is and why the series fixes one version, gets that version onto your machine, shows where things live in the tree, and then builds and boots it, so that you end the chapter at the prompt of xv6's shell.

**Prerequisites:** the RISC-V cross compiler and QEMU from [Setting up the toolchain](/riscv-toolchain-and-qemu-setup), the idea of a [monolithic kernel](/a-brief-on-kinds-of-os-kernels#monolithic), and a few shell commands (`cd`, `ls`) from [the command line chapter](/introduction-to-the-gnulinux-command-line). No experience with git is assumed.

## What xv6 is {#what-xv6-is}

An operating system gives programs [abstractions](/why-os#three-jobs) such as processes and files, and to understand how it does that you eventually have to read one. xv6 is a kernel small enough to read completely. Its README opens with a one-sentence description:

```text id="readme-head"
xv6 is a re-implementation of Dennis Ritchie's and Ken Thompson's Unix
Version 6 (v6).  xv6 loosely follows the structure and style of v6,
but is implemented for a modern RISC-V multiprocessor using ANSI C.
```

Full text: [`README` lines 1-3](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/README#L1-L3).

The history explains the name. Unix Version 6 came out of Bell Labs in 1975, and for years operating systems were taught from John Lions's commentary on its source. That system ran on the PDP-11, which students no longer use, so in 2006 Frans Kaashoek, Robert Morris and Russ Cox at MIT wrote xv6, a new kernel with the same structure for x86 PCs. In 2019 they ported it to RISC-V. The README states that xv6's main purpose is to be the teaching system of MIT's course 6.1810.

**How big it is.** The `kernel/` directory holds 45 files with 6,650 lines of C, assembly, headers and a linker script. All of it is compiled into one program, `kernel/kernel`, which runs in supervisor mode with access to all of memory and every device. That makes xv6 a monolithic kernel: the scheduler, the file system and the drivers are parts of one binary and call each other directly.

**What it has.** Within those lines xv6 has the core of a real Unix:

- processes created with `fork()` and replaced with `exec()`, a round-robin scheduler, `wait()` and `exit()`;
- virtual memory with RISC-V Sv39 page tables, one address space per process, and memory that grows with `sbrk()`;
- traps, device interrupts and 22 system calls;
- a file system with a buffer cache, a write-ahead log that survives crashes, inodes, directories and pipes;
- drivers for the serial console, a virtio disk and the interrupt controller;
- several processors (RISC-V calls them harts) running the kernel at once, protected by spinlocks and sleep-locks.

**What it leaves out.** xv6 has no networking, no users or file permissions, no copy-on-write `fork()` and no swapping of pages to disk. Its tables have fixed sizes, set in one small header:

```c id="param-h"
#define NPROC       64                // maximum number of processes
#define NCPU        8                 // maximum number of CPUs
#define NOFILE      16                // open files per process
#define NFILE       100               // open files per system
#define NINODE      50                // maximum number of active i-nodes
#define NDEV        10                // maximum major device number
#define ROOTDEV     1                 // device number of file system root disk
#define MAXARG      32                // max exec arguments
#define MAXOPBLOCKS 10                // max # of blocks any FS op writes
#define LOGBLOCKS   (MAXOPBLOCKS * 3) // max data blocks in on-disk log
#define NBUF        (MAXOPBLOCKS * 3) // size of disk block cache
#define FSSIZE      2000              // size of file system in blocks
#define MAXPATH     128               // maximum file path name
#define USERSTACK   1                 // user stack pages
```

Full file: [`kernel/param.h` lines 1-14](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/param.h#L1-L14).

So at most 64 processes exist at once, each can have 16 files open, and the whole file system is 2000 blocks. The kernel keeps its processes in an array of `NPROC` entries and searches it with a simple loop. A production kernel would use structures that grow and scale, but the loop is easy to read and plainly correct, and that trade is the point of a teaching kernel.

**Why read xv6 rather than Linux.** Linux implements the same ideas, but its source is thousands of times larger, supports many processor architectures and offers several ways to do each job. In xv6 each mechanism appears once, in a simple form that is still correct on a multiprocessor: one trap path from user space and one from the kernel, one page-table walker, one context switch, one sleep and wakeup, one log. You can read all of it, and when you later open the matching part of Linux you will recognise the mechanism under the optimisations. Performance engineering is what does not carry over, because xv6 makes no attempt to be fast.

## Why the series reads one exact commit {#why-pin}

Source code changes, and a sentence such as "the scheduler's name is on line 429 of `kernel/proc.c`" is true for one version of that file only. To keep every line number and excerpt checkable, all of them refer to one fixed snapshot.

**Commits and their names.** git stores a project's history as a chain of commits. A commit records a snapshot of every file, the id of the commit before it (its parent), the author and committer with timestamps, and a message. Its id is a SHA-1 hash of all of that, written as 40 hexadecimal digits. Each hex digit carries 4 bits, so an id has $40 \times 4 = 160$ bits. Changing one byte of one file, or anything in the history, gives a different id, so an id names exactly one state of the whole tree.

The commit this series reads, called the pin, is

`06aad25c735fd3159bdfae5680be4eab7b1668b2`

in the official repository [github.com/mit-pdos/xv6-riscv](https://github.com/mit-pdos/xv6-riscv). It was committed on 26 September 2026 with the message "Add killzero test". Prose abbreviates it to its first 7 hex digits, `06aad25`.

**Branches and tags move.** The repository's default branch is called `riscv`, and every new commit moves `riscv` forward. A note that says "the `riscv` branch" therefore means a different commit from one month to the next, and `riscv` has already moved past the pin. A tag such as `v1.0` is a name that by convention stays on one commit, but the repository's owner can still move or delete it. Only the full id names the same files forever.

**Why this commit.** The annotated site [xv6, line by line](https://xv6.jyotiprakash.org/) renders exactly this commit. So an excerpt in a chapter, a GitHub permalink to the same lines and the site's page for the file all show the same text at the same line numbers, and you can move between them freely. Figure 1 places the pin on the history.

![A timeline of upstream xv6-riscv commits from left to right. On the left, the commit the companion book describes, from December 2025. A dashed span of 70 commits leads to the pin from September 2026, drawn larger, labelled as the commit this series reads and the site renders, so excerpts, permalinks and site lines agree. An arrow continues to the right: the riscv branch keeps moving.](figures/commit-timeline.svg)

*Figure 1. The commits that matter for this series.*

The companion book of this series describes an earlier commit, `5474d4b` from December 2025, 70 commits before the pin. Where the two differ, the chapters teach the pin.

> [!DEEPER] Going deeper
> **Between the book's commit and the pin.** The 70 commits reformatted the whole tree with a code formatter, which moved nearly every line number, split the kernel's sleep function in two, added a 22nd system call (`sync`) and changed several function signatures.
>
> **Older xv6 you may meet.** Textbooks, course notes and the companion book were written against older commits. Against `5474d4b` expect these differences: the kernel's print file was `kernel/printf.c` with `printf()` and `printfinit()`, where the pin has `kernel/printk.c` with `printk()`; sleeping was one call, `sleep(chan, lk)`, where the pin has `sleep_prepare()`, a lock release and `sleep()`; spinlocks used `__sync_lock_test_and_set` and `__sync_lock_release`, where the pin uses `__atomic_exchange_n` and `__atomic_store_n` with acquire and release ordering; and the UART driver guarded a `tx_busy` flag with a spinlock, where the pin uses a sleep-lock. Older course notes and earlier editions of the MIT xv6 book also have `usertrapret()` where the pin has `prepare_return()`, start the first process from a tiny embedded program called `initcode` where the pin's `forkret()` calls `kexec()` on `/init`, give the UART driver a `uart_tx_buf` ring, and name the kernel's process functions `fork()`, `exec()`, `exit()`, `wait()` and `kill()` where the pin has `kfork()`, `kexec()`, `kexit()`, `kwait()` and `kkill()`. When a line number in older material does not match your checkout, search for the function name instead.

<Quiz id="q1" />

## Checking out the pinned commit {#checkout}

You need git and a network connection. Clone the repository, enter it, and check out the pin by its full id:

```console id="clone-checkout"
$ git clone https://github.com/mit-pdos/xv6-riscv.git
$ cd xv6-riscv
$ git checkout 06aad25c735fd3159bdfae5680be4eab7b1668b2
```

`git clone` copies the whole history and checks out the newest commit on `riscv`. `git checkout` with an id then replaces the files in your working directory with the files of that commit, and git prints a long note saying that you are in "detached HEAD" state. If you cloned some time ago and git does not know the commit, run `git fetch origin` to download the newer history and try again.

**Detached HEAD.** git keeps a pointer called HEAD that says what you have checked out. Normally HEAD names a branch, and a new commit moves that branch forward. After a checkout by id, HEAD names the commit itself with no branch in between, which git calls a detached HEAD. You can read, build and run everything as usual. The only risk is that commits made in this state belong to no branch, so once you check out something else nothing points at them and they are easy to lose.

![Three panels stacked vertically, each showing commits as circles on a line with the newest on the right and the pin in the middle. After git clone, HEAD points at the label riscv, which points at the newest commit. After checking out the pin, HEAD points directly at the pin; this is labelled detached HEAD. After git switch -c study, HEAD points at a new label study, which points at the pin.](figures/detached-head.svg)

*Figure 2. What HEAD points at after each command. A branch name between HEAD and the commit keeps new commits safe.*

**Confirm what you have.** `git rev-parse HEAD` prints the full id of the commit HEAD names:

```console id="verify-head"
$ git rev-parse HEAD
06aad25c735fd3159bdfae5680be4eab7b1668b2
```

If all 40 digits match the pin, every file in your tree is the file the series quotes. `git status` adds that HEAD is detached at `06aad25` and that no file differs from it.

**A branch for your experiments.** Later chapters ask you to change a line and rebuild. Before you edit anything, give the pin a branch of your own with `git switch -c study` (on an older git, `git checkout -b study`). The new branch starts at the pin, HEAD now names `study`, and your commits move `study` forward while `riscv` and the pin stay where they are. At any time `git diff 06aad25` shows everything you have changed relative to the pin, and `git restore <file>` throws away your changes to one file.

> [!DEEPER] Going deeper
> **What the id covers.** `git cat-file -p 06aad25` prints the commit object itself: a `tree` line with the id of the snapshot of all files (`b2a0dcb8...` for the pin), a `parent` line naming the commit before it (`ddc8d99`), `author` and `committer` lines with Unix timestamps and time zones, and the message. Because the parent's id is part of the commit, the pin's id also fixes the entire history before it.
>
> **Short ids.** `06aad25` is 7 hex digits, or $7 \times 4 = 28$ bits. git accepts any prefix that is unique in your repository and prints longer abbreviations once a project is large enough for 7 digits to collide. Prose can use the short form; links and scripts should use all 40 digits.
>
> **Downloading only the pin.** If you want the files without the history, GitHub lets you fetch a single commit by id into an empty repository:
>
> ```console id="shallow-fetch"
> $ git init xv6-riscv && cd xv6-riscv
> $ git fetch --depth 1 https://github.com/mit-pdos/xv6-riscv.git \
>     06aad25c735fd3159bdfae5680be4eab7b1668b2
> $ git checkout FETCH_HEAD
> ```
>
> The result has exactly one commit in its history. A plain `git clone --depth 1` would give you the newest commit on `riscv` instead, which is no longer the pin.
>
> **Lost commits.** Commits made on a detached HEAD stay in the repository for a while after you switch away, and `git reflog` lists them, so `git branch rescue <id>` can still save one. git deletes unreachable commits only later, during garbage collection.

<Quiz id="q2" />

## A tour of the source tree {#tree-tour}

A plain `ls` in your checkout shows seven entries:

- **`kernel/`** holds the whole kernel: 45 files of C, assembly, headers and one linker script. The Makefile compiles 27 of them into object files and links those into the single program `kernel/kernel`; the headers are included by the C files.
- **`user/`** holds the programs that run on xv6 and the small library they share, 26 files in all.
- **`mkfs/`** holds one file, `mkfs.c`, a program for your own computer that builds the disk image `fs.img`, an xv6 file system of 2000 blocks containing `README` and the user programs.
- **`Makefile`** builds the kernel, the user programs and `fs.img`, and starts QEMU with `make qemu`.
- **`README`** is the text quoted above. It is also copied into `fs.img`, so `cat README` inside xv6 shows it.
- **A Python test script** boots xv6 under QEMU and runs the test programs, including tests that crash the machine in the middle of a file-system operation and check that the log repairs it.
- **`LICENSE`** is the MIT licence.

`ls -a` also shows hidden settings files: the debugger template `.gdbinit.tmpl-riscv`, the code-style files `.clang-format`, `.editorconfig` and `.dir-locals.el`, `.gitignore`, and `.github/`, which tells GitHub to build xv6 on Linux and macOS and to run its tests on Linux after every push.

**The kernel by subsystem.** The 45 kernel files fall into eight groups. Figure 3 shows the whole tree and Figure 4 the size of each group.

- **Boot**: `entry.S`, `start.c`, `main.c`, `kernel.ld`. The first instructions, machine-mode setup, initialisation and the memory layout of the binary.
- **Memory**: `kalloc.c`, `vm.c`, `vm.h`, `memlayout.h`. The physical page allocator, page tables and the physical address map.
- **Traps and system calls**: `trampoline.S`, `kernelvec.S`, `trap.c`, `syscall.c`, `syscall.h`, `sysproc.c`, `sysfile.c`.
- **Processes**: `proc.c`, `proc.h`, `swtch.S`, `exec.c`, `elf.h`. The process table, the scheduler, context switching, fork, exit, wait, sleep and wakeup, and loading programs.
- **Locks**: `spinlock.c`, `spinlock.h`, `sleeplock.c`, `sleeplock.h`.
- **File system**: `bio.c`, `buf.h`, `log.c`, `fs.c`, `fs.h`, `file.c`, `file.h`, `pipe.c`, `stat.h`, `fcntl.h`. The buffer cache, the log, inodes and directories, open files and pipes.
- **Devices**: `uart.c`, `console.c`, `printk.c`, `plic.c`, `virtio_disk.c`, `virtio.h`. The serial port, the console, kernel printing, the interrupt controller and the disk.
- **Shared**: `defs.h`, `types.h`, `param.h`, `string.c`, `riscv.h`. Prototypes, types, limits, string functions and access to RISC-V registers.

![A tree diagram of the xv6-riscv source at the pin. The kernel box, 45 files, is divided into eight groups with their file counts: boot 4, memory 4, traps and system calls 7, processes 5, locks 4, file system 10, devices 6, shared 5. The user box, 26 files, is divided into 12 everyday programs, 8 test programs, 4 library files and 2 files for the header and linker script. Below are mkfs, which builds fs.img, the Makefile, README, LICENSE and a Python test script.](figures/source-tree.svg)

*Figure 3. The source tree at the pin, with the kernel and user directories grouped by purpose.*

![A horizontal bar chart of the number of lines in each group of kernel files at the pin, longest first: file system 1605, traps and system calls 1253, processes 1067, devices 989, shared 733, memory 638, locks 188, boot 177. The total is 6650 lines.](figures/kernel-lines.svg)

*Figure 4. Lines in each group of `kernel/`. The file system and the trap path are the largest; boot and locking together are under 400 lines.*

**The user directory.** Of the 26 files in `user/`, 12 are the everyday programs a Unix user expects (`sh`, `ls`, `cat`, `echo`, `grep`, `wc`, `mkdir`, `rm`, `ln`, `kill`, `init`, `sync`) and 8 are test programs (`usertests`, `forktest`, `grind`, `stressfs`, `logstress`, `forphan`, `dorphan` and `zombie`). Four files form the user library: `ulib.c` has string and memory functions, `printf.c` a user-level `printf()`, `umalloc.c` a `malloc()` built on `sbrk()`, and the Perl script `usys.pl` generates one small assembly stub per system call. The last two are `user.h`, which declares the system calls and library functions, and `user.ld`, the linker script for user programs. The Makefile builds each of the 20 programs as a file with a leading underscore, such as `user/_ls`, and `mkfs` copies them into `fs.img` without it.

The series reads these groups roughly in the order of the list: boot first, then memory, traps and system calls, processes, scheduling and locks, the file system and the devices, with pipes and the shell at the end.

**Finding a definition.** xv6's style puts a function's return type on one line and its name at the start of the next, so searching for the name at the start of a line finds the definition and skips the calls. `git grep -n '^scheduler'` searches only the files git tracks, and `-n` adds line numbers. It prints one match, in `kernel/proc.c` at line 429.

<Quiz id="q3" />

## Citing a line: permalinks and the site {#permalinks}

When a chapter points at code, it gives a link that cannot go stale. GitHub can show any file at any commit, and the address of that view, a permalink, contains the commit id. Figure 5 takes one apart, together with a link to one line on the annotated site.

![Top: a GitHub permalink split into five rows: the repository address on GitHub; /blob/, which asks for one file; the full commit id, highlighted, which fixes every byte; the path /kernel/proc.c; and #L428-L470, the lines to highlight. Bottom: a site link split into three rows: the address of the annotated site, which shows the same commit; /src/kernel/proc.c.html, the page of one file; and #L429, one line, here the line with the name of scheduler().](figures/link-anatomy.svg)

*Figure 5. The parts of a permalink and of a site line link. A permalink can highlight a range; a site link jumps to one line.*

For example, [`scheduler()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L428-L470) opens `kernel/proc.c` at the pin with lines 428 to 470 highlighted. When a permalink names a whole function, the series lets the range run from the line with the return type to the closing brace, so `scheduler()` starts at line 428 although its name is on line 429. A link with `/blob/riscv/` in place of the id would show the file as it is today, and after a few commits the highlighted lines would no longer be the scheduler. On a GitHub file page, pressing the `y` key replaces the branch name in the address with the commit id.

**The annotated site.** [xv6, line by line](https://xv6.jyotiprakash.org/) shows every line of xv6 with notes, explains concepts in the code and has guided tours that follow one path through the kernel. Because it renders the pin, its line numbers are your line numbers. The series links to it in four ways:

- a file, such as [param.h](xv6:kernel/param.h);
- a function, which lands on the line with its name, such as [scheduler()](xv6:kernel/proc.c#scheduler) on line 429;
- one line, such as [line 44 of `main()`](xv6:kernel/main.c#L44), the call into the scheduler;
- a concept, such as [the boot path](xv6:concept/boot-process), which opens the code where the concept lives.

A site link names one line, never a range; exact ranges are always GitHub permalinks.

**Problem.** `kwait()`, the kernel half of the `wait()` system call, has its return type on line 369 of `kernel/proc.c` at the pin and its closing brace on line 419. Write the permalink for the whole function and the site link that lands on its name.

> [!SOLUTION] Show solution
>
> 1. Write the five parts of Figure 5 one after another, with no spaces: the repository `https://github.com/mit-pdos/xv6-riscv`, then `/blob/`, the full id, the path `/kernel/proc.c` and the range `#L369-L419`. The result is the link [`kwait()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L369-L419).
>
> 2. The name follows the return type, so it is on line
>
>    $$
>    369 + 1 = 370.
>    $$
>
> 3. The site link is the file page with `#L370` added, which the series writes as [kwait()](xv6:kernel/proc.c#kwait). Since the site renders the pin, line 370 there is line 370 in your checkout.
>
> 4. The function spans $419 - 369 + 1 = 51$ lines, so the permalink highlights 51 lines while the site link marks one.

<Quiz id="q4" />

<Quiz id="q5" />

## How the Makefile finds your compiler {#toolprefix}

Your computer's own compiler produces x86-64 or ARM code, so xv6 needs a RISC-V cross compiler and QEMU, which [the setup chapter](/riscv-toolchain-and-qemu-setup) installs on [macOS](/riscv-toolchain-and-qemu-setup#macos) or [Linux](/riscv-toolchain-and-qemu-setup#linux). You never tell xv6 which compiler you installed. The Makefile works it out each time `make` starts, by trying five prefixes in a fixed order:

```makefile id="toolprefix-up"
# Try to infer the correct TOOLPREFIX if not set
ifndef TOOLPREFIX
TOOLPREFIX := $(shell if riscv64-unknown-elf-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-unknown-elf-'; \
	elif riscv64-elf-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-elf-'; \
	elif riscv64-none-elf-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-none-elf-'; \
	elif riscv64-linux-gnu-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-linux-gnu-'; \
	elif riscv64-unknown-linux-gnu-objdump -i 2>&1 | grep 'elf64-big' >/dev/null 2>&1; \
	then echo 'riscv64-unknown-linux-gnu-'; \
	else echo "***" 1>&2; \
	echo "*** Error: Couldn't find a riscv64 version of GCC/binutils." 1>&2; \
	echo "*** To turn off this error, run 'gmake TOOLPREFIX= ...'." 1>&2; \
	echo "***" 1>&2; exit 1; fi)
endif
```

Full text: [`Makefile` lines 37-53](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L37-L53).

Read it one piece at a time.

- `ifndef TOOLPREFIX` skips the whole search if the variable is already set, for example on the command line.
- `$(shell ...)` runs a shell command while `make` reads the Makefile and uses what it prints as the value. `:=` evaluates it once, at that moment.
- Each test runs `<prefix>objdump -i`, which lists the object-file formats objdump understands, and searches the list for `elf64-big`. A RISC-V objdump lists it. If the program does not exist, the shell's "not found" message is all that reaches `grep`, the search fails, and the next prefix is tried.
- The first prefix that passes becomes `TOOLPREFIX`. If none passes, the error lines go to standard error, but `exit 1` ends only the shell command inside `$(shell ...)`, which never stops `make`. `TOOLPREFIX` is left empty, so `make` goes on with your computer's own `gcc` and `ld`, and the build fails a moment later with errors about `-march=rv64gc` or `-mcmodel=medany`.

The prefix is glued in front of every tool name: [`CC = $(TOOLPREFIX)gcc`](xv6:Makefile#L58), and likewise `ld`, `objcopy` and `objdump`. With Homebrew's compiler on a Mac the prefix is `riscv64-elf-`, so `CC` becomes `riscv64-elf-gcc`. To use another toolchain than the one the search finds, set the variable yourself, as in `make TOOLPREFIX=riscv64-linux-gnu- qemu`; the trailing hyphen is part of the prefix. Two lines further up, the Makefile also names the emulator and [the oldest QEMU it accepts](xv6:Makefile#L56), 7.2. Before booting, `make qemu` compares your QEMU's version with that number and stops with an error if it is older. The minimum exists because older QEMU releases lack features the kernel relies on, such as the Sstc timer extension that [the timer chapter](/riscv-timers-clint-and-sstc#sstc) explains.

<Quiz id="q6" />

## Booting xv6 with make qemu {#make-qemu}

In your checkout, type `make qemu`. The first time, `make` compiles every kernel file and user program, builds `mkfs` with your computer's own compiler and runs it to make `fs.img`, printing each command as it goes. A plain `make` with no target builds only `kernel/kernel`, the first target in the Makefile; `make qemu` builds the disk image too and then reaches the `qemu` target:

```makefile id="qemuopts-up"
ifndef CPUS
CPUS := 3
endif

QEMUOPTS = -machine virt -bios none -kernel $K/kernel -m 128M -smp $(CPUS) -nographic
QEMUOPTS += -global virtio-mmio.force-legacy=false
QEMUOPTS += -drive file=fs.img,if=none,format=raw,id=x0
QEMUOPTS += -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0

qemu: check-qemu-version $K/kernel fs.img
	$(QEMU) $(QEMUOPTS)
```

Full text: [`Makefile` lines 173-183](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L173-L183).

The `qemu` target depends on the version check, the kernel and the disk image, so `make` brings each of them up to date and only then runs QEMU with these options. Figure 6 shows the whole path from sources to console, and [the site's guided tour from `make` to the disk image and the kernel](https://xv6.jyotiprakash.org/tours/01-make-to-disk-image-and-kernel.html) follows it step by step.

- `-machine virt`, `-bios none` and `-kernel $K/kernel` start QEMU's generic `virt` board with no firmware and loads `kernel/kernel` into RAM. [The setup chapter](/riscv-toolchain-and-qemu-setup#system-mode) explains this form, and [the boot chapter](/riscv-boot-sbi-and-device-trees#bios-none) why the first instruction of the kernel then runs in machine mode at 0x80000000.
- `-m 128M` gives the machine 128 MiB of RAM, and `-smp $(CPUS)` gives it `CPUS` harts, 3 unless you say otherwise.
- `-nographic` opens no window: the machine's serial port, and with it the xv6 console, is connected to your terminal.
- The last three lines attach `fs.img` as a virtio disk and ask QEMU for the modern virtio interface that xv6's disk driver expects.

![Three sources at the top: kernel/*.c and *.S, user/*.c and mkfs/mkfs.c. The cross compiler and linker turn the kernel sources into kernel/kernel, one ELF file, and the user sources into 20 programs such as user/_ls. The host compiler turns mkfs.c into mkfs/mkfs, which runs on your host and writes fs.img from README and the user programs. kernel/kernel and fs.img both feed qemu-system-riscv64, started with -machine virt -bios none -smp $(CPUS), and the xv6 console appears in your terminal.](figures/make-qemu.svg)

*Figure 6. What `make qemu` builds and runs. Only `mkfs` is built for your own computer; everything else is RISC-V code.*

**The boot messages.** A moment after QEMU starts, the terminal shows:

```text id="boot-out"
xv6 kernel is booting

hart 2 starting
hart 1 starting
init: starting sh
```

Between QEMU's start and the banner, each hart runs `_entry` in `kernel/entry.S` to get a stack, then `start()` in machine mode, which hands the hart to supervisor mode in `main()`; [the first boot chapter](/xv6-boot-entry-and-start) reads that path. Each line of the output has a definite source. Hart 0 runs `main()`, prints [the banner](xv6:kernel/main.c#L17) and sets up every subsystem. The other harts wait until it has finished and then each prints [its own line](xv6:kernel/main.c#L38). Harts 1 and 2 wait for the same signal, so their two lines can come in either order from one boot to the next. The last line comes from the first user program, `/init`, which then starts the shell. [The second boot chapter](/xv6-main-and-the-other-harts) reads `main()` in detail.

**Changing the number of harts.** `CPUS` is an ordinary make variable, so `make CPUS=1 qemu` boots a machine with one hart. Nothing is rebuilt, because only QEMU's `-smp` option changes, and the hart lines disappear:

```text id="boot1-out"
xv6 kernel is booting

init: starting sh
```

One hart makes later experiments easier to follow, because only one processor runs kernel code at a time. The kernel's tables have room for at most 8 harts, the `NCPU` of `kernel/param.h`.

**Talking to the shell.** `$ ` is the shell's prompt. Two commands to try, the second of which runs two programs connected by a pipe:

```text id="session-out"
$ echo hello xv6
hello xv6
$ echo one two three | grep two
one two three
```

`ls` lists the files of `fs.img`, one line per file with its name, its type (1 for a directory, 2 for a file, 3 for a device), its inode number and its size in bytes.

> [!REALRUN] On a real machine
> `ls` right after the first boot, with xv6 built by riscv64-unknown-elf-gcc on Ubuntu. The program sizes depend on the compiler version, so yours will differ a little.
>
> ```text id="ls-out"
> $ ls
> .              1 1 1024
> ..             1 1 1024
> README         2 2 2441
> cat            2 3 36760
> echo           2 4 35592
> forktest       2 5 17488
> grep           2 6 40200
> init           2 7 36048
> kill           2 8 35536
> ln             2 9 35344
> ls             2 10 38888
> mkdir          2 11 35576
> rm             2 12 35568
> sh             2 13 58640
> stressfs       2 14 36448
> usertests      2 15 203016
> grind          2 16 51824
> wc             2 17 37664
> zombie         2 18 34928
> logstress      2 19 37512
> forphan        2 20 36376
> dorphan        2 21 35840
> sync           2 22 34992
> console        3 23 0
> ```

<Quiz id="q7" />

## Quitting QEMU {#quitting}

xv6 has no `shutdown` command, and its shell does not know `exit` either: it tries to run a program of that name.

```text id="exit-out"
$ exit
exec exit failed
```

You leave by telling QEMU to quit: press **Ctrl-A**, release both keys, then press **x**. Under `-nographic`, Ctrl-A is the escape key of QEMU's console multiplexer, as [the setup chapter](/riscv-toolchain-and-qemu-setup#quitting) explains. Ctrl-C does not stop QEMU here: it reaches xv6 as an ordinary character, and xv6 has no signals to stop a running program. If a program inside xv6 loops forever, Ctrl-A x is the way out.

**Starting again.** `make qemu` boots a fresh machine on the same `fs.img`. Files you wrote in the last run, for example with `echo hi > f`, are still there, because `fs.img` is a file on your disk and QEMU writes the guest's disk blocks into it. The exception is a change to `README`, `mkfs` or a user program: then `make` rebuilds `fs.img` from scratch, and the files you created inside xv6 are gone. `make clean` deletes every build product, `fs.img` included.

<Quiz id="q8" />

## When the build or the boot fails {#troubleshooting}

Most problems with building and booting xv6 give one of a handful of messages.

| What you see | Cause and fix |
|---|---|
| `Couldn't find a riscv64 version`, followed by errors from `gcc` about `-march=rv64gc` or `-mcmodel=medany` | None of the five prefixes has an `objdump` on your `PATH`, so `make` fell back to your computer's own compiler. Put the toolchain's `bin` directory on the `PATH`, or set `TOOLPREFIX` to the prefix you have. |
| A tool such as `riscv64-linux-gnugcc` is not found | `TOOLPREFIX` was set without its trailing hyphen. Write `TOOLPREFIX=riscv64-linux-gnu-`. |
| `ERROR: Need qemu version >= 7.2` | Your QEMU is too old. Install a newer one as the setup chapter describes. |
| A message that `bc` is not found as `make qemu` starts | The version check pipes the two versions into `bc`. Without it the test fails to run and the check passes silently, whatever your QEMU. Install `bc`. |
| A message that `perl` is not found | The Makefile runs `usys.pl` to generate the system-call stubs. Install `perl`. |
| QEMU cannot get a write lock on `fs.img` | Another QEMU is still running this disk image, perhaps in a different terminal. Quit that one with Ctrl-A x. |

A change of toolchain needs one more step. `make` decides what to rebuild by comparing file times and keeps no record of which compiler built a file, so after you change `TOOLPREFIX` or install a different compiler, run `make clean` before `make qemu`.

## Lab: confirm your checkout and find your way around {#lab}

This lab needs your checkout and the tools. Each step has a result you can compare.

1. **Read.** Open [`kernel/param.h` on GitHub](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/param.h#L1-L14) and [on the site](xv6:kernel/param.h), then the same file in your editor, and check that the lines match.
2. **Run.** In your checkout, run `git rev-parse HEAD`, then `make qemu`. At the prompt, type `ls` and `echo hello xv6`.
3. **Observe.** The id is the pin, the boot prints two hart lines, and `ls` lists `README`, the 20 programs and `console`.
4. **Change.** Quit with Ctrl-A x and boot with `make CPUS=1 qemu`, then with `make CPUS=4 qemu`, counting the hart lines each time. Quit again, add a line of your own to the end of `README` on your `study` branch, and run `git diff --stat 06aad25`.
5. **Check.** With one hart there are no hart lines and with four there are three, always one fewer than the number of harts. git reports one changed file with one inserted line; `git restore README` undoes it. Finally, find `scheduler()` both ways: on the site through [its function page](xv6:kernel/proc.c#scheduler), and on GitHub by building its permalink from the range 428 to 470 in your own words.

With a booting xv6 in front of you, [the workbench chapter](/xv6-workbench) turns this setup into a working loop: adding your own user program, reading `kernel/kernel.asm`, printing from the kernel, tracing traps and attaching a debugger.
