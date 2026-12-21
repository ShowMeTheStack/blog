---
title: "Bare-Metal Labs I: Assembly, Hello World, an Atomic Counter and a Trap Handler"
slug: "riscv-bare-metal-labs-1"
date: "2026-12-22"
updated: "2026-12-22"
description: "Four labs on QEMU: three RV64 assembly functions called from C, a hello world in M-mode with no operating system, one counter shared by four harts, and an M-mode trap handler. Each lab has a starting point, hints, a check you run and a complete solution."
tags: [risc-v, assembly, bare-metal, qemu, linker-script, startup-code, atomics, lr-sc, amo, traps, labs]
series: "RISC-V"
series_order: 29
teaches: [lab-assembly-basics, lab-bare-metal-hello, lab-atomic-counter, lab-trap-handler]
mentions: [bare-metal-hello, lr-sc, amo-instructions, mtvec-direct-vectored, trap-handler-context-save, riscv-lp64-calling-convention, riscv-linker-scripts, medany-auipc, sifive-test-poweroff, constrained-lr-sc-loops, mcause-scause-codes, clint-mtime-mtimecmp]
prerequisites: [riscv-boot-sbi-and-device-trees]
merged_from: []
---

The chapters of this part described the privileged architecture from the outside. In these four labs you write the code yourself and run it on QEMU, with nothing between your program and the simulated machine. Lab 1 writes three functions in RV64 assembly and calls them from C. Lab 2 prints a line from M-mode with no operating system, no C library and no bootloader. Lab 3 lets four harts increment one counter and shows what the A extension is for. Lab 4 installs a trap handler that survives an `ecall` and a breakpoint and stops the machine on an illegal instruction.

Each lab states an objective, gives you a starting point, names a check you run, lists hints and ends with a complete solution in a box. Try the lab before you open the box.

