---
title: "Privilege Levels and Machine Mode"
slug: "riscv-privilege-levels"
date: "2026-12-22"
updated: "2026-12-22"
description: "RISC-V's three privilege modes and what each may touch, the identity registers misa and mhartid, a first look at mstatus, trap delegation with medeleg and mideleg, wfi and the TW bit, and a minimal machine-mode firmware that drops to supervisor mode with mret."
tags: [risc-v, privilege-levels, machine-mode, misa, mhartid, mstatus, delegation, wfi, firmware, privileged-architecture]
series: "RISC-V"
series_order: 19
teaches: [m-s-u-modes, misa-mhartid, mstatus-overview, medeleg-mideleg, m-mode-firmware, wfi-and-mstatus-tw]
mentions: [dual-mode, privileged-instructions, csr-address-map, csr-instructions, exceptions-recovery-debug-privilege]
prerequisites: [riscv-csrs-fence-i-and-the-extension-landscape, why-os]
merged_from: []
---

Every RISC-V hart comes out of reset in machine mode, where it can read and write every register, every byte of memory and every device. Firmware usually spends only a short time there. It sets the machine up and hands it to an operating system one level down, and the operating system runs its programs one level lower still. This chapter covers what each level may do and how the hardware enforces it, the registers that describe the machine, how traps are handed down to the operating system, and how a hart waits for an interrupt. Four short bare-metal programs on QEMU's `virt` machine show each rule at work.

**Prerequisites:** [the chapter on CSRs](/riscv-csrs-fence-i-and-the-extension-landscape) for the instructions `csrr`, `csrw`, `csrs` and `csrc` and for the meaning of a CSR's number, and [user mode and kernel mode](/why-os#dual-mode) from the operating-systems series.

## Why the hardware keeps the levels {#why}

