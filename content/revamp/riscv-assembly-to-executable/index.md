---
title: "From Assembly to Executable: Directives, Linker Scripts, Bare-Metal Startup and GDB"
slug: "riscv-assembly-to-executable"
date: "2026-12-22"
updated: "2026-12-22"
description: "How the assembler and the linker turn RISC-V source into a program that runs on a bare board: directives and sections, relocations and the auipc pair, code models, a linker script for QEMU's virt board, startup code for C, and a first look with GDB."
tags: [risc-v, assembly, linker-script, elf, qemu, bare-metal, gdb]
series: "riscv"
series_order: 6
teaches: [riscv-assembler-directives, riscv-relocations-and-la, medany-auipc, riscv-linker-scripts, qemu-virt-memory-map, bare-metal-hello, sifive-test-poweroff, gdb-with-qemu-riscv]
mentions: [elf-format, loaders-linkers, ldd-nm-objdump, gdb-break-run, lui-auipc]
prerequisites: [riscv-loads-stores-and-memory-ordering, riscv-toolchain-and-qemu-setup]
merged_from: []
---

The bare-metal program at the end of [the setup chapter](/riscv-toolchain-and-qemu-setup#system-mode) printed a line and switched the board off, and it left several questions open. Its source says `la t1, msg`, yet no RISC-V instruction can hold a 64-bit address. The option `-Ttext=0x80000000` placed the code, but nothing placed data or a stack. The addresses of the serial port and of the device that powers the board off appeared without explanation. This chapter answers these questions by following programs from the source file to the running machine. It covers the assembler's directives, the relocations through which the assembler and the linker build addresses together, the code model that bare-metal C needs, a linker script for QEMU's `virt` board, the board's memory map, the startup code that lets a C function run with no operating system, and GDB attached to the board before its first instruction.

**Prerequisites:** [the setup chapter](/riscv-toolchain-and-qemu-setup) for the two cross toolchains and `qemu-system-riscv64`; [loads and stores](/riscv-loads-stores-and-memory-ordering) for `lbu`, `ld`, `sd` and `sw`; `lui` and `auipc` from [the chapter on integer instructions](/riscv-registers-and-integer-instructions#lui-auipc); `jal`, `jalr` and the stack from [the chapter on calls](/riscv-branches-jumps-and-calling-convention#jal-jalr). [Object files and ELF](/system-calls#elf) and [the linker](/system-calls#linkers-loaders) are background.

## From source to ELF: preprocessor, assembler, linker {#pipeline}

`riscv64-unknown-elf-gcc` is a driver: it compiles nothing itself but runs other programs in turn, as Figure 1 shows.

1. A file whose name ends in `.S`, with a capital S, first passes through the C preprocessor, so it may use `#define` and `#include`. A file ending in a small `.s` goes straight to the assembler. A `.c` file is first compiled into assembly.
2. The assembler, `as`, turns assembly into an **object file** (`.o`). An object file is an ELF file that holds machine code and data in named sections, a symbol table of the labels it defines and uses, and **relocation records**, notes of the form "this instruction needs the address of `table`; fill it in once that address is known".
3. The linker, `ld`, combines the object files, decides the final address of every section, and patches every relocation. The result is an executable ELF file whose program headers tell a loader which bytes to copy to which addresses.

The option `-c` stops after the assembler, `-v` prints each command the driver runs, and `-save-temps` keeps the intermediate files.

![Top to bottom: start.S passes through the preprocessor cpp and then the assembler as into start.o; hello.c passes through the compiler cc1 and then as into hello.o. Each object file is drawn as a stack of sections, .text, .rodata, .data and .bss, plus a symbol table and relocations, all at address 0. Both feed the linker ld, which also reads the linker script hello.ld. Its output hello.elf holds the sections at their final addresses from 0x80000000, grouped into two loadable segments. QEMU's -kernel option copies the segments into the board's RAM.](figures/pipeline.svg)

*Figure 1. From source files to a running program. Addresses are decided only at the linker.*

## Assembler directives {#directives}

Lines whose first word starts with a dot are **directives**, commands to the assembler itself. They produce no instruction of their own. They choose the section that the following bytes go into, emit data, align, name constants and change how the assembler works. The common ones:

| Directive | Effect |
|---|---|
| `.text`, `.data`, `.bss`, `.section .rodata` | continue in that section |
| `.globl sym` | make the symbol `sym` visible to the linker and other files |
| `.equ name, value` | give a constant a name; takes no space |
| `.byte`, `.half`, `.word`, `.dword` | emit each value in 1, 2, 4 or 8 bytes, little-endian |
| `.ascii "s"`, `.string "s"` | emit the characters; `.string` (also `.asciz`) adds a zero byte |
| `.space n`, `.zero n` | emit n zero bytes |
| `.align n` | pad to the next multiple of $2^n$ bytes; `.balign b` pads to a multiple of b bytes |
| `.option norvc`, `.option rvc` | stop, or resume, using 2-byte compressed instructions |
| `.option push`, `.option pop` | save, and later restore, all `.option` settings |
| `.option norelax` | do not let the linker shorten the code that follows |

The four usual sections hold different kinds of contents. `.text` holds code, `.rodata` constants, `.data` writable variables with initial values, and `.bss` variables that start out zero. The file stores only the size of `.bss`, since its contents are known; whoever starts the program must fill that memory with zeros. Under Linux the kernel does it, and on a bare board the startup code must, as [a later section](#startup) shows.

A label such as `table:` names the current address in the current section. A label that is a plain number, such as `1:`, may be defined many times, and `1b` and `1f` refer to the nearest `1:` backwards or forwards, as in the functions of [the branches chapter](/riscv-branches-jumps-and-calling-convention#compare-and-branch). Labels that start with `.L` are private to the assembler and do not appear in the symbol list that `nm` prints. The program below puts one item of each kind into its sections, then exits with a value read from them. The first four lines of `_start` set the register `gp`, for a reason that [the relocations section](#relocations) explains.

```asm id="layout.S"
# layout.S: one item of each kind of data, then exit with a value read from it
        .equ    SYS_EXIT, 93            # a name for a number; takes no space
        .section .rodata
msg:    .string "rv"                    # 'r', 'v' and a zero byte
        .section .data
count:  .byte   3                       # one byte at offset 0
        .align  3                       # pad to a multiple of 2^3 = 8
table:  .dword  10, 20, 30              # three 8-byte values
        .section .bss
        .align  3
total:  .space  8                       # 8 zero bytes, not stored in the file
        .section .text
        .globl  _start
_start: .option push
        .option norelax                 # this one pair must stay as written
        la      gp, __global_pointer$   # set gp, as C startup code does
        .option pop
        la      t0, table               # t0 = address of table
        ld      t1, 16(t0)              # t1 = table[2] = 30
        lbu     t2, -8(t0)              # t2 = count = 3, 8 bytes before table
        add     a0, t1, t2              # a0 = 33
        li      a7, SYS_EXIT
        ecall                           # exit with status a0 = 33
```

The program reserves `total` but does not use it. A store to it would be written `sd a0, total, t3`: a store to a symbol needs a scratch register, here `t3`, in which the assembler builds the address of `total`. The compiled code in [the loads chapter](/riscv-loads-stores-and-memory-ordering#patterns) used the same form. Assemble the program, look at the sizes of the sections and at the symbols, then link and run it in user mode:

```console id="layout-out"
$ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -c layout.S
$ riscv64-unknown-elf-size -A layout.o
layout.o  :
section             size   addr
.text                 36      0
.data                 32      0
.bss                   8      0
.rodata                3      0
.riscv.attributes    114      0
Total                193


$ riscv64-unknown-elf-nm layout.o
0000000000000000 d count
                 U __global_pointer$
0000000000000000 r msg
0000000000000000 T _start
000000000000005d a SYS_EXIT
0000000000000008 d table
0000000000000000 b total
$ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -nostdlib -o layout layout.S
$ riscv64-unknown-elf-nm layout | grep -w _start
00000000000100e8 T _start
$ qemu-riscv64 ./layout
$ echo $?
33
```

Every section starts at address 0, because nothing has been placed yet. `.text` holds nine instructions of 4 bytes each. `.data` is 32 bytes: `count` takes 1 byte, `.align 3` adds 7 bytes of padding, and `table` takes $3 \times 8 = 24$. The symbol list confirms the padding, since `table` sits at offset 8. On RISC-V, `.align 3` therefore means $2^3 = 8$ bytes; some other architectures read the same directive as a byte count, which is why portable code uses `.balign` or `.p2align`. `.rodata` holds the 3 bytes of `"rv"`, `.bss` is 8 bytes long, and `.riscv.attributes` records the `-march` string, from which the linker works out what the combined program requires.

The letter after each address in the `nm` output gives the section, in capitals for global symbols: `T` for `_start` in `.text`, which `.globl` exported, and `d`, `r`, `b` for local symbols in `.data`, `.rodata` and `.bss`. `SYS_EXIT` is marked `a` for absolute: it is the number 93, which is 0x5d, and no address at all. `U` marks `__global_pointer$` as undefined, a symbol that this file uses and another file or the linker must define. After linking, `_start` has a real address, chosen by the linker's built-in script, and the program exits with $30 + 3 = 33$.

**Compressed instructions.** With `-march=rv64gc` the assembler writes a 2-byte compressed instruction wherever one has the same effect. None of the instructions in `layout.S` has such a form: `auipc`, `lbu` and `ecall` have no 2-byte version, and the others use registers or immediates outside the small ranges that compressed instructions encode. The startup code later in this chapter has several, among them `addi t0, t0, 8` and both `j` instructions. `.option norvc` stops this, so that every instruction after it takes 4 bytes. Code needs that when its layout is fixed in advance, for example a table of jump instructions that hardware enters at 4-byte steps. Wrapping such code in `.option push` and `.option pop` limits the change to that code. [The chapter on compressed instructions](/riscv-compressed-instructions#formats) explains the 2-byte formats.

<Quiz id="q1" />

<Quiz id="q2" />

## Relocations: how `la` and `call` reach their targets {#relocations}

When the assembler reads `la t0, table`, it cannot know where the linker will put `table`. It emits the instructions with zeros where the address parts go, and a relocation record for each part. `objdump -dr` prints both:

```console id="reloc-out"
$ riscv64-unknown-elf-objdump -dr layout.o
layout.o:     file format elf64-littleriscv


Disassembly of section .text:

0000000000000000 <_start>:
   0:	00000197          	auipc	gp,0x0
			0: R_RISCV_PCREL_HI20	__global_pointer$
   4:	00018193          	mv	gp,gp
			4: R_RISCV_PCREL_LO12_I	.L0 
   8:	00000297          	auipc	t0,0x0
			8: R_RISCV_PCREL_HI20	table
			8: R_RISCV_RELAX	*ABS*
   c:	00028293          	mv	t0,t0
			c: R_RISCV_PCREL_LO12_I	.L0 
			c: R_RISCV_RELAX	*ABS*
  10:	0102b303          	ld	t1,16(t0) # 18 <_start+0x18>
  14:	ff82c383          	lbu	t2,-8(t0)
  18:	00730533          	add	a0,t1,t2
  1c:	05d00893          	li	a7,93
  20:	00000073          	ecall
```

`la gp, __global_pointer$` and `la t0, table` each became two instructions. [`auipc t0, hi`](/riscv-registers-and-integer-instructions#lui-auipc) adds `hi` shifted left by 12 bits to the address of the `auipc` itself, and the following `addi`, printed here as `mv` because its immediate is still 0, adds a signed 12-bit `lo`. The record `R_RISCV_PCREL_HI20 table` asks the linker to fill the 20-bit field of the `auipc` with the upper part of the distance from this `auipc` to `table`. The record `R_RISCV_PCREL_LO12_I` on the `addi` asks for the lower part, placed in an I-type immediate. It names `.L0`, a label that the assembler put on the `auipc`, instead of `table`. The low part must belong to the same distance, which was measured from the `auipc`, so the linker follows `.L0` to the `auipc` and its high relocation to compute it. `ld` and `lbu` need no relocation: their offsets from `t0` were known when the file was assembled.

Other instructions get records of the same family. A store to a symbol uses `R_RISCV_PCREL_LO12_S`, because the [S-type format](/riscv-registers-and-integer-instructions#immediates) splits its immediate into two fields. A `call main`, as in the startup code later in this chapter, becomes `auipc ra` followed by `jalr ra`, with a single `R_RISCV_CALL_PLT` record that covers both instructions. An `R_RISCV_RELAX` record gives the linker permission to shorten the pair it sits on, as described below; the pair for `gp` has none, because `.option norelax` was in force when it was assembled.

**Splitting a distance into two parts.** Let $d$ be the distance from the `auipc` to the target. Because `lo` is signed and lies between $-2048$ and $2047$, `hi` has to be rounded to the nearest multiple of 4096 instead of simply cut off, the same rounding that [`li` uses to split a constant](/riscv-registers-and-integer-instructions#lui-auipc):

$$
\begin{aligned}
hi &= \left\lfloor \frac{d + 2048}{4096} \right\rfloor \\
lo &= d - 4096 \cdot hi
\end{aligned}
$$

For an example with friendly numbers, put the `auipc` at 0x10000 and `table` at 0x11A00, so that $d$ = 0x1A00 = 6656 bytes (Figure 2). Cutting off the low 12 bits would give $hi = 1$ and $lo = 2560$, which does not fit in 12 signed bits. The formula gives $hi = \lfloor 8704 / 4096 \rfloor = 2$ and $lo = 6656 - 8192 = -1536$. The `auipc` computes $\text{0x10000} + 2 \times 4096 = \text{0x12000}$, and the `addi` steps back 1536 bytes to 0x11A00, the address of `table`. Since `hi` is a signed 20-bit number, the pair reaches targets from $2^{31} + 2048$ bytes below the `auipc` to $2^{31} - 2049$ bytes above it, about 2 GiB in each direction.

![A number line of addresses. The auipc sits at 0x10000; a first arrow of hi = 2, that is 2 × 4096 bytes, leads up to 0x12000; a second arrow, lo = −1536, leads back down to the target at 0x11A00, which is 0x1A00 = 6656 bytes above the auipc. Below, the distance 6656 is written as 2 × 4096 − 1536, with a note that the naive split 1 × 4096 + 2560 fails because 2560 is larger than 2047.](figures/auipc-split.svg)

*Figure 2. The two parts of a PC-relative address. Rounding `hi` up keeps `lo` inside the signed 12-bit range.*

**Linker relaxation.** Once every address is known, the linker may replace a pair marked `R_RISCV_RELAX` by a shorter sequence. A `call` whose target lies within about 1 MiB becomes a single `jal`, [the reach of `jal`'s 20-bit offset](/riscv-branches-jumps-and-calling-convention#branch-range), which saves 4 bytes. When the link defines the symbol `__global_pointer$`, the linker also assumes that [`gp`](/riscv-registers-and-integer-instructions#abi-names) holds its address, and an `la` or a load of a variable within 2 KiB of it becomes one instruction relative to `gp`. Each change shifts everything after it, and the linker adjusts the other offsets to match. A disassembly therefore need not match the source instruction for instruction, as [the disassembly later in this chapter](#objdump) shows. `.option norelax` or the compiler flag `-mno-relax` turns relaxation off.

This explains the first lines of `layout.S`. The linker's built-in script defines `__global_pointer$` next to the program's data, so in the linked `layout` the pair for `la t0, table` has become a single `addi t0, gp, ...`. That instruction is only correct if something has set `gp`. In a C program the startup code of the C library does, and `layout.S` has to do it itself. The `la gp` pair must not be relaxed, since the linker would compute `gp` from `gp`, so it sits between `.option push`, `.option norelax` and `.option pop`. Without those four lines `gp` is still 0 when the relaxed `addi` runs, and the program dies of a segmentation fault, exit status 139 in the shell.

<Quiz id="q3" />

<Quiz id="q4" />

## Code models: why code at 0x80000000 needs medany {#medany}

In code that is not position-independent, as here, the assembler expands `la` into an `auipc` pair whatever the code model. The C compiler has a choice, and GCC's `-mcmodel` option states what it may assume about where the program will sit.

- **medlow** builds addresses with `lui` and an `addi` or a load. [`lui`](/riscv-registers-and-integer-instructions#lui-auipc) places a 20-bit immediate in bits 31:12 and sign-extends the result to 64 bits, so these absolute addresses run from $-2^{31} - 2048$ to $2^{31} - 2049$: the lowest 2 GiB and the highest 2 GiB of the 64-bit address space. It is the default of `riscv64-unknown-elf-gcc`.
- **medany** builds every address with an `auipc` pair, so a symbol may lie anywhere within about 2 GiB of the code that uses it, wherever that code is.

RAM on QEMU's `virt` board starts at 0x80000000, which is $2^{31}$, just above the top of the medlow range (Figure 3). `lui` cannot produce it, since an immediate of 0x80000 becomes the negative number $-2^{31}$ after sign extension. A C file compiled with medlow therefore cannot refer to a global variable or a string in this RAM, and the linker refuses the result. Bare-metal programs on this board, and kernels that run at high addresses, are compiled with `-mcmodel=medany`. The two models cost the same here, two instructions for each address.

![A horizontal line of 64-bit addresses with 0 in the middle; the highest 2 GiB wrap round to the left as negative values. The medlow window covers −2 GiB − 2048 up to 2 GiB − 2049 around address 0. At 2 GiB, 0x80000000, a box marks the program in RAM, just to the right of the medlow window. The medany window is drawn around the program: about 2 GiB on each side of the code.](figures/code-models.svg)

*Figure 3. The two code models. medlow reaches fixed addresses around 0; medany reaches whatever lies near the code.*

> [!REALRUN] On a real machine
> The hello program of [the startup section](#startup), built with `-mcmodel=medlow`, fails at the link step with Ubuntu's bare-metal GCC:
>
> ```console id="medlow-out"
> $ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -mcmodel=medlow -ffreestanding -nostdlib -O2 -T hello.ld -o hello.elf start.S hello.c
> /tmp/ccTEMP.o: in function `main':
> hello.c:(.text.startup+0x0): relocation truncated to fit: R_RISCV_HI20 against `.LANCHOR0'
> collect2: error: ld returned 1 exit status
> $ echo $?
> 1
> ```
>
> `R_RISCV_HI20` is the relocation for the `lui` of a medlow address, and `.LANCHOR0` is a label that GCC puts at the start of the file's variables. "Truncated to fit" means that the value does not fit in the instruction's 20-bit field. Leaving out `-mcmodel` gives the same error, because medlow is this compiler's default. The `la` instructions of `start.S` link without complaint, since assembly `la` uses `auipc` either way.

<Quiz id="q5" />

## A linker script for the virt board {#linker-script}

The `layout` program above linked without any instructions from us, and the linker's built-in script put its code at a low address that suits programs an operating system loads. With `-bios none`, the `virt` board's boot ROM sends every hart to 0x80000000, the first byte of RAM, so a bare-metal program brings its own **linker script** and hands it to the linker with `-T`:

```ld id="hello.ld"
/* hello.ld: where each part of the program goes on QEMU's virt board */
OUTPUT_ARCH(riscv)
ENTRY(_start)
PHDRS
{
    code PT_LOAD;                       /* loaded, read and execute */
    data PT_LOAD;                       /* loaded, read and write */
}
SECTIONS
{
    . = 0x80000000;                     /* the first byte of RAM */
    .text   : { *(.text.init) *(.text .text.*) } :code
    .rodata : { *(.rodata .rodata.*) *(.srodata .srodata.*) } :code
    .data   : { *(.data .data.*) *(.sdata .sdata.*) } :data
    .bss    : {
        . = ALIGN(8);
        _bss_start = .;
        *(.sbss .sbss.*) *(.bss .bss.*) *(COMMON)
        . = ALIGN(8);
        _bss_end = .;
    } :data
    . = ALIGN(16) + 4096;               /* 4 KiB of stack below this */
    _stack_top = .;
}
```

`ENTRY(_start)` writes the entry point into the ELF header, where debuggers and loaders look for it. QEMU started with `-bios none` ignores it and jumps to 0x80000000, so the script must also put `_start` first.

`SECTIONS` does the placing. The dot is the **location counter**, the address that the next byte will get, and `. = 0x80000000` sets it to the first byte of RAM. Each line such as `.text : { ... }` creates an output section from the input sections that its patterns match, in the order the patterns are written. `*(.text.init)` comes first, and the startup code puts `_start` in a section of that name, so `_start` lands exactly at 0x80000000, the address where the harts arrive. The `.s` names (`.srodata`, `.sdata`, `.sbss`) are where RISC-V compilers put small variables, 8 bytes or less by default; a script that forgets them leaves those variables in sections that the linker places by its own rules, possibly outside the range that the startup code clears.

A symbol assignment such as `_bss_start = .` defines a symbol with an address and no storage. The startup code uses `_bss_start` and `_bss_end` to find the memory to clear, and `_stack_top` as its initial stack pointer: `. = ALIGN(16) + 4096` rounds the counter up to a multiple of 16, the stack alignment that [the calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention) requires, and leaves 4 KiB for the stack to grow down into. C code can use such symbols too, declared as arrays (`extern char _bss_start[];`), so that the name stands for the address.

`PHDRS` declares the program headers, the **segments** that a loader copies into memory, and `:code` and `:data` assign each output section to one. Code and constants form a read-and-execute segment; variables form a read-and-write one. Without `PHDRS` this linker puts everything into one segment, and recent versions warn that it is writable and executable at once. QEMU's `-kernel` option reads these program headers and copies every loadable segment to its address before the hart starts. Figure 4 shows the resulting image.

![A memory column growing upwards from 0x80000000; at the bottom, .text, starting with _start from .text.init, then main; above it .rodata with greeting; these two form the code segment, read and execute. Then .data with expected and .bss from _bss_start to _bss_end holding sent; these two form the data segment, read and write. Above the image, after alignment to 16 bytes, 4 KiB of stack; its top is _stack_top, and an arrow shows the stack growing down from there.](figures/image-layout.svg)

*Figure 4. The program image that `hello.ld` lays out, and the stack above it.*

A linker script may also describe the board's memory in a `MEMORY` block, giving a region called `RAM` its permissions `(rwx)`, its start `ORIGIN = 0x80000000` and its size `LENGTH = 128M`, and then send each output section there with `> RAM`. The linker then also checks that the program fits into the 128 MiB.

> [!DEEPER] Going deeper
> **Load address and run address.** Every output section has two addresses: the address where it runs (the VMA) and the address where the loader puts its bytes (the LMA). In `hello.ld` they are the same, because QEMU copies the whole image into RAM. A board that starts from flash memory keeps its program there, and `.data` must then live in flash but run in RAM. A script expresses that with `> RAM AT> FLASH`, defines symbols for both copies, and the startup code copies `.data` from flash to RAM before it clears `.bss`. Interviewers like to ask exactly this: why the startup code of a microcontroller has a copy loop as well as a zero loop.
>
> **A global pointer of your own.** `hello.ld` defines no `__global_pointer$`, so the linker never relaxes anything to `gp` and `start.S` need not set it. A script that wants the shorter accesses defines it, usually 0x800 bytes past the start of the small-data sections so that the signed 12-bit offsets from `gp` cover 4 KiB of small variables, and the startup code then loads `gp` under `.option norelax`, as `layout.S` does. The xv6 teaching kernel takes the first route: its linker script defines no global pointer and its entry code never sets `gp`.

## QEMU's virt board: memory map and reset {#virt-map}

The `virt` board puts its devices at fixed physical addresses. The table and Figure 5 show the ones this series uses; the board has more, among them a real-time clock at 0x101000, flash at 0x20000000 and PCIe windows from 0x30000000 up to RAM. Eight virtio slots for virtual disks and network cards follow UART0, one 4 KiB page each, and are left out of the table. A program reaches a device by loading from and storing to its addresses, which is called memory-mapped I/O.

| Base address | Device | Used for |
|---|---|---|
| 0x1000 | boot ROM | the first instructions after reset |
| 0x100000 | test device (`sifive_test`) | powering the board off |
| 0x2000000 | CLINT | timer and software interrupts ([timers chapter](/riscv-timers-clint-and-sstc#clint)) |
| 0xc000000 | PLIC | interrupts from devices ([PLIC chapter](/riscv-plic#register-map)) |
| 0x10000000 | UART0, a 16550 | the serial console |
| 0x80000000 | RAM, 128 MiB by default | the program |

![A memory map drawn as a column with addresses growing upwards; box heights do not follow the sizes of the regions. From the bottom: boot ROM at 0x1000, test device at 0x100000, CLINT at 0x2000000, PLIC at 0xc000000, UART0 at 0x10000000 with the virtio slots just above it, then other devices such as flash and PCIe, not used here, then RAM from 0x80000000, 128 MiB by default, where -kernel loads hello.elf.](figures/virt-map.svg)

*Figure 5. The physical memory map of QEMU's `virt` board. The devices this series uses sit below RAM.*

**Reset.** As [the setup chapter](/riscv-toolchain-and-qemu-setup#system-mode) sketched, with `-bios none` every hart starts at 0x1000, in a boot ROM of a few instructions that QEMU writes there. They put the hart's number in `a0`, the address of a device tree, a description of the board, in `a1`, and jump to 0x80000000 with the hart still in M-mode. Before any hart starts, `-kernel` has already copied the program's segments into RAM. All harts take the same path, so a board started with `-smp 2` runs the program twice in parallel unless the program stops the extra harts. The chapter on boot and SBI covers [the boot ROM](/riscv-boot-sbi-and-device-trees#boot-rom), [the device tree](/riscv-boot-sbi-and-device-trees#device-tree) and firmware.

**The UART.** The 16550 serial port has byte-wide registers at small offsets from its base. A store to offset 0, the transmit holding register, sends one character. Offset 5 is the line status register, and its bit 5 (0x20) is set while the port can accept another character. QEMU's UART is always ready, but a real one sends each character over a slow serial line, so a driver waits for that bit before each store. Bit 0 of the same register says that a received character is waiting at offset 0.

**The test device.** A 32-bit store to 0x100000 is a command to QEMU, chosen by the low 16 bits: 0x5555 means pass, and QEMU exits with status 0; 0x3333 means fail, and QEMU exits with the status held in bits 31:16; 0x7777 resets the board; any other value is ignored. To exit with status 3, a program stores $(3 \ll 16) \mathbin{|} \text{0x3333} = \text{0x33333}$.

<Quiz id="q6" />

## Startup code: from reset to main {#startup}

A C function expects things that nothing on a bare board provides: a valid stack pointer, global variables at their initial values, and zeros in every variable without one. The ELF image brings the initial values of `.data`. The rest is the job of a few lines of startup code, which run first:

```asm id="start.S"
# start.S: the first code of ours a hart runs, at 0x80000000 in M-mode
        .section .text.init
        .globl  _start
_start: csrr    t0, mhartid             # this hart's number
        bnez    t0, park                # only hart 0 goes on
        la      sp, _stack_top          # the stack grows down from here
        la      t0, _bss_start          # zero .bss, 8 bytes at a time
        la      t1, _bss_end
1:      bgeu    t0, t1, 2f
        sd      zero, 0(t0)
        addi    t0, t0, 8
        j       1b
2:      call    main                    # main's result comes back in a0
        li      t1, 0x5555              # test device: pass
        beqz    a0, 3f
        slli    a0, a0, 16              # fail: exit code in bits 31:16
        li      t1, 0x3333
        or      t1, t1, a0
3:      li      t0, 0x100000            # the board's test device
        sw      t1, 0(t0)               # QEMU powers off here
park:   wfi                             # other harts sleep
        j       park
```

`csrr` reads a control and status register, here `mhartid`, which holds the hart's number; [the chapter on privilege levels](/riscv-privilege-levels#identity) introduces these registers. Every hart other than hart 0 goes to `park`, where `wfi` lets it sleep. The specification allows `wfi` to return at any time, so it sits in a loop. Hart 0 sets `sp` and clears `.bss` in steps of 8 bytes, which is why the script aligns `_bss_start` and `_bss_end` to 8. The comparison is `bgeu` because addresses are unsigned. QEMU's RAM starts out as zeros, so a missing clear goes unnoticed on QEMU; on a real board after a reset without power loss, the old contents would remain. Then `call main` runs the C code, and its return value in `a0` becomes the exit status through the test device.

The C part prints a line through the UART, with the wait on the line status register:

```c id="hello.c"
/* hello.c: print on the virt board's UART, with no C library */
#define UART0    0x10000000UL           /* base of the 16550 UART */
#define UART_THR 0                      /* transmit holding register */
#define UART_LSR 5                      /* line status register */
#define LSR_THRE 0x20                   /* bit 5: ready for a byte */

static volatile unsigned char *const uart = (volatile unsigned char *)UART0;

const char greeting[] = "Hello from bare metal\n";  /* .rodata */
int expected = sizeof greeting - 1;     /* .sdata: initialised */
int sent;                               /* .sbss: start.S zeroes it */

static void uart_putc(char c)
{
    while ((uart[UART_LSR] & LSR_THRE) == 0)
        ;                               /* wait until the UART is ready */
    uart[UART_THR] = c;
    sent++;
}

int main(void)
{
    for (const char *s = greeting; *s; s++)
        uart_putc(*s);
    return sent == expected ? 0 : 1;    /* 0 means pass */
}
```

`volatile` tells the compiler that every access through `uart` must really happen, in program order, because each one talks to the device: without it the compiler could read the status register once and reuse the value. How the hardware orders device accesses is a separate question, which [the section on device accesses](/riscv-loads-stores-and-memory-ordering#mmio) of the loads chapter answers. `greeting` goes to `.rodata`, `expected` to `.sdata`, with its value 22 stored in the file, and `sent` to `.sbss`, which the startup code clears. Build the two files with the script and run them:

```console id="build-run"
$ riscv64-unknown-elf-gcc -march=rv64gc -mabi=lp64d -mcmodel=medany \
>   -ffreestanding -nostdlib -O2 -T hello.ld -o hello.elf start.S hello.c
$ qemu-system-riscv64 -machine virt -bios none -nographic \
>   -nic none -kernel hello.elf
Hello from bare metal
$ echo $?
0
$ riscv64-unknown-elf-nm -n hello.elf
0000000080000000 T _start
000000008000004c t park
0000000080000052 T main
00000000800000a8 R greeting
00000000800000c0 D expected
00000000800000c8 B _bss_start
00000000800000c8 B sent
00000000800000d0 B _bss_end
00000000800010d0 B _stack_top
```

The options are those of the previous sections plus two. `-ffreestanding` tells GCC that no hosted C library exists, so it assumes nothing about functions such as `printf`. `-nostdlib` links neither the C library nor its startup files, so `start.S` is the whole runtime. GCC may still emit calls to `memcpy`, `memmove`, `memset` and `memcmp`, for example to copy a large structure, and a program that triggers them must define those four functions itself. The symbol list shows the layout of Figure 4 with real addresses: `_start` first at 0x80000000, `_bss_start` and `_bss_end` around `sent`, and `_stack_top` above the image. With `-smp 2` the line still appears once, because hart 1 parks.

<Quiz id="q7" />

## Reading the executable with objdump {#objdump}

The linked file shows what the assembler and the linker made of the source:

```console id="inspect-out"
$ riscv64-unknown-elf-objdump -d hello.elf | head -20
hello.elf:     file format elf64-littleriscv


Disassembly of section .text:

0000000080000000 <_start>:
    80000000:	f14022f3          	csrr	t0,mhartid
    80000004:	04029463          	bnez	t0,8000004c <park>
    80000008:	00001117          	auipc	sp,0x1
    8000000c:	0c810113          	addi	sp,sp,200 # 800010d0 <_stack_top>
    80000010:	00000297          	auipc	t0,0x0
    80000014:	0b828293          	addi	t0,t0,184 # 800000c8 <sent>
    80000018:	00000317          	auipc	t1,0x0
    8000001c:	0b830313          	addi	t1,t1,184 # 800000d0 <_bss_end>
    80000020:	0062f663          	bgeu	t0,t1,8000002c <_start+0x2c>
    80000024:	0002b023          	sd	zero,0(t0)
    80000028:	02a1                	addi	t0,t0,8
    8000002a:	bfdd                	j	80000020 <_start+0x20>
    8000002c:	026000ef          	jal	80000052 <main>
```

The relocations are filled in. `la sp, _stack_top` is now `auipc sp,0x1`, which adds 4096 to its own address, and `addi sp,sp,200`, which lands on the `_stack_top` named in objdump's comment. `la t0, _bss_start` points at `sent`, because both names belong to the same address. `addi t0,t0,8` and `j 1b` are compressed, so the addresses step by 2 there. `call main` became a single `jal`: the linker relaxed the pair, since `main` is close by. A loader for a real board often wants a raw image instead of an ELF file; `riscv64-unknown-elf-objcopy -O binary` writes just the bytes of the loadable sections, and the addresses are then up to whoever loads them.

## Debugging with GDB over a socket file {#gdb}

When a bare-metal program goes wrong, it often prints nothing at all. QEMU contains a GDB server that can stop the emulated hart, single-step it and show its registers and memory, and GDB is the client for it. The setup chapter installed a RISC-V GDB: `gdb-multiarch` on [Debian and Ubuntu](/riscv-toolchain-and-qemu-setup#linux), `riscv64-elf-gdb` from [Homebrew](/riscv-toolchain-and-qemu-setup#macos). The plain `gdb` of a PC usually understands only the PC's own architecture and cannot debug this board.

Rebuild with `-g` added, so that GDB knows the source lines. Then start the board in one terminal with the run command from above plus two options: `-gdb unix:rv.sock,server,nowait` makes QEMU's GDB server listen on a socket file named `rv.sock` in the current directory, and `-S` freezes the hart before its first instruction until GDB lets it go. In a second terminal, in the same directory, start the debugger on the same file, `gdb-multiarch hello.elf`, and connect with `target remote rv.sock`. A socket file can be reached only by programs on the same computer that may open that file, so nothing listens on the network. This series always connects that way. The often-quoted options `-s` and `-gdb tcp::1234` open a TCP port that, depending on the host's firewall, other machines may reach.

| Command | What it does and prints |
|---|---|
| `break _start`, `break *0x80000000` | stop when execution reaches a symbol or an address; prints the address |
| `continue` (`c`) | let the hart run until a breakpoint |
| `stepi` (`si`), `stepi 3` | execute one machine instruction, or three; prints the new position |
| `nexti` (`ni`) | like `stepi`, but runs a whole `call` as one step |
| `info registers a0 sp` | the named registers in hex and decimal; without names, the integer registers and pc (`info all-registers` adds the floating-point registers and CSRs) |
| `print/x $a0` | one register or expression, here in hex |
| `x/6i $pc` | disassemble six instructions from the pc |
| `x/4xg 0x80000000`, `x/s greeting` | memory as four 8-byte hex values, or as a string |
| `display/i $pc` | show the next instruction after every step |
| `detach`, `kill` | let the program run on without GDB, or stop QEMU |

GDB also shows control and status registers by name, as in `print/x $mstatus`, because QEMU reports them to it.

> [!REALRUN] On a real machine
> The commands below ran on Ubuntu with `gdb-multiarch`. They came from a file, so GDB echoes each one after a `+` sign instead of showing its `(gdb)` prompt.
>
> ```text id="gdb-out"
> +target remote rv.sock
> 0x0000000000001000 in ?? ()
> +info registers pc
> pc             0x1000	0x1000
> +x/6i $pc
> => 0x1000:	auipc	t0,0x0
>    0x1004:	addi	a2,t0,40
>    0x1008:	csrr	a0,mhartid
>    0x100c:	ld	a1,32(t0)
>    0x1010:	ld	t0,24(t0)
>    0x1014:	jr	t0
> +break _start
> Breakpoint 1 at 0x80000000: file start.S, line 4.
> +continue
>
> Breakpoint 1, _start () at start.S:4
> 4	_start: csrr    t0, mhartid             # this hart's number
> +info registers a0 a1 sp
> a0             0x0	0
> a1             0x87e00000	2279604224
> sp             0x0	0x0
> +print/x $mstatus
> $1 = 0xa00000000
> +stepi 3
> 0x000000008000000c in _start () at start.S:6
> 6	        la      sp, _stack_top          # the stack grows down from here
> +info registers sp
> sp             0x80001008	0x80001008
> +stepi
> _start () at start.S:7
> 7	        la      t0, _bss_start          # zero .bss, 8 bytes at a time
> +info registers sp
> sp             0x800010d0	0x800010d0
> +break main
> Breakpoint 2 at 0x80000052: file hello.c, line 23.
> +continue
>
> Breakpoint 2, main () at hello.c:24
> 24	        uart_putc(*s);
> +x/s greeting
> 0x800000a8 <greeting>:	"Hello from bare metal\n"
> +print sent
> $2 = 0
> +detach
> [Inferior 1 (process 1) detached]
> ```
>
> The hart waits at 0x1000, and the boot ROM's six instructions are the reset path described earlier: `a0` gets the hart number from `mhartid`, `a1` the device tree's address, loaded from a table after the code, and `jr t0` jumps to RAM. At `_start`, `a0` is 0 for hart 0, `a1` points near the top of the 128 MiB of RAM, and `sp` is still 0. `mstatus` reads 0xa00000000; [the chapter on privilege levels](/riscv-privilege-levels#mstatus) takes its fields apart. Three steps later the hart sits between the two halves of `la sp, _stack_top`: the `auipc` has added 0x1000 to its own address, 0x80000008, and one more step adds the `addi`'s 200 and gives `_stack_top`. In `main`, `sent` is 0 before the first character. After `detach` the program runs on, prints its line in the first terminal and powers the board off, which ends QEMU.

<Quiz id="q8" />

**Try it.** Change `hello.c` into an echo program: wait for bit 0 of the line status register, read the character from offset 0, and send it back with `uart_putc`. Run it with `-nographic`, type a few keys, and quit with Ctrl-A x. Then, under GDB, stop at `uart_putc` and print `c` for each key you type.

[The next chapter](/riscv-multiply-and-divide) returns to user mode and adds the M extension's multiply and divide instructions.