**Prerequisites:** [the calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention), [the bare-metal hello world, its linker script and its startup code](/riscv-assembly-to-executable#startup), [LR/SC and the AMOs](/riscv-atomics-lr-sc-and-amos), [trap causes](/riscv-trap-causes) and [trap entry and return](/riscv-trap-entry-and-return). The tools are installed in [the setup chapter](/riscv-toolchain-and-qemu-setup), and [the boot chapter](/riscv-boot-sbi-and-device-trees) follows QEMU from reset to your first instruction.

## Two machines, two compilers {#two-machines}

The labs use two different QEMU programs, and it helps to know which one runs what before the first build.

`qemu-riscv64` runs a single RISC-V Linux program. It translates the program's instructions and turns every Linux system call the program makes into a call to the host's kernel. There is no simulated machine underneath: the program sees only user mode and the system-call interface, with no M-mode, only the unprivileged CSRs (the counters and the floating-point and vector CSRs) and no devices. Lab 1 runs this way, because a function in assembly needs nothing more and the C library's `printf` makes testing easy. QEMU's user mode exists only on Linux hosts, so on a Mac lab 1 runs in the Lima virtual machine from [the setup chapter](/riscv-toolchain-and-qemu-setup#user-mode). The other labs run natively on both systems.

`qemu-system-riscv64 -machine virt` simulates a whole computer: harts, RAM, a UART, an interrupt controller and a timer. With `-bios none` there is no firmware. Every hart starts in M-mode in [a small boot ROM](/riscv-boot-sbi-and-device-trees#boot-rom) at `0x1000`, which jumps to `0x80000000`, where `-kernel` has loaded your ELF file. Labs 2 to 4 run this way, at the highest privilege level, with no firmware or kernel to call on. Output goes straight into the UART's registers, and a program ends by writing to a small test device that makes QEMU exit.

![Top: lab 1 on user-mode QEMU. A box for lab1, a RISC-V Linux program running in user mode, sits on qemu-riscv64, which translates the code and forwards system calls to the host's operating system below it; the compiler is riscv64-linux-gnu-gcc with the C library. Bottom: labs 2 to 4 on a whole simulated machine. A box for hello.elf, running in M-mode, loaded at 0x80000000 and starting there, sits on qemu-system-riscv64 -machine virt, which lists the boot ROM at 0x1000, the test device at 0x100000, the UART at 0x10000000 and RAM at 0x80000000; the compiler is riscv64-unknown-elf-gcc with no library.](figures/two-machines.svg)

*Figure 1. Lab 1 runs one Linux program on user-mode QEMU; labs 2 to 4 run on a simulated machine with no software below them.*

Two cross-compilers go with the two simulators. `riscv64-linux-gnu-gcc` builds Linux programs: it links the C library and its startup code, which sets up a stack and calls `main`. `riscv64-unknown-elf-gcc` builds for bare metal. It knows nothing about an operating system, and with `-nostdlib` it links nothing you did not write. Homebrew and Arch Linux call it `riscv64-elf-gcc`; the options are the same.

The addresses of QEMU's virt machine that this chapter uses are fixed by QEMU's board description; [the memory map of the virt board](/riscv-assembly-to-executable#virt-map) lists them all:

| Address | Device |
|---|---|
| `0x1000` | boot ROM: passes the hart number in a0 and jumps to RAM |
| `0x100000` | test device: storing `0x5555` makes QEMU exit with status 0 |
| `0x2000000` | CLINT, the machine timer, used in the next chapter |
| `0x10000000` | UART, an NS16550A with one byte register per offset |
| `0x80000000` | RAM; the linker script of lab 2 assumes 128 MiB |

## Lab 1: three functions in RV64 assembly {#lab1}

**Objective.** Write `my_strlen`, `my_memcpy` and `fib` in RV64 assembly so that C can call them. `my_strlen(s)` counts the bytes before the NUL terminator. `my_memcpy(dst, src, n)` copies `n` bytes and returns `dst`; for this lab the two areas do not overlap. `fib(n)` returns the Fibonacci number $F(n)$ with a loop, where $F(0) = 0$ and $F(1) = 1$. The prefix keeps the names apart from the C library's `strlen` and `memcpy`, which the test program also links.

**The contract.** C calls these functions through [the standard calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention). Arguments arrive in a0 to a7, the result leaves in a0, and ra holds the return address. The registers t0 to t6 and a0 to a7 are caller-saved, so a function may overwrite them freely. The registers s0 to s11 and sp are callee-saved: a function that changes them must restore them before `ret`. All three functions are leaves (they call nothing) and need only a few temporaries, so none of them needs a stack frame. On RV64 a C `unsigned long` is 64 bits wide, so sizes and counts fit in one register.

**Starting point.** The test program `lab1-test.c` declares the three prototypes, calls each function and prints `ok` or `FAIL` per test. Begin with a `lab1.S` in which each function is a label followed by `ret` (and `li a0, 0` for the two that return a number). That file already builds, and the harness then reports which tests still fail. Build with the Linux cross-compiler and run the result under user-mode QEMU. The option `-static` links the C library into the program, so `qemu-riscv64` needs no RISC-V copies of the dynamic loader and the shared libraries.

<details><summary>The test program, the starting lab1.S and the output of a finished lab</summary>

```c title="lab1-test.c"
/* Lab 1 test harness: calls the assembly functions from C. */
#include <stdio.h>
#include <string.h>

unsigned long my_strlen(const char *s);
void *my_memcpy(void *dst, const void *src, unsigned long n);
unsigned long fib(unsigned long n);

static int failures;

static void check(const char *what, unsigned long got, unsigned long want)
{
    printf("%-24s %20lu  %s\n", what, got, got == want ? "ok" : "FAIL");
    failures += got != want;
}

int main(void)
{
    char buf[8] = "xxxxxxx";
    unsigned long sum = 0;

    check("my_strlen(\"hello\")", my_strlen("hello"), 5);
    check("my_strlen(\"\")", my_strlen(""), 0);
    check("my_memcpy returns dst", my_memcpy(buf, "RISC", 5) == buf, 1);
    check("buf holds \"RISC\"", strcmp(buf, "RISC") == 0, 1);
    check("fib(10)", fib(10), 55);
    check("fib(93)", fib(93), 12200160415121876738UL);
    for (unsigned long i = 0; i <= 10; i++)   /* i and sum live in s-registers */
        sum += fib(i);
    check("fib(0) + ... + fib(10)", sum, 143);
    printf("%d failures\n", failures);
    return failures;
}
```

```asm title="lab1-stub.S"
# Lab 1 starting point: three labels that build but do no work yet.
        .globl my_strlen, my_memcpy, fib

my_strlen:                       # a0 = s; returns the length
        li   a0, 0
        ret

my_memcpy:                       # a0 = dst, a1 = src, a2 = n
        ret

fib:                             # a0 = n; returns F(n)
        li   a0, 0
        ret
```

```console id="lab1-out"
$ riscv64-linux-gnu-gcc -static -O2 -Wall -o lab1 lab1-test.c lab1.S
$ qemu-riscv64 ./lab1
my_strlen("hello")                          5  ok
my_strlen("")                               0  ok
my_memcpy returns dst                       1  ok
buf holds "RISC"                            1  ok
fib(10)                                    55  ok
fib(93)                  12200160415121876738  ok
fib(0) + ... + fib(10)                    143  ok
0 failures
```

</details>

**Check.** The lab is done when the harness prints `0 failures` and exits with status 0. The last test deserves a closer look. It calls `fib` in a loop and adds up $F(0)$ to $F(10)$, which is $F(12) - 1 = 143$. With `-O2` the compiler keeps the loop counter and the running sum in callee-saved registers across the calls, because the convention promises that they survive. A `fib` that uses s0 or s1 without saving them corrupts the caller's loop, so this test catches a broken convention that the other tests miss.

**Hints.**

- `my_strlen` needs one load and one branch per byte. `lbu` loads a byte and zero-extends it, and `beqz` stops at the NUL. The length is the address of the NUL minus the start address.
- `my_memcpy` must return `dst`, which arrives in a0. Walk the destination with another register so that a0 still holds `dst` at the `ret`. Copy byte by byte with `lbu` and `sb`.
- `fib` needs only three registers: two for the pair $F(i), F(i+1)$ and the argument as a down-counter. The pair moves on without a temporary: first $b \leftarrow a + b$, then $a \leftarrow b - a$, which is the old $b$.
- $F(93) = 12{,}200{,}160{,}415{,}121{,}876{,}738$ is the largest Fibonacci number that fits in an unsigned 64-bit register. $F(94)$ wraps around modulo $2^{64}$ without any trap, because RISC-V integer addition never traps on overflow.

> [!SOLUTION] Show solution
>
> 1. `my_strlen` walks t0 along the string until `lbu` loads a zero byte, then returns t0 minus the start, which is still in a0.
> 2. `my_memcpy` computes the end of the destination once, in t2, and copies until t0 reaches it. It never writes a0, so `dst` comes back unchanged. When $n = 0$ the first comparison already succeeds and nothing is copied.
> 3. `fib` keeps $F(i)$ in t0 and $F(i+1)$ in t1, starting at $i = 0$, and runs the loop $n$ times. None of the three functions touches an s register, so none needs to save anything.
>
> ```asm id="lab1-sol-a"
> my_strlen:                       # a0 = s; returns the length
>         mv   t0, a0              # t0 walks along the string
> 1:      lbu  t1, 0(t0)
>         beqz t1, 2f              # stop at the NUL byte
>         addi t0, t0, 1
>         j    1b
> 2:      sub  a0, t0, a0          # end minus start
>         ret
>
> my_memcpy:                       # a0 = dst, a1 = src, a2 = n
>         mv   t0, a0              # copy through t0: a0 is the return value
>         add  t2, a0, a2          # t2 = dst + n, one past the end
> 1:      beq  t0, t2, 2f
>         lbu  t1, 0(a1)
>         sb   t1, 0(t0)
>         addi t0, t0, 1
>         addi a1, a1, 1
>         j    1b
> 2:      ret
> ```
>
> ```asm id="lab1-sol-b"
> fib:                             # a0 = n; returns F(n), F(0) = 0
>         li   t0, 0               # t0 = F(i), starting at i = 0
>         li   t1, 1               # t1 = F(i + 1)
> 1:      beqz a0, 2f
>         add  t1, t0, t1          # t1 = F(i) + F(i + 1) = F(i + 2)
>         sub  t0, t1, t0          # t0 = the old F(i + 1)
>         addi a0, a0, -1
>         j    1b
> 2:      mv   a0, t0
>         ret
> ```
>
> The file starts with `.globl my_strlen, my_memcpy, fib`, which makes the three labels visible to the linker. Without it the C program fails to link with "undefined reference".

> [!DEEPER] Going deeper: faster versions and sign extension
> The C library's versions do the same work a word at a time. `strlen` loads 8 bytes with `ld` and tests them all for a zero byte at once with a bit trick: subtract a word that has 1 in every byte, clear the bits that were already set in the loaded word, and keep only the top bit of each byte. The result is nonzero exactly when some byte of the word is zero. `memcpy` copies 8 bytes per `ld`/`sd` pair once both pointers are aligned, and handles the ragged ends byte by byte. A `memmove`, which allows overlap, copies backward from the last byte whenever `dst` lies above `src`. On the choice between `lb` and `lbu`: both work in these two functions, because `my_strlen` only compares with zero and `sb` stores only the low 8 bits. The difference appears when a byte is used as a number: `lb` turns the byte `0xff` into $-1$, and `lbu` turns it into 255.

<Quiz id="q1" />

<Quiz id="q2" />

## Lab 2: hello world with no operating system {#lab2}

**Objective.** Print `Hello, RISC-V!` on QEMU's virt machine from M-mode, with no operating system, no C library and no bootloader. You supply the startup code in `start.S`; the C file and the linker script are given. [The all-assembly hello world of the setup chapter](/riscv-toolchain-and-qemu-setup#system-mode) needed none of this machinery. A C function does, and this lab is about what it needs. [From assembly to executable](/riscv-assembly-to-executable#startup) walked through a finished version; here you write the startup code yourself.

**What C expects before `main`.** As [the startup section](/riscv-assembly-to-executable#startup) explained, a C function relies on three things that nobody provides on bare metal. It needs a stack: sp must point to writable memory, aligned to 16 bytes, because every function with locals or calls moves sp down to make its frame. It needs zeroed static storage: C promises that a global without an initializer, such as `int zeroed;`, starts at 0. The compiler puts such variables in `.bss`, which takes no space in the ELF file, so something must clear that memory. And its first instruction must sit where the hart starts fetching. Initialized globals in `.data` are a fourth concern on a board that boots from flash, where the startup code copies them into RAM. QEMU's `-kernel` loads every section of the ELF file into RAM itself, so here they are already in place.

**Starting point: `hello.c` and the linker script.** The C side is given:

```c title="hello.c"
/* Lab 2: bare-metal hello world on QEMU's virt machine, in M-mode. */
#define UART      0x10000000UL   /* NS16550A registers */
#define UART_THR  0              /* transmit holding register */
#define UART_LSR  5              /* line status register */
#define LSR_THRE  0x20           /* transmitter can take a byte */

static volatile unsigned char *const uart = (volatile unsigned char *)UART;

char greeting[] = "Hello, RISC-V!\n";    /* .data: loaded with the program */
int zeroed;                              /* .bss: cleared by start.S */

static void uart_putc(char c)
{
    while ((uart[UART_LSR] & LSR_THRE) == 0)
        ;
    uart[UART_THR] = c;
}

static void uart_puts(const char *s)
{
    while (*s)
        uart_putc(*s++);
}

void main(void)
{
    uart_puts(greeting);
    uart_puts(zeroed == 0 ? "bss is zero\n" : "bss was not cleared\n");
}
```

The UART's registers appear as bytes in memory. A store at offset 0, the transmit holding register, sends one character. Offset 5 is the line status register, whose bit 5 (THRE, `0x20`) says that the transmitter can take another byte. The `volatile` qualifier makes the compiler perform every one of these loads and stores, in program order, instead of keeping the status in a register or merging the stores. QEMU's UART is always ready and needs no setup. On a real board you would first program the baud-rate divisor and the line format, and the wait on THRE would actually wait.

The linker script places the program at `0x80000000` and lays out its sections as Figure 2 shows. `.text.init` comes first, so the first instruction of `_start` lands exactly at `0x80000000`, where the boot ROM jumps. The script also gathers `.sdata` and `.sbss`. GCC puts small variables, of 8 bytes or less by default, into these small-data sections, and a script that listed only `.bss` would leave `zeroed` outside the range from `__bss_start` to `__bss_end`, where nothing clears it. Both ends of that range are aligned to 8 bytes because the startup loop clears 8 bytes per store; without the alignment the last store could write past `__bss_end`. The `*(COMMON)` pattern catches uninitialized globals from code compiled with `-fcommon`, which older compilers did by default. Finally, `__stack_top` lies 64 KiB (`0x10000` bytes) above the end of the program, aligned to 16 bytes, and the stack grows down from there. Compared with [the script in From assembly to executable](/riscv-assembly-to-executable#linker-script), this one places the sections in a `MEMORY` region called `RAM` instead of setting the location counter and declaring program headers, the symbols here carry two leading underscores (`__bss_start`, `__bss_end`, `__stack_top` instead of `_bss_start`, `_bss_end`, `_stack_top`), and the stack is 64 KiB instead of 4 KiB.

<details><summary>The linker script</summary>

```ld id="hello-ld"
OUTPUT_ARCH("riscv")
ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 128M
}

SECTIONS
{
    .text : { *(.text.init) *(.text .text.*) } > RAM
    .rodata : { *(.rodata .rodata.*) *(.srodata .srodata.*) } > RAM
    .data : { *(.data .data.*) *(.sdata .sdata.*) } > RAM
    .bss : {
        . = ALIGN(8);
        __bss_start = .;
        *(.sbss .sbss.*) *(.bss .bss.*) *(COMMON)
        . = ALIGN(8);
        __bss_end = .;
    } > RAM
    . = ALIGN(16);
    __stack_top = . + 0x10000;
}
```

</details>

![A column of memory from address 0x80000000 upward. At the bottom, .text.init with _start at exactly 0x80000000, where the boot ROM jumps. Above it .text with main and uart_puts, then .rodata with the two strings, then .data with the 16-byte greeting array, then .bss with the variable zeroed between the markers __bss_start and __bss_end, both aligned to 8 bytes. Above the program a dashed region of 64 KiB is the stack, with __stack_top at its top and an arrow showing that it grows down. A note below lists the other addresses the lab uses: 0x1000 for the boot ROM, 0x100000 for the test device and 0x10000000 for the UART, outside the program.](figures/hello-layout.svg)

*Figure 2. Where the linker script puts lab 2's program. The startup code clears the range from `__bss_start` to `__bss_end` and points sp at `__stack_top`.*

**Your task: `start.S`.** Write `_start`. It must give C a stack, clear `.bss`, call `main`, and power the machine off when `main` returns.

**Check.** The program prints the greeting and `bss is zero`, and QEMU exits by itself with status 0.

**Hints.**

- Read `mhartid` first and send every hart except hart 0 to a `wfi` loop. With one hart the test never fires, but the same file then still works under `-smp 4`, where all harts start at `_start` together.
- `la sp, __stack_top` builds the address from the pc with `auipc` and `addi`, so it works wherever the program is linked. For the same reason everything is compiled with `-mcmodel=medany`. The default model, `medlow`, forms addresses with `lui`, which reaches only addresses within 2 GiB of zero, and `0x80000000` lies exactly 2 GiB up, just outside. A `medlow` build of `hello.c` fails to link with "relocation truncated to fit", as [the section on code models](/riscv-assembly-to-executable#medany) showed.
- Clear `.bss` with `sd zero, 0(t0)` from `__bss_start` up to `__bss_end`, moving 8 bytes per step. Compare addresses with an unsigned branch (`bgeu`).
- After `main` returns there is nothing to return to. Store `0x5555` with `sw`, a 32-bit store that matches the device's register, into QEMU's test device at `0x100000`, and QEMU exits with status 0.

> [!SOLUTION] Show solution
>
> 1. Harts other than hart 0 park in a `wfi` loop, which waits for an interrupt that never comes.
> 2. Hart 0 sets sp, then clears `.bss` 8 bytes at a time. The loop tests the bound before the first store, so an empty `.bss` is handled.
> 3. `call main` saves the return address in ra. When `main` returns, the store to the test device ends the simulation.
>
> ```asm title="start.S"
> # Startup code: the first instructions after reset, in M-mode.
>         .section .text.init
>         .globl _start
> _start:
>         csrr t0, mhartid
>         bnez t0, park            # only hart 0 runs the program
>         la   sp, __stack_top     # C needs a stack
>         la   t0, __bss_start     # C expects zeroed globals
>         la   t1, __bss_end
> 1:      bgeu t0, t1, 2f
>         sd   zero, 0(t0)
>         addi t0, t0, 8
>         j    1b
> 2:      call main
>         li   t0, 0x100000        # main returned: power off
>         li   t1, 0x5555          # through QEMU's test device
>         sw   t1, 0(t0)
> park:   wfi
>         j    park
> ```

Build the two files with the bare-metal compiler and the script, then boot the result:

```console id="hello-out"
$ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -mcmodel=medany -ffreestanding -nostdlib -O2 -T hello.ld -o hello.elf start.S hello.c
$ qemu-system-riscv64 -machine virt -bios none -nographic -kernel hello.elf
Hello, RISC-V!
bss is zero
```

The option `-nostdlib` leaves out the C library and its startup file, so `_start` is yours alone, and `-ffreestanding` tells GCC not to assume a hosted C library (so `main` need not return `int`). QEMU's RAM holds zeros when the machine starts, so on QEMU the second line reads `bss is zero` even without the clearing loop. On a board, RAM holds garbage after power-on and whatever the last program left after a reset, and there the loop decides which line you see.

> [!DEEPER] Going deeper: the global pointer, hidden `memset` calls and flash
> The default linker script of the RISC-V toolchain defines a symbol `__global_pointer$`, and when it exists the linker rewrites accesses to globals within 2 KiB of it into single gp-relative instructions. Startup code must then load gp before any C runs, with `la gp, __global_pointer$` inside `.option norelax` so that the linker does not relax that very instruction. The script in this lab defines no `__global_pointer$`, so gp is never used. Second, `-ffreestanding` does not stop GCC from emitting calls to `memset`, `memcpy`, `memmove` and `memcmp`, for instance to zero a large local array, so a bare-metal program that does such things must define those functions itself. Third, on a board that boots from flash the linker script gives `.data` a load address in flash with `AT>`, and the startup code copies it to RAM next to the `.bss` loop. To watch `_start` at work, attach GDB to QEMU through a socket file, which keeps the debugger off the network, as in [the debugging section](/riscv-assembly-to-executable#gdb); sp reads 0 at the first instruction and holds `__stack_top` after the two instructions of `la`.

<Quiz id="q3" />

## Lab 3: one counter, four harts {#lab3}

**Objective.** Start QEMU with `-smp 4` and let each hart add 1 to a shared 64-bit counter $N = 100{,}000$ times. Write three versions: a plain load, add and store; an LR/SC retry loop; and a single `amoadd.d` per increment. The two atomic versions must end at $4 \times 100{,}000 = 400{,}000$. The plain version should come up short, and you should be able to explain why. [The atomics chapter](/riscv-atomics-lr-sc-and-amos#spinlock) ran the same experiment with `.w` counters and a spinlock as a fourth version; here you write the routines yourself, with the `.d` forms.

**Starting point: four harts, one program.** With `-smp 4` all four harts leave the boot ROM and start executing `_start` at the same moment, each with its own registers and all with the same memory. The first thing each hart does is read `mhartid`, which holds 0 to 3, to learn which hart it is. A program in which every hart runs C gives each one a stack of its own, computed from that number. The given program, `counter.S`, needs only one: hart 0 alone calls nested routines and prints. It sits in the box after the solution because it already contains the three routines. To start, copy it and replace the body of each of `add_plain`, `add_lrsc` and `add_amo` with a single `ret`; all three counters then print 0.

The given program keeps the harts in step with a barrier between the versions, so that all harts finish the plain version before any of them starts the LR/SC version. The barrier is a counter, `arrived`, that each hart increases with `amoadd.w.aqrl`; a hart that calls the barrier for the $k$-th time waits until `arrived` reaches $4k$. A single flag that hart 0 sets after its own setup would release the other harts once, at the start; the counting barrier does the same job at every boundary between versions. The `.aqrl` on the increment and the `fence r, rw` after the waiting loop make the counter values each hart wrote before arriving visible to hart 0 after it leaves, as [the aq and rl bits](/riscv-atomics-lr-sc-and-amos#aq-rl) require.

**Your task.** Write `add_plain`, `add_lrsc` and `add_amo`. Each receives the counter's address in a0 and adds 1 to it N times.

**Check.** Hart 0 prints the three counters. The LR/SC and AMO lines must read 400000 on every run; the plain line changes from run to run.

**Hints.**

- `lr.d` loads a doubleword and places a reservation on its address. `sc.d` stores only if the reservation still holds; it writes 0 to its destination register on success and a nonzero value on failure. Branch back to the `lr.d` when it fails.
- Keep only a few plain integer instructions between `lr.d` and `sc.d`. A loop of at most 16 instructions in a row, with no loads, stores, backward branches, fences or system instructions between the LR and the SC, is a [constrained LR/SC loop](/riscv-atomics-lr-sc-and-amos#constrained), and the architecture guarantees progress for such loops: when only harts running constrained loops write to the counter, at least one of them eventually succeeds. A particular hart can still fail repeatedly, because the guarantee covers the harts as a group and gives no fairness to any one of them. An extra memory access in between may cost the reservation every time.
- `amoadd.d rd, rs2, (rs1)` adds rs2 to the doubleword at the address in rs1 as one indivisible step and returns the old value in rd. Nobody needs the old value here, so rd is `zero`.
- None of the three loops needs `.aq` or `.rl`. Ordering matters when a variable guards other data, as a lock or the barrier's `arrived` does. A counter that is only counted needs atomicity and nothing more.

> [!SOLUTION] Show solution
>
> 1. `add_plain` reads, adds and writes back with three ordinary instructions.
> 2. `add_lrsc` does the same between `lr.d` and `sc.d`, and repeats the attempt until the store succeeds; only then does it count down.
> 3. `add_amo` hands the whole read, add and write to one `amoadd.d`, so there is nothing to retry.
>
> ```asm id="counter-loops"
> add_plain:                           # a0 = &counter
>         li   t2, N
> 1:      ld   t0, 0(a0)               # read
>         addi t0, t0, 1               # add
>         sd   t0, 0(a0)               # write: another hart may have
>         addi t2, t2, -1              # written in between
>         bnez t2, 1b
>         ret
>
> add_lrsc:                            # a0 = &counter
>         li   t2, N
> 1:      lr.d t0, (a0)                # read and reserve
>         addi t0, t0, 1
>         sc.d t1, t0, (a0)            # t1 = 0 if the reservation held
>         bnez t1, 1b                  # lost it: read again
>         addi t2, t2, -1
>         bnez t2, 1b
>         ret
>
> add_amo:                             # a0 = &counter
>         li   t2, N
>         li   t1, 1
> 1:      amoadd.d zero, t1, (a0)      # one indivisible read-add-write
>         addi t2, t2, -1
>         bnez t2, 1b
>         ret
> ```

<details><summary>Full program, with the solution</summary>

```asm title="counter.S"
# Lab 3: four harts add 1 to shared counters, 100000 times each,
# with plain loads and stores, with LR/SC, and with amoadd.d.
        .equ UART,  0x10000000
        .equ N,     100000           # increments per hart
        .equ HARTS, 4

        .section .text.init
        .globl _start
_start:
        csrr s0, mhartid             # every hart starts here
        bnez s0, 1f
        la   sp, stack_top           # only hart 0 calls nested routines
1:      li   a0, 1
        call barrier                 # all four harts are running
        la   a0, plain
        call add_plain
        li   a0, 2
        call barrier
        la   a0, lrsc
        call add_lrsc
        li   a0, 3
        call barrier
        la   a0, amo
        call add_amo
        li   a0, 4
        call barrier                 # every hart has finished
        bnez s0, park
        j    report

park:   wfi
        j    park

# barrier(a0 = k): wait until all harts have called barrier k times
barrier:
        la   t0, arrived
        li   t1, 1
        amoadd.w.aqrl zero, t1, (t0) # one more hart has arrived
        li   t2, HARTS
        mul  t2, t2, a0
1:      lw   t1, 0(t0)
        blt  t1, t2, 1b
        fence r, rw                  # later accesses wait for the load
        ret

add_plain:                           # a0 = &counter
        li   t2, N
1:      ld   t0, 0(a0)               # read
        addi t0, t0, 1               # add
        sd   t0, 0(a0)               # write: another hart may have
        addi t2, t2, -1              # written in between
        bnez t2, 1b
        ret

add_lrsc:                            # a0 = &counter
        li   t2, N
1:      lr.d t0, (a0)                # read and reserve
        addi t0, t0, 1
        sc.d t1, t0, (a0)            # t1 = 0 if the reservation held
        bnez t1, 1b                  # lost it: read again
        addi t2, t2, -1
        bnez t2, 1b
        ret

add_amo:                             # a0 = &counter
        li   t2, N
        li   t1, 1
1:      amoadd.d zero, t1, (a0)      # one indivisible read-add-write
        addi t2, t2, -1
        bnez t2, 1b
        ret

# hart 0 prints the three counters, then powers the machine off
report:
        la   a0, m_head
        call puts
        la   a0, m_lrsc
        la   a1, lrsc
        call show
        la   a0, m_amo
        la   a1, amo
        call show
        la   a0, m_plain
        la   a1, plain
        call show
        li   t0, 0x100000
        li   t1, 0x5555
        sw   t1, 0(t0)
        j    park

show:                                # print string a0, then the counter at a1
        addi sp, sp, -16
        sd   ra, 0(sp)
        sd   a1, 8(sp)
        call puts
        ld   a1, 8(sp)
        ld   a0, 0(a1)
        call putdec
        li   a0, '\n'
        call putc
        ld   ra, 0(sp)
        addi sp, sp, 16
        ret

putdec:                              # print a0 in decimal
        la   t0, digits_end
        li   t1, 10
1:      remu t2, a0, t1
        addi t2, t2, '0'
        addi t0, t0, -1
        sb   t2, 0(t0)
        divu a0, a0, t1
        bnez a0, 1b
        mv   a0, t0
        # fall through: print the digits as a string
puts:                                # print the NUL-terminated string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putc:                                # print the byte in a0
        li   t0, UART
        sb   a0, 0(t0)
        ret

        .section .rodata
m_head:  .string "4 harts x 100000 increments, expect 400000\n"
m_lrsc:  .string "lr/sc   : "
m_amo:   .string "amoadd  : "
m_plain: .string "plain   : "

        .data
        .balign 8
plain:   .dword 0
lrsc:    .dword 0
amo:     .dword 0
arrived: .word 0
digits:  .space 24
digits_end: .byte 0

        .bss
        .balign 16
        .space 4096
stack_top:
```

</details>

> [!REALRUN] On a real machine
> Built with the bare-metal compiler and started with `-smp 4`, one run printed the lines below. The two atomic counters always reach 400,000. The plain counter lands somewhere else on every run, far below the target.
>
> ```console id="counter-out"
> $ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -mcmodel=medany -nostdlib -T hello.ld -o counter.elf counter.S
> $ qemu-system-riscv64 -machine virt -bios none -nographic -smp 4 -kernel counter.elf
> 4 harts x 100000 increments, expect 400000
> lr/sc   : 400000
> amoadd  : 400000
> plain   : 119686
> ```

### Why the plain counter loses updates {#lost-updates}

This is the race that [opens the atomics chapter](/riscv-atomics-lr-sc-and-amos#lost-update), now in your own program. An increment with plain instructions is three steps: load the counter into a register, add 1 in the register, store the register back. Nothing stops another hart from storing to the counter between your load and your store, and your store then overwrites its work. Figure 3 shows the smallest case. The counter holds 41. Hart A loads 41, and before it stores, hart B also loads 41. Both add 1 and both store 42. Two increments ran, and the counter grew by one.

![Two lanes, hart A on the left and hart B on the right, with time running down, and the counter's value in memory in a middle column. The counter starts at 41. Hart A loads 41 into t0; hart B loads 41 into t0; hart A adds 1 and stores 42; hart B adds 1 and stores 42. The counter ends at 42 after two increments, so one increment is lost.](figures/lost-update.svg)

*Figure 3. Two plain increments that overlap. Each hart's store overwrites the other's, and one increment disappears.*

One collision can cost far more than one increment. If hart A loads 41 and is delayed while the other harts add 500, its store of 42 throws all 500 away. That is how a plain counter can end far below its target. QEMU normally runs each simulated hart on a host thread of its own, so the four harts really do overlap, and the loss is large.

LR/SC closes the gap by detecting it, as [the section on load-reserved and store-conditional](/riscv-atomics-lr-sc-and-amos#lr-sc) showed. In Figure 4 both harts again read 41, this time with `lr.d`, and each holds a reservation on the counter. Hart B's `sc.d` succeeds and stores 42. That store breaks hart A's reservation, so hart A's `sc.d` writes nothing and reports failure. Hart A goes round again, reads 42 and stores 43. No increment is lost, at the cost of one repeated attempt. An SC may also fail when no other hart wrote anything, for instance after an interrupt or because the implementation dropped the reservation, which is one more reason the retry loop is mandatory.

![Two lanes, hart A and hart B, with time running down and the counter in a middle column. The counter starts at 41. Hart A runs lr.d, reads 41 and reserves the counter; hart B runs lr.d, reads 41 and reserves it too. Hart B's sc.d succeeds and the counter becomes 42; this store cancels hart A's reservation. Hart A's sc.d fails and writes nothing, so it branches back, runs lr.d again, reads 42, and its sc.d succeeds with 43. Both increments count.](figures/lrsc-retry.svg)

*Figure 4. LR/SC under contention. A store by another hart cancels the reservation, the losing SC fails, and the retry reads the new value.*

An AMO needs no retry, because the memory system carries out the read, the add and the write as one operation on the location, and no other access to it can come in between. Under heavy contention that usually makes `amoadd` faster than an LR/SC loop, in which many harts may fail and retry. LR/SC is more general: any read-modify-write that fits between the two instructions works, such as a compare-and-swap or an increment that stops at a limit, while an AMO offers only its fixed set of operations. In C, the builtin `__atomic_fetch_add` compiles to an `amoadd` when the A extension is present, as [the C11 mapping in the atomics chapter](/riscv-atomics-lr-sc-and-amos#c11) shows.

Atomicity and ordering are separate guarantees. Both `sc.d` and `amoadd.d` promise that no other store to the counter slips in between their read and their write. Neither promises anything about other addresses unless you set the aq or rl bit: without them, the hart may make the counter update visible before or after its neighbouring loads and stores. That is enough for this lab, where hart 0 reads the counters only after the barrier, whose own `.aqrl` and fence supply the ordering.

> [!DEEPER] Going deeper: when the counter guards something
> The counter in this lab is only counted, so atomicity is all it needs. A [spinlock](/riscv-atomics-lr-sc-and-amos#spinlock) is different: it guards other data, and the writes made inside the critical section must be visible before the next hart sees the lock free. A typical lock acquires with `amoswap.w.aq` in a loop and releases with a store that has release ordering (`fence rw, w` followed by `sw zero`, or `amoswap.w.rl`). The barrier in this lab uses the same idea in both directions: `.aqrl` on the arrival and a fence after the waiting loop. A kernel booted with `-bios none`, such as the xv6 teaching kernel, starts its harts the same way: every hart runs the same entry code at once, is told apart only by `mhartid`, and computes a stack of its own from that number.

<Quiz id="q4" />

<Quiz id="q5" />

## Lab 4: a trap handler in M-mode {#lab4}

**Objective.** Install an M-mode trap handler and make it handle three events that `main` causes on purpose: an `ecall`, an `ebreak` and an illegal instruction. For each event the handler prints `mcause`. After the `ecall` and the `ebreak` it resumes `main` at the next instruction; after the illegal instruction it stops the machine. The program reuses lab 2's `start.S` and linker script.

**What the hart does on a trap.** As [trap entry and return](/riscv-trap-entry-and-return#entry-stack) describes, a trap taken in M-mode makes the hart do five things at once. It writes the address of the trapping instruction to `mepc`. It writes the cause to `mcause`, with bit 63 set for an interrupt and the code in the low bits. It writes extra information to `mtval`, or 0. It copies MIE to MPIE in `mstatus`, clears MIE, and records the previous privilege mode in MPP. Then it jumps to the address in `mtvec`. `mret` undoes this: the pc becomes `mepc`, MIE gets MPIE back, and the mode becomes MPP. Nothing else is saved. Every general-purpose register still holds the interrupted code's value, and the handler must save each one it might change.

The causes in this lab, with what QEMU leaves in `mtval` ([the cause tables](/riscv-trap-causes#cause-codes) list every code):

| mcause | Event | mtval |
|---|---|---|
| 2 | illegal instruction | the instruction's bits on QEMU (0 is also allowed) |
| 3 | breakpoint, from `ebreak` | the address of the `ebreak` on QEMU (0 is also allowed) |
| 11 | `ecall` from M-mode | 0 |
| $2^{63} + 7$ | machine timer interrupt (next chapter) | 0 |

**Starting point: the trap vector.** The given `trapvec.S` is the code `mtvec` points to. It saves the 16 caller-saved integer registers in a 128-byte frame on the stack, passes `mcause`, `mepc` and `mtval` to a C function, writes the address that the function returns into `mepc`, restores the registers and executes `mret`:

```asm id="trapvec"
        .globl trap_vector
        .balign 4                # mtvec ignores the two low address bits
trap_vector:
        addi sp, sp, -128        # room for the 16 caller-saved registers
        sd   ra, 0(sp)
        sd   t0, 8(sp)
        # then t1, t2, a0-a7 and t3-t5 at 16(sp) to 112(sp)
        sd   t6, 120(sp)
        csrr a0, mcause
        csrr a1, mepc
        csrr a2, mtval
        call handle_trap         # returns the pc to resume at
        csrw mepc, a0
        ld   ra, 0(sp)
        # then t0-t2, a0-a7 and t3-t5 from 8(sp) to 112(sp)
        ld   t6, 120(sp)
        addi sp, sp, 128
        mret                     # pc = mepc, MIE = MPIE, mode = MPP
```

Saving only the caller-saved registers is enough because `handle_trap` is an ordinary C function. The calling convention obliges it to restore s0 to s11 and sp itself, and it may destroy ra, the t registers and the a registers, which the interrupted code may have been using. Under the lp64d ABI the floating-point registers ft0 to ft11 and fa0 to fa7 are caller-saved too. This handler does no floating-point arithmetic, and on QEMU floating point is off in mstatus at reset (FS = 0), so it leaves them alone; a handler that might use floating point would have to save them as well. The handler runs on the interrupted code's stack; with one program in M-mode that is safe. A kernel that takes traps from user mode cannot trust the user's sp and switches to a stack of its own first, which is what [mscratch and sscratch](/riscv-trap-entry-and-return#context-save) are for. The `.balign 4` matters because the two low bits of `mtvec` hold the mode (0 for direct, 1 for vectored). With compressed instructions a label may sit at an address that is only a multiple of 2, and writing such an address would put a reserved value in the mode field. Note that `.balign` takes a byte count, while plain `.align` on RISC-V takes a power of two, so `.align 2` means the same 4 bytes.

![A timeline of the ecall in lab 4, privilege level M throughout. main executes ecall at address mepc. The hardware then sets mcause to 11, mepc to the ecall's address and mtval to 0, copies MIE into MPIE, clears MIE, sets MPP to M and jumps to mtvec. trap_vector lowers sp by 128 bytes and saves 16 integer registers: ra at offset 0, t0 to t2 at 8 to 24, a0 to a7 at 32 to 88, t3 to t6 at 96 to 120. It calls handle_trap with mcause, mepc and mtval, which returns mepc plus 4. trap_vector writes that into mepc, restores the registers, raises sp by 128 and executes mret, and main continues after the ecall.](figures/trap-flow.svg)

*Figure 5. The ecall's round trip. The hardware saves only the pc and a few mstatus bits; the trap vector saves the registers, and the C handler decides where to resume.*

**Your task.** Write `handle_trap(mcause, mepc, mtval)` in C. It returns the address at which `main` should continue. The rest of `trap.c` is given in the full program after the solution: `uart_puts(s)`; `put_num(x, base)`, which prints `x` in base 10 or 16; `halt(why, code)`, which prints `why` and makes QEMU exit with status `code`; and a `main` that points `mtvec` at `trap_vector` and then executes `ecall`, `ebreak` and `csrw cycle, zero`. To start, copy that file and replace the body of `handle_trap` with `halt("trap\n", 1);`.

**Check.** The program prints one line per trap and a line after each resumed trap, and QEMU exits with status 1 after the illegal instruction.

**Hints.**

- Test bit 63 first. An interrupt would be a bug here, because the program never enables one.
- After an `ecall`, `mepc` still points at the `ecall`. Returning `mepc` unchanged executes it again, and the program traps forever. An `ecall` is always 4 bytes long, so `mepc + 4` resumes after it.
- `ebreak` is different. With the C extension, the assembler quietly emits the 2-byte `c.ebreak` for `ebreak`, and adding 4 either lands in the middle of the next instruction (when that one is 4 bytes) or skips a 2-byte instruction completely. Read the first 16 bits at `mepc`: if their two low bits are both 1 the instruction is 4 bytes long, otherwise 2. That rule works for the `ecall` too.
- `main` uses `csrw cycle, zero` as its illegal instruction. `cycle` is a read-only CSR, so a write to it is illegal in every mode. The assembler encodes it as `csrrw zero, cycle, zero`, with the CSR number of `cycle`, `0xc00`, in the top 12 bits and the SYSTEM opcode `0x73` in the low 7 bits; the `unimp` pseudo-instruction produces the same word when compressed instructions are off. QEMU puts those bits into `mtval`. The specification also allows 0, so portable code must not depend on them.
- To stop, store `1 << 16 | 0x3333` into the test device: QEMU exits with status 1.

> [!SOLUTION] Show solution
>
> 1. Compute the length of the instruction at `mepc` once, from its two low bits.
> 2. Stop on an interrupt (bit 63) or on an illegal instruction, printing `mtval` for the latter.
> 3. For an `ecall` or an `ebreak`, return `mepc` plus the length. Any other cause is unexpected, and the handler stops.
>
> ```c id="handle-trap"
> unsigned long handle_trap(unsigned long mcause, unsigned long mepc,
>                           unsigned long mtval)
> {
>     unsigned long len = (*(unsigned short *)mepc & 3) == 3 ? 4 : 2;
>
>     if (mcause >> 63)                       /* bit 63: an interrupt */
>         halt("unexpected interrupt\n", 2);
>     uart_puts("trap: mcause ");
>     put_num(mcause, 10);
>     if (mcause == 2) {                      /* illegal instruction */
>         uart_puts(", illegal instruction ");
>         put_num(mtval, 16);                 /* QEMU: the instruction */
>         halt(", halting\n", 1);
>     }
>     if (mcause == 11)
>         uart_puts(", ecall from M-mode");
>     else if (mcause == 3)
>         uart_puts(mtval == mepc ? ", breakpoint, mtval = mepc" : ", breakpoint");
>     else
>         halt(", not handled\n", 3);
>     uart_puts(", resume at mepc + ");
>     put_num(len, 10);                       /* 2 or 4 bytes */
>     uart_puts("\n");
>     return mepc + len;
> }
> ```

<details><summary>Full program, with the solution: trap.c and trapvec.S</summary>

```c title="trap.c"
/* Lab 4: an M-mode trap handler for ecall, ebreak and an illegal instruction. */
#define UART 0x10000000UL
#define TEST 0x100000UL          /* QEMU's test device: a write powers off */

static volatile unsigned char *const uart = (volatile unsigned char *)UART;

static void uart_puts(const char *s)
{
    while (*s)
        *uart = *s++;            /* QEMU's UART is always ready */
}

static void put_num(unsigned long x, unsigned base)
{
    char buf[24], *p = buf + sizeof buf;

    *--p = 0;
    do
        *--p = "0123456789abcdef"[x % base];
    while ((x /= base) != 0);
    uart_puts(base == 16 ? "0x" : "");
    uart_puts(p);
}

__attribute__((noreturn)) static void halt(const char *why, unsigned code)
{
    uart_puts(why);
    *(volatile unsigned *)TEST = code << 16 | 0x3333;    /* QEMU exits with code */
    for (;;)
        ;
}

extern void trap_vector(void);

unsigned long handle_trap(unsigned long mcause, unsigned long mepc,
                          unsigned long mtval)
{
    unsigned long len = (*(unsigned short *)mepc & 3) == 3 ? 4 : 2;

    if (mcause >> 63)                       /* bit 63: an interrupt */
        halt("unexpected interrupt\n", 2);
    uart_puts("trap: mcause ");
    put_num(mcause, 10);
    if (mcause == 2) {                      /* illegal instruction */
        uart_puts(", illegal instruction ");
        put_num(mtval, 16);                 /* QEMU: the instruction */
        halt(", halting\n", 1);
    }
    if (mcause == 11)
        uart_puts(", ecall from M-mode");
    else if (mcause == 3)
        uart_puts(mtval == mepc ? ", breakpoint, mtval = mepc" : ", breakpoint");
    else
        halt(", not handled\n", 3);
    uart_puts(", resume at mepc + ");
    put_num(len, 10);                       /* 2 or 4 bytes */
    uart_puts("\n");
    return mepc + len;
}

void main(void)
{
    __asm__ volatile("csrw mtvec, %0" : : "r"(trap_vector));
    __asm__ volatile("ecall");
    uart_puts("back in main after ecall\n");
    __asm__ volatile("ebreak");
    uart_puts("back in main after ebreak\n");
    __asm__ volatile("csrw cycle, zero");   /* cycle is read-only */
    uart_puts("not reached\n");
}
```

```asm title="trapvec.S"
# Lab 4: the trap vector. mtvec points here; every trap in M-mode
# arrives with the interrupted pc in mepc and the reason in mcause.
        .section .text
        .globl trap_vector
        .balign 4                # mtvec ignores the two low address bits
trap_vector:
        addi sp, sp, -128        # room for the 16 caller-saved registers
        sd   ra, 0(sp)
        sd   t0, 8(sp)
        # then t1, t2, a0-a7 and t3-t5 at 16(sp) to 112(sp)
        sd   t1, 16(sp)
        sd   t2, 24(sp)
        sd   a0, 32(sp)
        sd   a1, 40(sp)
        sd   a2, 48(sp)
        sd   a3, 56(sp)
        sd   a4, 64(sp)
        sd   a5, 72(sp)
        sd   a6, 80(sp)
        sd   a7, 88(sp)
        sd   t3, 96(sp)
        sd   t4, 104(sp)
        sd   t5, 112(sp)
        sd   t6, 120(sp)
        csrr a0, mcause
        csrr a1, mepc
        csrr a2, mtval
        call handle_trap         # returns the pc to resume at
        csrw mepc, a0
        ld   ra, 0(sp)
        # then t0-t2, a0-a7 and t3-t5 from 8(sp) to 112(sp)
        ld   t0, 8(sp)
        ld   t1, 16(sp)
        ld   t2, 24(sp)
        ld   a0, 32(sp)
        ld   a1, 40(sp)
        ld   a2, 48(sp)
        ld   a3, 56(sp)
        ld   a4, 64(sp)
        ld   a5, 72(sp)
        ld   a6, 80(sp)
        ld   a7, 88(sp)
        ld   t3, 96(sp)
        ld   t4, 104(sp)
        ld   t5, 112(sp)
        ld   t6, 120(sp)
        addi sp, sp, 128
        mret                     # pc = mepc, MIE = MPIE, mode = MPP
```

</details>

> [!REALRUN] On a real machine
> Built from `start.S`, `trapvec.S` and `trap.c` with the same command as lab 2, the program printed these lines, and QEMU exited with status 1. The `ebreak` really was assembled as a 2-byte instruction.
>
> ```console id="trap-out"
> $ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -mcmodel=medany -ffreestanding -nostdlib -O2 -T hello.ld -o trap.elf start.S trapvec.S trap.c
> $ qemu-system-riscv64 -machine virt -bios none -nographic -kernel trap.elf
> trap: mcause 11, ecall from M-mode, resume at mepc + 4
> back in main after ecall
> trap: mcause 3, breakpoint, mtval = mepc, resume at mepc + 2
> back in main after ebreak
> trap: mcause 2, illegal instruction 0xc0001073, halting
> ```

The `asm` statements in `main` declare no clobbered registers, so the compiler assumes that every register keeps its value across the `ecall`. That assumption holds only because the vector and the C handler together restore all of them.

<Quiz id="q6" />

<Quiz id="q7" />

### The timer, the fourth event {#lab4-timer}

A complete M-mode handler also takes the machine timer interrupt, and [Lab 5 in the next chapter](/riscv-bare-metal-labs-2#lab-timer) builds a timer driver around it. Two rules carry over from what you have built. An interrupt arrives with `mcause` equal to $2^{63} + 7$, and `mepc` then holds the address of an instruction that has not yet run, so the handler resumes at `mepc` unchanged. And the timer interrupt stays pending for as long as `mtime` is at least `mtimecmp`, so the handler must move hart 0's `mtimecmp`, at `0x2004000` on the virt machine (the CLINT base plus `0x4000`), forward before `mret`; otherwise the interrupt fires again the moment MIE comes back on. [The timer chapter](/riscv-timers-clint-and-sstc#compare) explains both registers.

**Problem.** The trap vector saves 16 registers and lets the C compiler preserve the rest. Suppose the handler should, on some traps, return to a different program than the one that trapped, the way a kernel switches between programs on a timer interrupt. What must the vector save then, and where?

> [!SOLUTION] Show solution
>
> 1. The callee-saved registers are no longer safe. The C handler restores s0 to s11 before it returns, but it returns to the trap vector, which would then resume a different program. That program needs its own s registers back, and the trapped program's values must be kept for later.
> 2. So the vector must save all 31 general-purpose registers (x0 is always zero), together with `mepc` and the MPP and MPIE bits of `mstatus`, which the next trap would overwrite.
> 3. The save area can no longer live on the interrupted program's stack, which belongs to that program. Each program needs a save area of its own that the handler can find without trusting any register. A kernel keeps one per process and finds it through `mscratch` (or `sscratch` in S-mode), which it swaps with a register on entry, as [the section on saving registers](/riscv-trap-entry-and-return#context-save) shows.

The closing exercise of [the next chapter](/riscv-bare-metal-labs-2#two-tasks) builds exactly this in S-mode, with a frame per task found through `sscratch`.

<Quiz id="q8" />
