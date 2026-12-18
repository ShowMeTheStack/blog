---
title: "CSRs, fence.i and the Extension Landscape: Zicsr, Zifencei, Counters, Naming and Profiles"
slug: "riscv-csrs-fence-i-and-the-extension-landscape"
date: "2026-12-22"
updated: "2026-12-22"
description: "The six Zicsr instructions and what a CSR number says about access, the WPRI, WLRL and WARL field rules, the cycle, time and instret counters, fence.i for code written at run time, and how RISC-V names extensions, groups them into profiles and lets software discover them."
tags: [riscv, csr, zicsr, zifencei, fence-i, counters, isa-string, profiles, rva23, hwprobe]
series: "riscv"
series_order: 11
teaches: [csr-instructions, csr-address-map, csr-field-specs-warl, zicntr-counters, fence-i, isa-naming-convention, riscv-profiles, extension-discovery]
mentions: [riscv-isa-string-basics, processor-control-registers]
prerequisites: [riscv-compressed-instructions, riscv-floating-point-f-and-d]
merged_from: []
---

Every bare-metal program in this series is compiled with `-march=rv64gc`. The letters stand for RV64I with the extensions M, A, F, D and C of the previous chapters, but the G also contains two extensions that have not had a chapter yet. Zicsr provides the instructions that read and write the control and status registers, through which software controls the processor and reads its state. Zifencei provides one instruction, `fence.i`, which a program needs after it writes instructions into memory and before it runs them.

The second half of the chapter is about extensions in general: how a string such as `rv64imafdc_zicsr_zifencei` is put together, how profiles such as RVA23 fix a set of extensions that software may rely on, and how a program finds out at run time which extensions its processor has.

