---
title: "Setting Up: the RISC-V Cross Toolchain and QEMU on macOS and Linux"
slug: "riscv-toolchain-and-qemu-setup"
date: "2026-12-22"
updated: "2026-12-22"
description: "What a cross compiler and QEMU's two RISC-V emulators are, how to install them on macOS or Linux, and how to build and run a Linux user program and a bare-metal program, with the -march, -mabi and -cpu settings the series uses."
tags: [risc-v, toolchain, cross-compiler, qemu, gcc, bare-metal]
series: "riscv"
series_order: 2
teaches: [riscv-cross-toolchain, riscv-target-triples, march-mabi-flags, qemu-user-mode-riscv64, qemu-system-virt-bios-none, qemu-cpu-options, quitting-qemu]
mentions: [compile-run-cycle, gcc-hello-world, linking-overview]
prerequisites: [riscv-why-and-how-to-read-the-spec, your-first-steps-into-c-programming]
merged_from: []
---

Every program in this series is meant to be built and run by you. Your computer has an x86-64 or ARM processor, so it needs two extra pieces of software before it can do that: a compiler that writes RISC-V machine code, and an emulator that executes it. This chapter explains what each of them is, installs both on macOS or Linux, runs three small programs in the two ways QEMU offers, and introduces the flags the rest of the series relies on: `-march` and `-mabi` for the compiler, `-cpu` for QEMU, and the keys that stop QEMU again.

