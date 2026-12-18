---
title: "Atomics: LR/SC, AMOs and the aq and rl Bits"
slug: "riscv-atomics-lr-sc-and-amos"
date: "2026-12-22"
updated: "2026-12-22"
description: "How the RISC-V A extension makes a read-modify-write indivisible with load-reserved/store-conditional and atomic memory operations, how the aq and rl bits order memory around them, and how C11 atomics, spinlocks and compare-and-swap are built from them. Bare-metal programs on four QEMU harts show every rule."
tags: [risc-v, atomics, lr-sc, amo, memory-ordering, acquire-release, spinlock, compare-and-swap, c11-atomics, zacas, zabha]
series: "RISC-V"
series_order: 8
teaches: [lr-sc, constrained-lr-sc-loops, amo-instructions, aq-rl-bits, c11-atomics-to-riscv, riscv-spinlock-and-cas, zacas-and-zabha]
mentions: [atomic-rmw-and-spinlocks, fences-and-acquire-release, compare-and-swap, test-and-set, spinlock, rvwmo-memory-model, riscv-fence-instruction]
prerequisites: [riscv-loads-stores-and-memory-ordering, mutexes]
merged_from: []
---

When several harts share memory, ordinary loads and stores are no longer enough. A hart that reads a counter, adds 1 and writes it back can lose another hart's update, and a hart that frees a lock can make the lock look free before its own writes are visible. The A extension gives RISC-V the two tools that fix this: read-modify-write operations that no other hart can split, and two ordering bits on each of them that say which of the hart's other accesses must stay on which side. This chapter teaches both, then builds a spinlock, a compare-and-swap and the C11 atomics from them.

