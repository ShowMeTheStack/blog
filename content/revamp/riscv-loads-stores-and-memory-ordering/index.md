---
title: "Loads, Stores, Alignment and the RISC-V Memory Model"
slug: "riscv-loads-stores-and-memory-ordering"
date: "2026-12-22"
updated: "2026-12-22"
description: "Every RV64I load and store, how narrow loads fill a 64-bit register, little-endian byte order and what happens on a misaligned access. Then the RVWMO memory model, the fence instruction, fence.tso, Ztso and the fences that order device accesses."
tags: [risc-v, rv64i, loads-and-stores, sign-extension, endianness, alignment, memory-model, rvwmo, fence, mmio]
series: "riscv"
series_order: 5
teaches: [riscv-load-store-widths, riscv-misaligned-access, riscv-little-endian, rvwmo-memory-model, riscv-fence-instruction, fence-tso-and-ztso, mmio-fence-io]
mentions: [big-vs-little-endian, mips-base-plus-offset-only, fences-and-acquire-release, store-buffering-litmus-test, sequential-consistency, coherence-vs-consistency]
prerequisites: [riscv-branches-jumps-and-calling-convention, a-primer-on-cache-coherence-protocols]
merged_from: []
---

RISC-V is a load-store architecture: arithmetic works only on registers, and only loads and stores touch memory. This chapter covers all of them in RV64I, the 64-bit base. A load must decide what to put in the upper bits of a 64-bit register when it reads fewer than 8 bytes, the bytes of a value sit in memory in a fixed order, and an address that is not a multiple of the access size may work, run slowly or trap. Once two harts share memory, a further question arises: in what order does one hart see the other's stores? The RISC-V memory model, RVWMO, answers it, and the `fence` instruction lets a program ask for the order it needs, between harts and between a hart and a device.

**Prerequisites:** [Branches, jumps and the calling convention](/riscv-branches-jumps-and-calling-convention) for registers, `sp` and how functions use the stack, and [the primer on cache coherence](/a-primer-on-cache-coherence-protocols) for store buffers, sequential consistency and the store-buffering test.

## Seven loads, four stores, one addressing mode {#widths}

RV64I has seven loads and four stores. They differ in width and, for loads, in how the value is widened to fill the 64-bit destination register.

| Instruction | Bytes | Upper bits | funct3 |
|---|---|---|---|
| `lb` / `lbu` | 1 | bit 7 / zeros | `000` / `100` |
| `lh` / `lhu` | 2 | bit 15 / zeros | `001` / `101` |
| `lw` / `lwu` | 4 | bit 31 / zeros | `010` / `110` |
| `ld` | 8 | none | `011` |
| `sb`, `sh`, `sw`, `sd` | 1, 2, 4, 8 | (stores) | `000`, `001`, `010`, `011` |

The upper bits are filled with copies of the loaded value's top bit or with zeros. The funct3 field has a pattern. Its low two bits give the size as a power of two ($2^0$ to $2^3$ bytes), and its top bit marks the zero-extending loads.

Every load and store computes its address the same way:

$$
\text{address} = x[\text{rs1}] + \operatorname{sext}(\text{imm}_{11:0})
$$