**Prerequisites:** [Why RISC-V, and how to read its specification](/riscv-why-and-how-to-read-the-spec) for ISA strings such as `rv64gc`, and [your first steps into C programming](/your-first-steps-into-c-programming#compile-and-run) for compiling and running a program in a terminal. [What the linker does](/compile-time-versus-run-time#linking) is useful background for the start-up files mentioned below.

## A cross compiler and an emulator {#two-programs}

The C compiler on your computer translates C into instructions for the processor it runs on. A **cross compiler** runs on one machine, the *host*, and writes code for another, the *target*. Here the host is your Mac or Linux PC and the target is a 64-bit RISC-V processor. It comes as a whole toolchain for that target: the compiler driver `gcc`, the assembler `as`, the linker `ld`, and utilities such as `objdump`, which disassembles a binary, and `readelf`, which prints the headers of an ELF file (ELF, the Executable and Linkable Format, is the standard file format for object files and executables on Linux and in bare-metal toolchains). Every tool of one toolchain carries the same name prefix, as in `riscv64-linux-gnu-gcc` and `riscv64-linux-gnu-objdump`, so that it can sit next to the host's own `gcc` and `ld` without clashing.

The series uses two RISC-V cross compilers, because it runs programs in two different settings.

- `riscv64-linux-gnu-gcc` builds programs for RISC-V Linux. It links them against the GNU C library, glibc, so `printf` works, and glibc in turn asks the Linux kernel for services such as writing to the terminal by making system calls.
- `riscv64-unknown-elf-gcc`, called `riscv64-elf-gcc` in Homebrew and Arch Linux, builds programs that run with no operating system at all and talk to the hardware directly. The series calls them bare-metal programs. The C library of this toolchain, when it has one, is a small library for embedded systems: newlib in Arch Linux and RISC-V's own build, picolibc in Debian and Ubuntu; the series' bare-metal programs use no C library.

QEMU, the emulator, also comes in two forms, one for each setting.

- `qemu-riscv64` runs one RISC-V Linux program in **user mode**. It translates the program's RISC-V instructions into instructions of your own processor, and whenever the program makes a Linux system call, QEMU performs the matching system call on your host's kernel. Nothing else is emulated: there is no RISC-V kernel, disk or screen, and the program's output reaches your terminal because QEMU writes it there.
- `qemu-system-riscv64` emulates a whole computer in **system mode**: processors, memory, a serial port and other devices. The series uses its `virt` board, a generic machine designed for software development rather than modelled on a product. Started the way this series starts it, the board runs your program with the processor in its most privileged mode, machine mode or M-mode, as firmware runs on a real board.

Figure 1 shows the two arrangements side by side. In both, QEMU is an ordinary process on your computer, and the RISC-V hart (the specification's word for a hardware thread, here one processor core) exists only inside it. QEMU runs guest code by translating blocks of RISC-V instructions into host instructions the first time they execute, a form of [binary translation](/protection-virtual-everything#binary-translation).

![One box for your computer, which runs macOS or Linux on x86-64 or ARM. Top, user mode: the program hello, made of RISC-V instructions, runs inside the process qemu-riscv64; an arrow labelled ecall: write leads down to the host kernel, which writes to your terminal. Bottom, system mode: the process qemu-system-riscv64 contains a virt board made of software, with one hart that starts in M-mode, RAM starting at 0x80000000 holding bare.elf, a UART at 0x10000000 connected to your terminal and a test device at 0x100000 that powers the board off](figures/what-runs-where.svg)

*Figure 1. What runs where. User mode borrows your kernel for system calls; system mode builds a whole RISC-V board in software.*

User mode is the quicker route for learning instructions, since a program can print with `printf` and return a result to the shell. Parts I to III of the series use it. System mode is needed for everything a user program is not allowed to do: privileged registers, traps, timers, page tables and the hypervisor extension, which fill Parts IV and V.

<Quiz id="q1" />

## Target triples: reading a toolchain's name {#triples}

The prefix of a toolchain is its **target triple**, a name for the kind of system its programs will run on. Despite the name it has three or four parts joined by hyphens: the architecture, an optional vendor, the operating system, and sometimes an environment that names the C library. Figure 2 takes the two prefixes of this series apart.

- In `riscv64-unknown-elf`, `riscv64` is the architecture, `unknown` the vendor (no particular one) and `elf` the system part. A system part of `elf` means no operating system: the output is a plain ELF file meant to run directly on the processor.
- In `riscv64-linux-gnu`, the vendor is left out, `linux` is the operating system and `gnu` the environment, glibc. RISC-V's own GNU toolchain, built from source for Linux, spells the same target `riscv64-unknown-linux-gnu`.

Packagers drop or change the vendor freely, so `riscv64-elf-`, `riscv64-none-elf-` and `riscv64-unknown-elf-` all name bare-metal toolchains. Which ones you can install depends on where they come from: Homebrew packages `riscv64-elf-` only, Arch Linux packages `riscv64-elf-` and `riscv64-linux-gnu-`, Debian and Ubuntu package `riscv64-unknown-elf-` and `riscv64-linux-gnu-`, and Fedora packages `riscv64-linux-gnu-` only.

![The name riscv64-unknown-elf-gcc split into four boxes labelled architecture, vendor, system and tool, with the system part elf highlighted. Its panel, bare metal with no operating system: no C library unless you ask for newlib or picolibc, no start-up code because you write _start, and the program placed wherever the link says. Below, riscv64-linux-gnu-gcc split into architecture, system, environment and tool, with no vendor part. Its panel, Linux with glibc: glibc is linked in, the start-up code crt1.o calls main and then exit, and the program is laid out for a Linux kernel to load. A bar across the bottom says that the code generator, the assembler and the linker are the same in both](figures/triple.svg)

*Figure 2. Two target triples. The part after the architecture decides what gets linked in; the instructions come from the same code generator in both.*

**What the two kinds share.** Both kinds contain the same RISC-V code generator, assembler and linker. They differ in what the driver adds when it links a program, and in a few defaults. The Linux toolchain links glibc and its start-up files, the small pieces of code (`crt1.o` and its companions) that prepare the process, call `main`, and call `exit` with `main`'s return value. It also lays the program out the way a Linux kernel expects to load it. The bare-metal toolchain assumes no operating system: with its C library it adds only that library's small start-up file, and with `-nostdlib` it adds nothing.

So a program that brings its own start-up code and uses no C library, built with the `-nostdlib` flag, does not care which kind of toolchain built it. Both programs in this chapter that avoid the C library build and run correctly with either compiler, which matters on Fedora, where only the Linux one is packaged. A C program that calls `printf` and is meant for `qemu-riscv64` needs the Linux toolchain, because only that one has glibc.

<Quiz id="q2" />

## Choosing the instruction set: -march and -mabi {#march-mabi}

A RISC-V compiler needs two facts about its target that the triple does not give: which extensions the processor has, and how functions pass floating-point values. The flags `-march` and `-mabi` state them, and every program in this series depends on them.

`-march` takes an ISA string of the kind [the first chapter](/riscv-why-and-how-to-read-the-spec) decodes. The compiler generates instructions only from the extensions it names, and the assembler rejects any other instruction with an error that names the missing extension. The series uses three values.

| `-march` | Instructions allowed | Used in |
|---|---|---|
| `rv64gc` | RV64I with M, A, F, D, Zicsr, Zifencei and C | bare-metal programs of Parts I, II and IV (user programs use the Linux toolchain's default) |
| `rv64gcv` | the same plus the vector extension V | Part III |
| `rv64gc_h` | `rv64gc` plus the hypervisor extension H | Part V |

`-mabi` chooses the ABI, the rules for data sizes and for which registers carry arguments and results. On RV64 the choices are `lp64`, `lp64f` and `lp64d`. In all three, `int` is 32 bits wide while `long` and pointers are 64 bits wide, which is what "LP64" stands for. The last letter says which floating-point values travel in floating-point registers: none for `lp64`, `float` values for `lp64f`, and both `float` and `double` values for `lp64d`. RISC-V Linux uses `lp64d`, so the Linux toolchain defaults to it. Its default `-march` is a distribution choice: Ubuntu's `riscv64-linux-gnu-gcc` defaults to the extensions of the RVA23 profile, which include V and B, so a user program built without `-march` may contain vector and bit-manipulation instructions. The bare-metal commands in this series spell out `-march=rv64gc -mabi=lp64d`, so that they do not depend on how a particular toolchain was configured.

Two rules tie the flags together.

1. The ABI needs its extension. `lp64d` passes `double` values in the 64-bit floating-point registers, which only exist with D, so `-march=rv64imac -mabi=lp64d` is refused before any code is compiled.
2. Every object file and library linked into one program must use the same floating-point ABI. The ABI is recorded in each ELF file's header, and the linker refuses to mix them, because a function compiled for `lp64` would look for a `double` argument in an integer register that an `lp64d` caller never filled.

A wider `-march` is a promise about the processor that will run the program. A program built with `-march=rv64gcv` may contain vector instructions wherever the compiler chose to use them, since at higher optimisation levels it turns suitable loops into vector code by itself. On a processor without V the program then fails the first time it reaches one of them. QEMU makes that failure easy to see, as [the section on -cpu](#cpu) shows.

> [!REALRUN] On a real machine
> A file `v.S` holds a single vector instruction, `vsetvli t0, a0, e32, m1, ta, ma`. Ubuntu's Linux cross compiler (GCC 15) assembles it under three settings, then prints the ELF header flags of a statically linked `hello`:
>
> ```console id="march-out"
> $ riscv64-linux-gnu-gcc -c -march=rv64gc v.S
> /tmp/ccytdA4P.s: Assembler messages:
> v.S:2: Error: unrecognized opcode `vsetvli t0,a0,e32,m1,ta,ma', extension `v' or `zve64x' or `zve32x' required
> $ riscv64-linux-gnu-gcc -c -march=rv64gcv v.S
> $ riscv64-linux-gnu-gcc -c -march=rv64imac -mabi=lp64d v.S
> cc1: error: requested ABI requires ‘-march’ to subsume the ‘D’ extension
> $ riscv64-linux-gnu-gcc -static -o hello hello.c
> $ riscv64-linux-gnu-readelf -h hello | grep Flags
>   Flags:                             0x5, RVC, double-float ABI
> ```
>
> The first command fails because `rv64gc` has no vector instructions; the assembler names V and the two smaller vector subsets for embedded processors, Zve64x and Zve32x, that would also provide `vsetvli`. The second succeeds silently, and the third is refused because the ABI asks for D. The header flags of `hello` record the compressed extension (RVC) and the `lp64d` floating-point ABI, which is how the linker compares files.

<Quiz id="q3" />

## Installing on macOS {#macos}

Homebrew has QEMU, a bare-metal RISC-V GCC and a RISC-V debugger as ready-built packages. The last two lines set up a Linux virtual machine, for the reason given below.

```console id="install-macos"
$ brew install qemu riscv64-elf-gcc
$ brew install riscv64-elf-gdb
$ brew install lima
$ limactl start
$ lima
```

The compiler package pulls in `riscv64-elf-binutils`, which holds the assembler, the linker, `objdump` and `readelf`. The debugger is optional until [the chapter on assembly to executable](/riscv-assembly-to-executable). With these packages you can build and run every bare-metal program of the series natively; type `riscv64-elf-gcc` wherever a command in the series says `riscv64-unknown-elf-gcc`.

Two things are missing on a Mac. QEMU's user mode for Linux programs works by handing a guest's Linux system calls to a Linux host kernel, so it exists only on Linux hosts, and Homebrew's `qemu` installs the system emulators alone. Homebrew also has no RISC-V cross compiler that comes with a RISC-V glibc. For the user-mode programs you therefore run a small Ubuntu machine with Lima, a tool that manages Linux virtual machines on a Mac.

`limactl start` creates and boots a virtual machine called `default`, which runs Ubuntu. The first time, it asks how to continue; choose "Proceed with the current configuration". `lima` then opens a shell inside the machine. In that shell you are on Linux: follow the Debian and Ubuntu lines of [the next section](#linux) and run the user-mode programs there. Lima shares your Mac home folder with the machine under the same `/Users/...` path, but read-only, so a build inside it fails. Type `cd ~` first: inside the machine, `~` is the machine's own home folder, which is writable. Then copy your source files into it from the shared folder, for example `cp /Users/<you>/riscv/*.c ~`, or create them there.

Spike, the RISC-V reference simulator, with its proxy kernel is another way to run simple programs on a Mac; the series does not use it.

## Installing on Linux {#linux}

Every major distribution packages QEMU's two RISC-V emulators and at least one RISC-V cross compiler. Pick the lines for your distribution.

```console id="install-linux"
# Debian and Ubuntu
$ sudo apt install gcc-riscv64-linux-gnu gcc-riscv64-unknown-elf
$ sudo apt install qemu-user qemu-system-riscv
# Fedora
$ sudo dnf install gcc-riscv64-linux-gnu qemu-user qemu-system-riscv
# Arch Linux
$ sudo pacman -S riscv64-linux-gnu-gcc riscv64-elf-gcc
$ sudo pacman -S qemu-user qemu-system-riscv
```

Debian and Ubuntu are the reference for this series; every output shown in it comes from Ubuntu. `gcc-riscv64-linux-gnu` brings the RISC-V glibc in as a recommended package, which apt installs by default; if a build later reports that `stdio.h` is missing, add it with `sudo apt install libc6-dev-riscv64-cross`. Older releases of both distributions have no package named `qemu-system-riscv`. There the RISC-V system emulator is part of a larger package, which `sudo apt install qemu-system-misc` installs. For the debugger used from [the chapter on assembly to executable](/riscv-assembly-to-executable) on, Debian and Ubuntu offer `sudo apt install gdb-multiarch`, a GDB that understands many architectures.

Fedora's `gcc-riscv64-linux-gnu` is packaged for building kernels only and comes without a RISC-V C library. It builds the bare-metal programs and the assembly user program of this chapter, which use no C library, but it cannot link a C program such as `hello.c`. Fedora readers run the C user programs in an Ubuntu virtual machine (Lima runs on Linux too) or an Ubuntu container, using the apt lines above. On Arch, `riscv64-linux-gnu-gcc` depends on `riscv64-linux-gnu-glibc`, so the C library comes with the compiler.

**Checking the installation.** Every tool answers `--version`: try `qemu-riscv64 --version`, `qemu-system-riscv64 --version` and the same for each compiler. "Command not found" means that the package is missing or that its directory is not on your `PATH`.

> [!REALRUN] On a real machine
> The first line of each answer on the Ubuntu machine that produced the outputs of this series:
>
> ```text id="versions-out"
> qemu-riscv64 version 10.2.1 (Debian 1:10.2.1+ds-1ubuntu3.1)
> QEMU emulator version 10.2.1 (Debian 1:10.2.1+ds-1ubuntu3.2)
> riscv64-linux-gnu-gcc (Ubuntu 15.2.0-16ubuntu1) 15.2.0
> riscv64-unknown-elf-gcc (14.2.0+19) 14.2.0
> ```
>
> Older releases can lack what later parts of the series need: the vector programs need a QEMU that implements version 1.0 of the vector extension, and the `rva23u64` CPU model needs a QEMU that knows the RVA23 profiles.

## User mode: Linux programs under qemu-riscv64 {#user-mode}

The first program is ordinary C. It prints the width of `long` in bits, which is 64 under the `lp64d` ABI of the previous section.

```c title="hello.c"
#include <stdio.h>

int main(void)
{
    printf("Hello from RISC-V, %d-bit\n", (int)(8 * sizeof(long)));
    return 0;
}
```

The second program does the same kind of job without any C library. It is written in assembly and talks to the kernel itself through the `ecall` instruction. RISC-V Linux takes the system call number in register `a7` and up to six arguments in `a0` to `a5`, and it returns the result in `a0`. System call 64 is `write`, whose arguments are a file descriptor, an address and a byte count, and system call 93 is `exit`, whose argument is the exit status.

```asm id="exit7"
# exit7.S: print with the write system call, exit with status 7
        .section .rodata
msg:    .ascii "Hello from ecall\n"     # 17 bytes

        .section .text
        .globl _start
_start:
        li   a0, 1          # a0 = file descriptor 1, standard output
        la   a1, msg        # a1 = address of the bytes
        li   a2, 17         # a2 = number of bytes
        li   a7, 64         # a7 = system call number: write
        ecall               # ask the kernel to do it
        li   a0, 7          # a0 = exit status
        li   a7, 93         # a7 = system call number: exit
        ecall
```

`_start` is the linker's default entry point, the first instruction of the program. With `-nostdlib` no glibc start-up code exists to call a `main`, so `_start` is the whole program, and it has to end with the `exit` call because there is nothing to return to. The message is 17 bytes long, 16 characters and the newline, and `li`, `la` and `ecall` are explained properly in [the chapter on registers and integer instructions](/riscv-registers-and-integer-instructions) and the ones after it.

Build both with the Linux cross compiler and run them:

```console id="user-run"
$ riscv64-linux-gnu-gcc -static -o hello hello.c
$ qemu-riscv64 ./hello
Hello from RISC-V, 64-bit
$ riscv64-linux-gnu-gcc -static -nostdlib -o exit7 exit7.S
$ qemu-riscv64 ./exit7
Hello from ecall
$ echo $?
7
```

The `ecall` is where user mode differs from a real RISC-V machine. On a RISC-V Linux machine, `ecall` traps into the kernel, which carries out the request. Under `qemu-riscv64` there is no RISC-V kernel. QEMU stops at the `ecall`, reads `a7` and the arguments from the emulated registers, makes the same `write` call on your host kernel, puts the result into `a0` and continues with the next instruction. The `exit` call ends QEMU itself with status 7, which the shell shows through `$?` ([the exit status](/your-first-steps-into-c-programming#exit-status) explains this variable). The `printf` in `hello.c` ends in the same `write` system call, made from inside glibc.

`-static` copies the parts of glibc that the program uses into the executable, so it needs no shared libraries when it runs. A dynamically linked program would need the RISC-V dynamic loader and libraries at run time, and `qemu-riscv64` would have to be told where they are with its `-L` option. The series links statically to keep every run a single command.

<Quiz id="q4" />

## System mode: a bare machine with -bios none {#system-mode}

Without an operating system there is no `write` to call. A bare-metal program prints by storing bytes into the registers of the board's serial port, the UART, and it stops the machine by writing to a small test device that QEMU's `virt` board provides for that purpose. The program below does both. [The chapter on assembly to executable](/riscv-assembly-to-executable) explains each line, the linker's part and the board's memory map; here it only checks that the tools work.

```asm id="bare"
# bare.S: print a line on the virt board's UART, then power off
        .section .text
        .globl _start
_start:
        li   t0, 0x10000000     # UART0: a byte stored here is sent out
        la   t1, msg            # t1 walks through the string
1:      lbu  t2, 0(t1)          # next character
        beqz t2, 2f             # stop at the zero byte
        sb   t2, 0(t0)          # send it to the terminal
        addi t1, t1, 1
        j    1b
2:      li   t0, 0x100000       # the board's test device
        li   t1, 0x5555         # "pass": QEMU exits with status 0
        sw   t1, 0(t0)
3:      j    3b                 # wait until the machine is off
msg:    .string "Hello from M-mode, no OS\n"
```

Build it with the bare-metal compiler and start the board. The `>` marks the shell's continuation of a command split over two lines.

```console id="bare-run"
$ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -nostdlib \
>   -Ttext=0x80000000 -o bare.elf bare.S
$ qemu-system-riscv64 -machine virt -bios none -nographic \
>   -nic none -kernel bare.elf
Hello from M-mode, no OS
$ echo $?
0
```

Each option of the second command has a job.

- `-machine virt` selects the `virt` board. Unless `-smp` asks for more, it has one hart.
- `-bios none` starts the board with no firmware. By default QEMU loads OpenSBI, firmware that runs in M-mode at 0x80000000 and then starts the loaded program in supervisor mode, which is how Linux boots on RISC-V. With `-bios none` nothing runs before your program. The hart starts in the board's small boot ROM at 0x1000, which puts the hart's number in `a0` and the address of a description of the board (a device tree) in `a1` and jumps to 0x80000000, the first byte of RAM, still in M-mode.
- `-kernel bare.elf` copies the ELF file's contents into RAM at the addresses written in it. `-Ttext=0x80000000` in the build placed `_start` at exactly the address where the boot ROM jumps.
- `-nographic` opens no window. The board's serial port is connected to your terminal, together with QEMU's own control console, which [the section on quitting](#quitting) uses.
- `-nic none` turns off the user-mode network that QEMU sets up by default, so the board has no network at all; no program in the series uses one.

The program prints its line and stores 0x5555 at address 0x100000, the test device's register, and QEMU exits with status 0. A program that never writes there keeps the board running until you quit QEMU yourself. Figure 3 collects the three builds of this chapter.

![Three rows, each from a source file through a compiler command to an ELF file to the QEMU program that runs it. Row one: hello.c through riscv64-linux-gnu-gcc -static, with glibc linked in, to hello, run by qemu-riscv64. Row two: exit7.S through riscv64-linux-gnu-gcc -static -nostdlib, with nothing linked in, to exit7, run by qemu-riscv64. Row three: bare.S through riscv64-unknown-elf-gcc -nostdlib -Ttext=0x80000000 to bare.elf, run by qemu-system-riscv64 -machine virt -bios none. A note says that the two programs without a C library also build with the other compiler.](figures/build-pipeline.svg)

*Figure 3. The three builds. Only the C program needs glibc, and only the bare-metal program needs a whole board.*

<Quiz id="q5" />

## Choosing the CPU with -cpu {#cpu}

The extensions named in `-march` have to exist on the processor that runs the program. Both QEMU programs let you choose that processor with `-cpu`, followed by a CPU model and, optionally, settings separated by commas.

- Without `-cpu`, `qemu-riscv64` uses `max`, a CPU with every extension that QEMU implements, and the `virt` board uses `rv64`, a generic 64-bit CPU with the common extensions.
- Models named after profiles, such as `rva22u64`, `rva23u64` and `rva23s64`, have the extensions of that profile. A profile is a named list of extensions that software may rely on; [the chapter on the extension landscape](/riscv-csrs-fence-i-and-the-extension-landscape) covers them.
- Settings switch single extensions on or off, as `v=true` and `h=true` do, and set sizes such as `vlen`, the length of each vector register in bits, and `elen`, the widest vector element in bits.

The series uses these CPU settings.

| `-cpu` | The CPU you get | Used in |
|---|---|---|
| `max` | everything QEMU implements; the user-mode default | Parts I and II |
| `rv64,v=true,vlen=128,elen=64` | `rv64` plus V with 128-bit vector registers; for bare-metal programs, since glibc needs RVA23 | Part III bare-metal programs |
| `rva23u64,vlen=N` | an RVA23 user-mode CPU, which includes V, with N-bit vector registers (N = 128, 256, 512 or 1024) | Part III user programs |
| `rv64,h=true` | `rv64` with the hypervisor extension, stated explicitly | Part V |

The vector chapter of the unprivileged specification leaves the vector register length VLEN to each implementation, within limits: a power of two, at most $2^{16}$ bits, and at least 128 bits for the full V extension. `vlen=128` and `vlen=256` therefore describe two equally valid processors, and a vector program can behave differently on them. That is why the vector chapters always state the `-cpu` they ran with.

A smaller CPU is also a quick test of what a program needs. Ubuntu builds its RISC-V packages for the RVA23 profile from its 25.10 release on, and its cross compiler and cross glibc follow, so the static `hello` contains instructions that `rv64` lacks:

```console id="cpu-run"
$ qemu-riscv64 -cpu rv64 ./hello
$ echo $?
132
$ qemu-riscv64 -cpu rv64 ./exit7
Hello from ecall
$ echo $?
7
$ qemu-riscv64 -cpu rva23u64 ./hello
Hello from RISC-V, 64-bit
```

The C program dies inside glibc without printing anything, apart from a line in which an interactive shell may name the signal. The exit status explains what happened: a shell reports a process killed by a signal as 128 plus the signal number, and $132 - 128 = 4$ is SIGILL, the signal Linux sends for an illegal instruction. The assembly program, which uses only base instructions, runs on `rv64` unchanged, and `hello` works again on `rva23u64`. An assembly program with vector instructions, run under `rv64` without `v=true`, fails the same way at its first vector instruction; a C program linked with Ubuntu's glibc dies earlier, inside glibc. On the bare board the same mistake shows up as an illegal-instruction exception that the program itself must handle, which [the chapter on trap causes](/riscv-trap-causes) explains.

<Quiz id="q6" />

<Quiz id="q7" />

## Quitting QEMU {#quitting}

In user mode, `qemu-riscv64` is an ordinary process: it ends when the RISC-V program exits, and Ctrl-C stops a program that hangs, as for any program you start in a terminal.

System mode with `-nographic` is different. QEMU connects two things to your terminal, the board's serial port and its own control console, called the monitor, and sends your keystrokes through a small multiplexer (Figure 4). Ctrl-A is the multiplexer's escape key: the key after it is a command for QEMU, and every other key goes to the serial port. To quit, press **Ctrl-A**, release both keys, then press **x**. QEMU prints `QEMU: Terminated` and your shell prompt returns.

![Your keyboard feeds QEMU's console multiplexer, which passes keys either to the UART, the guest's console, which is the default, or to the QEMU monitor with its (qemu) prompt. A table lists the keys: Ctrl-A x makes QEMU exit, Ctrl-A c switches between console and monitor, Ctrl-A h lists these keys, Ctrl-A Ctrl-A sends one Ctrl-A to the guest, and Ctrl-C is an ordinary key for the guest.](figures/console-mux.svg)

*Figure 4. Where your keys go under `-nographic`. Only the key after Ctrl-A is a command for QEMU.*

Ctrl-A h lists the other commands. Ctrl-A c switches the terminal to the monitor, where `info registers` shows the registers of the harts and `quit` also ends QEMU; Ctrl-A c again switches back. Ctrl-A Ctrl-A sends a single Ctrl-A to the guest. Ctrl-C does not stop QEMU here: with `-nographic` it is passed to the guest as an ordinary character, and a bare-metal program that ignores its input simply never sees it. The terminal multiplexer `screen` also uses Ctrl-A, so inside `screen` the sequence becomes Ctrl-A, a, x.

Scripts often start QEMU with `-serial stdio`, `-monitor none` and `-display none` instead of `-nographic`. That connects only the serial port to the terminal, with no multiplexer and no monitor, so Ctrl-A is an ordinary key and Ctrl-C ends QEMU. Before typing keys at a running board, check which of the two forms started it.

<Quiz id="q8" />

## When something fails {#troubleshooting}

Most setup problems produce one of a few messages. The first column is what you see; the second says what it means and what to do.

| What you see | Cause and fix |
|---|---|
| `riscv64-unknown-elf-gcc`: command not found, on a Mac | Homebrew's prefix is `riscv64-elf-`. Type `riscv64-elf-gcc`. |
| `qemu-riscv64`: command not found, on a Mac | QEMU's user mode exists only on Linux hosts. Run the user-mode programs in the Lima machine. |
| `stdio.h`: No such file or directory | The compiler has no RISC-V glibc. On Debian or Ubuntu install `libc6-dev-riscv64-cross`; on Fedora use an Ubuntu machine or container. |
| A user-mode program prints nothing and `echo $?` gives 132 | It died of SIGILL: the program uses an instruction the chosen CPU lacks: Ubuntu's glibc under `-cpu rv64`, or vector code without `v=true`. Use the default `max`, a profile such as `rva23u64`, or switch the extension on. |
| "unrecognized opcode", ending with the names of the extensions that are required | `-march` lacks the extension's letter. Use `rv64gcv` for vector code and `rv64gc_h` for hypervisor code. |
| "requested ABI requires ‘-march’ to subsume the ‘D’ extension" | `-mabi=lp64d` with an `-march` that has no D. Add D to `-march` or choose `lp64`. |
| QEMU starts the board, prints nothing and never exits | `_start` is not at 0x80000000 (the `-Ttext` option is missing), or the program never writes the test device. Quit with Ctrl-A x. |
| `qemu-system-riscv64`: command not found | Install `qemu-system-riscv`, or `qemu-system-misc` on older Debian and Ubuntu releases. |

> [!DEEPER] Going deeper
> **Building the tools from source.** When no package fits, both tools build from source on macOS and Linux. RISC-V's GNU toolchain lives at [github.com/riscv-collab/riscv-gnu-toolchain](https://github.com/riscv-collab/riscv-gnu-toolchain). After cloning it and installing the build dependencies its README lists, `./configure --prefix=/opt/riscv` followed by `make` builds the bare-metal toolchain, with prefix `riscv64-unknown-elf-`, into `/opt/riscv/bin`, which you then add to your `PATH`; `make linux` builds `riscv64-unknown-linux-gnu-` with glibc instead. The configure options `--with-arch` and `--with-abi` set the default `-march` and `-mabi`. The build compiles GCC, binutils and a C library and takes a long time. For QEMU, running the source release's `./configure` with `--target-list` set to `riscv64-softmmu,riscv64-linux-user` restricts the build to the two RISC-V emulators of this chapter (the second builds only on a Linux host), and `make` leaves them in the `build` directory.

With both emulators answering, [the next chapter](/riscv-registers-and-integer-instructions) starts on the instructions themselves: the integer registers, the instruction formats and integer arithmetic, each example run as a user-mode program in the way `hello.c` ran here.