**Prerequisites:** [Loads, stores and the RISC-V memory model](/riscv-loads-stores-and-memory-ordering#rvwmo) for RVWMO and [the `fence` instruction](/riscv-loads-stores-and-memory-ordering#fence), and [mutexes](/mutexes) for spinlocks, [test-and-set](/mutexes#test-and-set) and [compare-and-swap](/mutexes#compare-and-swap) in general.

## Two harts, one counter {#lost-update}

A shared counter at address 1000 holds 41, and two harts each execute `counter++`. The compiler turns the increment into three instructions, `lw`, `addi` and `sw`, and nothing stops the two harts from interleaving them:

| Step | Hart 0 | Hart 1 | Memory at 1000 |
|---|---|---|---|
| 1 | `lw t0, 0(a0)` reads 41 | | 41 |
| 2 | | `lw t0, 0(a0)` reads 41 | 41 |
| 3 | `addi t0, t0, 1` gives 42 | `addi t0, t0, 1` gives 42 | 41 |
| 4 | `sw t0, 0(a0)` writes 42 | | 42 |
| 5 | | `sw t0, 0(a0)` writes 42 | 42 |

Both harts added 1, and the counter ends at 42 instead of 43. Cache coherence does not prevent this. Each load and each store is coherent on its own; what is missing is a way to make the load, the add and the store one indivisible step, so that no other hart's store can fall between them. [The coherence chapter](/a-primer-on-cache-coherence-protocols#atomics-spinlocks) explains atomic read-modify-write in general.

The A extension (version 2.1 in the current unprivileged specification) provides it in two forms, which the specification also names as two smaller extensions. Zalrsc holds the pair load-reserved/store-conditional, from which software can build any read-modify-write on one word. Zaamo holds the atomic memory operations, which perform one of a fixed set of read-modify-writes in a single instruction. The G in RV64GC includes A, so every RV64GC core has both.

## Load-reserved and store-conditional {#lr-sc}

`lr.w rd, (rs1)` loads the 32-bit word at the address in rs1 into rd, sign-extended to 64 bits as `lw` does. It also registers a **reservation** on a set of bytes that contains the word, called the **reservation set**. `sc.w rd, rs2, (rs1)` stores the word in rs2 at the address only if the hart still holds a valid reservation whose set contains the bytes being written. If the store happens, SC writes 0 into rd; if it does not, SC writes a nonzero value and memory is unchanged. The specification defines the failure code 1 as "unspecified failure" and reserves all other codes, so portable code tests only for nonzero. Whether it succeeds or fails, an SC ends the hart's reservation. On RV64, `lr.d` and `sc.d` do the same for 64-bit doublewords.

With the pair, any update of one word becomes atomic: load it with LR, compute the new value, store it with SC, and start again if the SC failed. This is the increment from the four-hart program later in the chapter:

```asm id="lrsc-loop"
add_lrsc:                               # a0 = &counter
        li      t2, N
retry:  lr.w    t0, (a0)                # load and reserve
        addi    t0, t0, 1
        sc.w    t1, t0, (a0)            # t1 = 0 if the store happened
        bnez    t1, retry               # reservation lost: try again
        addi    t2, t2, -1
        bnez    t2, retry
        ret
```

If another hart stores to the counter between this hart's `lr.w` and `sc.w`, the reservation is gone, the SC writes nothing and returns nonzero, and the loop loads the new value. Figure 1 follows two harts on a counter that holds 7.

![Two lanes, hart 0 and hart 1, over time, for a counter at address 1000 that holds 7. Hart 0 executes lr.w, reads 7 and reserves the word. Hart 1 executes lr.w and reads 7, adds 1 and executes sc.w, which succeeds with t1 = 0 and writes 8. That store breaks hart 0's reservation. Hart 0 adds 1 to get 8 and executes sc.w, which fails with t1 = 1 and writes nothing, so memory keeps 8. Hart 0 retries: lr.w reads 8, it adds 1, and sc.w succeeds and writes 9.](figures/lrsc-timeline.svg)

*Figure 1. A failed store-conditional. Hart 1's successful SC breaks hart 0's reservation, so hart 0's SC writes nothing and its loop retries with the new value. The counter ends at 9, two more than it started.*

### When an SC must fail, and when it may {#sc-failure}

The specification lists the cases in which an SC must fail:

- its address is not in the reservation set of the hart's most recent LR;
- another hart stored into the reservation set after the LR, or a device other than a hart wrote to the bytes the LR read;
- the hart executed another SC, to any address, after the LR.

An SC may fail in other situations too. An implementation may reserve more than the word, often a whole cache line, so a store by another hart to a neighbouring word in the same line breaks the reservation; this is [false sharing](/a-primer-on-cache-coherence-protocols#false-sharing) again. On a hart with page-based virtual memory, the privileged specification requires the reservation set to lie inside one naturally aligned 4 KiB physical page. A trap may drop the reservation, and [`mret` and `sret`](/riscv-trap-entry-and-return#xret) are allowed to clear it. A store by the same hart into the reservation set between its LR and SC is not on the must-fail list, so the SC may succeed or fail. An implementation may even fail an SC with no visible cause at all. Code that uses LR/SC therefore always retries. Failing does not exempt an SC from protection checks, though: an SC to a page the hart may not write traps like a store, whether or not it would have stored.

A one-hart program on QEMU shows a successful SC and two of the must-fail rules (the third needs a second hart). An SC right after an LR of the same word stores and returns 0. A second SC immediately after it returns 1, because the first SC ended the reservation. A fresh LR of one word followed by an SC to a word in another 4 KiB page returns 1: on a hart with virtual memory that address cannot be in the reservation set. (QEMU happens to use the code 1.) The program is listed in full under [atomic memory operations](#amo).

```text id="sc-out"
sc right after lr:  rd = 0
second sc:          rd = 1
sc to another page: rd = 1
```

Each hart holds at most one reservation. A second LR replaces the first, and an SC pairs only with the most recent LR, so two words cannot be updated together with nested LR/SC pairs. A reservation also belongs to the hart rather than to a thread. If an operating system switched from thread X, stopped between its LR and SC, to thread Y, a store by Y need not break the reservation, because it comes from the same hart, so X's SC could later succeed after the word changed. The specification therefore asks the kernel to execute an SC to a scratch word on every preemptive context switch. It does not require `mret` and `sret` to clear reservations, because then a debugger that single-steps through an LR/SC sequence, trapping after each instruction, could never complete it.

<Quiz id="q1" />

## Constrained LR/SC loops and forward progress {#constrained}

Because an SC may fail for no visible reason, a retry loop could in principle spin for ever. The specification rules this out for **constrained LR/SC loops**, which meet all of these conditions:

- the loop consists only of the LR/SC sequence and the code that retries it, and has at most 16 instructions placed one after another in memory (64 bytes);
- between the LR and the SC, the instructions executed come from the base I instruction set (or their compressed forms), excluding loads, stores, backward jumps, taken backward branches, `jalr`, `fence` and system instructions;
- the retry code may branch or jump backwards to repeat the sequence but otherwise obeys the same restriction;
- the SC uses the same address and the same data size as the latest LR;
- the address lies in a memory region that the platform says has the "LR/SC eventuality" property, which the privileged specification recommends for main memory.

For a hart H in such a loop, the execution environment guarantees that one of four things eventually happens: H or another hart executes a successful SC to the reservation set; another hart or a device writes to that set with an ordinary store or an AMO; H leaves the loop by a branch or jump; or H takes a trap. If several harts run constrained loops on the same word and nothing else writes to it, at least one of them therefore gets through. This is freedom from livelock, a guarantee for the system as a whole. One unlucky hart can still lose every race to its neighbours, so the loop is lock-free but not wait-free. The specification notes that earlier versions promised the stronger starvation freedom and that the weaker guarantee suffices for C11 and C++11.

An LR/SC sequence that breaks any of the rules is unconstrained. It may succeed on some implementations and never succeed on others, which are allowed to fail every unconstrained SC. Software that uses one must detect repeated failure and fall back to another method. The limits have reasons. Sixty-four bytes of loop keep the instruction-cache and TLB requirements small, the ban on loads and stores lets a simple core track the reservation in its private data cache without the loop evicting the line, and the ban on multiply, divide and floating point keeps the loop free of instructions an operating system may have to emulate on a core that lacks them.

The `add_lrsc` loop above is constrained: from `retry` to `bnez t1` it has four instructions, and only one `addi` sits between the LR and the SC. A loop that calls a validation function between LR and SC, or loads a second word there, is unconstrained, however short it is.

<Quiz id="q2" />

## Atomic memory operations {#amo}

An atomic memory operation (AMO) does a whole read-modify-write in one instruction. `amoadd.w rd, rs2, (rs1)` loads the word at the address in rs1, writes that old value into rd, adds rs2 to it and stores the sum back to the same address, and no other hart's store to that word can fall between the load and the store. If the word at 1000 holds 7 and t0 holds 5, `amoadd.w a1, t0, (a0)` with a0 = 1000 leaves 12 in memory and 7 in a1, as Figure 2 shows.

![Left, before: memory at address 1000 holds 7 and register t0 holds 5. Middle, one box labelled amoadd.w a1, t0, (a0) containing three steps: read the old value 7, compute 7 + 5 = 12, write 12. The yellow box around the three steps marks them as one indivisible operation: no other hart's store can come between the read and the write. Right, after: a1 holds 7, the old value, and memory at 1000 holds 12.](figures/amo-step.svg)

*Figure 2. `amoadd.w` in one step. The register gets the old value and memory gets the result.*

The A extension has nine AMOs, each in a `.w` and a `.d` form:

| AMO | Memory becomes |
|---|---|
| `amoswap` | rs2 |
| `amoadd` | old + rs2 |
| `amoand`, `amoor`, `amoxor` | old AND, OR or XOR rs2 |
| `amomin`, `amomax` | the smaller or larger of old and rs2, compared as signed numbers |
| `amominu`, `amomaxu` | the same, compared as unsigned numbers |

Every AMO writes the old value into rd. The `.w` forms sign-extend it to 64 bits and ignore the upper 32 bits of rs2. When the old value is not needed, rd is `zero`, and the lost update from the first section needs no loop at all: with t0 = 1, `amoadd.w zero, t0, (a0)` adds 1 indivisibly. A swap of 1 into a lock word is the classic test-and-set, and the old value it returns says whether the lock was free.

A one-hart bare-metal program runs a chain of AMOs on one word that starts at 7, then tries two atomics at an address that is not a multiple of 4. A small trap handler records the cause code of each trap and skips the instruction:

```text id="probe-out"
amoadd.w  rs2 = 5:  rd = 7, memory = 12
amoswap.w rs2 = 1:  rd = 12, memory = 1
amomax.w  rs2 = -1: rd = 1, memory = 1
amomaxu.w rs2 = -1: rd = 1, memory = -1
amominu.w rs2 = 3:  rd = -1, memory = 3
misaligned amoadd.w: mcause 4
misaligned lr.w:     mcause 4
```

The signed and unsigned forms disagree as soon as a negative number appears. As a signed number, -1 is smaller than 1, so `amomax.w` leaves 1 in memory. As an unsigned number, the all-ones word is the largest 32-bit value, so `amomaxu.w` stores it, and the next line prints it as -1 because the program reads it back with `lw`.

**Alignment.** LR, SC and the AMOs need naturally aligned addresses: a multiple of 4 for `.w` and of 8 for `.d`. A misaligned one raises an address-misaligned exception or an access-fault exception, and the implementation chooses which. It is never split into two smaller accesses, because a split access could not be atomic. The privileged specification also fixes which family of codes applies: an LR raises a load exception (cause 4 for misaligned, 5 for an access fault), while an SC or AMO raises a store/AMO exception (cause 6 or 7). [The chapter on trap causes](/riscv-trap-causes#cause-codes) lists all the codes. QEMU traps on both instructions as it must, but it reports cause 4 for the AMO as well, where the specification asks for 6 or 7. An emulator is one implementation of the specification, and here it is not an exact one.

**The encoding.** LR, SC and all the AMOs share one R-type layout with the major opcode AMO, as Figure 3 shows. Bits 31:27 (funct5) select the operation, bits 14:12 (funct3) the width (010 for `.w`, 011 for `.d`), and bits 26 and 25 hold the two ordering bits aq and rl that the next section explains.

![A 32-bit instruction word drawn as fields from bit 31 on the left to bit 0 on the right: funct5 in bits 31 to 27, aq in bit 26, rl in bit 25, rs2 in bits 24 to 20, rs1 in bits 19 to 15, funct3 in bits 14 to 12, rd in bits 11 to 7 and the opcode in bits 6 to 0. Below, the fields of amoswap.w.aq t0, t3, (a1): funct5 00001 for swap, aq 1, rl 0, rs2 11100 for t3 (x28), rs1 01011 for a1 (x11), funct3 010 for a word, rd 00101 for t0 (x5) and opcode 0101111 for AMO. The bottom line gives the whole word in hexadecimal.](figures/amo-encoding.svg)

*Figure 3. The AMO encoding, filled in for `amoswap.w.aq t0, t3, (a1)`, the instruction that takes the spinlock later in the chapter.*

**AMO or LR/SC.** An AMO is one instruction with no retry loop, and the memory system may carry it out close to the data, in a shared cache or even at the memory controller, which scales better than LR/SC when many harts update the same word. The nine operations were chosen to cover the C11 atomic read-modify-writes, parallel reductions (where rd is `zero`) and setting or clearing bits in device registers. A small microcontroller without caches may implement only Zaamo, because LR/SC is hard to support without a cache that can hold the reservation. LR/SC covers everything else: compare-and-swap, a decrement that stops at zero, a saturating add, or any update that no single AMO computes.

> [!DEEPER] Going deeper
> **Which memory supports which atomics.** The privileged specification lets each region of the physical address space declare, as physical memory attributes, which atomics it supports. For AMOs there are four levels: none, swap only, swap plus the logical AMOs (and, or, xor), and all of them. For LR/SC there are three: no reservations, reservations without the eventual-success guarantee, and reservations with it. Most device regions support no LR/SC at all, because reservations are most easily built on the cache-coherence machinery. An atomic to a region that does not support it fails the attribute check, which the specification recommends trapping precisely as an access fault.
>
> **Misaligned AMOs.** An optional attribute, the misaligned atomicity granule, names a naturally aligned power-of-two block size. An AMO, or an ordinary load or store, whose bytes all fall inside one such block then runs without an alignment exception and as one atomic access. It never applies to LR and SC.

<details><summary>Full program (dec_if_positive is the solution of the closing exercise)</summary>

```asm id="probe-full"
# probe.S: one hart in M-mode on QEMU's virt machine. What a store-conditional
# writes to rd, what each AMO returns and leaves in memory, what a misaligned
# atomic does, and the decrement-if-positive routine of the closing exercise.
        .option norvc
        .equ    UART, 0x10000000

        .macro  SAY text                # print a string literal
        .pushsection .rodata
.Lsay\@: .string "\text"
        .popsection
        la      a0, .Lsay\@
        call    puts
        .endm

        .macro  NUM reg                 # print a register as a signed number
        mv      a0, \reg
        call    putdec
        .endm

        .section .text.init
        .globl  _start
_start:
        la      sp, _stack_top
        la      t0, on_trap
        csrw    mtvec, t0

        # ---- store-conditional: 0 means stored, nonzero means not stored
        la      a0, word_a
        la      a1, word_b              # word_b lies in another 4 KiB page
        li      t0, 5
        lr.w    t1, (a0)
        sc.w    s1, t0, (a0)            # right after the LR
        sc.w    s2, t0, (a0)            # a second SC: no reservation is left
        lr.w    t1, (a0)
        sc.w    s3, t0, (a1)            # an SC to a word the LR did not reserve
        SAY     "sc right after lr:  rd = "
        NUM     s1
        SAY     "\nsecond sc:          rd = "
        NUM     s2
        SAY     "\nsc to another page: rd = "
        NUM     s3

        # ---- AMOs: rd receives the old value, memory the result (SAY and show
        # clobber t0, so rs2 is loaded again before each AMO)
        la      s0, word_c              # holds 7
        li      t0, 5
        amoadd.w  s1, t0, (s0)          # 7 + 5
        SAY     "\namoadd.w  rs2 = 5:  rd = "
        call    show
        li      t0, 1
        amoswap.w s1, t0, (s0)          # swap in 1
        SAY     "\namoswap.w rs2 = 1:  rd = "
        call    show
        li      t0, -1
        amomax.w  s1, t0, (s0)          # signed: 1 is larger than -1
        SAY     "\namomax.w  rs2 = -1: rd = "
        call    show
        li      t0, -1
        amomaxu.w s1, t0, (s0)          # unsigned: all ones is larger than 1
        SAY     "\namomaxu.w rs2 = -1: rd = "
        call    show
        li      t0, 3
        amominu.w s1, t0, (s0)          # unsigned: 3 is smaller than all ones
        SAY     "\namominu.w rs2 = 3:  rd = "
        call    show

        # ---- misaligned atomics trap; the handler records mcause and skips them
        addi    s0, s0, 2               # word_c + 2: not a multiple of 4
        li      t0, 1
        la      t1, last_cause
        sd      zero, 0(t1)
        amoadd.w  zero, t0, (s0)
        ld      s1, 0(t1)
        sd      zero, 0(t1)
        lr.w    t2, (s0)
        ld      s2, 0(t1)
        SAY     "\nmisaligned amoadd.w: mcause "
        NUM     s1
        SAY     "\nmisaligned lr.w:     mcause "
        NUM     s2

        # ---- the closing exercise: decrement a word only while it is positive
        la      s0, word_d              # holds 2
        SAY     "\ndec_if_positive:"
        li      s1, 3
1:      SAY     " "
        mv      a0, s0
        call    dec_if_positive
        NUM     a0
        addi    s1, s1, -1
        bnez    s1, 1b
        SAY     ", memory = "
        lw      a0, 0(s0)
        call    putdec
        SAY     "\n"
        j       pass

# dec_if_positive(a0 = address of a word): if the word is positive, subtract 1
# atomically and return the old value; otherwise leave it alone and return -1.

# show: print s1 (the AMO's rd), then ", memory = " and the word at s0
show:   addi    sp, sp, -16
        sd      ra, 8(sp)
        NUM     s1
        SAY     ", memory = "
        lw      a0, 0(s0)
        call    putdec
        ld      ra, 8(sp)
        addi    sp, sp, 16
        ret

# trap handler: record mcause, step over the trapping 4-byte instruction
on_trap:
        csrr    t6, mcause
        la      t5, last_cause
        sd      t6, 0(t5)
        csrr    t6, mepc
        addi    t6, t6, 4
        csrw    mepc, t6
        mret

putc:   li      t0, UART
1:      lbu     t1, 5(t0)               # line status register
        andi    t1, t1, 0x20            # transmit holding register empty?
        beqz    t1, 1b
        sb      a0, 0(t0)
        ret

puts:   addi    sp, sp, -16
        sd      ra, 8(sp)
        sd      s11, 0(sp)
        mv      s11, a0
1:      lbu     a0, 0(s11)
        beqz    a0, 2f
        call    putc
        addi    s11, s11, 1
        j       1b
2:      ld      s11, 0(sp)
        ld      ra, 8(sp)
        addi    sp, sp, 16
        ret

putdec: addi    sp, sp, -48
        sd      ra, 40(sp)
        mv      t2, a0
        addi    t3, sp, 39
        sb      zero, 0(t3)
        bgez    t2, 1f
        neg     t2, t2
1:      li      t4, 10
2:      remu    t5, t2, t4
        addi    t5, t5, '0'
        addi    t3, t3, -1
        sb      t5, 0(t3)
        divu    t2, t2, t4
        bnez    t2, 2b
        bgez    a0, 3f
        addi    t3, t3, -1
        li      t5, '-'
        sb      t5, 0(t3)
3:      mv      a0, t3
        call    puts
        ld      ra, 40(sp)
        addi    sp, sp, 48
        ret

        .include "exit.S"

        .section .data
        .balign 8
last_cause: .dword 0
word_c: .word 7
word_d: .word 2
        .balign 4096
word_a: .word 0
        .balign 4096
word_b: .word 0
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## Ordering: the aq and rl bits {#aq-rl}

Atomicity is half of a lock; ordering is the other half. Under RVWMO, [the RISC-V memory model](/riscv-loads-stores-and-memory-ordering#rvwmo), other harts may see a hart's loads and stores to different addresses take effect in an order different from program order. Suppose hart 0 writes 42 into a buffer and then sets a flag to 1, and hart 1 waits for the flag and then reads the buffer. Unless something orders them, hart 1 can see the flag at 1 and still read the buffer's old value, as in [the message-passing test](/riscv-loads-stores-and-memory-ordering#litmus) of that chapter. A lock has the same problem: if the stores inside a critical section became visible after the store that frees the lock, the next holder could read stale data.

Every LR, SC and AMO therefore carries the two ordering bits of Figure 3, written as suffixes on the mnemonic:

- **aq** (acquire), as in `amoswap.w.aq`: no later memory operation of this hart can be observed to take place before this one.
- **rl** (release), as in `amoswap.w.rl`: this operation cannot be observed to take place before any earlier memory operation of this hart.
- **both**, as in `amoswap.w.aqrl`: the operation is sequentially consistent, ordered against everything before and after it in the same hart.

Each bit is a one-way barrier, as Figure 4 shows. Taking a lock with an acquire keeps the critical section below the lock operation, and freeing it with a release keeps the critical section above. Accesses from outside may still move into the critical section, which is harmless. For an LR/SC sequence, aq goes on the LR and rl on the SC; with both, the sequence is sequentially consistent in the sense of C++ `memory_order_seq_cst`, although it still does not act as a fence for ordinary loads and stores around it. The specification advises against the two remaining combinations, rl on an LR without aq and aq on an SC without rl: they are not guaranteed to order anything more than an instruction with neither bit and may be slower.

![A vertical program-order column: earlier accesses, then amoswap.w.aq that takes the lock, then the critical section with a load and a store, then amoswap.w.rl that frees the lock, then later accesses. Green arrows show an earlier access allowed to move down into the critical section past the acquire and a later access allowed to move up into it past the release. Red crossed arrows show a critical-section access not allowed to move above the acquire or below the release.](figures/aq-rl.svg)

*Figure 4. Acquire and release as one-way barriers. Nothing in the critical section may move above the acquire or below the release; accesses from outside may move in.*

The base ISA already has [`fence pred, succ`](/riscv-loads-stores-and-memory-ordering#fence), and `fence r, rw` after a plain AMO acquires just as well, while `fence rw, w` before it releases. A classic interview question asks for the difference. The fence orders every earlier load of the hart, including loads that have nothing to do with the lock, before every later access, so a hart with an unrelated cache miss in flight waits for it. The aq bit ties the ordering to the one instruction that needs it. The specification's own example puts an unrelated load before the lock: with `amoswap.w.aq` the critical section may complete before that load, and with `amoswap.w` followed by `fence r, rw` it may not.

One more detail matters for drivers. The aq and rl bits order accesses only within the address domain the atomic itself accesses, main memory or I/O. Ordering a memory access against a device register access needs a `fence` with the i and o sets, as [the section on device accesses](/riscv-loads-stores-and-memory-ordering#mmio) explains.

<Quiz id="q5" />

## A spinlock and a compare-and-swap {#spinlock}

A spinlock is a word that holds 0 when the lock is free and 1 when it is held. Acquiring it is a test-and-set with acquire ordering: swap 1 in with `amoswap.w.aq` and look at the old value, which is 0 only for the hart that found the lock free. Releasing it is a store of 0 with release ordering. The four-hart program protects a plain increment with such a lock:

```asm id="spinlock"
add_lock:                               # a0 = &counter, a1 = &lock
        li      t2, N
        li      t3, 1
acquire:
        lw      t0, (a1)                # test with a plain load
        bnez    t0, acquire             # held: keep reading
        amoswap.w.aq t0, t3, (a1)       # test-and-set: write 1, get old
        bnez    t0, acquire             # someone else got it first
        lw      t0, 0(a0)               # critical section: a plain
        addi    t0, t0, 1               # increment, safe because only
        sw      t0, 0(a0)               # the lock holder runs it
        amoswap.w.rl zero, zero, (a1)   # release: write 0 after the sw
        addi    t2, t2, -1
        bnez    t2, acquire
        ret
```

The two instructions before the swap make it a test-and-test-and-set lock, the form the specification's own example uses. While the lock is held, a waiting hart spins on plain loads, which keep the cache line shared instead of pulling it over with a write on every attempt ([the mutex chapter](/mutexes#ttas) explains the difference). Only when the lock looks free does the hart try the swap. Figure 5 follows a hand-over between two harts.

![Two lanes, hart 0 and hart 1, and the lock word in a third column. Hart 0 executes amoswap.w.aq, gets old value 0 and the lock word becomes 1: it holds the lock and runs its critical section. Meanwhile hart 1 reads the lock word with lw, sees 1 and keeps spinning. Hart 0 executes amoswap.w.rl zero, zero, and the lock word becomes 0. Hart 1's next lw sees 0; its amoswap.w.aq gets old value 0, the lock word becomes 1, and hart 1 runs its critical section.](figures/spinlock.svg)

*Figure 5. A spinlock changing hands. The release on hart 0 makes its critical section visible before the 0 that hart 1 then reads.*

The release has two correct forms. `amoswap.w.rl zero, zero, (a1)` is the AMO form, which the specification recommends for both acquire and release because hardware that elides locks speculatively can then recognise the pair. `fence rw, w` followed by a plain `sw zero, 0(a1)` is the fence form, which compilers emit for a C11 release store. An aligned `sw` is already a single indivisible write, so the release needs no AMO for atomicity, only the ordering. A plain `sw zero` with neither fence nor rl is a bug that rarely shows: the increment inside the critical section could become visible after the lock word reads 0, and the next holder could add 1 to a stale value.

Each of four harts on QEMU's `virt` machine adds 1 to four counters 100,000 times: with plain `lw`, `addi` and `sw`, with the `add_lrsc` loop, with `amoadd.w`, and with the locked increment above. A barrier between the phases makes the harts run each phase together. Hart 0 then prints the totals:

```text id="counter-out"
4 harts x 100000 increments, expect 400000
amoadd.w : 400000
lr/sc    : 400000
spinlock : 400000
```

Each atomic total is $4 \times 100\,000 = 400\,000$ whatever order the harts ran in, so the output is the same on every run. [The atomic-counter lab](/riscv-bare-metal-labs-1#lab3) has you write the plain, LR/SC and AMO routines yourself, with doubleword counters and the `.d` forms.

> [!REALRUN] On a real machine
> The fourth counter, the plain one, is different on every run, because QEMU runs the four harts on four host threads and their loads and stores really interleave. One run printed:
>
> ```text id="counter-real"
> amoadd.w : 400000
> lr/sc    : 400000
> spinlock : 400000
> plain    : 101449
> ```
>
> About three increments in four were lost.

<details><summary>Full program</summary>

```asm id="counter-full"
# counter.S: four harts in M-mode on QEMU's virt machine add 1 to four shared
# counters, N times each: with plain lw/addi/sw, with an LR/SC loop, with
# amoadd.w, and with lw/addi/sw inside a spinlock. Hart 0 prints the totals.
        .option norvc
        .equ    UART, 0x10000000
        .equ    N, 100000               # increments per hart and counter
        .equ    HARTS, 4

        .section .text.init
        .globl  _start
_start:
        csrr    s0, mhartid             # every hart starts here
        li      a0, HARTS * 1
        call    barrier                 # wait until all four harts run
        la      a0, plain
        call    add_plain
        li      a0, HARTS * 2
        call    barrier
        la      a0, lrsc
        call    add_lrsc
        li      a0, HARTS * 3
        call    barrier
        la      a0, amo
        call    add_amo
        li      a0, HARTS * 4
        call    barrier
        la      a0, locked
        la      a1, lock
        call    add_lock
        li      a0, HARTS * 5
        call    barrier                 # every hart has finished
        bnez    s0, park
        j       report

park:   wfi
        j       park

# barrier(a0 = k * HARTS): count this hart in, wait until the count is a0
barrier:
        la      t0, arrived
        li      t1, 1
        amoadd.w.aqrl zero, t1, (t0)    # one more hart has arrived
1:      lw      t1, 0(t0)
        blt     t1, a0, 1b
        fence   r, rw                   # later accesses wait for that load
        ret

add_plain:                              # a0 = &counter
        li      t2, N
1:      lw      t0, 0(a0)               # read
        addi    t0, t0, 1               # add
        sw      t0, 0(a0)               # write: another hart may have
        addi    t2, t2, -1              # written in between
        bnez    t2, 1b
        ret

add_lrsc:                               # a0 = &counter
        li      t2, N
retry:  lr.w    t0, (a0)                # load and reserve
        addi    t0, t0, 1
        sc.w    t1, t0, (a0)            # t1 = 0 if the store happened
        bnez    t1, retry               # reservation lost: try again
        addi    t2, t2, -1
        bnez    t2, retry
        ret

add_amo:                                # a0 = &counter
        li      t2, N
        li      t1, 1
1:      amoadd.w zero, t1, (a0)         # one indivisible read-add-write
        addi    t2, t2, -1
        bnez    t2, 1b
        ret

add_lock:                               # a0 = &counter, a1 = &lock
        li      t2, N
        li      t3, 1
acquire:
        lw      t0, (a1)                # test with a plain load
        bnez    t0, acquire             # held: keep reading
        amoswap.w.aq t0, t3, (a1)       # test-and-set: write 1, get old
        bnez    t0, acquire             # someone else got it first
        lw      t0, 0(a0)               # critical section: a plain
        addi    t0, t0, 1               # increment, safe because only
        sw      t0, 0(a0)               # the lock holder runs it
        amoswap.w.rl zero, zero, (a1)   # release: write 0 after the sw
        addi    t2, t2, -1
        bnez    t2, acquire
        ret

# hart 0 prints the four counters, then powers the machine off
report:
        la      sp, _stack_top
        la      a0, m_head
        call    puts
        la      a0, m_amo
        la      a1, amo
        call    show
        la      a0, m_lrsc
        la      a1, lrsc
        call    show
        la      a0, m_lock
        la      a1, locked
        call    show
        la      a0, m_plain
        la      a1, plain
        call    show
        j       pass

show:                                   # print string a0, then the word at a1
        addi    sp, sp, -16
        sd      ra, 8(sp)
        sd      a1, 0(sp)
        call    puts
        ld      a1, 0(sp)
        lwu     a0, 0(a1)
        call    putdec
        li      a0, '\n'
        call    putc
        ld      ra, 8(sp)
        addi    sp, sp, 16
        ret

putdec:                                 # print a0 (unsigned) in decimal
        addi    sp, sp, -48
        sd      ra, 40(sp)
        addi    t3, sp, 39
        sb      zero, 0(t3)
        li      t4, 10
1:      remu    t5, a0, t4
        addi    t5, t5, '0'
        addi    t3, t3, -1
        sb      t5, 0(t3)
        divu    a0, a0, t4
        bnez    a0, 1b
        mv      a0, t3
        call    puts
        ld      ra, 40(sp)
        addi    sp, sp, 48
        ret

puts:                                   # print the NUL-terminated string at a0
        addi    sp, sp, -16
        sd      ra, 8(sp)
        sd      s1, 0(sp)
        mv      s1, a0
1:      lbu     a0, 0(s1)
        beqz    a0, 2f
        call    putc
        addi    s1, s1, 1
        j       1b
2:      ld      s1, 0(sp)
        ld      ra, 8(sp)
        addi    sp, sp, 16
        ret

putc:   li      t0, UART                # print the byte in a0
1:      lbu     t1, 5(t0)               # line status register
        andi    t1, t1, 0x20            # transmit holding register empty?
        beqz    t1, 1b
        sb      a0, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
m_head:  .string "4 harts x 100000 increments, expect 400000\n"
m_amo:   .string "amoadd.w : "
m_lrsc:  .string "lr/sc    : "
m_lock:  .string "spinlock : "
m_plain: .string "plain    : "

        .section .data
        .balign 64                      # each word in its own 64-byte block
plain:  .word 0
        .balign 64
lrsc:   .word 0
        .balign 64
amo:    .word 0
        .balign 64
locked: .word 0
        .balign 64
lock:   .word 0
        .balign 64
arrived: .word 0
```

</details>

**Compare-and-swap.** RV64GC has no compare-and-swap instruction; it is four instructions of LR/SC. With the address in a0, the expected value in a1 and the new value in a2, the loop is `lr.w t0, (a0)`, then `bne t0, a1, fail` to give up when the word differs, then `sc.w t0, a2, (a0)`, then `bnez t0` back to the LR. That is a constrained loop, so the forward-progress guarantee applies: some hart's SC to the word eventually succeeds, although one unlucky hart may keep retrying.

The specification explains why RISC-V made LR/SC the primitive and left compare-and-swap out of the base A extension. A compare-and-swap instruction needs three source registers (address, expected value, new value), a new instruction format and a new kind of memory-system message; it needs a second load to check the value; and it suffers from the ABA problem, where another hart changes a word from A to B and back to A and the compare cannot tell. An SC fails on any store to the reservation set, even one that wrote back the same value, so inside one LR/SC window there is no ABA problem. A lock-free algorithm that uses a compare-and-swap function still has [the ABA problem](/mutexes#aba), though, because it reads the old value earlier with a plain load and only compares inside the LR/SC window.

**Problem.** A ticket lock hands out numbers in order. The lock is two words: `next` at offset 0 and `serving` at offset 4. To acquire, a hart takes a ticket with `amoadd.w.aq t1, t0, (a0)` (t0 = 1) and then spins with `lw t2, 4(a0)` and `bne t1, t2` until `serving` equals its ticket. To release, the holder executes `fence rw, w` and stores `serving + 1`. Is this lock correct under RVWMO?

> [!SOLUTION] Show solution
>
> 1. The aq bit sits on the wrong instruction. It orders the critical section after the `amoadd.w` that takes the ticket, but the hart owns the lock only once the `lw` of `serving` returns its ticket.
> 2. RVWMO does not order a later load after an earlier load just because a branch depends on the first one. A load in the critical section may therefore be satisfied before the final `lw t2, 4(a0)`, while the previous holder is still writing the data, and read a stale value.
> 3. Stores in the critical section are safe: RVWMO keeps a store after an earlier load whenever a branch between them depends on that load.
> 4. The fix is an acquire after the wait loop: `fence r, rw` right after the loop exits. The `amoadd.w` that takes the ticket then needs no aq bit. The release is correct: `fence rw, w` keeps the critical section before the store to `serving`.

<Quiz id="q6" />

## From C11 atomics to instructions {#c11}

Programs rarely write these instructions by hand; they use C11's `<stdatomic.h>` (or the C++ equivalent), and the compiler picks the instructions. The memory-model appendix of the unprivileged specification gives the mapping that compilers follow. Its main rows are:

| C11 operation | RISC-V instructions |
|---|---|
| load, relaxed | `lw` |
| load, acquire | `lw; fence r,rw` |
| load, seq_cst | `fence rw,rw; lw; fence r,rw` |
| store, relaxed | `sw` |
| store, release or seq_cst | `fence rw,w; sw` |
| read-modify-write, relaxed / acquire / release | `amo<op>.w` / `.aq` / `.rl` |
| read-modify-write, acq_rel or seq_cst | `amo<op>.w.aqrl` |
| fence, acquire / release / seq_cst | `fence r,rw` / `fence rw,w` / `fence rw,rw` |

Operations without a matching AMO, such as compare-exchange, use an LR/SC loop with aq on the LR and rl on the SC (and both bits on the LR for seq_cst). The file below has one small function per case:

```c id="atomics.c"
#include <stdatomic.h>
#define RLX memory_order_relaxed
#define ACQ memory_order_acquire
#define REL memory_order_release

atomic_int lock, flag, count;
atomic_char hits;

int  take(void)    { return atomic_exchange_explicit(&lock, 1, ACQ); }
void give(void)    { atomic_store_explicit(&lock, 0, REL); }
int  peek(void)    { return atomic_load_explicit(&flag, ACQ); }
void bump(void)    { atomic_fetch_add_explicit(&count, 1, RLX); }
int  load_sc(void) { return atomic_load(&flag); }
void store_sc(void){ atomic_store(&flag, 1); }
int  add_sc(void)  { return atomic_fetch_add(&count, 1); }
void fence_sc(void){ atomic_thread_fence(memory_order_seq_cst); }
_Bool cas(int old) { return atomic_compare_exchange_strong(&lock, &old, 1); }
void bump8(void)   { atomic_fetch_add_explicit(&hits, 1, RLX); }
```

Compiled with GCC for RV64GC at `-O2`, keeping only the atomic, fence, load, store and branch instructions of each function, it gives:

```text id="c11-out"
take:     amoswap.w.aq a0,a0,0(a5)
give:     fence rw,w; sw zero,0(a5)
peek:     lw a0,0(a5); fence r,rw
bump:     amoadd.w zero,a4,0(a5)
load_sc:  fence rw,rw; lw a0,0(a5); fence r,rw
store_sc: fence rw,w; sw a4,0(a5); fence rw,rw
add_sc:   amoadd.w.aqrl a0,a4,0(a5)
fence_sc: fence rw,rw
cas:      lr.w.aqrl a5,0(a4); bne a5,a0,1f; sc.w.rl a2,a3,0(a4); bnez a2,1b
bump8:    lr.w a1, 0(a5); sc.w a0, a6, 0(a5); bnez a0, 1b
== with Zacas and Zabha
cas:      fence rw,rw; amocas.w.aqrl a5,a3,0(a4)
bump8:    amoadd.b zero,a4,0(a5)
```

Most lines are the table's rows. The acquire exchange `take` is an AMO with aq. The release store `give` needs no AMO, because an aligned `sw` is already a single indivisible write; the `fence rw,w` in front of it supplies the release. The acquire load `peek` is the load followed by `fence r,rw`, the relaxed increment `bump` is a bare `amoadd.w` whose rd is `zero` because the result is unused, and the sequentially consistent `add_sc` sets both bits. The compare-exchange `cas` is the four-instruction LR/SC loop of the previous section, with aq and rl on the LR and rl on the SC (`1f` and `1b` are its exit and retry labels). The byte increment `bump8` is a masked LR/SC loop on the word that contains the byte; only its LR, SC and branch are shown.

The seq_cst store is stronger than the table: GCC follows the store with a second `fence rw,rw`. The specification's appendix gives the reason. It also lists a second mapping for load-acquire and store-release instructions that RISC-V may add, and a seq_cst store compiled with the first table followed by a seq_cst load compiled with the second could be reordered unless the store gets a trailing fence (or becomes an `amoswap` with rl). The extra fence keeps code compiled today correct when it is later linked with code that uses such instructions.

The same relaxed `amoadd.w` runs in a C program in which four POSIX threads each add 1 to an `atomic_int` 100,000 times. Under QEMU's user mode it prints `count = 400000` on every run. Relaxed order is enough for this counter, because nothing reads it until `pthread_join` has waited for every thread, and the join itself orders the threads' work before the final load.

<details><summary>Full program: four threads and a relaxed counter</summary>

```c id="count.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#define THREADS 4
#define N 100000

static atomic_int count;

static void *worker(void *arg)
{
    (void)arg;
    for (int i = 0; i < N; i++)
        atomic_fetch_add_explicit(&count, 1, memory_order_relaxed);
    return NULL;
}

int main(void)
{
    pthread_t t[THREADS];
    for (int i = 0; i < THREADS; i++)
        pthread_create(&t[i], NULL, worker, NULL);
    for (int i = 0; i < THREADS; i++)
        pthread_join(t[i], NULL);
    printf("count = %d\n", atomic_load(&count));
    return 0;
}
```

</details>

<Quiz id="q7" />

## Zacas and Zabha {#zacas-zabha}

Two newer extensions fill the gaps that the original A extension left. **Zacas** adds compare-and-swap after all: `amocas.w` and `amocas.d`, and on RV64 `amocas.q` for a 128-bit quadword. The rd register holds the expected value on entry; the instruction loads the memory word, stores rs2 only if the loaded value equals rd, and writes the loaded value into rd either way, so a compare-and-swap is one instruction whose success the program checks by comparing rd with what it expected. **Zabha** adds byte and halfword AMOs (`amoadd.b`, `amoswap.h` and the rest, plus `amocas.b` and `amocas.h` when Zacas is also present). It adds no byte or halfword LR and SC, which the specification judged of little use. Both use the same AMO encoding and the same aq and rl bits. In the compiler output above, Zacas turns `cas` into a single `amocas.w.aqrl`, which GCC precedes with a `fence rw,rw`, and Zabha turns `bump8` into a single `amoadd.b`.

> [!DEEPER] Going deeper
> **Why compare-and-swap came back.** The specification's argument for LR/SC holds for one hart's view of one word, but a compare-and-swap can be carried out far from the hart, at a shared cache or memory controller, like any other AMO, and it scales better than LR/SC when many harts hammer one word. The quadword form also serves lock-free algorithms that keep a pointer and a counter side by side and swap both at once, the usual defence against ABA. On RV64, `amocas.q` takes its operands in even-odd register pairs, `rd` and `rd+1` and `rs2` and `rs2+1`.
>
> **Byte atomics without Zabha.** A C `atomic_char` still works on a core without Zabha. The compiler rounds the address down to the containing aligned word, builds a mask for the byte, and runs an LR/SC loop on the whole word that changes only the masked byte. The `bump8` lines above show both versions.

<Quiz id="q8" />

## Exercise: decrement only while positive {#exercise}

**Problem.** Write an RV64 routine `dec_if_positive` that takes the address of a 32-bit word in a0. If the word is greater than 0, it subtracts 1 atomically and returns the old value in a0; otherwise it leaves the word alone and returns -1. Make the retry loop constrained, and say why no single AMO can do this.

> [!SOLUTION] Show solution
>
> 1. No AMO can do it: `amoadd.w` with -1 always subtracts, and there is no AMO that tests a condition before it writes. An LR/SC loop can, because the code between LR and SC may branch.
> 2. Load and reserve the word, branch forward out of the loop if it is 0 or negative, compute the new value, and try the SC; if the SC fails, start again from the LR.
>
> ```asm id="dec-if-positive"
> dec_if_positive:
> 1:      lr.w    t0, (a0)                # load and reserve
>         blez    t0, 2f                  # zero or negative: give up
>         addi    t1, t0, -1
>         sc.w    t2, t1, (a0)            # store only if still reserved
>         bnez    t2, 1b                  # reservation lost: try again
>         mv      a0, t0                  # the old value
>         ret
> 2:      li      a0, -1
>         ret
> ```
>
> 3. The loop from `1:` to `bnez t2` has five instructions in a row. Between the LR and the SC there are only `blez` (a forward branch, which leaves the loop when taken) and `addi`, both base I instructions, so the loop is constrained.
> 4. On a word that starts at 2, three calls return 2, 1 and -1, and the word ends at 0. The one-hart program of the AMO section runs exactly this.

The next chapter, [floating point](/riscv-floating-point-f-and-d), leaves memory ordering behind and turns to the F and D extensions.

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture*, version 20250508: the chapters on the A extension, Zacas and Zabha, and the memory-model explanations with the C/C++ mapping table.
- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, version 20250508: the cause codes, the reservation-set page rule and the rule on `mret` and `sret`.
