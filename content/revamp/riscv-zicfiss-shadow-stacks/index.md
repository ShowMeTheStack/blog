---
title: "RISC-V Shadow Stacks: the Zicfiss Extension"
slug: "riscv-zicfiss-shadow-stacks"
date: "2026-12-23"
updated: "2026-12-23"
description: "How RISC-V protects return addresses in hardware: the ssp register, sspush and sspopchk, the shadow-stack page type that ordinary stores cannot write, the enable bits for each privilege mode, stack switching with ssamoswap, a QEMU run that catches an overflow, the hardware cost and a comparison with Intel CET."
tags: [hardware-security, risc-v, control-flow-integrity, shadow-stack, zicfiss, return-oriented-programming, page-tables]
series: "Hardware Security"
series_order: 63
teaches: [hws-ssp-csr, hws-sspush-sspopchk, hws-shadow-stack-pages, hws-ssamoswap, hws-sse-enables]
mentions: [hws-shadow-stack-concept, sv39-pte-format, hws-software-check-exception]
prerequisites: [riscv-zicfilp-landing-pads]
merged_from: []
---

A function that calls other functions must keep its own return address somewhere while it runs, and on RISC-V that place is the ordinary stack. A buffer overflow that reaches the saved copy can then choose where the function returns, which is the first step of return-oriented programming. The Zicfiss extension gives each protected function a second copy of its return address, on a shadow stack that ordinary stores cannot write, and compares the two copies before the function returns.

This chapter covers the shadow-stack pointer `ssp`, the instructions `sspush`, `sspopchk`, `ssrdp` and `ssamoswap`, the shadow-stack page type in the page tables, the enable bit for each privilege mode, a bare-metal run on QEMU in which the check catches an overflow, stack switching, the hardware cost measured on an open core, and a comparison with Intel CET.