The 12-bit immediate is sign-extended, so the offset runs from $-2048$ to $2047$ bytes around the base register. This is the only data addressing mode, the same [base plus offset that MIPS uses](/addressing-modes#base-plus-offset). There is no register plus register, no scaled index and no autoincrement; the compiler builds those from `add` and `slli`, as [a later section](#patterns) shows.

Loads use the I-type format: `rd`, `rs1` and a contiguous 12-bit immediate. A store has no destination register but needs two sources, the base `rs1` and the data `rs2`. The S-type format keeps `rs1` and `rs2` in the same bit positions as every other format and splits the immediate around them: imm[11:5] goes in bits 31 to 25 and imm[4:0] in bits 11 to 7, where I-type has `rd`, as [the integer chapter's immediate figure](/riscv-registers-and-integer-instructions#immediates) shows. The [six formats](/mips-instruction-set-architecture#riscv-formats) were chosen this way so that the register fields can be read before the instruction is fully decoded.

Three consequences show up in every program. First, there is no store-immediate instruction: to store 42, a program puts 42 in a register first (`li t0, 42`, then `sw t0, 0(sp)`). Second, a store takes the low 1, 2, 4 or 8 bytes of `rs2` and ignores the rest, so `sb` of a register holding 511 writes 255. Third, as [the integer chapter](/riscv-registers-and-integer-instructions#register-file) noted, a load whose destination is `x0` still reads memory; the value is thrown away, but the access happens and can raise an exception.

**Problem.** Encode `sw t2, -8(s0)`. The opcode of every store is `0100011` (0x23), and `sw` has funct3 `010`. Register `t2` is `x7` and `s0` is `x8`.

> [!SOLUTION] Show solution
>
> 1. The 12-bit immediate $-8$ in two's complement is $4096 - 8 = 4088$, which is 0xff8 or `1111 1111 1000` in binary.
> 2. Split it: imm[11:5] is `1111111` (127) and imm[4:0] is `11000` (24).
> 3. Place the fields, from bit 31 down: imm[11:5] = `1111111`, rs2 = 7 (`00111`), rs1 = 8 (`01000`), funct3 = `010`, imm[4:0] = `11000`, opcode = `0100011`.
> 4. Write the 32 bits in that order and group them in fours from the left: `1111 1110 0111 0100 0010 1100 0010 0011`.
> 5. Each group of four bits is one hex digit, so the word is `fe742c23`, the word the disassembler prints for this instruction in [the fence section](#fence).

## Filling the upper bits: sign and zero extension {#extension}

When a load reads fewer than 8 bytes, the remaining upper bits of the 64-bit register must be filled. [Sign extension](/numbers-in-a-computer#extension) copies the top bit of the loaded value into all of them, which keeps a two's-complement number's value. Zero extension fills them with zeros, which keeps an unsigned number's value. `lb`, `lh` and `lw` sign-extend; `lbu`, `lhu` and `lwu` zero-extend.

![A byte at address 1000 holds 0x80, whose top bit is 1. Top row: lb copies that bit into the seven upper bytes, so the register holds ff in every upper byte and 80 in the low byte, which is -128. Bottom row: lbu fills the upper bytes with 00 instead, which gives 128.](figures/extension.svg)

*Figure 1. The same byte loaded two ways. Only the upper seven bytes differ.*

Take the byte 0x80 at address 1000. Its top bit is 1, so `lb` produces `0xffff_ffff_ffff_ff80`, which is $-128$, and `lbu` produces `0x80`, which is 128. A C compiler picks the instruction from the type: `signed char` and `short` give `lb` and `lh`, `unsigned char` and `unsigned short` give `lbu` and `lhu`.

`lw` sign-extends on RV64. A 32-bit word with bit 31 set, such as `0x89ab_cdef`, becomes `0xffff_ffff_89ab_cdef` after `lw` and `0x0000_0000_89ab_cdef` after `lwu`. If code meant the word as the unsigned number 2309737967 and uses it in 64-bit arithmetic, `lw` gives $2309737967 - 2^{32} = -1985229329$ instead. `lwu` exists only on RV64, because on RV32 a word already fills the register and there is nothing to extend. For the same reason there is no `ldu` on RV64.

> [!DEEPER] Going deeper
> When the [LP64 calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention) passes an integer narrower than 64 bits in a register or on the stack, it widens the value to 32 bits according to the sign of its type and then sign-extends it to 64 bits, even for an `unsigned int`. An `unsigned int` argument with bit 31 set therefore arrives with its upper 32 bits all ones, exactly the form `lw` produces, and a callee that converts it to `unsigned long` must clear those bits itself. The W instructions of [the integer chapter](/riscv-registers-and-integer-instructions#word-ops), such as `addw`, produce the same sign-extended form.

<Quiz id="q1" />

## Little-endian byte order {#endianness}

A multi-byte value occupies consecutive addresses, and the machine must fix which byte goes where. [Byte order](/demystifying-instruction-set-architecture#endianness) is either little-endian, least significant byte at the lowest address, or big-endian, most significant byte first. The unprivileged specification leaves the choice to the execution environment but says that RISC-V is byte-address invariant: a byte stored at an address reads back as the same byte with `lb` or `lbu`, whatever the order. In a little-endian system, the configuration Linux and QEMU use, a store writes the least significant register byte at the lowest address and the others in ascending order.

![Eight boxes for addresses 1000 to 1007 holding the bytes ef, cd, ab, 89, 67, 45, 23, 01 after sd stores a doubleword at 1000. Brackets below show what loads at 1000 read: lh reads 1000 to 1001 and gives cdef, lw reads 1000 to 1003 and gives 89abcdef, ld reads all eight bytes. The least significant byte ef is at the lowest address.](figures/endianness.svg)

*Figure 2. `sd` stores `0x0123_4567_89ab_cdef` at address 1000. Every narrower load at 1000 reads the low end of the value.*

Figure 2 shows the doubleword `0x0123_4567_89ab_cdef` stored at 1000. The byte at 1000 is `ef` and the byte at 1007 is `01`. A useful property follows: a narrower load at the same address returns the low part of the value. `lw` at 1000 reads `0x89ab_cdef`, and `lh` reads `0xcdef`. Inside a register there is no byte order at all; bit 0 is always the least significant bit, and the order only matters when bytes cross between registers and memory.

Three more facts complete the picture. Instructions are always stored little-endian, in 16-bit parcels, even on a hart that reads data big-endian. The privileged architecture has optional bits (`mstatus.MBE`, `SBE` and `UBE`) that switch data accesses of a privilege mode to big-endian, and a system that supports only little-endian keeps them at 0. And network protocols use big-endian order, so network code swaps bytes, with shifts and masks in the base ISA or with the `rev8` instruction of the Zbb extension.

The program below checks all of this under QEMU. A macro defines one small C function per load instruction, each a single line of inline assembly, so the program runs exactly the instruction it names. `main` stores the doubleword with `sd`, prints the eight bytes in address order, and then loads the bytes 0x80 and 0xff and the start of the doubleword with every width.

```c id="widths-main"
int main(void)
{
    _Alignas(8) uint8_t mem[8];
    uint64_t x = 0x0123456789abcdefULL;
    __asm__ volatile("sd %0, 0(%1)" : : "r"(x), "r"(mem) : "memory");
    printf("bytes +0..+7:");
    for (int i = 0; i < 8; i++)
        printf(" %02x", mem[i]);
    printf("\n");

    const uint8_t b[2] = {0x80, 0xff};
    show("lb  0x80", lb(&b[0]));
    show("lbu 0x80", lbu(&b[0]));
    show("lb  0xff", lb(&b[1]));
    show("lbu 0xff", lbu(&b[1]));
    show("lh  +0", lh(mem));
    show("lhu +0", lhu(mem));
    show("lw  +0", lw(mem));
    show("lwu +0", lwu(mem));
    show("ld  +0", ld(mem));
    return 0;
}
```

<details><summary>Full program</summary>

```c id="widths-full"
#include <inttypes.h>
#include <stdio.h>

/* one C function per load instruction: v = load(p) */
#define LOADER(op) static int64_t op(const void *p) \
    { int64_t v; __asm__ volatile(#op " %0, 0(%1)" : "=r"(v) : "r"(p) : "memory"); return v; }
LOADER(lb) LOADER(lbu) LOADER(lh) LOADER(lhu) LOADER(lw) LOADER(lwu) LOADER(ld)

static void show(const char *what, int64_t v)
{
    printf("%-12s %016" PRIx64 "  %" PRId64 "\n", what, (uint64_t)v, v);
}

int main(void)
{
    _Alignas(8) uint8_t mem[8];
    uint64_t x = 0x0123456789abcdefULL;
    __asm__ volatile("sd %0, 0(%1)" : : "r"(x), "r"(mem) : "memory");
    printf("bytes +0..+7:");
    for (int i = 0; i < 8; i++)
        printf(" %02x", mem[i]);
    printf("\n");

    const uint8_t b[2] = {0x80, 0xff};
    show("lb  0x80", lb(&b[0]));
    show("lbu 0x80", lbu(&b[0]));
    show("lb  0xff", lb(&b[1]));
    show("lbu 0xff", lbu(&b[1]));
    show("lh  +0", lh(mem));
    show("lhu +0", lhu(mem));
    show("lw  +0", lw(mem));
    show("lwu +0", lwu(mem));
    show("ld  +0", ld(mem));
    return 0;
}
```

</details>

Each line prints the register in hex and as a signed number:

```text id="widths-out"
bytes +0..+7: ef cd ab 89 67 45 23 01
lb  0x80     ffffffffffffff80  -128
lbu 0x80     0000000000000080  128
lb  0xff     ffffffffffffffff  -1
lbu 0xff     00000000000000ff  255
lh  +0       ffffffffffffcdef  -12817
lhu +0       000000000000cdef  52719
lw  +0       ffffffff89abcdef  -1985229329
lwu +0       0000000089abcdef  2309737967
ld  +0       0123456789abcdef  81985529216486895
```

The first line is Figure 2 in text. The byte 0xff is $-1$ to `lb` and 255 to `lbu`. The halfword `0xcdef` and the word `0x89ab_cdef` both have their top bit set, so the signed loads give negative numbers and the unsigned loads give 52719 and 2309737967.

<Quiz id="q2" />

<Quiz id="q3" />

## Addressing patterns in compiled code {#patterns}

One addressing mode is enough because a compiler lays out data so that most accesses are a base register plus a small constant. Locals sit at fixed offsets from `sp`, as in [the prologues of the previous chapter](/riscv-branches-jumps-and-calling-convention#prologue-epilogue), struct fields at fixed offsets from a pointer, and globals at addresses the linker fixes. Here is a struct and a function that touches each kind of data:

```c id="fields-c"
struct rec {
    char tag;
    int count;
    long total;
    short vals[4];
};

static long calls;

long get(struct rec *p, long i)
{
    calls++;
    p->tag = 1;
    return p->total + p->count + p->vals[i];
}
```

On RV64 with the LP64 data model, `tag` is at offset 0, `count` at 4 (after three bytes of padding), `total` at 8, `vals` at 16, and the struct takes 24 bytes. The compiler's code for `get` at optimisation level 2 is:

```text id="fields-asm"
get:
        li      a5,1
        slli    a1,a1,1
        lw      a4,4(a0)
        ld      a3,8(a0)
        sb      a5,0(a0)
        add     a1,a0,a1
        ld      a5,.LANCHOR0
        lh      a0,16(a1)
        add     a4,a4,a3
        addi    a5,a5,1
        add     a0,a4,a0
        sd      a5,.LANCHOR0,a4
        ret
```

Each access is one instruction with the field's offset as its immediate. `p` arrives in `a0` and `i` in `a1`. The `int` field gives `lw a4,4(a0)`, the `long` gives `ld a3,8(a0)`, and the `short` element gives `lh`, a sign-extending halfword load, because `short` is signed. For `vals[i]` the compiler shifts `i` left by 1 (each element is 2 bytes), adds the base, and folds the array's offset 16 into the load's immediate. The constant 1 for `tag` goes into `a5` first, since there is no store-immediate. The global `calls` uses `ld a5,.LANCHOR0` and `sd a5,.LANCHOR0,a4`, which are assembler pseudo-instructions: each becomes an [`auipc`](/riscv-registers-and-integer-instructions#lui-auipc) that forms the high part of the address relative to the program counter, followed by the load or store with the low 12 bits as its offset. The store needs `a4` as a scratch register for the `auipc`. [The next chapter](/riscv-assembly-to-executable#relocations) shows how the assembler and linker fill in those two halves. The instructions are also interleaved: the compiler starts loads early so that their results are ready when the adds need them. Inside a loop over an array, a compiler usually goes one step further: it keeps a pointer to the current element in a register and adds the element size to it on each iteration, so the load itself needs no shift and no add.

When an offset does not fit in 12 bits, as in a stack frame over 2 KiB or a field deep inside a large struct, the compiler first builds the larger offset in a register with `lui` and `addi` and adds it to the base.

## Alignment and misaligned accesses {#alignment}

An access is **naturally aligned** when its address is a multiple of its size: halfwords at even addresses, words at multiples of 4, doublewords at multiples of 8. A word at 1004 is aligned; a word at 1003 is misaligned, since $1003 \bmod 4 = 3$, and its four bytes 1003 to 1006 straddle two aligned words. Compilers align every object they lay out, which is where the three padding bytes in `struct rec` come from.

The unprivileged specification is careful about what happens otherwise. Aligned loads and stores never raise an address-misaligned exception. For misaligned ones the behaviour belongs to the execution environment (the EEI), which has two broad options.

- It may guarantee that misaligned accesses always work. Hardware can do them directly, or the hart can trap invisibly into firmware running in M-mode, which emulates the access byte by byte and returns. The program never sees a trap either way.
- It may give no such guarantee. Then a misaligned access may complete or may raise [an exception](/riscv-trap-causes#cause-codes): an address-misaligned exception (cause 4 for loads, cause 6 for stores) or an access-fault exception (cause 5 or 7). The access fault is meant for accesses that should not be emulated, for example to a device region where a split access would have side effects. The EEI also says whether such a trap can be handled by the program or ends it.

Two warnings hold in every case. A misaligned access that works may be very slow, if firmware emulates it. And it is not guaranteed to be atomic: the specification allows it to be split into smaller accesses, down to single bytes, so another hart can see half of a misaligned store. Naturally aligned loads and stores are always atomic. Load-reserved and store-conditional, the atomic instructions of [the atomics chapter](/riscv-atomics-lr-sc-and-amos#amo), go further and always raise an exception when misaligned. In C, a misaligned pointer dereference is undefined behaviour anyway, and `memcpy` is the portable way to read packed data.

QEMU's virt machine is one allowed implementation. This [bare-metal](/riscv-toolchain-and-qemu-setup#system-mode) program runs in M-mode with a trap handler that records `mcause` and `mtval`, the cause and the faulting address, and then skips the instruction. `buf` starts at a 16-byte boundary and holds the bytes 0x00, 0x11, ..., 0xff, so `buf + 1` is misaligned for every access wider than a byte.

```c id="misalign-main"
int main(void)
{
    uint8_t *p = buf + 1;               /* 1 past a 16-byte boundary */
    uint64_t v = 0;

    __asm__ volatile("ld %0, 0(%1)" : "=r"(v) : "r"(p) : "memory");
    report("ld       buf+1: ", v);
    __asm__ volatile("sw %0, 2(%1)" : : "r"(0xcafef00dUL), "r"(p) : "memory");
    __asm__ volatile("lwu %0, 2(%1)" : "=r"(v) : "r"(p) : "memory");
    report("lwu      buf+3: ", v);
    __asm__ volatile("lr.w %0, (%1)" : "=r"(v) : "r"(p) : "memory");
    report("lr.w     buf+1: ", v);
    return 0;
}
```

<details><summary>Full program</summary>

```c id="misalign-full" title="misalign.c"
/* Misaligned accesses on QEMU's virt machine, M-mode: plain loads and stores, then LR. */
#include <stdint.h>

unsigned long trapinfo[3];              /* mcause, mtval, a saved register (start.S) */
static _Alignas(16) uint8_t buf[16] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff};

static void putch(char c) { *(volatile char *)0x10000000 = c; }
static void puts_(const char *s) { while (*s) putch(*s++); }

static void report(const char *what, uint64_t v)
{
    puts_(what);
    if (trapinfo[0] != 0) {
        puts_("trap, mcause ");
        putch('0' + (char)trapinfo[0]);
        puts_(", mtval buf+");
        putch('0' + (char)(trapinfo[1] - (unsigned long)buf));
        trapinfo[0] = 0;
    } else {
        for (int i = 60; i >= 0; i -= 4)
            putch("0123456789abcdef"[(v >> i) & 15]);
    }
    putch('\n');
}

int main(void)
{
    uint8_t *p = buf + 1;               /* 1 past a 16-byte boundary */
    uint64_t v = 0;

    __asm__ volatile("ld %0, 0(%1)" : "=r"(v) : "r"(p) : "memory");
    report("ld       buf+1: ", v);
    __asm__ volatile("sw %0, 2(%1)" : : "r"(0xcafef00dUL), "r"(p) : "memory");
    __asm__ volatile("lwu %0, 2(%1)" : "=r"(v) : "r"(p) : "memory");
    report("lwu      buf+3: ", v);
    __asm__ volatile("lr.w %0, (%1)" : "=r"(v) : "r"(p) : "memory");
    report("lr.w     buf+1: ", v);
    return 0;
}
```

```asm id="misalign-start" title="start.S"
# Bare-metal start for misalign.c: a stack, a trap handler that records mcause and mtval and skips the
# faulting instruction (4 bytes: the program is built without compressed instructions), then main().
        .section .text.init
        .globl _start
_start: la   sp, _stack_top
        la   t0, handler
        csrw mtvec, t0
        la   t0, trapinfo
        csrw mscratch, t0
        call main
        j    pass

        .align 2
handler:
        csrrw t0, mscratch, t0          # t0 = trapinfo, mscratch = old t0
        sd   t1, 16(t0)
        csrr t1, mcause
        sd   t1, 0(t0)
        csrr t1, mtval
        sd   t1, 8(t0)
        csrr t1, mepc
        addi t1, t1, 4                  # resume after the faulting instruction
        csrw mepc, t1
        ld   t1, 16(t0)
        csrrw t0, mscratch, t0          # t0 restored, mscratch = trapinfo again
        mret

        .include "exit.S"
```

The last line of `start.S` brings in the few lines that power off the virt machine, which [the next chapter](/riscv-assembly-to-executable#virt-map) explains. The section `.text.init` and the symbol `_stack_top` come from a linker script of the kind that [the same chapter](/riscv-assembly-to-executable#linker-script) writes.

</details>

```text id="misalign-out"
ld       buf+1: 8877665544332211
lwu      buf+3: 00000000cafef00d
lr.w     buf+1: trap, mcause 4, mtval buf+1
```

QEMU completes the misaligned `ld`, which reads the bytes 0x11 to 0x88 in little-endian order, and the misaligned `sw` and `lwu`. The same address makes `lr.w` raise a load address-misaligned exception, cause 4, with the address in `mtval`. A real core may trap on the plain accesses too, so code that wants to run everywhere keeps its data aligned. [The trap chapters](/riscv-trap-causes#cause-codes) list every cause code.

**Problem.** A sensor record is a struct with the fields `uint8_t id`, `uint16_t level`, `uint32_t stamp` and `uint64_t value`, laid out in this order with natural alignment. Give each field's offset and the size of the struct.

> [!SOLUTION] Show solution
>
> 1. `id` takes byte 0. The next free offset is 1.
> 2. `level` needs an even offset, so one padding byte goes at 1 and `level` takes 2 and 3.
> 3. `stamp` needs a multiple of 4. The next free offset, 4, already is one, so `stamp` takes 4 to 7.
> 4. `value` needs a multiple of 8, and 8 is free, so it takes 8 to 15.
> 5. The offsets are 0, 2, 4 and 8, and the struct is 16 bytes, a multiple of its largest alignment, 8, so no tail padding is needed. Each field is read with the load that matches its type: `lbu`, `lhu`, `lwu` and `ld`.

<Quiz id="q4" />

## The RISC-V memory model, RVWMO {#rvwmo}

On one hart, memory behaves as expected: each load sees the hart's own latest store to that address. With several harts, a second question arises, which the [cache-coherence primer](/a-primer-on-cache-coherence-protocols#coherence-vs-consistency) separates from coherence: in what order do other harts see one hart's loads and stores to *different* addresses? [Sequential consistency](/a-primer-on-cache-coherence-protocols#sequential-consistency) keeps every hart's program order, and x86's total store order (TSO) keeps all of it except that a load may pass an earlier store, which is what the [store-buffering test](/a-primer-on-cache-coherence-protocols#store-buffering) shows. RISC-V's model is weaker than both. It is called RVWMO, RISC-V Weak Memory Ordering, and the unprivileged specification defines it in a chapter of its own.

RVWMO describes every execution by a **global memory order**, one total order of all the loads and stores of all harts. Each hart's program order constrains it only partly. The part of program order that the global order must respect is called **preserved program order**. A load returns the value of the latest store to its address in the global order, except that a hart also sees its own earlier stores even before other harts do, which is how a store buffer forwards a value to a later load.

For two memory operations of one hart, an earlier $a$ and a later $b$, preserved program order keeps $a$ before $b$ in three kinds of case:

- **Same address.** $b$ is a store to an address that overlaps $a$'s. Two loads of the same byte also stay in order when they return values from different stores, so a hart never sees a location's values go backwards.
- **Dependencies.** $b$'s address is computed from the value $a$ loaded (an address dependency); $b$ is a store whose data came from $a$ (a data dependency); or $b$ is a store that follows a branch depending on $a$ (a control dependency). A branch does not order a later load.
- **Explicit ordering.** A `fence` between them orders them, or they carry the acquire and release bits of the atomic instructions, which [the atomics chapter](/riscv-atomics-lr-sc-and-amos#aq-rl) covers.

Everything else may be reordered. For an earlier and a later access to different addresses, with no dependency and no fence, all four pairs can appear out of order to another hart. The TSO column is the model of x86 and of the Ztso extension below.

| Pair | SC | TSO | RVWMO |
|---|---|---|---|
| load, then load | kept | kept | may reorder |
| load, then store | kept | kept | may reorder |
| store, then store | kept | kept | may reorder |
| store, then load | kept | may reorder | may reorder |

A weak model lets simple in-order cores, out-of-order cores and accelerators all issue memory operations in whatever order suits them, and leaves it to software to say where order matters. In return, code that is correct under RVWMO is correct on every RISC-V core.

These rules have to be applied by reasoning; testing is a poor substitute. QEMU runs the harts of a RISC-V program on the host's processors under the host's own memory model, so it may never show an outcome that RVWMO allows, and a program that passes there proves little. The two litmus tests below are therefore worked out from the rules.

## Message passing and store buffering {#litmus}

**Message passing** is the pattern behind every producer and consumer: one hart writes data and then sets a flag, and the other waits for the flag and then reads the data. Both locations start at 0.

| Hart 0 | Hart 1 |
|---|---|
| `sw` 42 to `data` | `lw r1` from `flag` |
| `sw` 1 to `flag` | `lw r2` from `data` |

Under SC and TSO the outcome r1 = 1, r2 = 0 is impossible: once hart 1 sees the flag, it must see the data. Under RVWMO it is allowed in two ways. Hart 0's two stores go to different addresses, so `flag` may become visible before `data`. Hart 1's two loads also go to different addresses, so the load of `data` may be performed before the load of `flag`. Either reordering alone produces the stale read, so both must be blocked.

![Top, without fences: hart 0 stores data = 42 then flag = 1, hart 1 loads r1 = flag then r2 = data; curved arrows mark that either pair may swap, and the outcome r1 = 1, r2 = 0 is allowed. Bottom, with fences: fence w,w sits between hart 0's stores and fence r,r between hart 1's loads, and the outcome r1 = 1, r2 = 0 is forbidden.](figures/message-passing.svg)

*Figure 3. Message passing. Each side needs its own fence; one fence alone still allows the stale read.*

The fix is a `fence w,w` between hart 0's stores, so the data store is ordered before the flag store, and a `fence r,r` between hart 1's loads, so the flag load is ordered before the data load. A common mistake is to rely on hart 1's spin loop: when hart 1 loops with `beqz` until the flag is 1 and only then loads the data, the branch is a control dependency, and a control dependency does not order a later load. The `fence r,r` is still required. An address dependency, by contrast, does keep order: if hart 1 reads a pointer from `flag` and loads through that pointer, the second load cannot be performed before the first, and hart 1 needs no fence.

**Store buffering** reverses the pattern: each hart stores to its own location and then loads the other's.

| Hart 0 | Hart 1 |
|---|---|
| `sw` 1 to `x` | `sw` 1 to `y` |
| `lw r1` from `y` | `lw r2` from `x` |

The outcome r1 = 0, r2 = 0 is allowed under TSO, as the primer showed with store buffers, and RVWMO allows it too. Here `fence w,w` and `fence r,r` do not help, because the reordering is a store followed by a load. Each hart needs a fence that orders its earlier store before its later load, `fence w,r` at least, and in practice usually the full `fence rw,rw`.

<Quiz id="q5" />

<Quiz id="q6" />

## The fence instruction {#fence}

`fence` orders memory and device accesses as other harts and devices see them. It divides accesses into four kinds: memory reads (R), memory writes (W), device input (I) and device output (O). The predecessor set names kinds before the fence, the successor set names kinds after it, and informally no other hart or device can observe an access of the successor set that follows the fence before an access of the predecessor set that precedes it. `fence w,w` orders earlier stores before later stores and leaves loads free; `fence rw,rw` orders everything before against everything after, a full fence for memory.

![The 32-bit fence encoding in two rows of fields, high bits first. Top row: fm in bits 31 to 28, then eight single-bit fields, PI, PO, PR, PW in bits 27 to 24 (the predecessor set) and SI, SO, SR, SW in bits 23 to 20 (the successor set). Bottom row: rs1 in bits 19 to 15, funct3 in bits 14 to 12, rd in bits 11 to 7, and the opcode MISC-MEM in bits 6 to 0.](figures/fence-encoding.svg)

*Figure 4. The fence encoding. Each set has one bit per kind of access, in the order I, O, R, W.*

Figure 4 shows the encoding. The two 4-bit sets sit in bits 27 to 20, `rs1` and `rd` are zero and reserved for finer fences in the future, and the fm field in bits 31 to 28 selects the fence mode: `0000` for a normal fence, `1000` for `fence.tso`. Assembling and disassembling a few fences shows the sets in the hex words:

```text id="enc-out"
0000000000000000 <.text>:
0:      fe742c23                sw      t2,-8(s0)
4:      00553023                sd      t0,0(a0)
8:      0140000f                fence   w,o
c:      0065a023                sw      t1,0(a1)
10:     0ff0000f                fence
14:     0330000f                fence   rw,rw
18:     0110000f                fence   w,w
1c:     0220000f                fence   r,r
20:     0230000f                fence   r,rw
24:     0310000f                fence   rw,w
28:     8330000f                fence.tso
```

Read the second and third hex digits (bits 27 to 20): they are the predecessor and successor sets, and the first digit is fm. In `fence rw,rw` both are 3 (R and W), in `fence w,w` both are 1, and in `fence r,rw` they are 2 and 3. A bare `fence` sets all eight bits, so it is `fence iorw,iorw`, the strongest fence, written as the hex digits ff. The first word is the store of the encoding problem above.

Two forms appear often enough to have names. `fence r,rw` after a load orders it before everything that follows, which gives the load acquire semantics, and `fence rw,w` before a store orders everything earlier before it, which gives the store release semantics. The primer introduced [acquire and release](/a-primer-on-cache-coherence-protocols#fences) in general, and [the atomics chapter](/riscv-atomics-lr-sc-and-amos#spinlock) builds locks with them.

Unused fm values and set combinations are reserved, and a hart must treat them as a normal `fence`. The specification also allows a simple core to ignore the two sets and run every fence as a full one, which is always correct, only slower. Three things lie outside what `fence` orders. It does not order instruction fetches, so code that writes instructions and then runs them needs `fence.i` (see [the chapter on CSRs and fence.i](/riscv-csrs-fence-i-and-the-extension-landscape#fence-i)). It does not order the page-table reads of address translation, which `sfence.vma` handles in [the paging chapters](/riscv-satp-tlb-and-page-faults#sfence-forms). And it orders a device's view of memory accesses only; a signal such as an interrupt line that a device raises through some other path is outside its reach.

## fence.tso and the Ztso extension {#fence-tso}

`fence.tso` is `fence rw,rw` with fm set to `1000`, the word `8330000f` above. It orders every earlier load before every later load and store, and every earlier store before every later store. The one order it leaves out is store then load, exactly the reordering that TSO allows. Placed between every pair of accesses, it would make RVWMO behave like TSO, and the specification's table of Linux mappings suggests it in front of a release store. A core may ignore the fm field and run `fence.tso` as `fence rw,rw`, which orders more and is therefore also correct.

In the store-buffering test, `fence.tso` on both harts still allows r1 = 0, r2 = 0, because store then load is the one pair it leaves unordered. In message passing it is enough on both sides, since it orders store before store and load before load.

The **Ztso** extension goes further and changes the memory model itself. On a hart with Ztso, every load behaves as if it had acquire ordering, every store as if it had release ordering, and every atomic memory operation as if it had both, which gives total store order (RVTSO). Ztso adds no instructions. It exists so that code written for x86 or SPARC, which assumes TSO, can run without fences, and so that cores that are TSO anyway can say so. A binary that relies on Ztso runs incorrectly on a core without it, so such binaries are marked and a platform without Ztso should refuse them.

> [!DEEPER] Going deeper
> The specification gives the mapping in the other direction, from TSO code to plain RVWMO: every x86 load becomes `l{b|h|w|d}; fence r,rw`, every store becomes `fence rw,w; s{b|h|w|d}`, and a locked read-modify-write becomes an atomic memory operation with both the acquire and release bits. Each load then has acquire semantics and each store release semantics, which together are TSO. Preserved program order has thirteen numbered rules in all: three for overlapping addresses, five for explicit synchronization (fences, the acquire and release bits, and paired load-reserved and store-conditional), three for syntactic dependencies and two for pipeline dependencies, which capture cases such as a load that reads a value from an earlier store whose address depended on a previous load. The explanatory appendix of the unprivileged specification works through each rule with its own litmus test.

<Quiz id="q7" />

## Ordering device accesses {#mmio}

Devices on RISC-V are memory-mapped: a driver reads and writes device registers with ordinary loads and stores to addresses that the platform marks as I/O regions. The fence sets treat those accesses differently. A load from an I/O region is device input (I) and a store is device output (O); only accesses to main memory count as R and W. So `fence w,w` orders memory stores among themselves and says nothing about a store to a device register.

The typical case is a driver that prepares work for a device that reads memory directly (DMA). The driver writes a descriptor into main memory and then writes the device's doorbell register to start it. The device may read the descriptor the moment the doorbell arrives, so the descriptor store must be ordered before the doorbell store, a W before an O:

```asm id="mmio"
        sd   t0, 0(a0)        # a0: a buffer in main memory
        fence w, o
        sw   t1, 0(a1)        # a1: a device register
```

The specification uses this very sequence: once the fence is there, the device's later reads of the buffer must see the store. The reverse direction is the same with the other bits: after a load from a status register says that the device has written a reply into memory (I), the driver needs `fence i,r` before it reads the reply (R). Linux's general barriers follow this scheme: `wmb()` orders device output and memory writes with `fence ow,ow`, `rmb()` orders device input and memory reads with `fence ir,ir`, and `mb()` is `fence iorw,iorw`.

Accesses to the same I/O region are often kept in order without a fence, because the platform can mark a region as strongly ordered, and accesses to overlapping device addresses are always ordered. Fences are needed between main memory and devices, and between device regions that make no such promise. Ordering also stops at the edge of the processor's own interconnect: past a bridge to an external bus such as PCIe, the bus's own rules apply.

<Quiz id="q8" />

**A last exercise.** A hart sends a message to a device and waits for the answer. It writes a 16-byte request into a buffer in main memory and stores 1 to the device's doorbell register. The device reads the request, writes a 16-byte reply into a second buffer, and sets its status register to 1. The hart polls the status register with `lw` until it reads 1, then reads the reply. Where do fences go, and which sets do they need?

> [!SOLUTION] Show solution
>
> 1. The request stores are memory writes (W) and the doorbell store is device output (O). The device may read the request as soon as the doorbell arrives, so a `fence w,o` goes between the last request store and the doorbell store.
> 2. The status load is device input (I) and the reply loads are memory reads (R). Without a fence, the hart could perform a reply load before the status load that saw 1 and read a stale reply, and the polling branch does not order later loads. So a `fence i,r` goes after the loop and before the first reply load.
> 3. `fence w,w` and `fence r,r` would not work, because neither names the device accesses. `fence iorw,iorw` in both places is also correct, only stronger than needed.