An operating system can protect programs from each other only if no program can change the page tables, switch off the timer or reprogram a disk controller. [The operating-systems series](/why-os#dual-mode) showed why this rule has to be kept by the processor: a flag in memory that says "privileged" can be overwritten by the very program it is meant to restrict. RISC-V therefore keeps the current privilege level inside the hart, where no ordinary instruction can change it. In normal execution there are exactly two ways to move between levels:

- A **trap** (an exception, an interrupt or an `ecall`) moves the hart to the same level or a more privileged one, and it always lands at an address that the software at that level chose in advance.
- A **trap-return instruction**, `mret` or `sret`, moves the hart back down. Only privileged code may execute it.

A user program can therefore enter the kernel only through the entry points the kernel set up, and it has no way to raise its own level. x86 calls its levels rings and Arm calls them exception levels; the idea is the same. The RISC-V version is small: three levels, a two-bit code for each, and a fixed set of control and status registers (CSRs) that belong to each level.

## Three modes: M, S and U {#three-modes}

RISC-V calls its privilege levels **modes** and gives each a two-bit code.

| Code | Mode | Who runs there |
|---|---|---|
| 00 | User (U) | application programs |
| 01 | Supervisor (S) | the operating-system kernel |
| 10 | reserved | no mode |
| 11 | Machine (M) | firmware, and every hart after reset |

![Three nested boxes. The outer box is machine mode, code 11: firmware, every CSR, all memory and every device. Inside it, supervisor mode, code 01: the kernel, the S CSRs and satp, and the memory that PMP allows. Inside that, user mode, code 00: applications, ordinary registers, user pages only. Arrows on the right show a trap going up and mret or sret coming down.](figures/privilege-modes.svg)

*Figure 1. The three modes. Each inner mode reaches a subset of what the mode around it reaches. Traps lead up, and mret and sret lead down.*

**Machine mode (M)** is the only mode every RISC-V hart must have, and every hart starts in it after reset. Code in M-mode can use every CSR, all of physical memory and every device. On a real board the firmware lives here: the code that initialises the hardware and then starts an operating system below it. M-mode is also where a trap goes when no lower mode has been told to take it.

**Supervisor mode (S)** is meant for an operating-system kernel. It has its own CSRs, among them `sstatus`, `stvec`, `sepc`, `scause` and `satp`, and it controls virtual memory, since `satp` selects the page table. S-mode cannot touch the machine-level CSRs, and M-mode decides which physical memory S-mode may use through [physical memory protection](/riscv-pmp#why-pmp) (PMP).

**User mode (U)** runs application code. It can use the ordinary registers, the memory the kernel mapped for it and the counters it has been allowed to read. Every privileged instruction and every S-mode or M-mode CSR is out of its reach.

S-mode and U-mode are optional, so the privileged specification lists the combinations a hart may implement:

| Modes | Intended use |
|---|---|
| M | simple embedded systems, with no protection from the application |
| M and U | secure embedded systems: PMP keeps the application away from the firmware |
| M, S and U | systems that run a Unix-like operating system with virtual memory |

M with S but without U is not among them; the specification even says that a hart which disables U through the register `misa` loses S as well. A machine with only M and U has no `satp` and therefore no page tables. It can still fence a program in, but only with PMP's coarse regions, which is why a Linux with virtual memory needs S-mode.

The code 10 is reserved. The hypervisor extension does not use it: it adds a separate virtualisation bit instead, so that a guest kernel runs in S-mode with that bit set, a mode called VS. [Part V](/h-extension-modes-and-csrs#v-bit) is about that extension.

**No CSR tells software the current mode.** Code knows its mode from where it runs. A handler reached through `stvec`, for example, runs in S-mode. What the hardware does record is the mode a trap came *from*: in the field MPP of `mstatus` for traps into M-mode (two bits, since the trap may come from U, S or M), and in the one-bit field SPP for traps into S-mode (which can come only from U or S). The specification calls a trap that raises the privilege level a *vertical* trap and one that stays at the same level a *horizontal* trap.

> [!DEEPER] Going deeper
> **Finding the current mode anyway.** Since no CSR holds the mode, software that must know can provoke the hardware. It installs a trap handler and reads a machine-level CSR such as `mstatus`. If the read succeeds, the code runs in M-mode; if it traps as an illegal instruction, the handler learns the old mode from MPP or SPP. An external debugger is the one exception: in debug mode, the field `prv` of the CSR `dcsr` shows the mode the hart was in when it stopped.
>
> **Why M-mode exists when the kernel runs in S.** M-mode gives a machine one layer that is always present and always trusted, whatever kernel is loaded. Firmware there can hide the differences between boards behind a standard interface, emulate an instruction the hardware lacks by catching its exception, and keep the PMP settings and platform secrets out of the kernel's reach. Because the kernel only ever runs in S-mode, a hypervisor can later run the same kernel unchanged as a guest.

<Quiz id="q1" />

## Who may touch what {#access}

A mode's limits come down to two things: the CSRs it may use and the privileged instructions it may execute. [The chapter on CSRs](/riscv-csrs-fence-i-and-the-extension-landscape#csr-address) showed that a CSR's 12-bit number carries its own access rule. Bits 11 and 10 are 11 for a read-only CSR, and bits 9 and 8 name the lowest mode that may use it: 00 for U, 01 for S and 11 for M. The machine-level CSRs that this chapter and the next ones use are all M-only. The first five are read-only, and the rest may be written:

| CSR | Number | Holds |
|---|---|---|
| `mvendorid` | 0xF11 | the vendor's JEDEC code |
| `marchid` | 0xF12 | the microarchitecture |
| `mimpid` | 0xF13 | the implementation's version |
| `mhartid` | 0xF14 | the number of this hart |
| `mconfigptr` | 0xF15 | the address of a machine description |
| `mstatus` | 0x300 | status and control fields |
| `misa` | 0x301 | register width and extensions |
| `medeleg` | 0x302 | exceptions handed to S-mode |
| `mideleg` | 0x303 | interrupts handed to S-mode |
| `mie` | 0x304 | interrupt enables |
| `mtvec` | 0x305 | address of the M-mode trap handler |
| `mcounteren` | 0x306 | which counters S-mode may read |

Take `mhartid`, number 0xF14, which is 1111 0001 0100 in binary. Bits 11 and 10 are 11, so it is read-only, and bits 9 and 8 are also 11, so only M-mode may read it. The `mstatus` number 0x300 is 0011 0000 0000: bits 11 and 10 are 00, so it may be written, and bits 9 and 8 are 11, so it too belongs to M-mode.

Code that breaks such a rule gets no value at all: the instruction does not execute and raises an **illegal-instruction exception**, cause 2, and the trap carries the hart up to a mode that can deal with it. Privileged instructions follow the same pattern. `mret` is legal only in M-mode. `sret` is legal in M-mode and, unless M-mode has set the TSR bit of `mstatus` ([a later chapter](/riscv-trap-entry-and-return#mprv-tsr)), in S-mode; in U-mode it raises the exception. `wfi`, the instruction that waits for an interrupt, has its own rule, which [a later section](#wfi) explains.

<Quiz id="q2" />

## Who am I? misa, mhartid and the ID registers {#identity}

Before firmware configures a machine, it reads a small group of M-mode CSRs that say what the machine is.

**mhartid** holds the number of the hart that reads it. Hart numbers are unique, they need not be consecutive, and one of them must be 0, so that exactly one hart can be chosen to run start-up code. Firmware usually lets hart 0 do the initialisation while the others wait, and it uses the number to give each hart its own stack: with a stack area at address 10000 and 4096 bytes per hart, hart 0 starts with `sp` at $10000 + 1 \times 4096 = 14096$ and hart 1 at $10000 + 2 \times 4096 = 18192$, each stack growing down into its own 4096 bytes. S-mode cannot read `mhartid`, so firmware passes the number to the kernel in a register.

**misa** describes the instruction set. Its top two bits, called MXL, give the register width of M-mode: 1 means 32 bits and 2 means 64 bits, and 3 is reserved. Its low 26 bits stand for the letters of the alphabet: bit 0 is A, bit 1 is B, and so on up to bit 25 for Z. A set bit means the extension with that letter is present. The letters that matter most are I (bit 8) for the base integer set, M (bit 12), A (bit 0), F (bit 5), D (bit 3) and C (bit 2), and the two mode letters S (bit 18) and U (bit 20), which say whether supervisor and user mode exist.

![The 64-bit misa register. Bits 63 and 62 hold MXL, which is 2 on a 64-bit hart; bits 61 to 26 are zero. Bits 25 to 0 are drawn as two rows of thirteen cells, each labelled with its letter, Z at bit 25 down to A at bit 0. For the example value in the text, the cells for U, S, M, I, F, D, C and A are shaded.](figures/misa-bits.svg)

*Figure 2. misa: two bits of width and one bit per letter. The shaded letters belong to the example value in the text.*

Take the value 0x8000_0000_0014_112d. Its top hex digit 8 is 1000 in binary, so bits 63 and 62 are 10 and MXL is 2: a 64-bit hart. The low bits are 0x14112d, and splitting that into powers of two finds bits 20, 18, 12, 8, 5, 3, 2 and 0, which are U, S, M, I, F, D, C and A. The hart is RV64IMAFDC, usually written RV64GC, with supervisor and user mode.

Firmware tests a single letter with a mask: if `misa & (1 << 18)` is 0, there may be no S-mode to hand over to. The word "may" matters, because `misa` is a WARL register (write any value, read a legal value), and the specification leaves implementations a lot of room:

- `misa` may read as 0 altogether, which means the hart does not report its features this way and firmware has to find them by other means.
- On some harts M-mode may clear a letter to switch an extension off. Dependent letters go together: clearing F while setting D clears both, and clearing U while setting S clears both.
- A set bit means the feature is there, but a clear bit does not prove that it is missing.

Code in S-mode and U-mode cannot read `misa` at all. It asks the software below it, and [the chapter on CSRs](/riscv-csrs-fence-i-and-the-extension-landscape#discovery) shows how a Linux program does that.

Three more read-only CSRs name the hardware. **mvendorid** holds the vendor's JEDEC manufacturer code, or 0 for a non-commercial design. **marchid** names the microarchitecture: open-source designs get numbers from RISC-V International with the top bit clear, and vendors number their own designs with the top bit set. **mimpid** gives the version of the implementation. Firmware uses the three to apply workarounds for a particular chip. **mconfigptr** may hold the address of a data structure that describes the machine, or 0 when there is none.

The program `whoami.S` runs in M-mode and prints all of this. Its key part reads `misa` and prints a letter for every set bit among the low 26:

```asm id="whoami-key"
        csrr    s0, misa
        la      a0, m_mxl
        srli    a1, s0, 62          # MXL: 1 = 32 bits, 2 = 64 bits
        call    showln
        la      a0, m_ext
        call    puts
        li      s1, 0               # bit number, 0 = A ... 25 = Z
1:      srl     t0, s0, s1
        andi    t0, t0, 1
        beqz    t0, 2f
        addi    a0, s1, 'A'         # bit n set: print letter n
        call    putc
2:      addi    s1, s1, 1
        li      t0, 26
        blt     s1, t0, 1b
```

The rest prints `mhartid`, the ID registers and `mstatus`, writes the reserved code 10 into MPP to see what sticks, and writes ones into every bit of the two delegation registers of [the delegation section](#delegation). All programs in this chapter print through four small routines, `putc`, `puts`, `show` and `showln`, which write to the UART of QEMU's `virt` machine at address 0x10000000, and power the machine off by jumping to `pass`.

<details><summary>Full program</summary>

```asm title="whoami.S"
# whoami.S: read the machine's identity CSRs in M-mode and print them.
        .section .text.init
        .globl  _start
_start: csrr    t0, mhartid
        bnez    t0, park            # only hart 0 goes on
        la      sp, _stack_top

        la      a0, m_misa
        csrr    a1, misa
        call    showln
        csrr    s0, misa
        la      a0, m_mxl
        srli    a1, s0, 62          # MXL: 1 = 32 bits, 2 = 64 bits
        call    showln
        la      a0, m_ext
        call    puts
        li      s1, 0               # bit number, 0 = A ... 25 = Z
1:      srl     t0, s0, s1
        andi    t0, t0, 1
        beqz    t0, 2f
        addi    a0, s1, 'A'         # bit n set: print letter n
        call    putc
2:      addi    s1, s1, 1
        li      t0, 26
        blt     s1, t0, 1b
        li      a0, '\n'
        call    putc

        la      a0, m_hart
        csrr    a1, mhartid
        call    showln
        la      a0, m_vendor
        csrr    a1, mvendorid
        call    showln
        la      a0, m_arch
        csrr    a1, marchid
        call    showln
        la      a0, m_imp
        csrr    a1, mimpid
        call    showln
        la      a0, m_status
        csrr    a1, mstatus
        call    showln

        li      t0, 3 << 11         # MPP is WARL: try the reserved code 2
        csrc    mstatus, t0
        li      t0, 2 << 11
        csrs    mstatus, t0
        csrr    a1, mstatus
        srli    a1, a1, 11
        andi    a1, a1, 3
        la      a0, m_mpp
        call    showln

        li      t0, -1              # write ones everywhere, read back what sticks
        csrw    medeleg, t0
        csrw    mideleg, t0
        la      a0, m_edeleg
        csrr    a1, medeleg
        call    showln
        la      a0, m_ideleg
        csrr    a1, mideleg
        call    showln
        j       pass

park:   wfi
        j       park

        .section .rodata
m_misa:   .string "misa      = "
m_mxl:    .string "MXL       = "
m_ext:    .string "letters   = "
m_hart:   .string "mhartid   = "
m_vendor: .string "mvendorid = "
m_arch:   .string "marchid   = "
m_imp:    .string "mimpid    = "
m_status: .string "mstatus   = "
m_mpp:    .string "MPP after writing 2 = "
m_edeleg: .string "medeleg   = "
m_ideleg: .string "mideleg   = "

        .include "exit.S"
```

</details>

<details><summary>The print routines every program uses</summary>

```asm title="print.S"
# print.S: console output through the UART of QEMU's virt machine.
        .equ    UART, 0x10000000
        .section .text
        .globl  putc, puts, puthex, show, showln

# putc: a0 = character
putc:   li      t0, UART            # the UART's transmit register
        sb      a0, 0(t0)
        ret

# puts: a0 = address of a NUL-terminated string
puts:   addi    sp, sp, -16
        sd      ra, 8(sp)
        sd      s0, 0(sp)
        mv      s0, a0
1:      lbu     a0, 0(s0)
        beqz    a0, 2f
        call    putc
        addi    s0, s0, 1
        j       1b
2:      ld      s0, 0(sp)
        ld      ra, 8(sp)
        addi    sp, sp, 16
        ret

# puthex: a0 = value, printed as 0x... without leading zeros
puthex: addi    sp, sp, -32
        sd      ra, 24(sp)
        sd      s0, 16(sp)
        sd      s1, 8(sp)
        sd      s2, 0(sp)
        mv      s0, a0
        li      a0, '0'
        call    putc
        li      a0, 'x'
        call    putc
        li      s1, 60              # shift of the top hex digit
        li      s2, 0               # 1 once a digit has been printed
1:      srl     a0, s0, s1
        andi    a0, a0, 15
        bnez    a0, 2f
        bnez    s2, 2f
        bnez    s1, 4f              # skip leading zeros, keep the last digit
2:      li      s2, 1
        li      t0, 10
        blt     a0, t0, 3f
        addi    a0, a0, 'a' - '0' - 10
3:      addi    a0, a0, '0'
        call    putc
4:      addi    s1, s1, -4
        bgez    s1, 1b
        ld      s2, 0(sp)
        ld      s1, 8(sp)
        ld      s0, 16(sp)
        ld      ra, 24(sp)
        addi    sp, sp, 32
        ret

# show: a0 = label, a1 = value; prints the label and the value in hex
show:   addi    sp, sp, -16
        sd      ra, 8(sp)
        sd      s0, 0(sp)
        mv      s0, a1
        call    puts
        mv      a0, s0
        call    puthex
        ld      s0, 0(sp)
        ld      ra, 8(sp)
        addi    sp, sp, 16
        ret

# showln: the same, then a newline
showln: addi    sp, sp, -16
        sd      ra, 8(sp)
        call    show
        li      a0, '\n'
        call    putc
        ld      ra, 8(sp)
        addi    sp, sp, 16
        ret
```

</details>

> [!REALRUN] On a real machine
> On QEMU's `virt` machine with one hart, `whoami.S` printed:
>
> ```text id="whoami-out"
> misa      = 0x80000000001411ad
> MXL       = 0x2
> letters   = ACDFHIMSU
> mhartid   = 0x0
> mvendorid = 0x0
> marchid   = 0x0
> mimpid    = 0x0
> mstatus   = 0xa00000000
> MPP after writing 2 = 0x0
> medeleg   = 0xf4bfff
> mideleg   = 0x3666
> ```
>
> QEMU's default hart is RV64GC with S-mode and U-mode, plus H (bit 7), the hypervisor extension. Its three ID registers read 0, as expected of an emulator that is no vendor's chip. At reset `mstatus` holds only the fields SXL and UXL, each 2, which say that S-mode and U-mode run with 64-bit registers; MIE, MPIE and MPP are 0. The write of the reserved code to MPP left the old value 0 in place.
>
> The last two lines are the delegation registers; [the delegation section](#delegation) reads them.

<Quiz id="q3" />

## mstatus, first pass: MIE, MPIE and MPP {#mstatus}

`mstatus` is the central control register of the privileged architecture. On RV64 it is 64 bits wide and packs together interrupt enables, the record of where the last trap came from, and switches that change how memory is accessed. Later chapters add its fields a few at a time. This one needs the four shaded in Figure 3.

![The fields of mstatus on RV64 in three rows. Row one: SD at bit 63, MBE at 37, SBE at 36, SXL at 35 to 34 and UXL at 33 to 32. Row two: TSR 22, TW 21, TVM 20, MXR 19, SUM 18, MPRV 17, XS 16 to 15, FS 14 to 13. Row three: MPP 12 to 11, VS 10 to 9, SPP 8, MPIE 7, UBE 6, SPIE 5, MIE 3, SIE 1. MPP, MPIE, MIE and TW are shaded as the fields of this chapter.](figures/mstatus-v1.svg)

*Figure 3. mstatus, first version. The shaded fields belong to this chapter; TW comes in the section on wfi, and the others in later chapters.*

- **MIE**, bit 3, is the global interrupt enable for M-mode.
- **MPIE**, bit 7, keeps the value MIE had before the last trap into M-mode.
- **MPP**, bits 12 and 11, keeps the mode the hart was in before that trap: 00, 01 or 11.

MIE matters only *while the hart runs in M-mode*. While the hart runs in S-mode or U-mode, interrupts meant for M-mode are always globally enabled, whatever MIE says (each still needs its own bit in `mie`), so a less privileged mode can never keep the firmware from hearing its own interrupts. In the same way, while the hart runs in M-mode, interrupts meant for S-mode are never taken ([Traps I](/riscv-trap-causes#pending-and-enabled)).

These fields change on every trap into M-mode and on every `mret`. When a trap is taken into M-mode, the hardware does four things at once:

1. MPIE gets the old MIE, and MIE becomes 0, so the handler starts with interrupts off.
2. MPP gets the mode the hart was running in.
3. `mepc` gets the address of the instruction that trapped (for an interrupt, the one that would have run next), and `mcause` gets the cause.
4. The hart switches to M-mode and jumps to the address in `mtvec`.

`mret` runs this backwards. The hart switches to the mode in MPP and jumps to the address in `mepc`; MIE gets MPIE, and MPIE becomes 1; and MPP is set to the least privileged mode the hart has, which is U on a hart with U-mode and M on a hart without it. The last rule means that a second `mret`, executed by mistake without setting MPP again, drops to the lowest mode instead of keeping the hart privileged. [Traps II](/riscv-trap-entry-and-return#entry-stack) follows every bit of this, including the S-mode fields and `sret`.

MPP is a WARL field that holds only modes the hart has. Writing a mode the hart lacks, or the reserved code 10, leaves some legal value there, which QEMU chooses to be the old one. M-mode software can therefore find out whether a mode exists by writing its code into MPP and reading it back.

Because `mret` takes its mode from MPP and its target from `mepc`, firmware does not need a trap to enter a lower mode for the first time. It fills in both itself and executes `mret` as if returning from a trap that never happened. To set MPP to S, code must clear both bits first and then set 01. Setting bit 11 alone is not enough: if MPP happened to hold 11, the result $11 \mathbin{|} 01$ would still be 11, and the `mret` would stay in M-mode.

The specification fixes only a few values at reset: the mode is M; in `mstatus`, MIE and the memory-access field MPRV are 0; `misa` enables every extension the hart supports; and every PMP entry is switched off, which matters in [the firmware section](#firmware). The rest of `mstatus` and most other CSRs may hold any legal value, so careful firmware writes the fields it depends on instead of trusting them.

<Quiz id="q4" />

## Delegation: medeleg and mideleg {#delegation}

By default every trap, from any mode, goes to M-mode. For a machine whose kernel runs in S-mode, that is a detour. A user program's system call or page fault would first land in the firmware, which would have to read `mcause`, see that the trap belongs to the kernel, copy the details into the S-mode CSRs and jump into the kernel by hand. With **delegation**, M-mode tells the hardware once which traps belong to S-mode, and from then on those traps go there directly.

**medeleg** delegates exceptions and **mideleg** delegates interrupts. Bit $n$ of each stands for the trap whose cause code is $n$, the number that `mcause` or `scause` reports. If bit $n$ is set and a trap with code $n$ happens while the hart runs in U-mode or S-mode, the trap goes to S-mode: `scause`, `sepc` and `stval` are written, SPP records the old mode, SPIE takes SIE, SIE is cleared, and the hart jumps to the address in `stvec`. The M-mode CSRs and MPP stay untouched. A hart without S-mode should not have the two registers at all. [Traps I](/riscv-trap-causes#cause-codes) explains every cause code; the base exceptions are these:

| Code | Exception | Can be delegated |
|---|---|---|
| 0, 4, 6 | address misaligned (fetch, load, store) | yes |
| 1, 5, 7 | access fault (fetch, load, store) | yes |
| 2 | illegal instruction | yes |
| 3 | breakpoint | yes |
| 8 | `ecall` from U-mode (a system call) | yes |
| 9 | `ecall` from S-mode | yes, but firmware that answers ecalls leaves it clear |
| 11 | `ecall` from M-mode | cannot be delegated |
| 12, 13, 15 | page fault (fetch, load, store) | yes |

Firmware chooses which of them it actually delegates. OpenSBI, for example, delegates the instruction-misaligned exception, breakpoints, user ecalls and page faults, but keeps misaligned loads and stores, access faults and illegal instructions in M-mode so that it can emulate what the hardware lacks, and forwards to the kernel what it cannot handle.

The interrupt codes come in pairs, one for S-mode and one for M-mode: software interrupts are 1 and 3, timer interrupts 5 and 7, external interrupts 9 and 11. Only the supervisor ones, 1, 5 and 9, are delegated. The specification forbids hard-wiring the machine-level bits of `mideleg` to one, and harts in practice keep them at zero, so the machine-level interrupts stay with M-mode.

![Two registers drawn as rows of sixteen bit cells, bit 15 on the left. In medeleg, the cells for exception codes 0 to 9, 12, 13 and 15 are green, delegated by writing 0xffff; cell 11, an ecall from M-mode, stays with M; cells 10 and 14 are grey, reserved or used by extensions. In mideleg, the cells 1, 5 and 9 are green, the machine-level cells 3, 7 and 11 stay with M, and the rest are grey. Below, a user ecall, code 8: with bit 8 set it goes to S-mode at stvec, with bit 8 clear to M-mode at mtvec.](figures/delegation.svg)

*Figure 4. Delegation as two bit masks, and where a user `ecall` goes with and without bit 8 of medeleg.*

Three rules bound what delegation can do:

- **A trap never moves the hart to a less privileged mode.** A trap that happens while the hart runs in M-mode is taken in M-mode, whatever the delegation bits say. This is why bit 11 of `medeleg`, for an `ecall` from M-mode, is read-only zero in the specification. Bit 16, the double trap, is read-only zero for another reason: it reports that S-mode trapped at a moment when it could not take a trap safely, so only M-mode can handle it. A delegated trap from S-mode stays in S-mode.
- **A delegated interrupt is masked at the delegating level.** If the supervisor timer interrupt is delegated, it is never taken while the hart runs in M-mode. It waits until the hart is back in S-mode or U-mode.
- **Delegation only chooses where a trap goes.** Whether a delegated interrupt is taken at all still depends on its enable bit in [`sie`](/riscv-supervisor-mode#sie-sip) and, while the hart runs in S-mode, on SIE in `sstatus`.

An implementation may support only some delegation bits. Software finds out which by writing ones to every bit and reading the register back, which is exactly what `whoami.S` did above. On QEMU, `medeleg` kept every code from 0 to 15 except the reserved 14 (code 10 belongs to the hypervisor extension), plus the codes above 16 that extensions add, while bit 16, the double trap, stayed 0. Bit 11 stuck too, although the specification makes it read-only zero; it does no harm, because an `ecall` in M-mode is taken in M-mode whatever the bit says. In `mideleg` the supervisor bits 1, 5 and 9 stuck and the machine bits 3, 7 and 11 did not. A firmware that wants to give S-mode everything it can often writes 0xffff, bits 0 to 15, to both registers: the bits that cannot be delegated have no effect (the specification makes them read back as 0; QEMU keeps bit 11). Bit 9 deserves care: when resident firmware offers services, a kernel's `ecall` is a request to the firmware, and delegating code 9 would send it back to the kernel itself.

**Problem.** A user program executes `ecall` on a machine whose firmware left bit 8 of `medeleg` clear. Which mode takes the trap, and what do `mcause` and MPP hold?

> [!SOLUTION] Show solution
>
> 1. The trap is an `ecall` from U-mode, exception code 8.
> 2. Bit 8 of `medeleg` is clear, so the trap is not delegated. It goes to M-mode, at the address in `mtvec`.
> 3. `mcause` holds 8, and MPP holds 00, the code of the mode the trap came from.
> 4. If the firmware wants the kernel to handle the call, it must copy the cause and `mepc` into `scause` and `sepc`, set SPP, SPIE and SIE as a real trap into S-mode would, and jump to the address in `stvec` with an `mret` whose MPP says S. Every system call then takes a detour through M-mode: the trap into the firmware, its copying, and an extra `mret` before the kernel's handler even starts.

<Quiz id="q5" />

## A minimal M-mode firmware {#firmware}

QEMU's `virt` machine, started without firmware of its own (`-bios none`), shows the first step of every boot. Each hart starts in M-mode at the reset address 0x1000, where a few instructions of boot ROM put the hart's number in `a0` and the address of the machine's device tree in `a1` and jump to 0x80000000, the start of RAM. The programs of this chapter are linked to start there, so they are the machine's firmware. [The boot chapter](/riscv-boot-sbi-and-device-trees#boot-rom) follows the longer path through real firmware.

The pieces so far are enough for a small firmware that drops to S-mode with `mret` and lets the S-mode code read `mstatus`, a CSR it may not touch, twice. Nothing is delegated at first, so the first trap comes up to M-mode, whose handler delegates illegal instructions to S-mode; the second lands in S-mode's own handler. The setup part runs only on hart 0:

```asm id="fw-setup"
_start: csrr    t0, mhartid
        bnez    t0, park            # harts other than 0 wait
        la      sp, _stack_top
        la      t0, m_trap
        csrw    mtvec, t0           # traps that reach M-mode go here
        csrw    medeleg, zero       # delegate nothing (yet)
        csrw    mideleg, zero
        li      t0, -1
        csrw    pmpaddr0, t0        # PMP entry 0: all of memory
        li      t0, 0x0f
        csrw    pmpcfg0, t0         # R, W and X for S-mode and U-mode
        li      t0, 3 << 11
        csrc    mstatus, t0         # MPP = 00
        li      t0, 1 << 11
        csrs    mstatus, t0         # MPP = 01, S-mode
        la      t0, s_main
        csrw    mepc, t0            # where mret will jump
        mret
```

Each line has a reason:

- Harts other than 0 wait in a loop of `wfi`, so only one hart prints.
- `mtvec` must point at a handler before anything can trap into M-mode. Without it, the first trap would jump to whatever address `mtvec` held after reset.
- The two PMP lines give S-mode and U-mode read, write and execute rights on all of physical memory. On a hart with PMP, an S-mode or U-mode access that matches no PMP entry fails, so without them S-mode could not even fetch its first instruction. [The PMP chapter](/riscv-pmp#open-entry) decodes the two values.
- The MPP lines clear both bits with `csrc` and then set 01 with `csrs`.
- `mepc` gets the S-mode entry point, and `mret` jumps there in S-mode.

The S-mode part and the two handlers are short:

```asm id="fw-traps"
s_main: la      a0, m_hello
        call    puts                # "now in S-mode"
        la      t0, s_trap
        csrw    stvec, t0           # S-mode's own trap handler
probe:  csrr    t0, mstatus         # an M-mode CSR: illegal in S-mode
        la      a0, m_back
        call    puts                # "back in S-mode"
        csrr    t0, mstatus         # the same mistake, now delegated
        j       park
```

Both handlers start at a multiple of 4 bytes (`.align 2`), because the low two bits of `mtvec` and `stvec` select a mode and are not part of the address. The M-mode handler prints `mcause`, MPP and how far `mepc` is from the label `probe`. It then sets bit 2 of `medeleg`, adds 4 to `mepc` to step over the 4-byte `csrr`, and executes `mret`. The S-mode handler prints `scause` and SPP and powers the machine off. The output is the same on every run:

```text id="fw-out"
now in S-mode
trap in M-mode
  mcause = 0x2
  MPP    = 0x1
  mepc - probe = 0x0
back in S-mode
trap in S-mode
  scause = 0x2
  SPP    = 0x1
```

<details><summary>Full program</summary>

```asm title="firmware.S"
# firmware.S: a minimal M-mode firmware that drops to S-mode with mret.
        .section .text.init
        .globl  _start
_start: csrr    t0, mhartid
        bnez    t0, park            # harts other than 0 wait
        la      sp, _stack_top
        la      t0, m_trap
        csrw    mtvec, t0           # traps that reach M-mode go here
        csrw    medeleg, zero       # delegate nothing (yet)
        csrw    mideleg, zero
        li      t0, -1
        csrw    pmpaddr0, t0        # PMP entry 0: all of memory
        li      t0, 0x0f
        csrw    pmpcfg0, t0         # R, W and X for S-mode and U-mode
        li      t0, 3 << 11
        csrc    mstatus, t0         # MPP = 00
        li      t0, 1 << 11
        csrs    mstatus, t0         # MPP = 01, S-mode
        la      t0, s_main
        csrw    mepc, t0            # where mret will jump
        mret

park:   wfi
        j       park

s_main: la      a0, m_hello
        call    puts                # "now in S-mode"
        la      t0, s_trap
        csrw    stvec, t0           # S-mode's own trap handler
probe:  csrr    t0, mstatus         # an M-mode CSR: illegal in S-mode
        la      a0, m_back
        call    puts                # "back in S-mode"
        csrr    t0, mstatus         # the same mistake, now delegated
        j       park

        .align  2                   # mtvec needs a 4-byte aligned handler
m_trap: la      a0, m_mtrap
        call    puts                # "trap in M-mode"
        la      a0, m_mcause
        csrr    a1, mcause
        call    showln
        csrr    a1, mstatus
        srli    a1, a1, 11
        andi    a1, a1, 3           # MPP: the mode the trap came from
        la      a0, m_mpp
        call    showln
        csrr    a1, mepc
        la      t0, probe
        sub     a1, a1, t0          # 0: mepc is the trapping instruction
        la      a0, m_mepc
        call    showln
        csrsi   medeleg, 1 << 2     # from now on, illegal instructions go to S
        csrr    t0, mepc
        addi    t0, t0, 4           # skip the 4-byte csrr
        csrw    mepc, t0
        mret                        # back to the mode in MPP

        .align  2                   # stvec too
s_trap: la      a0, m_strap
        call    puts                # "trap in S-mode"
        la      a0, m_scause
        csrr    a1, scause
        call    showln
        csrr    a1, sstatus
        srli    a1, a1, 8
        andi    a1, a1, 1           # SPP: the mode the trap came from
        la      a0, m_spp
        call    showln
        j       pass                # power off

        .section .rodata
m_hello:  .string "now in S-mode\n"
m_back:   .string "back in S-mode\n"
m_mtrap:  .string "trap in M-mode\n"
m_strap:  .string "trap in S-mode\n"
m_mcause: .string "  mcause = "
m_scause: .string "  scause = "
m_mpp:    .string "  MPP    = "
m_spp:    .string "  SPP    = "
m_mepc:   .string "  mepc - probe = "

        .include "exit.S"
```

</details>

The program reached S-mode, so `mret` used MPP and `mepc`. Reading `mstatus` in S-mode raised exception 2, an illegal instruction. With `medeleg` at 0 the trap went to M-mode, where MPP read 1, the code of S, and `mepc` pointed at the `csrr` itself, an offset of 0 from `probe`. The handler's `mret` went back to S-mode, because MPP said so, at the next instruction. The second `csrr` raised the same exception, but bit 2 of `medeleg` was now set, so the trap went to `stvec`, and SPP recorded that it came from S-mode. Figure 5 follows the first trap through MIE, MPIE and MPP.

![Three snapshots of the hart from top to bottom. First, running in S-mode at probe, with MIE 0, MPIE 1 and MPP 00, as the first mret left them (MPIE was 0 at reset on QEMU). An arrow labelled illegal instruction, cause 2. Second, in M-mode at m_trap: MIE 0, MPIE 0 (the old MIE), MPP 01 because the trap came from S, and mepc equal to probe. An arrow labelled mret. Third, back in S-mode at mepc, which the handler set to probe plus 4: MIE 0 from MPIE, MPIE 1, MPP 00.](figures/trap-and-mret.svg)

*Figure 5. The first trap of the firmware and the mret back. MPP remembers where the trap came from, and mret resets it to U.*

The firmware never writes MPIE before its first `mret`, so MIE afterwards holds whatever MPIE held at reset, which QEMU makes 0 and the specification leaves open. That does not matter here: MIE counts only while the hart runs in M-mode, and in S-mode the machine-level interrupts are enabled anyway.

> [!NOTE]
> The same firmware without its two PMP lines never prints "now in S-mode". On QEMU its M-mode handler reports `mcause = 0x1`, an instruction access fault, with MPP = 3 and `mepc` pointing at the `mret` itself. QEMU refuses the `mret` because S-mode would have no memory to run in, so the hart never leaves M-mode. The specification only says that the S-mode fetch must fail, so another hart may take the same fault on the first S-mode instruction instead, with MPP = 1.

<details><summary>The firmware without the PMP lines</summary>

```asm title="nopmp.S"
# nopmp.S: the firmware without its PMP entry. S-mode cannot fetch a single instruction.
        .section .text.init
        .globl  _start
_start: csrr    t0, mhartid
        bnez    t0, park            # harts other than 0 wait
        la      sp, _stack_top
        la      t0, m_trap
        csrw    mtvec, t0           # traps that reach M-mode go here
        csrw    medeleg, zero       # delegate nothing
        csrw    mideleg, zero
        li      t0, 3 << 11
        csrc    mstatus, t0         # MPP = 00
        li      t0, 1 << 11
        csrs    mstatus, t0         # MPP = 01, S-mode
        la      t0, s_main
        csrw    mepc, t0            # where mret will jump
drop:   mret

park:   wfi
        j       park

s_main: la      a0, m_hello
        call    puts                # never printed
        j       pass

        .align  2                   # mtvec needs a 4-byte aligned handler
m_trap: la      a0, m_mtrap
        call    puts                # "trap in M-mode"
        la      a0, m_mcause
        csrr    a1, mcause
        call    showln
        csrr    a1, mstatus
        srli    a1, a1, 11
        andi    a1, a1, 3           # MPP: the mode the trap came from
        la      a0, m_mpp
        call    showln
        csrr    a1, mepc
        la      t0, drop
        sub     a1, a1, t0          # 0 if mepc is the mret itself
        la      a0, m_mepc
        call    showln
        j       pass                # power off

        .section .rodata
m_hello:  .string "now in S-mode\n"
m_mtrap:  .string "trap in M-mode\n"
m_mcause: .string "  mcause = "
m_mpp:    .string "  MPP    = "
m_mepc:   .string "  mepc - drop = "

        .include "exit.S"
```

```text id="nopmp-out"
trap in M-mode
  mcause = 0x1
  MPP    = 0x3
  mepc - drop = 0x0
```

</details>

A real firmware does more before its `mret`. It enables the counters S-mode may read in `mcounteren` ([the timer chapter](/riscv-timers-clint-and-sstc#enable-bits)), enables the interrupts the kernel needs in `mie`, delegates the usual exceptions and the supervisor interrupts, and passes the hart number and the device-tree address to the kernel. It also stays in memory. Firmware such as OpenSBI keeps a trap handler in M-mode that answers the kernel's `ecall` requests through the [Supervisor Binary Interface](/riscv-boot-sbi-and-device-trees#sbi), handles the machine timer, and emulates what the hardware lacks.

> [!DEEPER] Going deeper
> **A kernel that boots without firmware.** The teaching kernel xv6 runs on QEMU with `-bios none`, so its own first function runs in M-mode and does what this firmware does: it writes 0xffff to both delegation registers, opens all memory with one PMP entry, sets MPP to S and `mepc` to its `main`, and executes `mret`. It never installs an M-mode handler, because after that `mret` nothing is meant to trap into M-mode.
>
> **Codes above 15.** Writing 0xffff covers the exception codes of the base privileged architecture. The hypervisor extension adds exceptions with codes 20 to 23 (guest-page faults and the virtual-instruction exception), and newer extensions add 18 (software check) and 19 (hardware error); 0xffff delegates none of them. A firmware for such a hart builds its mask from the codes it means to delegate.

<Quiz id="q6" />

## Waiting for an interrupt: wfi and mstatus.TW {#wfi}

A hart with nothing to do should stop burning power until something happens. `wfi`, wait for interrupt, tells the hart that it may stall until an interrupt might need attention, and the specification is deliberately loose about the details:

- `wfi` is a hint. The hart may resume for any reason, or not stall at all, so a valid implementation of `wfi` is a no-op. Software must therefore check for work after every `wfi` and loop back if there is none. The `park` loop of the firmware, `wfi` followed by a jump back to it, is the usual shape.
- The hart resumes when an interrupt that is enabled in `mie` becomes pending, even if it is globally disabled by MIE or SIE and even if it is delegated. If the interrupt is globally enabled, it is taken right away, and the saved program counter (`mepc` or `sepc`) points at the instruction after the `wfi`. If not, execution simply continues after the `wfi`.

Which modes may execute it is the job of the TW bit, bit 21 of `mstatus` (timeout wait). With TW = 0, S-mode may use `wfi`. With TW = 1, a `wfi` in any mode below M raises an illegal-instruction exception if it does not complete within a bounded time that the implementation chooses, and an implementation may raise the exception at once. A hypervisor uses this: when a guest kernel goes idle, the trap gives the host the hart back, and it can run another guest. U-mode is stricter still. On a hart that has S-mode, a `wfi` in U-mode raises the exception unless it completes within that bound, whatever TW says, so a user program cannot halt a hart that the kernel is sharing among many programs. On a hart without modes below M, TW is read-only 0.

The program `wfi.S` tries all three cases. Its setup delegates the supervisor software interrupt to S-mode, enables it in `mie` and makes it pending, and then drops to S-mode. The interesting code is this:

```asm id="wfi-key"
s_main: csrci   sstatus, 1 << 1     # SIE = 0: S-mode takes no interrupt
        wfi                         # TW = 0: an enabled interrupt is pending
        la      a0, m_woke
        call    puts
        ecall                       # ask M-mode to set TW
s_wfi:  wfi                         # TW = 1: illegal instruction
        j       park

u_main:
u_wfi:  wfi                         # U-mode on a hart with S-mode
        j       park
```

The M-mode handler answers the `ecall` by setting TW and returning. For an illegal instruction it prints `mcause`, MPP and `mtval`; after the trap from S-mode it clears TW and the pending interrupt again and drops to U-mode at `u_main`, and after the trap from U-mode it powers off.

> [!REALRUN] On a real machine
> On QEMU's `virt` machine with one hart, `wfi.S` printed:
>
> ```text id="wfi-out"
> S-mode: wfi returned with TW = 0
> M-mode: ecall from S-mode, TW set to 1
> M-mode: mcause = 0x2, MPP = 0x1, mtval = 0x10500073
> M-mode: mcause = 0x2, MPP = 0x0, mtval = 0x10500073
> ```
>
> In both traps QEMU put the instruction's own encoding into `mtval`. 0x10500073 is `wfi`: the operation code 0x73 of the system instructions, with 0x105 in the top 12 bits. The specification also allows `mtval` to be 0 for an illegal instruction, as [Traps I](/riscv-trap-causes#mtval) explains.

<details><summary>Full program</summary>

```asm title="wfi.S"
# wfi.S: wfi in S-mode with TW = 0, in S-mode with TW = 1, and in U-mode.
        .section .text.init
        .globl  _start
_start: csrr    t0, mhartid
        bnez    t0, park            # harts other than 0 wait
        la      sp, _stack_top
        la      t0, m_trap
        csrw    mtvec, t0
        li      t0, -1
        csrw    pmpaddr0, t0        # PMP: S and U may use all of memory
        li      t0, 0x0f
        csrw    pmpcfg0, t0
        csrwi   mideleg, 1 << 1     # supervisor software interrupt: to S
        csrsi   mie, 1 << 1         # SSIE: enabled for the hart
        csrsi   mip, 1 << 1         # SSIP: and pending from the start
        li      t0, 3 << 11
        csrc    mstatus, t0
        li      t0, 1 << 11
        csrs    mstatus, t0         # MPP = S
        la      t0, s_main
        csrw    mepc, t0
        mret

park:   wfi
        j       park

s_main: csrci   sstatus, 1 << 1     # SIE = 0: S-mode takes no interrupt
        wfi                         # TW = 0: an enabled interrupt is pending
        la      a0, m_woke
        call    puts
        ecall                       # ask M-mode to set TW
s_wfi:  wfi                         # TW = 1: illegal instruction
        j       park

u_main:
u_wfi:  wfi                         # U-mode on a hart with S-mode
        j       park

        .align  2
m_trap: csrr    s0, mcause
        li      t0, 9
        bne     s0, t0, 1f
        li      t0, 1 << 21         # an ecall from S-mode: set TW
        csrs    mstatus, t0
        la      a0, m_tw
        call    puts
        csrr    t0, mepc
        addi    t0, t0, 4
        csrw    mepc, t0
        mret
1:      csrr    s1, mstatus
        srli    s1, s1, 11
        andi    s1, s1, 3           # MPP
        la      a0, m_cause
        mv      a1, s0
        call    show
        la      a0, m_mpp
        mv      a1, s1
        call    show
        la      a0, m_mtval
        csrr    a1, mtval
        call    showln
        bnez    s1, 2f
        j       pass                # the trap came from U-mode: done
2:      li      t0, 1 << 21
        csrc    mstatus, t0         # TW = 0 again
        csrci   mip, 1 << 1         # SSIP = 0: nothing pending any more
        li      t0, 3 << 11
        csrc    mstatus, t0         # MPP = U
        la      t0, u_main
        csrw    mepc, t0
        mret

        .section .rodata
m_woke:  .string "S-mode: wfi returned with TW = 0\n"
m_tw:    .string "M-mode: ecall from S-mode, TW set to 1\n"
m_cause: .string "M-mode: mcause = "
m_mpp:   .string ", MPP = "
m_mtval: .string ", mtval = "

        .include "exit.S"
```

</details>

The first line shows a `wfi` that returned without taking an interrupt. The supervisor software interrupt was enabled in `mie` and pending, which is enough to wake the hart, but SIE was 0, so S-mode did not take it and simply carried on. The third line is the same `wfi` with TW = 1: QEMU raised the illegal-instruction exception at once, which the specification allows, and MPP = 1 shows that it came from S-mode. The last line is the `wfi` in U-mode with TW back at 0, refused all the same because the hart has S-mode.

<Quiz id="q7" />

## Exercise: hand the machine to U-mode {#exercise}

Change the firmware so that it drops straight to U-mode instead of S-mode, keeping the S-mode handler for delegated traps. Predict the output before you run it. Two questions guide the change: which value MPP needs, and who can now set `stvec`.

> [!SOLUTION] Show solution
>
> 1. U-mode has code 00, so the firmware clears both MPP bits and does not set bit 11 afterwards.
> 2. `stvec` is an S-mode CSR, so U-mode cannot write it. M-mode writes it during setup instead, next to `mtvec`.
> 3. The setup of `user.S`: `stvec` is written next to the PMP lines, and only the clearing half of the MPP sequence remains:
>
> ```asm id="user-change"
>         la      t0, s_trap
>         csrw    stvec, t0           # U-mode cannot write stvec, so M-mode does
>         li      t0, -1
>         csrw    pmpaddr0, t0        # PMP entry 0: all of memory
>         li      t0, 0x0f
>         csrw    pmpcfg0, t0         # R, W and X for S-mode and U-mode
>         li      t0, 3 << 11
>         csrc    mstatus, t0         # MPP = 00, U-mode
> ```
>
>    The `mret` now goes to `u_main` (`la t0, u_main` before `csrw mepc`), which is the old `s_main` without its two `stvec` lines, and its messages say U-mode.
>
> 4. The prediction: the first `csrr` traps into M-mode with MPP = 0, the second is delegated to S-mode with SPP = 0, the code of U. A trap from U-mode may go to S-mode, because S-mode is more privileged. The run agrees:
>
> ```text id="user-out"
> now in U-mode
> trap in M-mode
>   mcause = 0x2
>   MPP    = 0x0
>   mepc - probe = 0x0
> back in U-mode
> trap in S-mode
>   scause = 0x2
>   SPP    = 0x0
> ```

Every trap in this chapter was an illegal instruction. [Traps I](/riscv-trap-causes) lists the other causes a hart can report, what `mepc` and `mtval` hold for each, and the full rules for which mode takes a trap.