**Prerequisites:** [compressed instructions](/riscv-compressed-instructions), which completed the C of RV64GC, and [the F and D extensions](/riscv-floating-point-f-and-d#fcsr), whose `fcsr`, `frm` and `fflags` are the first CSRs this chapter uses.

## Control and status registers {#csrs}

Besides its 32 integer registers, each hart has a second, much larger set of registers, the control and status registers or CSRs. They hold the state that controls the processor rather than the data a program computes with. The privilege level a trap returns to, the address of the trap handler, the root of the page table and the floating-point rounding mode all live in CSRs, and so do counters such as the number of clock cycles since reset. The model processor of the architecture series keeps the same kind of state in its [control registers](/arbitration-and-interrupts#control-registers); RISC-V gives such registers an address space of their own.

A CSR is named by a 12-bit number, so that space has $2^{12} = 4096$ addresses. Most of them are unused, and an implementation provides only the CSRs of the extensions it has. No load or store can reach a CSR, and no arithmetic instruction takes one as an operand. Only the CSR instructions name a CSR and read or write it explicitly; other instructions and events change some CSRs as a side effect, as a floating-point instruction does when it sets a flag in `fflags` or a trap does when it records the trap's cause.

Those instructions form their own extension, Zicsr, outside RV64I. A very small core that runs a single program without traps or privilege levels needs no CSRs and can leave their decoding out. Every extension that has CSRs depends on Zicsr: F keeps its rounding mode and exception flags in `fcsr`, so F implies Zicsr.

## The six CSR instructions {#csr-instructions}

Each CSR instruction reads the old value of one CSR into `rd` and writes a new value into the CSR, as one indivisible step. An interrupt therefore cannot arrive between the read and the write, so setting one bit never undoes a change that an interrupt handler made to another bit in the meantime.

| Instruction | `rd` receives | The CSR becomes |
|---|---|---|
| `csrrw rd, csr, rs1` | the old value | the value of `rs1` |
| `csrrs rd, csr, rs1` | the old value | old OR `rs1`: the 1 bits of `rs1` are set |
| `csrrc rd, csr, rs1` | the old value | old AND NOT `rs1`: the 1 bits of `rs1` are cleared |
| `csrrwi`, `csrrsi`, `csrrci` | the old value | the same, with a 5-bit immediate in place of `rs1` |

The immediate forms put an unsigned 5-bit value, `uimm`, in the field where `rs1` would be and zero-extend it to 64 bits, so they can write values from 0 to 31, or set and clear bits 0 to 4. The old value is zero-extended as well, which matters only for CSRs narrower than 64 bits. In the set and clear forms the operand is a mask, and only the writable bits of the CSR change.

All six share the I-type layout under the SYSTEM opcode, with the CSR number in the 12 bits where other I-type instructions keep their immediate (Figure 1). The field `funct3` selects the instruction, and its top bit says whether bits 19:15 name a register or hold the immediate.

![The 32-bit CSR instruction format: csr in bits 31 to 20, rs1 or uimm in bits 19 to 15, funct3 in bits 14 to 12, rd in bits 11 to 7 and the opcode in bits 6 to 0. Below it, csrr a0, cycle as the word c0002573 in hexadecimal: csr 0xc00 for cycle, rs1 00000 for x0, funct3 010 for csrrs, rd 01010 for a0 and opcode 1110011 for SYSTEM. At the bottom, the six funct3 codes: 001 csrrw, 010 csrrs, 011 csrrc, 101 csrrwi, 110 csrrsi, 111 csrrci.](figures/csr-format.svg)

*Figure 1. The CSR instruction format, with `csrr a0, cycle` as an example.*

### When an instruction reads or writes {#read-write-rules}

Reading or writing a CSR can do more than move a value: a write to `satp` switches the page table, and a write to `mstatus` can enable interrupts. The specification therefore says exactly when each instruction counts as a read and when as a write.

- `csrrw` and `csrrwi` with `rd` = `x0` do not read the CSR, so nothing that a read would cause happens.
- `csrrs` and `csrrc` with `rs1` = `x0`, and `csrrsi` and `csrrci` with `uimm` = 0, do not write the CSR. They cause nothing that a write would cause, and they raise no exception on a read-only CSR.
- Every other case both reads and writes.

The rules look at the register number in the instruction, never at the value in the register. `csrrs a0, cycle, t0` with `t0` holding 0 changes no bit, yet it counts as a write, and because `cycle` is read-only it raises an illegal-instruction exception. Likewise `csrrw` with `rs1` = `x0` writes zero.

The standard CSRs have no side effects on reads, though vendors may add CSRs that do. Writes to standard CSRs may have side effects. The two rules let software read a CSR without writing it and write one without reading it, so it never triggers an effect it did not ask for.

### Pseudo-instructions {#csr-pseudos}

The assembler names the common cases. `csrr rd, csr` is `csrrs rd, csr, x0`, a pure read, and `csrw csr, rs` is `csrrw x0, csr, rs`, a pure write. `csrs` and `csrc` set and clear bits with `rd` = `x0`, and `csrwi`, `csrsi` and `csrci` are their immediate forms. The counter reads of [a later section](#counters) are pseudo-instructions too, and so are [the F extension's](/riscv-floating-point-f-and-d#fcsr) `frcsr`, `fscsr`, `frflags` and `fsflags`, which access `fcsr` and `fflags`. The disassembler shows both views: by default it prints the pseudo-instruction, and with aliases switched off it prints the instruction underneath.

```text id="enc-out"
00359573  fscsr a0,a1         csrrw a0,fcsr,a1
c0002573  rdcycle a0          csrrs a0,cycle,zero
30059073  csrw mstatus,a1     csrrw zero,mstatus,a1
30046073  csrsi mstatus,8     csrrsi zero,mstatus,8
0010f573  csrrci a0,fflags,1  csrrci a0,fflags,1
c0102573  rdtime a0           csrrs a0,time,zero
0000100f  fence.i             fence.i
```

The top three hex digits of each word are the CSR number: 0x003 is `fcsr`, 0xC00 `cycle`, 0x300 `mstatus`, 0x001 `fflags` and 0xC01 `time`. The last word, `fence.i`, is the subject of [a later section](#fence-i).

Two mistakes are common. `csrrs` and `csrs` are different: the first returns the old value in a register, the second discards it into `x0`. And the immediate of `csrsi` is a mask, not a bit number, so `csrsi mstatus, 8` sets bit 3. Bit 13 is out of reach of a 5-bit immediate, so its mask must be in a register: `li t0, 1 << 13`, then `csrs mstatus, t0`.

### Trying them on fflags {#csr-demo}

A user program may read and write `fflags`, the five floating-point exception flags, so it serves well for a test. The routine below steps through the instructions and stores what `rd` received each time; the comments give the expected values.

```asm id="csr-steps"
csr_steps:
        csrwi   fflags, 5           # fflags = 5
        li      t1, 9
        csrrw   t0, fflags, t1      # t0 = 5, fflags = 9
        sd      t0, 0(a0)
        csrrs   t0, fflags, x0      # t0 = 9, no write
        sd      t0, 8(a0)
        csrrsi  t0, fflags, 6       # t0 = 9, fflags = 9 | 6
        sd      t0, 16(a0)
        csrrci  t0, fflags, 1       # t0 = 15, fflags = 15 & ~1
        sd      t0, 24(a0)
        csrr    t0, fflags          # t0 = 14
        sd      t0, 32(a0)
        li      t1, -1
        csrw    fcsr, t1            # try to set all 64 bits of fcsr
        csrr    t0, fcsr
        sd      t0, 40(a0)
        csrwi   fcsr, 0             # leave fcsr clean
        ret
```

A C program calls the routine and prints the six values. It then executes six single CSR instructions that may be illegal in user mode. Linux turns an illegal-instruction exception in a user program into the signal SIGILL, and the program's signal handler records the signal and moves the saved program counter past the 4-byte instruction, so the program carries on.

```text id="csr-out"
csrrw  t0, fflags, t1      t0 = 5
csrrs  t0, fflags, x0      t0 = 9
csrrsi t0, fflags, 6       t0 = 9
csrrci t0, fflags, 1       t0 = 15
csrr   t0, fflags          t0 = 14
fcsr after writing -1      0xff
csrr   a0, cycle           ok
csrw   cycle, a0           SIGILL
csrrs  a0, cycle, t0 (t0=0) SIGILL
csrrsi a0, cycle, 0        ok
csrr   a0, sstatus         SIGILL
csrr   a0, mhartid         SIGILL
```

The first five lines follow the table: each instruction returns the old value, 9 OR 6 is 15, and 15 with bit 0 cleared is 14. The sixth line belongs to [the section on field rules](#field-rules). In the second group, user mode may read `cycle` under QEMU, and `csrrsi` with an immediate of 0 is allowed because it does not write. Writing `cycle` traps, and so does `csrrs` with `t0` = 0, exactly as the rules say. The last two instructions name a supervisor CSR and a machine CSR, which user mode may not access at all; the next section shows how the CSR number alone says so.

<details><summary>Full program</summary>

```c title="csrlab.c"
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <ucontext.h>

void csr_steps(long out[6]);
long read_cycle(void), write_cycle(void), csrrs_cycle(void);
long csrrsi_cycle(void), read_sstatus(void), read_mhartid(void);

static volatile sig_atomic_t trapped;

static void on_sigill(int sig, siginfo_t *si, void *ctx)
{
    ucontext_t *uc = ctx;
    (void)sig;
    (void)si;
    uc->uc_mcontext.__gregs[REG_PC] += 4;   /* skip the 4-byte CSR instruction */
    trapped = 1;
}

static void probe(const char *text, long (*f)(void))
{
    trapped = 0;
    f();
    printf("%-26s %s\n", text, trapped ? "SIGILL" : "ok");
}

int main(void)
{
    static const char *step[] = {
        "csrrw  t0, fflags, t1", "csrrs  t0, fflags, x0", "csrrsi t0, fflags, 6",
        "csrrci t0, fflags, 1", "csrr   t0, fflags",
    };
    struct sigaction sa = {0};
    long r[6];

    sa.sa_sigaction = on_sigill;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGILL, &sa, NULL);

    csr_steps(r);
    for (int i = 0; i < 5; i++)
        printf("%-26s t0 = %ld\n", step[i], r[i]);
    printf("%-26s 0x%lx\n", "fcsr after writing -1", (unsigned long)r[5]);

    probe("csrr   a0, cycle", read_cycle);
    probe("csrw   cycle, a0", write_cycle);
    probe("csrrs  a0, cycle, t0 (t0=0)", csrrs_cycle);
    probe("csrrsi a0, cycle, 0", csrrsi_cycle);
    probe("csrr   a0, sstatus", read_sstatus);
    probe("csrr   a0, mhartid", read_mhartid);
    return 0;
}
```

```asm id="csr-probes"
# Probes: each runs one CSR instruction that may trap.
        .globl  read_cycle, write_cycle, csrrs_cycle, csrrsi_cycle
        .globl  read_sstatus, read_mhartid
read_cycle:
        csrr    a0, cycle           # read a read-only user CSR
        ret
write_cycle:
        csrw    cycle, a0           # write a read-only CSR
        ret
csrrs_cycle:
        li      t0, 0
        csrrs   a0, cycle, t0       # rs1 is t0, not x0: a write
        ret
csrrsi_cycle:
        csrrsi  a0, cycle, 0        # uimm = 0: no write
        ret
read_sstatus:
        csrr    a0, sstatus         # a supervisor CSR
        ret
read_mhartid:
        csrr    a0, mhartid         # a machine CSR
        ret
```

`csrsteps.S` holds the routine `csr_steps` from above, preceded by the lines `.text` and `.globl csr_steps`, followed by the probes. It is compiled and linked with the C file into one static program, which runs under QEMU's `rva23u64` CPU.

</details>

<Quiz id="q1" />

<Quiz id="q2" />

## The CSR address map {#csr-address}

The 12-bit CSR number is not an arbitrary label. Its top four bits state whether the register can be written and who may access it, so the hardware can check an access without a table of every CSR (Figure 2).

- Bits 11:10 are 11 for a read-only CSR; 00, 01 and 10 mean read/write.
- Bits 9:8 give the lowest privilege level that may access the CSR: 00 user, 01 supervisor, 10 hypervisor-level (the H extension's CSRs and the VS copies of supervisor CSRs; there is no separate hypervisor privilege level, and these CSRs are used by HS-mode, which is supervisor mode with the H extension, and by machine mode), 11 machine. A more privileged level may access every CSR of the levels below it.
- Bits 7:4 split each range into standard and custom parts. Custom ranges, such as 0x7C0 to 0x7FF for machine-mode read/write CSRs and 0xCC0 to 0xCFF for user-mode read-only ones, belong to vendors, and no future standard extension will use them.

![A CSR number split into bits 11:10 for the access, bits 9:8 for the lowest privilege level and bits 7:0 for the number. Four examples: mstatus, 0x300, has 00 and 11, read/write and machine; sstatus, 0x100, has 00 and 01, read/write and supervisor; cycle, 0xC00, has 11 and 00, read-only and user; mhartid, 0xF14, has 11 and 11 with number bits 0001 0100, read-only and machine. A legend: 00, 01 and 10 in bits 11:10 mean read/write and 11 read-only; 00, 01, 10 and 11 in bits 9:8 mean user, supervisor, hypervisor and machine.](figures/csr-address.svg)

*Figure 2. The access and privilege bits of a CSR number.*

| CSR | Number | Bits 11:10 | Bits 9:8 | Access |
|---|---|---|---|---|
| `fflags` | 0x001 | 00 | 00 | read/write from user mode |
| `cycle` | 0xC00 | 11 | 00 | read-only, user mode and above |
| `sstatus` | 0x100 | 00 | 01 | read/write, supervisor mode and above |
| `hstatus` | 0x600 | 01 | 10 | read/write, HS-mode (supervisor with H) and machine mode |
| `mstatus` | 0x300 | 00 | 11 | read/write, machine mode only |
| `mhartid` | 0xF14 | 11 | 11 | read-only, machine mode only |

An access that breaks these rules raises an illegal-instruction exception: a write to a read-only CSR, or any access from a level below the one in bits 9:8. With the hypervisor extension, some such accesses from a virtual machine raise a virtual-instruction exception instead, which [the hypervisor chapters](/h-extension-modes-and-csrs#vs-csrs) explain. An instruction naming a CSR that the implementation lacks is reserved, and implementations normally trap on it as well. The probes above fit the rules: `sstatus` (0x100) needs supervisor mode and `mhartid` (0xF14) machine mode.

The counters show why one register can have two numbers. User code may read the cycle count but must not change it, while machine-mode software must be able to set it. The specification therefore gives the counter two addresses: `cycle` at 0xC00 is read-only and open to user mode, and `mcycle` at 0xB00 is read/write and reserved for machine mode. So far the counters are the only CSRs with such shadow copies.

**Problem.** What do the numbers 0x7C0 and 0xC22 alone say about these two CSRs?

> [!SOLUTION] Show solution
>
> 1. 0x7C0 is 0111 1100 0000 in binary. Bits 11:10 are 01, so it is read/write. Bits 9:8 are 11, so only machine mode may access it. Bits 7:4 are 1100, which puts it in the range 0x7C0 to 0x7FF, reserved for custom machine-mode CSRs. It is a vendor's own machine-mode register.
> 2. 0xC22 is 1100 0010 0010. Bits 11:10 are 11, so it is read-only, and bits 9:8 are 00, so user mode may read it. Bits 7:4 are 0010, inside 0xC00 to 0xC7F, the range of standard read-only user CSRs. It is `vlenb`, the length of a vector register in bytes, which [the vector chapters](/rvv-vector-model#register-state) use.

<Quiz id="q3" />

## Field rules: WPRI, WLRL and WARL {#field-rules}

Many CSRs are collections of fields, and implementations differ in which values a field supports: one processor has a feature that another lacks, and a field may have room for encodings that no specification defines yet. The privileged specification labels each field with one of three rules, which say what software may write and what it reads back.

**WPRI**, reserved writes preserve values, reads ignore values. The field is reserved for future use. Software ignores what it reads there and, when it updates other fields of the register, writes back what it read. An implementation that does not furnish the field makes it read-only zero. Bits 31:8 of `fcsr` work this way: they are reserved for other extensions, and an implementation without those extensions ignores writes to them and returns zeros. That is why writing all ones to `fcsr` in the program above read back 0xff, the 3-bit `frm` and the 5-bit `fflags` and nothing above them. Updating a register with `csrs` and `csrc` preserves the reserved bits automatically; a read-modify-write with `csrr`, `and`, `or` and `csrw` must keep them on purpose.

**WLRL**, write/read only legal values. Software must write only supported values. After an unsupported value, a read may return any bit pattern, which the specification asks to depend deterministically on the value written and the old value, and the implementation may raise an illegal-instruction exception, though it need not.

**WARL**, write any values, reads legal values. Software may write any value, no exception is raised, and a read always returns a supported value. After an unsupported write, the implementation chooses which legal value a read returns, and the specification asks that the choice depend deterministically on the value written and the state of the hart. WARL fields make a simple probe possible: write the setting you want and read it back to see whether it stuck.

Most fields of the privileged CSRs are WARL. `misa`, which lists the hart's extensions, may let machine mode switch extensions off, or may ignore such writes. `mtvec`, the trap-vector base, has a 2-bit MODE field in which the values 2 and 3 are reserved. `mstatus.MPP` holds a privilege level, and 2 is not one.

> [!REALRUN] On a real machine
> A bare-metal program on QEMU's `virt` board writes each value in machine mode and reads it back (full program below):
>
> ```text id="warl-out"
> mscratch wrote 0xffffffffffffffff  read 0xffffffffffffffff
> misa     wrote 0x0  read 0x80000000001411ad
> mtvec    wrote 0x80000003  read 0x80000000
> mstatus  wrote 0xa00001000  read 0xa00001800
> mstatus.MPP now 0x3
> ```
>
> `mscratch` is a plain storage register for machine-mode software, and every bit holds. QEMU makes `misa` read-only, one of the choices WARL allows, so clearing it changes nothing. The `mtvec` write with MODE 3 is ignored and the previous value, the program's own start address in Direct mode, stays. The `mstatus` write asks for MPP = 2; QEMU keeps the old MPP, 3, and accepts the rest of the value. Another implementation could answer the last three writes differently and still follow the specification.

<details><summary>Full program</summary>

```asm title="warl.S"
# Write a value to a CSR in M mode, read it back, print both: how an
# implementation answers writes it cannot hold.
        .equ    UART, 0x10000000

        .macro  probe name, csr
        la      a0, \name
        call    puts
        mv      a1, s1
        call    hex
        la      a0, s_read
        call    puts
        csrw    \csr, s1
        csrr    a1, \csr
        call    hex
        la      a0, s_nl
        call    puts
        .endm

        .option norvc
        .section .text.init
        .globl  _start
_start:
        li      s1, -1
        probe   s_mscratch, mscratch    # every bit holds what is written
        li      s1, 0
        probe   s_misa, misa            # clear every extension bit
        la      t0, _start
        csrw    mtvec, t0               # a legal value first: Direct mode
        addi    s1, t0, 3
        probe   s_mtvec, mtvec          # MODE = 3 is reserved
        li      t0, 0x1800
        csrs    mstatus, t0             # MPP = 3 (M)
        csrr    t0, mstatus
        li      t1, 0x800
        xor     s1, t0, t1              # the same value with MPP = 2
        probe   s_mstatus, mstatus
        csrr    a1, mstatus
        srli    a1, a1, 11
        andi    a1, a1, 3
        la      a0, s_mpp
        call    puts
        call    hex
        la      a0, s_nl
        call    puts
        j       pass

puts:   li      t0, UART                # print the string at a0
1:      lbu     t1, 0(a0)
        beqz    t1, 2f
        sb      t1, 0(t0)
        addi    a0, a0, 1
        j       1b
2:      ret

hex:    li      t0, UART                # print a1 as 0x... without leading zeros
        li      t1, '0'
        sb      t1, 0(t0)
        li      t1, 'x'
        sb      t1, 0(t0)
        li      t2, 60
        li      t3, 0
3:      srl     t1, a1, t2
        andi    t1, t1, 15
        bnez    t1, 4f
        bnez    t3, 4f
        bnez    t2, 6f
4:      li      t3, 1
        li      t4, 10
        blt     t1, t4, 5f
        addi    t1, t1, 'a' - '0' - 10
5:      addi    t1, t1, '0'
        sb      t1, 0(t0)
6:      addi    t2, t2, -4
        bgez    t2, 3b
        ret

        .include "exit.S"

        .section .rodata
s_mscratch: .asciz "mscratch wrote "
s_misa:     .asciz "misa     wrote "
s_mtvec:    .asciz "mtvec    wrote "
s_mstatus:  .asciz "mstatus  wrote "
s_read:     .asciz "  read "
s_mpp:      .asciz "mstatus.MPP now "
s_nl:       .asciz "\n"
```

`exit.S` powers the board off through its test device, as in [the bare-metal setup](/riscv-assembly-to-executable#virt-map), and the program runs on QEMU's `virt` board without firmware.

</details>

> [!DEEPER] Going deeper
> **One CSR changing another.** A write to one CSR can change which values are legal in a field of another; clearing the F bit of a writable `misa`, for instance, removes the floating-point state that `mstatus.FS` describes. Unless the specification says otherwise, the affected field then immediately takes an unspecified value from its new set of legal values, even if its old value is still legal. This change is not a write to the second CSR and has none of a write's side effects. Code that has just changed a controlling CSR reads the dependent fields again instead of trusting the values it saw before.

<Quiz id="q4" />

## Counters: cycle, time and instret {#counters}

Zicntr adds three 64-bit counters that user mode can at least name:

| CSR | Number | Read with | Counts |
|---|---|---|---|
| `cycle` | 0xC00 | `rdcycle rd` | clock cycles of the core the hart runs on |
| `time` | 0xC01 | `rdtime rd` | ticks of a real-time clock with a constant rate |
| `instret` | 0xC02 | `rdinstret rd` | instructions retired by this hart |

Each pseudo-instruction is a `csrrs rd, counter, x0`. All three count from an arbitrary moment in the past, so a single value means little, and the difference between two readings measures an interval. `time` is the wall clock: its rate is fixed for a platform, the platform reports it, and the `time` values of all harts agree to within one tick. `cycle` counts the cycles of a core whose clock may change speed, so cycles convert to seconds only while the clock is fixed. `instret` counts instructions that complete. An instruction that raises an exception, including `ecall` and `ebreak`, does not retire and is not counted. A second extension, Zihpm, adds 29 more counters, `hpmcounter3` to `hpmcounter31` at 0xC03 to 0xC1F, which count events the implementation chooses, such as cache misses.

**Who may read them.** The counter numbers allow user mode, but each more privileged level can withhold them. Machine mode grants supervisor mode access counter by counter in `mcounteren`, which comes with [the timer chapter](/riscv-timers-clint-and-sstc#enable-bits), and supervisor mode grants user mode access in `scounteren`, covered in [the chapter on supervisor mode](/riscv-supervisor-mode#scounteren). A denied read raises an illegal-instruction exception. Some systems withhold counters to make timing attacks harder, and Linux withholds two of them: under its default setting a user program that executes `rdcycle` or `rdinstret` gets SIGILL and must ask for cycle counts through the kernel's perf interface, while `rdtime` always works. QEMU's user-mode emulator, which runs the user programs of this series, allows all three.

> [!REALRUN] On a real machine
> This program reads the three counters before and after a loop of 1,000,000 iterations of two instructions:
>
> ```c id="counters"
> #include <stdio.h>
>
> #define READ_CSR(name) ({ unsigned long v_; \
>     __asm__ volatile("csrr %0, " #name : "=r"(v_)); v_; })
>
> int main(void)
> {
>     unsigned long t0 = READ_CSR(time), c0 = READ_CSR(cycle), i0 = READ_CSR(instret);
>     __asm__ volatile("li t0, 1000000\n"
>                      "1: addi t0, t0, -1\n"
>                      "bnez t0, 1b" ::: "t0");   /* 1,000,000 times 2 instructions */
>     unsigned long t1 = READ_CSR(time), c1 = READ_CSR(cycle), i1 = READ_CSR(instret);
>
>     printf("time    advanced by %lu\n", t1 - t0);
>     printf("cycle   advanced by %lu\n", c1 - c0);
>     printf("instret advanced by %lu\n", i1 - i0);
>     return 0;
> }
> ```
>
> Under `qemu-riscv64` on an x86-64 host it printed
>
> ```text id="counters-out"
> time    advanced by 1136112
> cycle   advanced by 1134542
> instret advanced by 1133588
> ```
>
> and different numbers of about the same size on every run. On hardware `instret` would advance by a little over 2,000,000, the loop's instructions plus the few that read the counters. Here all three counters advance by almost the same amount, so QEMU's user-mode emulator is not counting the program's instructions in `instret`. A measurement that needs real instruction counts must run on hardware, or under an emulator configured to count them.

> [!DEEPER] Going deeper
> **Reading a 64-bit counter on RV32.** The counters are 64 bits wide on every base, so they practically never wrap. An RV32 program reads them in halves: `rdcycle` gives bits 31:0, and `rdcycleh`, reading `cycleh` at 0xC80, gives bits 63:32 (likewise `timeh` and `instreth`). The low half can wrap between the two reads, so the specification's sequence reads the high half, then the low half, then the high half again, and repeats all three if the two high halves differ: `rdcycleh x3`, `rdcycle x2`, `rdcycleh x4`, `bne x3, x4, again`. RV64 has no such CSRs and needs no loop.

<Quiz id="q5" />

## fence.i: running code you just wrote {#fence-i}

Most processors that run an operating system have separate first-level caches for instructions and data, the [modified Harvard arrangement](/introduction-to-computer-organization-and-architecture#modified-harvard). A store goes through the data cache, while the instruction cache may still hold the old bytes at that address, and the pipeline may already have fetched them. Ordinary programs never notice, because they do not write the code they run. Some programs do: a loader that copies a program into memory, a just-in-time (JIT) compiler that emits machine code, a debugger that plants a breakpoint.

RISC-V does not promise that a hart's instruction fetches see stores to instruction memory until that hart executes `fence.i`, the only instruction of Zifencei. After a `fence.i`, later instruction fetches on the hart see every store that was already visible to the hart. A simple core implements it by invalidating its instruction cache and flushing its pipeline; a core whose instruction cache watches the data cache only needs to flush the pipeline. The encoding, 0x0000100f in the listing above, uses the opcode of `fence`, and the unused fields are reserved for finer-grained fences in the future.

`fence.i` acts on one hart only (Figure 3). If hart 0 writes code that hart 1 will run, hart 0 executes a data `fence` so that its stores are visible to other harts, and then hart 1 must execute its own `fence.i`. An operating system arranges that with an inter-processor interrupt or through the firmware's remote-fence call, which [the chapter on boot and the SBI](/riscv-boot-sbi-and-device-trees#sbi-extensions) describes.

![Two harts, each with a pipeline, an instruction cache and a data cache, above a shared memory. On hart 0 a store goes from the pipeline through the data cache into memory, and after fence.i hart 0's instruction cache refills from memory, so its fetches see the new code. Hart 1's instruction cache still holds the old bytes; hart 1 needs its own fence.i. A caption line says that fence.i on hart 0 does nothing for hart 1.](figures/fence-i.svg)

*Figure 3. fence.i brings one hart's instruction fetches up to date with its own stores.*

Two other fences are easy to confuse with it. The data `fence` of [the memory-model chapter](/riscv-loads-stores-and-memory-ordering#fence) orders loads and stores as other harts and devices see them, and says nothing about instruction fetch. `sfence.vma` flushes cached address translations after a page-table change, as [the TLB chapter](/riscv-satp-tlb-and-page-faults#sfence-forms) explains.

### fence.i in user programs {#fence-i-user}

A user program on Linux should not rely on executing `fence.i` itself. The scheduler may move its thread to another hart at any moment, including right after the fence, and the fence did nothing for the new hart. The Linux user interface therefore excludes `fence.i` and offers a system call, `riscv_flush_icache` (number 259), after which every hart that runs the process fetches the new code, also after a migration. glibc wraps it as `__riscv_flush_icache`, and GCC's `__builtin___clear_cache` calls that wrapper. The RISC-V profiles follow the same reasoning: Zifencei is mandatory in the supervisor-mode profiles but not in the user-mode ones, because user code synchronises through the operating system.

The program below is a two-instruction JIT. It maps a page that may be written and executed, stores the words for `addi a0, a0, 1` and `ret`, flushes, and calls the page as a function. Then it patches the immediate of the first word from 1 to 5 and calls it again. The immediate of `addi` sits in bits 31:20, so the patch turns the word 0x00150513 into 0x00550513 and leaves the rest of it alone.

```c id="jit"
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

typedef long (*fn)(long);

int main(void)
{
    uint32_t *code = mmap(NULL, 4096, PROT_READ | PROT_WRITE | PROT_EXEC,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (code == MAP_FAILED)
        return 1;
    code[0] = 0x00150513;                   /* addi a0, a0, 1 */
    code[1] = 0x00008067;                   /* ret            */
    __builtin___clear_cache((char *)code, (char *)(code + 2));
    fn f = (fn)(uintptr_t)code;
    printf("f(41) = %ld\n", f(41));

    code[0] = 0x00550513;                   /* addi a0, a0, 5 */
    __builtin___clear_cache((char *)code, (char *)(code + 1));
    printf("f(41) = %ld\n", f(41));
    return munmap(code, 4096);
}
```

```text id="jit-out"
f(41) = 42
f(41) = 46
```

With both flushes deleted, QEMU still prints 42 and 46, because it notices stores to memory that holds code it has already translated and throws the stale translation away. A real processor whose instruction cache does not watch stores could run the old `addi` after the patch and print 42 twice.

<Quiz id="q6" />

## Reading an ISA string {#isa-strings}

[The first chapter](/riscv-why-and-how-to-read-the-spec#isa-string) read short ISA strings such as `rv64gc`: a base followed by single letters. Longer strings also name multi-letter extensions, and the unprivileged specification fixes how they are written (Figure 4). Case does not matter.

1. The base comes first: RV32I, RV64I, RV32E or RV64E.
2. Single-letter extensions follow in the canonical order I, M, A, F, D, Q, C, B, P, V, H. G abbreviates IMAFD with Zicsr and Zifencei.
3. Standard unprivileged extensions with longer names start with Z, and the letter after the Z names the closest single-letter category: Zicsr and Zifencei belong to I, Zba to B, Zca to C. They are ordered by category, in the canonical order, and then alphabetically.
4. Supervisor-level extensions (Ss..., and Sv... for virtual memory) come next, then hypervisor-level (Sh...) and machine-level (Sm...) ones, each group in alphabetical order.
5. Non-standard extensions start with X and come last.
6. An underscore must separate each multi-letter name from the next multi-letter name. Between the single letters and the first multi-letter name it is optional (the specification's own example is RV32IMACZicsr_Zifencei), though toolchains write one. Underscores between single letters are allowed but not needed.
7. A version may follow a name as major, `p`, minor: `rv64i2p1` is version 2.1 of I, and a minor version of 0 may be left out, so `m2` means version 2.0 of M.

![The string rv64imafdcv_zicsr_zifencei_zba_sstc_xabc in parts. Top row: rv64i, the base, and mafdcv, the single letters. Second row: zicsr, zifencei and zba, the Z extensions, ordered by category and then by name; sstc, a supervisor extension marked S; xabc, a vendor extension marked X; underscores between them. Notes below: the letter order is I, M, A, F, D, Q, C, B, P, V, H; zicsr and zifencei of category I come before zba of category B; an underscore separates consecutive multi-letter names.](figures/isa-string.svg)

*Figure 4. The parts of an ISA string.*

Some extensions imply others: D implies F, F implies Zicsr, M implies [Zmmul](/riscv-multiply-and-divide#why-extension) (multiplication without division), and V implies D. A toolchain that normalises a string writes the implied extensions out. GCC prints the full string it derives from a `-march` value, here for three values, followed by what the assembler says when Zicsr or Zifencei is missing:

```text id="isa-out"
-march=rv64gc
  rv64imafdc_zicsr_zifencei_zmmul_zaamo_zalrsc_zca_zcd
-march=rv64gc_zbb_zba
  rv64imafdc_zicsr_zifencei_zmmul_zaamo_zalrsc_zca_zcd_zba_zbb
-march=rv64gc_zicond_zbs_zbb_zba
  rv64imafdcb_zicond_zicsr_zifencei_zmmul_zaamo_zalrsc_zca_zcd_zba_zbb_zbs
Error: unrecognized opcode `csrr a0,cycle', extension `zicsr' required
Error: unrecognized opcode `fence.i', extension `zifencei' required
```

G became `imafd` with `zicsr` and `zifencei`. M brought Zmmul, A brought Zaamo and Zalrsc, the two halves of A that the atomics chapter uses for [AMOs](/riscv-atomics-lr-sc-and-amos#amo) and [LR/SC](/riscv-atomics-lr-sc-and-amos#lr-sc), and C brought [Zca, plus Zcd](/riscv-compressed-instructions#zc) because D is present. GCC sorted `zbb_zba` into `zba_zbb`. In the third string, Zba, Zbb and Zbs together make up B, so `b` joins the single letters; Zicond sorts before Zicsr inside category I; and Zca and Zcd come before Zba, because C precedes B in the canonical order. The two errors come from the strings `rv64ima`, which cannot read `cycle`, and `rv64ima_zicsr`, which has no `fence.i`.

**Problem.** A core implements RV64I with M, A, F, D, C and V, the extensions Zicsr, Zifencei, Zba and Sstc, and a vendor extension Xabc. Write its ISA string in canonical order, then shorten it with G.

> [!SOLUTION] Show solution
>
> 1. The base is `rv64i`.
> 2. The single letters in canonical order are m, a, f, d, c, v, since C comes before V.
> 3. Zicsr and Zifencei (category I) come before Zba (category B), and within I, Zicsr sorts before Zifencei.
> 4. The supervisor extension Sstc follows the Z extensions, and the vendor extension comes last.
> 5. With underscores between multi-letter names: `rv64imafdcv_zicsr_zifencei_zba_sstc_xabc`.
> 6. G replaces imafd together with zicsr and zifencei, which leaves `rv64gcv_zba_sstc_xabc`.

<Quiz id="q7" />

## Profiles: RVA20, RVA22 and RVA23 {#profiles}

An ISA string describes one processor. Software distributed in binary form needs the opposite: one list of extensions that every processor of a class has, so that a single build runs on all of them. A profile is such a list, ratified as a specification. It names mandatory extensions, which software may use without checking, and optional ones, which software must detect before using.

A profile name has five parts: RV, a family, a year, the privilege mode the profile describes (U for user mode, S for supervisor mode, M for machine mode) and the XLEN. The A family is for application processors that run an operating system such as Linux; the I, M and B families cover the generic base, microcontrollers and customised application processors. The two digits are a year counted from 2000: the first full calendar year after the specifications the profile builds on were ratified. The RVA20 profiles collect specifications ratified during 2019, so their year is 2020. RVA23U64 is thus the RVA23 profile as user-mode code on a 64-bit processor sees it, and RVA23S64 adds what a supervisor-mode kernel may rely on.

| Profile | New mandatory extensions for user mode |
|---|---|
| RVA20U64 | RV64I with M, A, F, D, C, Zicsr and Zicntr, and guarantees about main memory (instruction fetch, LR/SC progress, atomics, misaligned access) |
| RVA22U64 | B (Zba, Zbb, Zbs), Zihpm, Zihintpause, cache-block operations Zicbom, Zicbop and Zicboz on 64-byte blocks, Zfhmin, Zkt, Za64rs (LR/SC reservation sets of at most 64 bytes) |
| RVA23U64 | V, Zvfhmin, Zvbb, Zvkt, Zihintntl, Zicond, Zimop, Zcmop, Zcb, Zfa, Zawrs, Supm |

Each profile includes everything its predecessor made mandatory. V was an option in RVA22U64 and became mandatory in RVA23U64. The supervisor-mode profiles add privileged extensions: all three require Zifencei and Sv39 paging, RVA22S64 adds page-based memory types (Svpbmt) and finer TLB invalidation (Svinval), and RVA23S64 adds among others the Sstc timer and the hypervisor extension H. Zifencei appears only in the S64 profiles, for the reason [the previous section](#fence-i-user) gave.

Profiles decide what distributions build for. Ubuntu targets RVA23S64 from its release 25.10 on and leaves RVA20 machines on its 24.04 LTS release, which is why the C programs in this series run on QEMU's `rva23u64` CPU, as [the setup chapter](/riscv-toolchain-and-qemu-setup#cpu) showed.

A few of these extensions appear in ordinary compiler output. Zba adds `sh1add`, `sh2add` and `sh3add`, which compute `rs2 + (rs1 << n)` and so index arrays of 2-, 4- and 8-byte elements in one instruction. Zbb adds bit counting (`clz`, `ctz`, `cpop`), `min` and `max`, byte reversal with `rev8`, and rotations. Zbs sets, clears, inverts and extracts single bits. Zicond adds `czero.eqz` and `czero.nez`, which produce zero or a register's value depending on whether another register is zero, so that `c ? a : b` becomes three instructions without a branch. V has Part III of this series to itself, starting with [the vector model](/rvv-vector-model).

## Discovering extensions at run time {#discovery}

A program compiled with `-march=rv64gc_zba` may contain Zba instructions anywhere, and it dies with SIGILL on a processor without Zba. Code that must run on every RVA20 processor but wants V or Zba where they exist compiles most of the program for the baseline, builds the fast paths as separate functions with a wider `-march`, and picks one at run time. That needs a reliable answer to the question of which extensions are present, and there are four places to ask.

**misa.** This machine-mode CSR has one bit per letter, bit 0 for A up to bit 25 for Z, and an MXL field in its top two bits that gives the XLEN. It covers only single-letter extensions, it may read as zero on implementations that do not provide it, and only machine mode can read it. QEMU's value in the field-rules box above has MXL = 2, for 64 bits, and bits 0, 2, 3, 5, 7, 8, 12, 18 and 20 set, the letters A, C, D, F, H, I, M, S and U. [The chapter on privilege levels](/riscv-privilege-levels#identity) decodes it in full.

**The device tree.** Firmware describes the machine to the kernel in a device tree, where each CPU node lists its extensions: as one ISA string in the older `riscv,isa` property, or as a list of names in the newer `riscv,isa-extensions`. [The boot chapter](/riscv-boot-sbi-and-device-trees#device-tree) reads one.

**/proc/cpuinfo.** Linux prints an `isa` line with the extensions that every hart has and the kernel recognises, in canonical order. A name missing from the line does not prove the hardware lacks the extension, since the kernel may not know it.

**riscv_hwprobe.** This Linux system call, number 258, answers in key/value pairs. The program fills in the keys and the kernel fills in the values; a key the kernel does not know comes back as -1 with the value 0. Key 4 returns a bit mask of extensions: bit 0 for F and D together, bit 2 for V, bits 3 and 4 for Zba and Zbb, bit 35 for Zicond, and many more. When the call names no CPU set, a bit is set only if every online CPU has the extension. glibc wraps the call as `__riscv_hwprobe` in `<sys/hwprobe.h>`; the assembly program below makes it directly and asks for key 4 and key 8, the tick rate of `time`. `check` is a macro that prints a name followed by yes or no, depending on one bit of `s0`.

```asm id="hwprobe-call"
_start:
        la      a0, pairs               # { key 4, value }, { key 8, value }
        li      a1, 2                   # two pairs
        li      a2, 0                   # cpusetsize 0 and cpus NULL:
        li      a3, 0                   #   the answer must hold on all CPUs
        li      a4, 0                   # flags
        li      a7, SYS_riscv_hwprobe
        ecall
        ld      s0, pairs+8             # value of key 4: extension bits
        check   0, "F and D"
        check   2, "V"
        check   3, "Zba"
        check   4, "Zbb"
        check   35, "Zicond"
```

Under `qemu-riscv64 -cpu rva23u64` it prints

```text id="hwprobe-out"
F and D: yes
V: yes
Zba: yes
Zbb: yes
Zicond: yes
time frequency known: no
```

and under `-cpu rv64`, QEMU's generic CPU, the same binary answers no for V and for Zicond. QEMU's emulation of the call does not know key 8, so that key comes back as -1.

<details><summary>Full program</summary>

```asm title="hwprobe.S"
# Ask Linux which extensions the CPUs have: one riscv_hwprobe call with two
# key/value pairs, then one line per extension bit of interest.
        .option norelax                 # no gp-relative addressing: gp is not set up
        .equ    SYS_write, 64
        .equ    SYS_exit, 93
        .equ    SYS_riscv_hwprobe, 258

        .macro  check bit, name         # print "name: yes" or "name: no"
        .section .rodata
1:      .asciz  "\name"
        .text
        srli    a3, s0, \bit
        andi    a3, a3, 1
        la      a1, 1b
        call    report
        .endm

        .text
        .globl  _start
_start:
        la      a0, pairs               # { key 4, value }, { key 8, value }
        li      a1, 2                   # two pairs
        li      a2, 0                   # cpusetsize 0 and cpus NULL:
        li      a3, 0                   #   the answer must hold on all CPUs
        li      a4, 0                   # flags
        li      a7, SYS_riscv_hwprobe
        ecall
        ld      s0, pairs+8             # value of key 4: extension bits
        check   0, "F and D"
        check   2, "V"
        check   3, "Zba"
        check   4, "Zbb"
        check   35, "Zicond"
        ld      a0, pairs+16            # an unknown key comes back as -1
        addi    a0, a0, 1
        snez    a3, a0
        la      a1, s_key8
        call    report
        li      a0, 0
        li      a7, SYS_exit
        ecall

report: mv      s1, a3                  # a1 = name (NUL-terminated), a3 = yes/no
        mv      a2, a1
4:      lbu     t0, 0(a2)               # a2 = length of the name
        beqz    t0, 5f
        addi    a2, a2, 1
        j       4b
5:      sub     a2, a2, a1
        li      a0, 1
        li      a7, SYS_write
        ecall
        li      a0, 1
        la      a1, s_yes
        li      a2, 6
        bnez    s1, 3f
        la      a1, s_no
        li      a2, 5
3:      ecall
        ret

        .data
        .balign 8
pairs:  .dword  4, 0, 8, 0
        .section .rodata
s_yes:  .ascii  ": yes\n"
s_no:   .ascii  ": no\n"
s_key8: .asciz  "time frequency known"
```

The program is linked without the C library (`-static -nostdlib`), so that it also runs on CPUs that lack the RVA23 extensions glibc is built for.

</details>

<Quiz id="q8" />

## Decoding one CSR instruction {#decode-exercise}

A user program crashed with SIGILL, and the dump shows the 32-bit instruction word 34102573 (hexadecimal) at the faulting address. Without a disassembler, which instruction is it, and why did it trap?

> [!SOLUTION] Show solution
>
> 1. Bits 6:0 are 0x73, the SYSTEM opcode, and bits 14:12 are 010, so the instruction is `csrrs`.
> 2. Bits 11:7 are 01010, register 10, which is `a0`. Bits 19:15 are 00000, so `rs1` is `x0`.
> 3. `csrrs a0, csr, x0` is the pseudo-instruction `csrr a0, csr`, a pure read.
> 4. Bits 31:20 hold the CSR number 0x341, whose bits 11:10 are 00, so the CSR is read/write, and bits 9:8 are 11, so only machine mode may access it. 0x341 is `mepc`, the machine exception program counter.
> 5. The instruction is `csrr a0, mepc`, which [the trap chapters](/riscv-trap-causes#mepc) use. A user-mode program may not read a machine-mode CSR, so the read raised an illegal-instruction exception, which Linux delivered as SIGILL.

The vector chapters that follow read their first CSRs, `vl`, `vtype` and `vlenb`, with the same instructions, starting with [the vector model](/rvv-vector-model).

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, and Volume II: Privileged Architecture, version 20250508, RISC-V International.
- RISC-V Profiles, version 1.1 (RVA20 and RVA22), and the ratified RVA23 Profiles, RISC-V International.
- The Linux kernel documentation: RISC-V Hardware Probing Interface, RISC-V Linux User ABI, and the `perf_user_access` setting in the sysctl documentation.
- The release notes of Ubuntu release 25.10 (Questing Quokka), Canonical.