**Prerequisites:** [control-flow integrity](/control-flow-integrity-principles) for the idea of a shadow stack and the difference between forward and backward edges, [RISC-V landing pads](/riscv-zicfilp-landing-pads#software-check) for the software-check exception, and [Sv39 page tables](/riscv-sv39-page-tables#rwx) for the R, W and X bits of a page-table entry.

## Two copies of the return address {#two-copies}

A call on RISC-V is a `jal` or `jalr` that writes the return address into the link register `ra` (`x1`). A **leaf** function, one that calls nothing, can leave the return address in `ra` until it returns, and no store can reach it there. A **non-leaf** function overwrites `ra` with its own calls, so its prologue saves `ra` on the stack and its epilogue loads it back before `ret`. The saved copy sits in the same memory as the function's local arrays, which is why an overflow of a local buffer can rewrite it.

A [shadow stack](/control-flow-integrity-principles#shadow-stacks) keeps a second copy of each saved return address in memory that the program's ordinary stores cannot write. Zicfiss leaves the work to software: the compiler adds one instruction to the prologue of each non-leaf function and one to its epilogue.

- `sspush ra` in the prologue moves the shadow-stack pointer down by one entry and stores `ra` there.
- `sspopchk` in the epilogue loads the shadow copy, compares it with the return address that was just reloaded from the regular stack, and raises an exception if they differ.

Here is the check on a small example, on RV64 where an entry is 8 bytes. A non-leaf function is entered with `ra` = `0x10254` and `ssp` = `0x201000`. The prologue's `sspush ra` stores `0x10254` at `0x200FF8` and sets `ssp` to `0x200FF8`; the next instructions save the same value on the regular stack. A buffer overflow in the function's body now overwrites the regular-stack copy with `0x10232`. The epilogue reloads `0x10232`, and `sspopchk` loads `0x10254` from `0x200FF8`. The two differ, so the hart raises a software-check exception (cause 18) with the value 3, "shadow stack fault", in the trap value register `xtval`. `ssp` stays at `0x200FF8`, because it moves only when the check passes. Without the overflow the values match, `ssp` returns to `0x201000` and the return goes ahead.

![Two stacks drawn side by side. On the left, the regular stack with the caller's frame, the saved return address, which an overflow changed from 0x10254 to 0x10232, and the local buffer below it. On the right, the shadow stack on a shadow-stack page, holding 0x10254 at address 0x200FF8, where ssp points. An arrow between the two copies is marked as not equal, and the note says sspopchk raises cause 18 with xtval 3 and leaves ssp at 0x200FF8 unchanged.](figures/two-stacks.svg)

*Figure 1. The worked example. The overflow can write the regular stack but not the shadow-stack page, so the comparison in `sspopchk` catches the change.*

Two words from the specification will appear throughout. The **regular stack** is the ordinary stack that `sp` points to, and the **shadow stack** is the second stack that `ssp` points to. Zicfiss protects **backward edges**, the returns. Forward edges, indirect jumps and calls, are the job of [landing pads](/riscv-zicfilp-landing-pads).

## The shadow-stack pointer {#ssp}

`ssp` is a control and status register at address `0x011`. It is unprivileged and read-write, so user code may read and write it when shadow stacks are enabled for user mode. It is always as wide as XLEN in the current mode, so there is no high half on RV32. Bits 1 and 0 always read as zero, and on a machine where user and supervisor XLEN can never be 32, bit 2 does too, so an RV64-only `ssp` is always a multiple of 8.

`ssp` holds the address of the last entry stored, the top of the shadow stack. The shadow stack grows downwards like the regular stack, and every entry is XLEN bits wide: 8 bytes on RV64 and 4 bytes on RV32. This is the compact layout of [the CFI principles chapter](/control-flow-integrity-principles#shadow-stacks), with a pointer of its own. An empty shadow stack therefore has `ssp` equal to the address just above its highest slot. In the QEMU run later in this chapter the shadow stack is the 4 KiB page at virtual addresses `0x200000` to `0x200FFF`, and the empty stack has `ssp` = `0x201000`, the same value as in the example above.

Reading or writing `ssp` with a CSR instruction is checked against the enable bits that [a later section](#enables) explains:

- Below M-mode with `menvcfg.SSE` = 0, the access raises an illegal-instruction exception.
- In U-mode with `senvcfg.SSE` = 0, it raises an illegal-instruction exception.
- In VS-mode with `henvcfg.SSE` = 0, or in VU-mode with `henvcfg.SSE` or `senvcfg.SSE` equal to 0, it raises a virtual-instruction exception.
- Otherwise the access is allowed. M-mode may always access `ssp`, which is how firmware or a kernel prepares a shadow stack before it turns the checks on.

## sspush, sspopchk and ssrdp {#push-pop}

Table 1 lists the instructions. All of them except `ssamoswap` reuse encodings from the may-be-operation extensions Zimop and Zcmop, which [the next section](#mop) explains.

| Instruction | Encoding | Effect when shadow stacks are active |
|---|---|---|
| `sspush x1`, `sspush x5` | MOP.RR.7 | store the register at `ssp` − XLEN/8, then subtract XLEN/8 from `ssp` |
| `c.sspush x1` | C.MOP.1 | the same as `sspush x1`, in 16 bits |
| `sspopchk x1`, `sspopchk x5` | MOP.R.28 | load the entry at `ssp`; if it differs from the register, raise a software-check exception with `xtval` = 3; otherwise add XLEN/8 to `ssp` |
| `c.sspopchk x5` | C.MOP.5 | the same as `sspopchk x5`, in 16 bits |
| `ssrdp rd` | MOP.R.28, `rs1` = `x0` | copy `ssp` into `rd` (`rd` may not be `x0`) |
| `ssamoswap.w`, `ssamoswap.d` | AMO, funct5 = `01001` | atomically swap a register with a shadow-stack word |

*Table 1. The Zicfiss instructions.*

Three details of the table matter in interviews. Only `x1` and `x5` can be pushed or checked, because those are the two link registers of the calling convention, the ones the return-address predictor already treats as returns. `sspush` changes `ssp` only if its store succeeds, and `sspopchk` changes `ssp` only if its load succeeds and the values match, so a faulting instruction can be restarted after the handler has dealt with it. And the [software-check exception](/riscv-zicfilp-landing-pads#software-check) from `sspopchk` has lower priority than a load, store or AMO access fault, so a bad `ssp` is reported as the access fault.

GCC emits these instructions when it is given the extension and asked for return protection. The test function calls another function twice, so it is a non-leaf function:

```c title="toy.c"
long leaf(long x);                      /* defined elsewhere */
long twice(long x) { return leaf(x) + leaf(x + 1); }
```

```sh id="cfi-cmd"
riscv64-linux-gnu-gcc -O2 -march=rv64gc_zicfiss -fcf-protection=return -c toy.c
riscv64-linux-gnu-objdump -d toy.o
```

```text id="cfi-out"
0000000000000000 <twice>:
   0:	ce104073          	sspush	ra
   4:	1101                	addi	sp,sp,-32
   6:	ec06                	sd	ra,24(sp)
   8:	e822                	sd	s0,16(sp)
   a:	e426                	sd	s1,8(sp)
   c:	842a                	mv	s0,a0
   e:	00000097          	auipc	ra,0x0
  12:	000080e7          	jalr	ra # e <twice+0xe>
  16:	84aa                	mv	s1,a0
  18:	00140513          	addi	a0,s0,1
  1c:	00000097          	auipc	ra,0x0
  20:	000080e7          	jalr	ra # 1c <twice+0x1c>
  24:	6442                	ld	s0,16(sp)
  26:	62e2                	ld	t0,24(sp)
  28:	9526                	add	a0,a0,s1
  2a:	64a2                	ld	s1,8(sp)
  2c:	6105                	addi	sp,sp,32
  2e:	cdc2c073          	sspopchk	t0
  32:	8282                	jr	t0
```

The first instruction pushes `ra` on the shadow stack, and the third saves it on the regular stack. Each `auipc` and `jalr` pair is a `call leaf` whose offset the linker fills in later. The epilogue reloads the return address into `t0` (`x5`) instead of `ra`, checks it with `sspopchk t0` and returns with `jr t0`. Using `x5` keeps the return visible to the return-address predictor, since a `jalr` through `x5` with `rd` = `x0` counts as a return just as one through `x1` does, and it is what allows the 16-bit `c.sspopchk x5` on a core with Zcmop. With Zicfilp added to the `-march` string and `-fcf-protection=full`, GCC also places the `lpad` instructions of [the previous chapter](/riscv-zicfilp-landing-pads#compiler). The function `leaf` would get no shadow-stack code at all.

The two 32-bit words in the disassembly can be checked against the encoding. `sspush` has funct7 = `1100111`, `rs2` = the pushed register, `rs1` = 0, funct3 = `100`, `rd` = 0 and the SYSTEM opcode `1110011`. With `rs2` = 1 the fields give the word `ce104073`. `sspopchk` has the 12-bit field `110011011100` where an I-type instruction has its immediate, `rs1` = the checked register, funct3 = `100` and `rd` = 0, so `sspopchk t0`, with `rs1` = 5, is `cdc2c073`, and `sspopchk ra` would be `cdc0c073`.

<Quiz id="q1" />

<Quiz id="q2" />

## Running on cores without Zicfiss {#mop}

The Zimop extension reserves 32 one-source encodings, `mop.r.0` to `mop.r.31`, and 8 two-source encodings, `mop.rr.0` to `mop.rr.7`, for later extensions. Until an extension gives one a meaning, it simply writes 0 to its destination register. Zcmop does the same for eight 16-bit encodings, which have no effect at all. Zicfiss takes some of these encodings (Table 1). On a core that implements Zimop (and Zcmop for the 16-bit forms), when Zicfiss is absent, or present but not enabled in the current mode, its instructions fall back to the may-be-operation behaviour:

- `sspush` and `sspopchk` write 0 to `x0`, which changes nothing, so a protected binary runs unprotected on a core that has Zimop but not Zicfiss.
- `ssrdp` writes 0 to its destination. Software tests for active shadow stacks with `ssrdp t0` followed by `beqz t0`, and for that reason an operating system must never place a shadow stack at address 0.
- `ssamoswap` is a new AMO with no fallback. Below M-mode, where shadow stacks are not enabled, it raises an illegal-instruction exception (a virtual-instruction exception inside a virtual machine).

One binary can therefore carry the checks on every core with Zimop, and each system decides whether to turn them on. A core without Zimop, which includes many cores designed before the RVA23 profile made Zimop mandatory, treats these encodings as illegal instructions, and the specification does not support running such binaries there. The specification adds rules for mixing code. Compilers should mark each object file built with Zicfiss instructions, for example in its ELF attributes. The linker should mark the executable only if every object in it is marked, and the dynamic loader should enable shadow stacks only if the program and every shared library it loads are marked. If a running program later loads an unmarked library with `dlopen()`, the loader must either refuse it or turn shadow stacks off for the program, and the specification strongly recommends refusing.

## Shadow-stack pages {#ss-pages}

A shadow stack is only useful if the attacker's stores cannot reach it. Physical memory protection cannot provide that, because it grants read and write permission to a range of addresses and cannot tell an `sd` apart from an `sspush`. Zicfiss uses the page tables instead. A Sv39 leaf entry has three permission bits, and the combination R = 0, W = 1, X = 0 had always been reserved, because a page that can be written but not read made no sense. Zicfiss gives that combination a meaning: when `menvcfg.SSE` = 1 it marks a **shadow-stack page** (an SS page). When `menvcfg.SSE` = 0 it stays reserved and any access to such a page raises a page fault. For a guest's own page tables, `henvcfg.SSE` plays the same role.

![A table of the eight values of the X, W and R bits of a page-table entry. Six rows are the usual pointer and leaf types. The row X = 0, W = 1, R = 0 is highlighted: reserved when menvcfg.SSE is 0, a shadow-stack page when it is 1. Beside it, three boxes list who may touch a shadow-stack page: sspush, c.sspush and ssamoswap may write it; every load may read it; ordinary stores, AMOs, cache-block operations and instruction fetches fault. The row X = 1, W = 1, R = 0 stays reserved.](figures/pte-encoding.svg)

*Figure 2. The permission bits of a page-table entry. The pattern W without R becomes the shadow-stack page type.*

The rules for an SS page and for the shadow-stack instructions are these.

- **Writes.** Only `sspush`, `c.sspush` and `ssamoswap` may write an SS page. Any other store or AMO raises a store/AMO **access fault** (cause 7), and so does a cache-block operation (`cbo.*`). An instruction fetch from an SS page raises an instruction access fault.
- **Reads.** Every instruction that only loads may read an SS page, so debuggers, profilers and unwinders can inspect the saved return addresses. The `MXR` bit has no effect on this.
- **Where the shadow-stack instructions may go.** They may access only SS pages. On a read-only page (R = 1, W = 0, X = 0) they raise a store/AMO **page fault** (cause 15). On every other kind of page they raise a store/AMO access fault.
- **How their faults are reported.** A fault from a shadow-stack instruction is always reported as a store/AMO fault, even for `sspopchk`, which only reads.
- **Alignment and memory type.** If `ssp` is not a multiple of XLEN/8, the shadow-stack instructions raise a store/AMO access fault rather than a misaligned-address exception. The memory must be idempotent, PMP must grant both read and write, and `ssamoswap` also needs memory that supports AMO swaps; otherwise the result is again a store/AMO access fault.
- **No translation, no shadow stack.** If `satp.MODE` is Bare and the effective mode is below M, every shadow-stack access raises a store/AMO access fault. In M-mode, any memory access by `ssamoswap` raises a store/AMO access fault.
- **The usual checks still apply.** The `U` bit and `sstatus.SUM` work as for any other access.

The choice between access faults and page faults is deliberate. A page fault tells the kernel that it may be able to fix the problem and retry, for example by reading a page in from disk. An ordinary store into a shadow stack can never be fixed, so it is an access fault, and the kernel can treat it as fatal without decoding the faulting instruction. Shadow-stack instructions on a read-only page raise a page fault for one good reason, copy-on-write: after `fork()` the kernel marks the shadow-stack pages read-only, the first `sspush` faults, and the handler copies the page and maps the copy as an SS page again. Reporting `sspopchk` faults as stores keeps this distinction intact. If they were reported as load page faults, a kernel could treat a shadow-stack access to a truly read-only page as recoverable and retry it forever.

The page type protects a virtual mapping, and the physical memory behind it may have other mappings. The specification therefore makes the operating system responsible for two more things. No other writable mapping of the same physical pages may exist, or an attacker could write the shadow stack through the alias. And each shadow stack should have a guard page, a page the process cannot access, at each end, so that an overflow or underflow of one shadow stack faults instead of running into another.

<Quiz id="q3" />

<Quiz id="q4" />

> [!DEEPER] Going deeper
> Two corner cases come up in design reviews. First, a fast core may forward data from a store in its store buffer to a later load before it has looked at the store's page-table entry. An ordinary store to an SS page will fault, but until it does, its data could be forwarded to a following `sspopchk`, which would then compare against the attacker's value during a transient window. The specification therefore allows implementations to block forwarding from non-shadow-stack stores to `sspopchk`. Second, Zicfiss changes only the single-stage and VS-stage page tables. In a hypervisor's G-stage tables the pattern W without R stays reserved, and a shadow-stack instruction needs read and write permission there, or it raises a store/AMO guest-page fault (cause 23). A hypervisor therefore cannot yet mark a guest's shadow stack in its own tables, and the specification mentions that a future extension may add such an encoding.

## Turning shadow stacks on {#enables}

Zicfiss is enabled separately for each privilege mode, and the bit that controls each mode lives in the environment-configuration register of the mode above it. The specification writes the result as `xSSE` for the current mode. Each `SSE` field is bit 3 of its register, `menvcfg`, `senvcfg` or `henvcfg`.

![A diagram with one row per privilege mode and the bit that decides xSSE. M-mode: always 0, no shadow stack. S or HS-mode: menvcfg.SSE. VS-mode: henvcfg.SSE. U or VU-mode: senvcfg.SSE. A note says that each SSE field is bit 3 of its register, that clearing menvcfg.SSE makes senvcfg.SSE and henvcfg.SSE read as zero, and that without S-mode shadow stacks are off in both M and U.](figures/enables.svg)

*Figure 3. Which bit enables shadow stacks in each mode.*

| Current mode | `xSSE` comes from |
|---|---|
| M | always 0 |
| S or HS | `menvcfg.SSE` |
| VS | `henvcfg.SSE` |
| U or VU | `senvcfg.SSE` |

*Table 2. The enable bit for each mode, on a hart that implements S-mode.*

`menvcfg.SSE` is the master switch. While it is 0, the 32-bit Zicfiss instructions in S-mode and below behave as Zimop defines them and the 16-bit ones as Zcmop defines them, the pattern R = 0, W = 1, X = 0 is reserved in S-stage and VS-stage page tables, `ssamoswap` raises an illegal-instruction exception, and `senvcfg.SSE` and `henvcfg.SSE` read as 0. A change to an `SSE` bit takes effect at once, without an `sfence.vma`.

Two consequences matter for real systems. A kernel enables shadow stacks for each user process separately, by setting `senvcfg.SSE` when it switches to a process that was built with Zicfiss, so old programs keep running unprotected. A kernel that was not itself compiled with Zicfiss can still enable it for its user programs. The second consequence is that **M-mode is never protected**: `xSSE` is always 0 there, and on a hart without S-mode it is 0 in U-mode too. A microcontroller with only M and U modes therefore cannot use Zicfiss at all; the specification says that such support may come in a future extension.

<Quiz id="q5" />

## Watching the check on QEMU {#qemu-run}

QEMU models Zicfiss, so the worked example can be run. The program below starts in M-mode on QEMU's virt machine with no firmware. It builds an Sv39 page table that maps its own code and data, the serial port, and one 4 KiB shadow-stack page at virtual address `0x200000`, whose entry has V, W, A and D set and R and X clear. It then runs a series of short tests, each in M-mode or S-mode, and every test ends in a trap back to M-mode, which prints the cause (`mcause`) and trap value (`mtval`) and goes on to the next test.

The toy victim is written as GCC would compile it: a non-leaf function with `sspush` in its prologue and `sspopchk` in its epilogue. It copies `n` bytes into a 16-byte local buffer and never checks `n`. The assembler on this machine is older than Zicfiss, so the program defines `sspush_ra` and `sspopchk_ra` as macros that emit the encodings of `sspush ra` and `sspopchk ra`.

```asm id="victim"
victim:
        sspush_ra                       # shadow copy of ra
        addi sp, sp, -32
        sd   ra, 24(sp)                 # regular copy, above the buffer
        mv   a2, a1
        mv   a1, a0
        addi a0, sp, 8                  # buf = sp+8 ... sp+23
        call copy                       # the bug: n is never checked
        ld   ra, 24(sp)
        addi sp, sp, 32
check:  sspopchk_ra                     # ra must equal the shadow copy
        ret
```

The buffer occupies bytes 8 to 23 of the frame and the saved `ra` occupies bytes 24 to 31. The honest test copies 16 bytes. The attack test copies 24 bytes of `0x44`, so the last 8 overwrite the saved return address with `0x4444444444444444`. The tests run first with `menvcfg.SSE` = 0 and then with `menvcfg.SSE` = 1 and `ssp` = `0x201000`. The output:

```text id="out-tests"
probe    ssrdp gives 0x0
mswap    trap: mcause 7, mtval 0x0
--- menvcfg.SSE = 0
probe    ssrdp gives 0x0
attack   trap: mcause 12, mtval 0x4444444444444444, mepc 0x4444444444444444
store    trap: mcause 15, mtval 0x200ff8
--- menvcfg.SSE = 1, ssp = 0x201000
probe    ssrdp gives 0x201000
honest   returned, ssrdp gives 0x201000
         an ordinary load of slot 0x200ff8 gives back1: yes
attack   trap: mcause 18, mtval 0x3, at check, ssp 0x200ff8
store    trap: mcause 7, mtval 0x200ff8
```

Each line matches a rule from the earlier sections.

1. In M-mode `ssrdp` gives 0, because shadow stacks are never active there, and `ssamoswap` raises a store/AMO access fault (cause 7). QEMU leaves `mtval` at 0 for this fault, which the specification permits.
2. With `menvcfg.SSE` = 0, `sspush` and `sspopchk` do nothing. The attack works: `ret` jumps to the overwritten address `0x4444444444444444`, and the fault comes only afterwards, as an instruction page fault (cause 12) at that address, because it is not a valid Sv39 address. The return itself was hijacked.
3. With `menvcfg.SSE` = 0, the pattern R = 0, W = 1, X = 0 is still reserved, so an ordinary store to the page raises a store/AMO page fault (cause 15).
4. With `menvcfg.SSE` = 1, `ssrdp` returns `ssp`. The honest call returns normally, `ssp` is back at `0x201000`, and an ordinary load of the slot at `0x200FF8` reads the return address that `sspush` left there, which the program checks against `back1`, the label just after the call.
5. The same attack is now stopped at `check`, the `sspopchk`, before the `ret`: cause 18 with `mtval` = 3, and `ssp` still points at `0x200FF8`, the entry that did not match. The hijacked return never happens.
6. The same ordinary store to the same page is now a store/AMO access fault (cause 7), the fatal kind.

QEMU, which runs this program, lets `sspush` write an ordinary read-write page without a fault, so the run does not test the rule that shadow-stack instructions may only touch SS pages. A core that follows the specification raises a store/AMO access fault there.

<details><summary>Full program</summary>

```asm title="ss.S"
# Zicfiss on QEMU's virt machine, run with no firmware. M mode builds an
# Sv39 page table with one shadow-stack page, then runs short tests in M
# and S mode, first with menvcfg.SSE = 0 and then with SSE = 1. Each
# test ends with ecall; every trap comes back to M mode, which prints
# the cause and goes on with the next test.
        .equ UART, 0x10000000
        .equ MENVCFG, 0x30a
        .equ SSP, 0x011                 # the shadow stack pointer CSR
        .equ SSE, 1 << 3                # menvcfg.SSE
        .equ SSPHYS, 0x80200000         # RAM for the shadow-stack page,
        .equ SSPAGE, 0x200000           # mapped here: PTE R=0 W=1 X=0
        .equ SSTOP, 0x201000            # an empty stack: ssp = page end
        .equ STOKEN, 0x2007f8           # top slot of a second stack
        .equ MODE_M, 3 << 11            # mstatus.MPP values
        .equ MODE_S, 1 << 11

# Zicfiss instructions by encoding (this assembler predates them)
        .macro sspush_ra                # sspush x1
        .insn r 0x73, 4, 0x67, x0, x0, x1
        .endm
        .macro sspopchk_ra              # sspopchk x1
        .insn i 0x73, 4, x0, x1, -804   # imm 0xcdc
        .endm
        .macro ssrdp reg                # ssrdp rd
        .insn i 0x73, 4, \reg, x0, -804
        .endm
        .macro ssamoswap_d rd, rs2, rs1 # ssamoswap.d rd, rs2, (rs1)
        .insn r 0x2f, 3, 0x24, \rd, \rs1, \rs2
        .endm

        .macro say str                  # print a string literal
        la   a0, 99f
        call puts
        .pushsection .rodata
99:     .string "\str"
        .popsection
        .endm

        .macro test label, mode         # run one test in M or S mode
        la   a0, \label
        li   a1, \mode
        call run
        li   t0, SSTOP                  # reset ssp after every test
        csrw SSP, t0
        .endm

        .option norvc
        .section .text.init
        .globl _start
_start:
        la   sp, _stack_top
        la   t0, mtrap
        csrw mtvec, t0
        li   t0, -1                     # PMP entry 0: all memory, RWX,
        csrw pmpaddr0, t0               # so that S mode may run
        li   t0, 0x1f
        csrw pmpcfg0, t0
        call build_tables
        la   t0, root                   # satp: Sv39, root table
        srli t0, t0, 12
        li   t1, 8 << 60
        or   t0, t0, t1
        csrw satp, t0
        sfence.vma
        test t_probe, MODE_M
        test t_mswap, MODE_M
        say  "--- menvcfg.SSE = 0\n"
        test t_probe, MODE_S
        test t_attack, MODE_S
        test t_store, MODE_S
        li   t0, SSE                    # switch shadow stacks on for S
        csrs MENVCFG, t0
        say  "--- menvcfg.SSE = 1, ssp = 0x201000\n"
        test t_probe, MODE_S
        test t_honest, MODE_S
        test t_attack, MODE_S
        test t_store, MODE_S
        test t_switch, MODE_S
        j    pass

# ---------------------------------------------------------------- the toy
# victim(src, n) copies n bytes into a 16-byte local buffer and never
# checks n. It calls copy, so it is not a leaf and must spill ra.
victim:
        sspush_ra                       # shadow copy of ra
        addi sp, sp, -32
        sd   ra, 24(sp)                 # regular copy, above the buffer
        mv   a2, a1
        mv   a1, a0
        addi a0, sp, 8                  # buf = sp+8 ... sp+23
        call copy                       # the bug: n is never checked
        ld   ra, 24(sp)
        addi sp, sp, 32
check:  sspopchk_ra                     # ra must equal the shadow copy
        ret

copy:                                   # copy(dst, src, n), a leaf
        beqz a2, 2f
1:      lbu  t0, 0(a1)
        sb   t0, 0(a0)
        addi a0, a0, 1
        addi a1, a1, 1
        addi a2, a2, -1
        bnez a2, 1b
2:      ret

# ---------------------------------------------------------------- tests
t_probe:                                # what does ssrdp give here?
        say  "probe    ssrdp gives "
        ssrdp a0
        call puthex
        say  "\n"
        ecall

t_mswap:                                # ssamoswap is refused in M mode
        say  "mswap    "
        li   t0, SSPHYS + 0x800         # M mode: no translation
        ssamoswap_d x0, t0, t0
        say  "no trap\n"
        ecall

t_honest:                               # a call with 16 bytes: fits
        say  "honest   "
        la   a0, input
        li   a1, 16
        call victim
back1:  say  "returned, ssrdp gives "
        ssrdp a0
        call puthex
        li   t0, SSTOP - 8
        ld   s0, 0(t0)                  # loads may read a shadow page
        say  "\n         an ordinary load of slot 0x200ff8 gives back1: "
        la   a0, yes
        la   t1, back1
        beq  s0, t1, 1f
        la   a0, no
1:      call puts
        ecall

t_attack:                               # a call with 24 bytes: overflow
        say  "attack   "
        la   a0, input
        li   a1, 24
        call victim
        say  "returned normally\n"
        ecall

t_store:                                # ordinary store to the SS page
        say  "store    "
        li   t0, SSTOP - 8
        sd   zero, 0(t0)
        say  "no trap\n"
        ecall

t_switch:                               # switch to stack B, then again
        li   t0, STOKEN                 # B's checkpoint: value = address
        ssamoswap_d x0, t0, t0
        li   a0, STOKEN
        call switch
        say  "switch   to B: ssp "
        ssrdp a0
        call puthex
        say  ", A's slot 0x200ff8 holds "
        li   t0, SSTOP - 8
        ld   a0, 0(t0)
        call puthex
        say  "\n         to B again: "
        li   a0, STOKEN
        call switch                     # B's checkpoint was used up
        say  "no trap\n"
        ecall

# switch(a0 = checkpoint on the new stack): the sequence the Zicfiss
# chapter of the ISA manual gives, with XLEN/8 = 8 on RV64.
switch:
        mv   t1, ra                     # keep the return address
        ssrdp ra
        beqz ra, 2f                     # Zicfiss not active: skip
        ssamoswap_d ra, x0, a0          # ra = [a0], [a0] = 0
        beq  ra, a0, 1f                 # a legal checkpoint holds a0
        unimp                           # else crash
1:      addi ra, ra, 8                  # pop the checkpoint
        csrrw ra, SSP, ra               # swap: ssp = new, ra = old
        addi ra, ra, -8
        ssamoswap_d x0, ra, ra          # checkpoint on the old stack
2:      mv   ra, t1
        ret

# ---------------------------------------------------------------- M mode
# run(a0 = test, a1 = mode): enter the test with mret. The test ends
# with ecall, and every trap returns to run's caller through mtrap.
run:
        addi sp, sp, -16
        sd   ra, 8(sp)
        csrw mscratch, sp
        csrw mepc, a0
        li   t0, MODE_M
        csrc mstatus, t0
        csrs mstatus, a1
        mret

mtrap:
        csrr sp, mscratch               # back on run's frame
        csrr s1, mcause
        li   t0, 9                      # ecall from S: test finished
        beq  s1, t0, 6f
        li   t0, 11                     # ecall from M: test finished
        beq  s1, t0, 6f
        say  "trap: mcause "
        mv   a0, s1
        call putdec
        li   t0, 2                      # illegal instruction: no mtval
        beq  s1, t0, 7f
        say  ", mtval "
        csrr a0, mtval
        call puthex
        li   t0, 18                     # a shadow stack fault:
        bne  s1, t0, 8f                 # where, and what is ssp now?
        csrr t0, mepc
        la   t1, check
        bne  t0, t1, 8f
        say  ", at check, ssp "
        csrr a0, SSP
        call puthex
8:      li   t0, 12                     # instruction page fault: where
        bne  s1, t0, 7f
        say  ", mepc "
        csrr a0, mepc
        call puthex
7:      say  "\n"
6:      ld   ra, 8(sp)
        addi sp, sp, 16
        ret

build_tables:                           # Sv39
        la   t0, root
        la   t1, l1lo
        srli t2, t1, 2
        ori  t2, t2, 1
        sd   t2, 0(t0)                  # root[0] -> l1lo: VA 0 to 1 GiB
        la   t3, l1hi
        srli t2, t3, 2
        ori  t2, t2, 1
        sd   t2, 16(t0)                 # root[2] -> l1hi: VA 0x80000000 up
        li   t2, (0x80000000 >> 2) | 0xcf
        sd   t2, 0(t3)                  # 2 MiB of code and data, V R W X A D
        li   t2, (UART >> 2) | 0xc7
        sd   t2, 1024(t1)               # l1lo[128]: 2 MiB at UART, V R W A D
        la   t3, l0
        srli t2, t3, 2
        ori  t2, t2, 1
        sd   t2, 8(t1)                  # l1lo[1] -> l0: VA 0x200000
        li   t2, (SSPHYS >> 2) | 0xc5
        sd   t2, 0(t3)                  # l0[0]: V W A D, the shadow stack
        ret

# ---------------------------------------------------------------- output
puts:                                   # a0 = string
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec:                                 # a0 < 100
        li   t0, UART
        li   t1, 10
        bltu a0, t1, 1f
        divu t2, a0, t1
        remu a0, a0, t1
        addi t2, t2, '0'
        sb   t2, 0(t0)
1:      addi a0, a0, '0'
        sb   a0, 0(t0)
        ret

puthex:                                 # 0x and the digits, no zeros
        li   t0, UART                   # in front
        li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60                     # shift of the next digit
        li   t3, 0                      # 1 once a digit is printed
1:      srl  t1, a0, t2
        andi t1, t1, 15
        or   t4, t1, t3
        seqz t5, t2
        or   t4, t4, t5
        beqz t4, 3f                     # leading zero: skip
        li   t3, 1
        li   t4, 10
        bltu t1, t4, 2f
        addi t1, t1, 'a' - '0' - 10
2:      addi t1, t1, '0'
        sb   t1, 0(t0)
3:      addi t2, t2, -4
        bgez t2, 1b
        ret

        .include "exit.S"

        .section .rodata
input:  .fill 24, 1, 0x44               # 24 bytes of 0x44
yes:    .string "yes\n"
no:     .string "no\n"

        .section .bss
        .align 12
root:   .space 4096
l1lo:   .space 4096
l1hi:   .space 4096
l0:     .space 4096
```

</details>

## Switching shadow stacks {#switching}

A program sometimes needs more than one stack. Each thread has its own, a coroutine library keeps one per coroutine, and a kernel switches stacks whenever it changes tasks. With shadow stacks the switch must change `ssp` as well as `sp`. Saving the old `ssp` in a context structure in ordinary memory would give an attacker who can write that structure control over which shadow stack is used next, and through it over the return addresses, the hole that [the CFI principles chapter](/control-flow-integrity-principles#traps) pointed out.

Zicfiss keeps the saved pointer on the shadow stack itself. Before leaving a shadow stack, software stores a **checkpoint** on it, an entry whose value is its own address: a checkpoint at address X holds X. Only shadow-stack instructions can write a shadow-stack page, so an attacker cannot forge a checkpoint, and a switch to a stack can check that its top slot really holds one. The instruction that does the check and the update together is `ssamoswap`, an atomic swap restricted to SS pages: `ssamoswap.d rd, rs2, (rs1)` loads the doubleword at the address in `rs1` into `rd` and stores `rs2` there in one atomic step.

The ISA manual gives the following switch sequence, which the QEMU program uses as its `switch` function. `a0` holds the address of the checkpoint on the new stack.

```asm id="switch"
switch:
        mv   t1, ra                     # keep the return address
        ssrdp ra
        beqz ra, 2f                     # Zicfiss not active: skip
        ssamoswap_d ra, x0, a0          # ra = [a0], [a0] = 0
        beq  ra, a0, 1f                 # a legal checkpoint holds a0
        unimp                           # else crash
1:      addi ra, ra, 8                  # pop the checkpoint
        csrrw ra, SSP, ra               # swap: ssp = new, ra = old
        addi ra, ra, -8
        ssamoswap_d x0, ra, ra          # checkpoint on the old stack
2:      mv   ra, t1
        ret
```

The QEMU program tries it with two stacks on the same page. Stack A is the one in use, empty, with `ssp` = `0x201000`. Stack B occupies the lower half of the page, so its highest slot is `0x2007F8`. The program first creates B's checkpoint with `ssamoswap.d x0, t0, (t0)` and `t0` = `0x2007F8`, which stores `0x2007F8` at `0x2007F8`. Then it calls `switch` with `a0` = `0x2007F8`:

1. `ssrdp ra` gives `0x201000`, which is not 0, so Zicfiss is active.
2. `ssamoswap.d ra, x0, (a0)` loads `0x2007F8` into `ra` and writes 0 into the slot, consuming the checkpoint.
3. `ra` equals `a0`, so the checkpoint is legal. Adding 8 gives `0x200800`, the value of `ssp` once the checkpoint has been popped.
4. `csrrw` writes `0x200800` into `ssp` and puts the old value `0x201000` into `ra`.
5. Subtracting 8 gives `0x200FF8`, and the last `ssamoswap.d` stores `0x200FF8` at `0x200FF8`, a checkpoint on A, ready for a later switch back.

The program then calls `switch` a second time with the same `a0`, as a second thread trying to resume stack B would. The output:

```text id="out-switch"
switch   to B: ssp 0x200800, A's slot 0x200ff8 holds 0x200ff8
         to B again: trap: mcause 2
```

The first switch left `ssp` at `0x200800` and a checkpoint on A, as computed. The second found 0 in B's top slot, because the first switch had swapped the checkpoint out, so the sequence reached `unimp` and raised an illegal-instruction exception, cause 2. Because the load and the store happen in one atomic swap, two harts that race to resume the same shadow stack cannot both see the checkpoint.

![Two shadow stacks, A and B, on one page, before and after the switch. Before: ssp is 0x201000 and stack A is empty, and B's top slot at 0x2007F8 holds the checkpoint 0x2007F8; after: B's slot holds 0, ssp is 0x200800, and A's top slot at 0x200FF8 holds the checkpoint 0x200FF8, and an arrow labelled switch(0x2007F8) leads from the first state to the second.](figures/switch.svg)

*Figure 4. Switching from shadow stack A to B. The checkpoint on B is consumed and a new one is left on A.*

`ssamoswap.w` swaps 32 bits, and on RV64 it sign-extends the loaded value into `rd`. Both forms need a naturally aligned address and accept the `aq` and `rl` ordering bits of the [A extension's AMOs](/riscv-atomics-lr-sc-and-amos#aq-rl). Below M-mode, `ssamoswap` raises an illegal-instruction exception when `menvcfg.SSE` = 0, when S-mode is not implemented, or in U-mode when `senvcfg.SSE` = 0; in VS-mode and VU-mode the matching cases raise a virtual-instruction exception. A supervisor that creates a new shadow stack writes its first checkpoint at the highest slot with `ssamoswap`, as the program did for B. The sequence uses `ra`, so a trap handler that can interrupt it should save `ra` on the shadow stack, where it cannot be altered, and restore it before returning. A trap does not change `ssp`, so a kernel that runs on its own shadow stack switches `ssp` in its trap entry code, as it switches `sp`.

`setjmp`, `longjmp` and C++ exceptions also move up the stack in one jump, and the shadow stack must follow. The pattern the specification suggests is for `setjmp` to save the value of `ssrdp` and for `longjmp` to move `ssp` up towards it in steps of at most 4 KiB. After each step, `sspush x5` followed by `sspopchk x5` touches the page that `ssp` now points into, so an unwind that would run past the end of the shadow stack hits the guard page and faults.

<Quiz id="q6" />

## What the hardware and the code pay {#cost}

In 2026, Manoni and colleagues at the University of Bologna described what they call the first design, integration and evaluation of both RISC-V CFI extensions in a real core, CVA6, a 64-bit application-class core with an in-order, six-stage pipeline (IEEE ISCAS 2026). [The landing-pad chapter](/riscv-zicfilp-landing-pads#cost) gives their numbers for both extensions together: about 1.0% more pipeline area with no change in frequency, 7.6% to 9.2% more code on the MiBench automotive programs, and a worst slowdown of 15.6%. Their shadow-stack unit sits in the execute stage. It handles `sspush` as a tagged store and `sspopchk` as a tagged load, refuses `ssamoswap` in M-mode and shadow-stack instructions with translation off before they reach the load-store unit, and compares the loaded value with the buffered link register. The memory-management unit enforces the SS page type. The paper adds three details:

- The CSR file had the largest share of the added area, growing by 5.0%.
- CFI instructions were under 0.5% of the instructions executed, yet the slowdown came mostly from the memory accesses of `sspush` and `sspopchk`.
- No benchmark executed `ssamoswap`.

The speed cost is memory traffic: every protected call adds a store, and every protected return adds a load whose value must be compared before the function can finish. The area cost is small because the unit reuses the load-store path and the page-table permission logic that the core already has. Farnaghinejad and Sánchez presented another CVA6 integration of Zicfiss alone (IEEE LATS 2026), validated across privilege levels, as a baseline for later studies of how well it resists physical and microarchitectural attacks.

## Zicfiss and Intel CET {#cet}

Intel's Control-flow Enforcement Technology (CET) has a shadow stack too, and interviewers like to ask how the two differ. [The next chapter](/cet-bti-and-pointer-authentication#cet-shadow-stack) covers CET in full; Table 3 sets the shadow-stack parts side by side.

| | RISC-V Zicfiss | Intel CET shadow stack |
|---|---|---|
| Who pushes and checks | compiler-emitted `sspush` and `sspopchk`, in non-leaf functions | every `CALL` pushes and every `RET` pops and compares, in hardware |
| On a mismatch | software-check exception, cause 18, `xtval` = 3 | control-protection exception (#CP), vector 21 |
| Page marking | R = 0, W = 1, X = 0 in the page-table entry | R/W = 0 with the dirty bit D = 1 |
| Explicit writes | `ssamoswap` | `WRSS` and `WRUSS` |
| Switching | checkpoint whose value is its own address, swapped with `ssamoswap` | restore tokens, checked by `RSTORSSP` and created by `SAVEPREVSSP` |
| Detecting it | `ssrdp` gives 0 when off | `RDSSP` is a no-op when off |

*Table 3. The two shadow stacks compared.*

The first row holds the main difference. CET needs no compiler support for the push and the check, and every call is covered. Zicfiss keeps the hardware simpler and spares leaf functions any shadow-stack traffic, at the price of trusting the compiler to emit the instructions and to keep `ra` safe between the check and the return; the specification asks compilers not to emit code sequences that let `ra` be changed arbitrarily.

<Quiz id="q7" />

## What a shadow stack leaves open {#limits}

A shadow stack protects returns and nothing else. A function pointer overwritten in memory still sends an indirect call wherever the attacker wants, which is what [Zicfilp](/riscv-zicfilp-landing-pads) narrows. [Data-only attacks](/data-oriented-attacks-and-information-leaks) never touch a return address. Code that runs without the checks is open: M-mode firmware, any process for which the kernel did not set `senvcfg.SSE`, and any library the loader accepted without the marking. The protection also rests on the kernel, which must keep writable aliases of shadow-stack memory out of every page table, place guard pages, and handle `longjmp`, signals and context switches without leaving a usable checkpoint behind. Finally, a core may compare against data forwarded from a faulting store during a transient window unless its design blocks that forwarding, as the deeper note on shadow-stack pages explained.

## Exercise: the same push on RV32 {#exercise}

An RV32 hart runs a non-leaf function with shadow stacks enabled. On entry `ssp` = `0x3400` and `ra` = `0x1F0`. Give the memory write and the value of `ssp` after `sspush ra`, and the value of `ssp` after the matching `sspopchk ra` if nothing was overwritten.

> [!SOLUTION] Show solution
> 1. On RV32 an entry is XLEN/8 = 4 bytes.
> 2. `sspush ra` stores `0x1F0` at `0x33FC` and then sets `ssp` to that address:
>
> $$\texttt{0x3400} - 4 = \texttt{0x33FC}$$
>
> 3. `sspopchk ra` loads `0x1F0` from `0x33FC`. It equals `ra`, so there is no exception, and `ssp` goes back up by one entry:
>
> $$\texttt{0x33FC} + 4 = \texttt{0x3400}$$

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, the control-flow integrity chapter (Zicfiss), and Volume II: Privileged Architecture, the shadow-stack sections and the `menvcfg` and `senvcfg` registers. RISC-V International, 2025.
- S. Manoni, E. Parisi, R. Tedeschi, D. Rossi, A. Acquaviva and A. Bartolini, "CVA6-CFI: A First Glance at RISC-V Control-Flow Integrity Extensions", IEEE International Symposium on Circuits and Systems (ISCAS), 2026.
- B. Farnaghinejad and E. Sánchez, "Case Study: Integrating RISC-V Zicfiss Shadow Stack Support for Control-Flow Integrity on the CVA6 Processor", IEEE Latin American Test Symposium (LATS), 2026.
- Intel 64 and IA-32 Architectures Software Developer's Manual, the chapters on Control-flow Enforcement Technology.
