---
title: "The Hypervisor Extension III: Guest-Page Faults, htval and the HLV/HSV Instructions"
slug: "guest-page-faults-and-hlv"
date: "2026-12-22"
updated: "2026-12-22"
description: "What happens when a guest's access fails in the hypervisor's G stage: the three guest-page-fault causes, what stval, htval and htinst report, backing guest RAM on first touch, splitting a 2 MiB G-stage page, and the HLV, HLVX and HSV instructions with hstatus.SPVP and HU. One bare-metal program shows every step on QEMU."
tags: [risc-v, hypervisor, h-extension, virtualization, guest-page-fault, htval, hlv, hsv, two-stage-translation, demand-paging]
series: "riscv"
series_order: 34
teaches: [guest-page-fault-causes, htval-and-stval-on-guest-faults, lazy-guest-memory, g-stage-superpage-split, hlv-hlvx-hsv, spvp-and-hu]
mentions: [page-fault-causes, g-stage-translation, gpa-gva-hpa, page-fault-handling-steps, demand-fault-handler-bare]
prerequisites: [two-stage-translation]
merged_from: []
---

The [previous chapter](/two-stage-translation) gave every guest access two translations. The guest's own page tables, rooted in `vsatp`, turn a guest virtual address (GVA) into a guest physical address (GPA), and the hypervisor's G-stage tables, rooted in `hgatp`, turn the GPA into a host physical address (HPA). Either stage can fail. This chapter follows what happens then: which exception the hart raises, which mode receives it, what the trap registers tell the handler, and how a hypervisor uses these faults to hand a guest its memory a piece at a time. The last part covers HLV, HLVX and HSV, the instructions with which a hypervisor reads and writes guest memory through the guest's own translation, and the two `hstatus` fields that control them, SPVP and HU.

One bare-metal program on QEMU runs through the whole chapter. Its hypervisor starts a guest whose RAM has no G-stage mappings at all, backs each 2 MiB piece of that RAM when the guest first touches it, later splits one piece into 4 KiB pages and takes one page away, and finally reads and writes the guest's memory with HLV and HSV.

**Prerequisites:** [the H extension's modes and CSRs](/h-extension-modes-and-csrs), [two-stage translation](/two-stage-translation), and [page faults](/riscv-satp-tlb-and-page-faults#page-faults) for causes 12, 13 and 15.

## Which stage failed {#which-stage}

When a guest load misses in the TLB, the hart walks the guest's page tables and the G stage. Each stage can fail, and the two failures are different exceptions with different receivers.

A **VS-stage failure** happens in the guest's own tables: an invalid PTE, a missing permission, a misaligned superpage. These are the ordinary page faults that S-mode already knows: cause 12 for an instruction fetch, 13 for a load and 15 for a store or AMO. They belong to the guest kernel, which built the tables and knows what each page should hold. A hypervisor normally sets bits 12, 13 and 15 of `hedeleg`, so these faults go straight to the guest's handler in VS-mode without passing through HS-mode ([trap routing](/h-extension-modes-and-csrs#trap-routing)).

A **G-stage failure** happens in the hypervisor's tables: the GPA has no valid leaf, or the leaf does not allow the access. The hart then raises a **guest-page fault**:

| Cause | Name | Raised by |
|---|---|---|
| 20 | instruction guest-page fault | an instruction fetch |
| 21 | load guest-page fault | a load |
| 23 | store/AMO guest-page fault | a store or AMO |

Cause 22, between them, is the virtual-instruction exception, which has nothing to do with memory; it gets [its own chapter](/hypervisor-sbi-and-virtual-instructions#virtual-instruction).

A guest-page fault always goes to the hypervisor. The privileged specification lets M-mode delegate it to HS-mode through `medeleg` and to no other mode: bits 20, 21 and 23 of `hedeleg` are read-only zero. The reason is that the guest could not repair the fault if it received it. It cannot read or write `hgatp` or the G-stage tables, and it does not know which host memory holds its RAM. As far as the guest knows, every address of its RAM exists.

Two less obvious conditions also raise guest-page faults. A GPA wider than the G-stage mode allows (for Sv39x4, any bit from 41 to 63 set) cannot be translated. And every G-stage access counts as a user-mode access, so a G-stage leaf with U = 0 refuses even the guest kernel ([G-stage PTE rules](/two-stage-translation#g-stage-ptes)).

**Implicit accesses.** While the hart walks the guest's tables, every read of a guest PTE uses a GPA, and that GPA must itself go through the G stage. If the page that holds one of the guest's page tables has no G-stage leaf, the walk cannot continue, and the hart raises a guest-page fault. The specification checks such a G-stage access as an [implicit load](/two-stage-translation#g-stage-ptes) (or a store, when the walk wants to set A or D), but it reports the exception for the original access type. A fetch whose walk fails raises cause 20, and a store whose walk fails raises cause 23, although the walk itself was only reading a PTE.

The walk stops at the first problem it meets. Suppose a guest load at GVA 0x5008 needs the PTE in the guest's last-level table, that table's page has no G-stage leaf, and the PTE inside it is invalid as well. The hart reads the table before it can look at the PTE, so the hypervisor sees a load guest-page fault first. Once the hypervisor maps the page and the load runs again, the walk reaches the invalid PTE, and the guest kernel receives a load page fault, cause 13.

![A guest load at GVA 0x5008 passes down through two boxes: the VS stage, the guest's tables rooted in vsatp, which produces GPA 0x205008, and the G stage, the hypervisor's tables rooted in hgatp, which leads to host memory. Each stage has a fault box to its right. From the VS stage: an invalid or forbidding guest PTE gives page fault 12, 13 or 15, which goes to the guest kernel in VS-mode when hedeleg delegates it. From the G stage: no leaf or a forbidding leaf for GPA 0x205008 gives guest-page fault 20, 21 or 23, which always goes to HS-mode. A dashed arrow labelled PTE reads goes from the VS stage down to the G stage: reading a guest page-table page whose GPA has no G-stage leaf also gives a guest-page fault to HS-mode, with the cause of the original access.](figures/fault-routing.svg)

*Figure 1. Where a guest access can fail, and who receives each fault.*

<Quiz id="q1" />

<Quiz id="q2" />

## What the trap tells the hypervisor {#trap-values}

A guest-page fault enters HS-mode like any trap from a guest: V becomes 0, `sepc` holds the address of the faulting instruction and `scause` the cause. Several more registers are written, and together they say where the guest was and what it touched:

- `hstatus.SPV` (bit 7) is 1, because the trap came from V = 1, and `hstatus.SPVP` (bit 8) records the guest's privilege, 1 for VS and 0 for VU, just as `sstatus.SPP` does.
- `stval` holds the faulting guest virtual address, and `hstatus.GVA` (bit 6) is set to 1 to say that `stval` holds a guest virtual address.
- `htval` holds the faulting guest physical address **shifted right by 2 bits**, or zero.
- `htinst` holds zero, a transformed copy of the trapping instruction, or a special pseudoinstruction. The [next chapter](/trap-and-emulate-mmio#htinst) decodes transformed instructions; here only the pseudoinstructions matter.

**Why the shift.** `htval` is as wide as HS-mode's XLEN. An RV32 hypervisor can give its guests 34-bit guest physical addresses (Sv32x4), and a 34-bit address fits in 32 bits only without its 2 low bits, so `htval` holds bits 33 to 2. The same shifted encoding is used for addresses in PTEs and in `pmpaddr` registers, and RV64 keeps it although its registers are wide enough.

For a fault on the access itself, the 2 missing bits are easy to recover. A virtual address and the physical address it translates to share the page offset, so bits 1 and 0 of `stval` are bits 1 and 0 of the GPA:

$$
\text{GPA} = (\texttt{htval} \ll 2) \;|\; (\texttt{stval} \mathbin{\&} 3)
$$

Take a guest whose `vsatp` is Bare, so its virtual addresses are guest physical addresses, and let it load a halfword from address 0x600006 in a part of its RAM that has no G-stage leaf yet. Then `stval` is 0x600006 and `htval` is 0x600006 shifted right by 2, which is 0x180001; shifting `htval` back gives 0x600004, and the low 2 bits of `stval`, which are 2, restore 0x600006 in full.

![Two bit fields drawn as rows of hex digits. Top: stval = 0x600006, the guest virtual address, equal to the GPA because vsatp is Bare. Middle: the GPA 0x600006 with its two lowest bits, binary 10, marked. Bottom: htval = 0x180001, the GPA shifted right by 2: the two low bits fall off the right end. An arrow shows htval shifted left by 2, 0x600004, combined with bits 1 and 0 of stval to give 0x600006 again. A note below: for a fault during the guest's page-table walk, htval holds the address of the guest PTE and bits 1 and 0 are zero.](figures/htval.svg)

*Figure 2. htval drops the two low bits of the GPA; stval supplies them again.*

For an implicit access the rule changes. `stval` still holds the GVA of the original access, but `htval` holds the GPA of the guest PTE that the walk could not read. The two addresses are unrelated, so the low bits of `stval` say nothing about `htval`, and the specification says the low 2 bits of the GPA are zero in this case. The hypervisor tells the two cases apart with `htinst`. When a guest-page fault comes from an implicit access and `htval` is nonzero, `htinst` must hold one of four pseudoinstructions: 0x3000 for a read of an RV64 guest PTE, 0x3020 for a write that sets A or D in one, and 0x2000 and 0x2020 for an RV32 guest. All four have bits 1 and 0 equal to 00. `htinst` never uses that pattern for a transformed instruction, which always ends in 11, or in 01 when the trapping instruction was a compressed one, so the two cases cannot be confused.

Three more rules complete the picture:

- `htval` may be zero on any guest-page fault: the specification allows an implementation to report the GPA or to write zero. QEMU reports the GPA. A hypervisor that must also run on hardware that writes zero finds the GPA another way, which the [exercise at the end](#exercise) works out.
- When a misaligned access or an instruction fetch crosses a page boundary and the second page faults, `stval` holds the first address on the faulting page, which is higher than the instruction's own address, and `htval` holds the GPA of that same byte.
- For a fault of the guest's own access, GVA and SPV are both 1. They differ only for the hypervisor's HLV and HSV instructions, which come at the [end of the chapter](#hlv).

<Quiz id="q3" />

## Guest RAM on first touch {#first-touch}

A hypervisor that allocated and zeroed all of a guest's RAM before starting it would pay for memory the guest might never use, and the start would take as long as the zeroing. A common design therefore starts a guest with no G-stage mappings for its RAM and back each piece on the first guest-page fault that touches it. The guest starts at once, the host spends memory only as the guest uses it, and the guests together may be promised more RAM than the host has, which is called overcommitting. This is [demand paging](/demand-paging-and-copy-on-write#page-fault-steps) one level down: the guest kernel plays the process, and the hypervisor plays its operating system.

A first-touch handler does six things:

1. It rebuilds the GPA from `htval`, `stval` and `htinst` as described above.
2. It checks that the GPA lies inside the guest's RAM. Anything else is a device the hypervisor emulates ([the next chapter](/trap-and-emulate-mmio#unmapped)) or a bug in the guest.
3. It takes a free host block and zeroes it. The zeroing is a security requirement: the block may still hold another guest's data or the host's.
4. It writes a G-stage leaf with V, R, W, X, U, A and D set. U is needed because G-stage accesses count as user accesses, and setting A and D in advance means the hart never has to update them (a hart that does not update them in hardware raises a guest-page fault instead).
5. It runs [`hfence.gvma`](/two-stage-translation#hfence) so that the hart's next G-stage walk sees the new leaf. Without the fence the specification does not promise that the hart ever sees the new leaf (only the Svvptc extension guarantees that within a bounded time), so the guest could fault again and again on the same access. A handler that finds the piece already backed must therefore fence again before it returns.
6. It returns with `sret` **without changing `sepc`**. The faulting instruction runs again, the translation now succeeds, and the guest sees only an instruction that took longer than usual. An `ecall` handler does the opposite and adds 4 to `sepc`; adding 4 after a guest-page fault would skip the guest's load or store.

**Pages or chunks.** The handler may back 4 KiB at a time or a whole 2 MiB **chunk** with one level-1 G-stage leaf. A guest with 128 MiB of RAM consists of 64 chunks or 32768 pages, so touching all of it costs at most 64 exits instead of 32768. A 2 MiB leaf also shortens every G-stage walk by one level. With an Sv39 guest over Sv39x4, a TLB miss costs at most $(3+1)(3+1)-1 = 15$ memory reads with 4 KiB G-stage pages ([walk cost](/two-stage-translation#walk-cost)) and $(3+1)(2+1)-1 = 11$ with 2 MiB ones. The price is that each first touch zeroes 2 MiB, and a guest that uses 4 KiB of a chunk is charged for all of it. A 2 MiB leaf must also point to a 2 MiB-aligned host block: a level-1 leaf whose lowest 9 PPN bits are not zero is a misaligned superpage, and the walk raises a guest-page fault.

**The program.** The hypervisor in this chapter's program backs whole chunks. The guest's RAM is GPA 2 MiB up to 12 MiB, five chunks numbered 1 to 5 by GPA bits 21 and up. The guest's code sits at GPA 0x80000000, mapped to the same host address with one 2 MiB leaf, the way a hypervisor that loaded the guest's image in place would map it. In the program that 2 MiB also holds the hypervisor's own code and tables, a shortcut a real hypervisor avoids by giving the guest's image pages of its own. Host blocks come from a pool that starts at 0x80400000 and hands out 2 MiB at a time. The [second hypervisor lab](/build-a-tiny-hypervisor-2#lazy-memory) builds the same handler for single pages. The guest begins in VS-mode with `vsatp` Bare, so its virtual addresses are guest physical addresses:

```asm id="guest"
guest:                                  # VS-mode, vsatp = Bare: GVA = GPA
        li   a0, 0x205008
        li   a1, 42
        sd   a1, 0(a0)                  # first store to chunk 1
        li   a0, 0x600006
        lh   a2, 0(a0)                  # first load from chunk 3
        li   t0, 0x400000
        jalr t0                         # first fetch from chunk 2
        # Next, the guest writes its own Sv39 tables into chunk 1.
        li   a7, 1
        ecall                           # report a0 and a2
        li   t0, (8 << 60) | (0x210000 >> 12)
        csrw satp, t0                   # really vsatp: the guest's Sv39 on
        sfence.vma
        li   a0, 0x5008                 # GVA 0x5008 is GPA 0x205008
        ld   a2, 0(a0)                  # the walk reads page 0x212000
        li   a7, 2
        ecall                           # ask the hypervisor to look at a0
        ld   a2, 0(a0)
        li   a7, 0
        ecall                           # report a2 and stop
```

The first seven instructions touch three chunks for the first time, one with each kind of access. The rest of the guest belongs to the later sections. The hypervisor's trap handler saves the guest's registers, reads `scause` into register s0 and, for causes 20, 21 and 23, rebuilds the GPA:

```asm id="gpf-gpa"
on_gpf:                                 # cause 20, 21 or 23: the G stage said no
        call show_fault                 # print scause, SPV, GVA and the CSRs
        csrr s1, htval
        slli s1, s1, 2                  # GPA bits 63:2
        csrr t0, htinst
        andi t1, t0, 3
        bnez t1, 1f                     # a transformed instruction
        bnez t0, 2f                     # a pseudoinstruction: bits 1:0 are 0
1:      csrr t0, stval
        andi t0, t0, 3
        or   s1, s1, t0                 # bits 1:0 from the guest address
2:      li   t0, RAM_LO
        bltu s1, t0, bad_gpa
        li   t0, RAM_HI
        bgeu s1, t0, bad_gpa            # not guest RAM: a device, or a bug
        srli s2, s1, 21                 # chunk number
```

Then it backs the chunk. The hypervisor keeps a table `chunks` with one doubleword per chunk, holding the chunk's host block or 0; in this program a fault on a chunk that already has a host block happens only after a split (the next section). Register s0 still holds `scause`:

```asm id="gpf-back"
        slli t0, s2, 3
        la   t1, chunks
        add  t1, t1, t0
        ld   s3, 0(t1)                  # its host block, or 0
        bnez s3, swap_in                # backed already: a split chunk's page
        la   t0, pool_next
        ld   s3, 0(t0)
        li   t1, CHUNK
        add  t1, s3, t1
        sd   t1, 0(t0)                  # take the next 2 MiB host block
        mv   t2, s3
3:      sd   zero, 0(t2)                # zero it: it may hold old data
        addi t2, t2, 8
        bltu t2, t1, 3b
        li   t0, 20
        bne  s0, t0, 4f
        call load_image                 # a fetch: fill it from the image
4:      srli t0, s3, 2
        ori  t0, t0, LEAF
        la   t1, gl1
        slli t2, s2, 3
        add  t1, t1, t2
        sd   t0, 0(t1)                  # a 2 MiB leaf in the G stage
        hfence.gvma zero, zero          # the hart must see the new leaf
        j    hs_return                  # sepc unchanged: the access runs again
```

The full program also stores the new block in `chunks`, the table the fourth line reads, before the fence.

A fetch fault is the one case where zeroes are the wrong content, since the guest wants to run code there. The program's hypervisor copies two instructions from the guest's image into the block (`li a0, 7` and `ret`) and runs `fence.i`, because the hart is about to execute bytes it has just stored. A real hypervisor would read that part of the guest's kernel image at this point. The first part of the output:

```text id="out-touch"
HS: cause 23 SPV 1 GVA 1 htinst 0xb03023
    stval 0x205008 htval 0x81402
    GPA 0x205008, chunk 1 -> host 0x80400000
HS: cause 21 SPV 1 GVA 1 htinst 0x1603
    stval 0x600006 htval 0x180001
    GPA 0x600006, chunk 3 -> host 0x80600000
HS: cause 20 SPV 1 GVA 1 htinst 0x0
    stval 0x400000 htval 0x100000
    GPA 0x400000, chunk 2 -> host 0x80800000
HS: ecall a7 1, a0 0x7 a2 0x0
```

Read it fault by fault:

- The store gives cause 23 with SPV = 1 and GVA = 1. `stval` is 0x205008, which is also the GPA because `vsatp` is Bare, and `htval` is 0x81402, the GPA shifted right by 2. Chunk 1 gets 0x80400000, the first host block. `htinst` is 0xb03023, the guest's `sd a1, 0(a0)` (encoded 0xb53023) with its rs1 field cleared, a transformed instruction that the next chapter decodes.
- The halfword load gives cause 21, and the handler rebuilds 0x600006 from `htval` 0x180001 and the 2 in `stval`, as in Figure 2. Chunk 3 gets the next block, 0x80600000, and the load then reads 0 from it, which the ecall line reports as `a2 0x0`.
- The jump gives cause 20. The `jalr` itself completed; the fault belongs to the fetch at its target, so `sepc` and `stval` both hold the target address, 0x400000, for the retry. `htinst` is 0, because a fault that prevented the fetch has no fetched instruction to report. Chunk 2 gets 0x80800000, filled from the image, and the guest's call returns 7 in `a0`.

The guest's later stores into its page tables at GPA 0x210000 to 0x212fff land in chunk 1, which is already backed, and cost no exits. Host blocks are handed out in the order of first touch, which is why chunk 3 received its block before chunk 2.

![The guest-physical range from GPA 0 to 12 MiB drawn as a column of six 2 MiB chunks, numbered 0 to 5 from the bottom, with addresses growing upwards; chunk 0 is not guest RAM. Arrows lead from the chunks to a host-memory column: chunk 1 to host 0x80400000 (first touched by a store, cause 23), chunk 3 to host 0x80600000 (a load, cause 21), chunk 2 to host 0x80800000 (a fetch, cause 20, filled from the guest's image) and chunk 5 to host 0x80a00000 (backed later during the hypervisor's own hlv.d, cause 21). Chunk 4 is never touched and uses no host memory. Above, the guest's code at GPA 0x80000000 maps to the same host address with one 2 MiB leaf.](figures/first-touch.svg)

*Figure 3. Guest RAM at the end of the run. Only touched chunks use host memory.*

<details><summary>Full program</summary>

```asm id="gpf-full"
# Guest-page faults on QEMU's virt machine (-bios none, a CPU with H).
# M drops to HS. HS, the hypervisor, gives the guest an empty G stage for
# its RAM and backs each 2 MiB chunk on first touch. Later it splits one
# chunk into 4 KiB pages, swaps one page out, and reads guest memory with
# hlv.d, hsv.d and hlvx.wu.
        .equ UART,    0x10000000
        .equ CHUNK,   0x200000          # 2 MiB
        .equ RAM_LO,  0x200000          # guest RAM: GPA 2 MiB up to 12 MiB
        .equ RAM_HI,  0xc00000
        .equ LEAF,    0xdf              # G-stage leaf: V R W X U A D
        .equ IMG,     0x5b              # G-stage leaf: V R X U A
        .equ VSLEAF,  0xc7              # VS-stage leaf: V R W A D
        .equ VSCODE,  0x4b              # VS-stage leaf: V R X A
        .equ SPV,     1 << 7            # hstatus.SPV
        .equ SPVP,    1 << 8            # hstatus.SPVP
        .equ SPP,     1 << 8            # sstatus.SPP
        .equ FRAME,   160               # registers saved by the trap handler

        .macro SAY label                # print a string
        la   a0, \label
        call puts
        .endm
        .macro HEX reg                  # print a register in hex
        mv   a1, \reg
        call puthex
        .endm
        .macro DEC reg                  # print a small number in decimal
        mv   a1, \reg
        call putdec
        .endm

        .option norvc                   # 4-byte instructions only
        .section .text.init
        .globl _start
_start:                                 # M-mode, after reset
        li   t0, 0x3fffffffffffff
        csrw pmpaddr0, t0
        li   t0, 0xf
        csrw pmpcfg0, t0                # S and U may use all memory
        la   t0, m_trap
        csrw mtvec, t0
        li   t0, (1 << 10) | (1 << 20) | (1 << 21) | (1 << 23)
        csrw medeleg, t0                # VS ecall, guest-page faults: to HS
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S and MPV = 0: mret enters HS
        la   t0, hs_main
        csrw mepc, t0
        mret

m_trap:                                 # nothing should reach M-mode
        SAY  t_mtrap
        csrr t5, mcause
        HEX  t5
        call newline
        li   a0, 1
        j    fail

hs_main:                                # HS-mode: the hypervisor
        la   sp, _stack_top
        la   t0, hs_trap
        csrw stvec, t0
        la   t0, groot
        la   t1, gl1
        srli t1, t1, 2
        ori  t1, t1, 1
        sd   t1, 0(t0)                  # root[0]: GPA 0 to 1 GiB, all empty
        la   t1, gl1_img
        srli t1, t1, 2
        ori  t1, t1, 1
        sd   t1, 16(t0)                 # root[2]: GPA 2 GiB to 3 GiB
        li   t1, (0x80000000 >> 2) | IMG
        la   t2, gl1_img
        sd   t1, 0(t2)                  # the guest's code: GPA = HPA, 2 MiB
        srli t0, t0, 12
        li   t1, (8 << 60) | (1 << 44)  # Sv39x4, VMID 1
        or   t0, t0, t1
        csrw hgatp, t0
        hfence.gvma zero, zero
        csrw vsatp, zero                # the guest starts with Bare
        li   t0, SPV | SPVP
        csrs hstatus, t0
        li   t0, SPP
        csrs sstatus, t0                # sret enters VS
        la   t0, guest
        csrw sepc, t0
        sret

guest:                                  # VS-mode, vsatp = Bare: GVA = GPA
        li   a0, 0x205008
        li   a1, 42
        sd   a1, 0(a0)                  # first store to chunk 1
        li   a0, 0x600006
        lh   a2, 0(a0)                  # first load from chunk 3
        li   t0, 0x400000
        jalr t0                         # first fetch from chunk 2
        # Next, the guest writes its own Sv39 tables into chunk 1.
        li   t0, 0x210000               # root table at GPA 0x210000
        li   t1, (0x211000 >> 2) | 1
        sd   t1, 0(t0)                  # root[0] -> L1 at GPA 0x211000
        li   t1, (0x80000000 >> 2) | VSCODE
        sd   t1, 16(t0)                 # root[2]: its code, GVA = GPA
        li   t0, 0x211000
        li   t1, (0x212000 >> 2) | 1
        sd   t1, 0(t0)                  # L1[0] -> L0 at GPA 0x212000
        li   t0, 0x212000
        li   t1, (0x205000 >> 2) | VSLEAF
        sd   t1, 40(t0)                 # L0[5]: GVA 0x5000 -> GPA 0x205000
        li   t1, (0xa00000 >> 2) | VSLEAF
        sd   t1, 48(t0)                 # L0[6]: GVA 0x6000 -> GPA 0xa00000
        li   a7, 1
        ecall                           # report a0 and a2
        li   t0, (8 << 60) | (0x210000 >> 12)
        csrw satp, t0                   # really vsatp: the guest's Sv39 on
        sfence.vma
        li   a0, 0x5008                 # GVA 0x5008 is GPA 0x205008
        ld   a2, 0(a0)                  # the walk reads page 0x212000
        li   a7, 2
        ecall                           # ask the hypervisor to look at a0
        ld   a2, 0(a0)
        li   a7, 0
        ecall                           # report a2 and stop

        .balign 8
guest_lib:                              # code the hypervisor loads on demand
        li   a0, 7
        ret

hs_trap:                                # HS-mode, from VS or from HS itself
        addi sp, sp, -FRAME
        sd   ra, 0(sp)
        sd   t0, 8(sp)
        sd   t1, 16(sp)
        sd   t2, 24(sp)
        sd   t3, 32(sp)
        sd   t4, 40(sp)
        sd   t5, 48(sp)
        sd   t6, 56(sp)
        sd   a0, 64(sp)
        sd   a1, 72(sp)
        sd   a2, 80(sp)
        sd   a3, 88(sp)
        sd   a4, 96(sp)
        sd   a5, 104(sp)
        sd   a6, 112(sp)
        sd   a7, 120(sp)
        sd   s0, 128(sp)
        sd   s1, 136(sp)
        sd   s2, 144(sp)
        sd   s3, 152(sp)
        csrr s0, scause
        li   t0, 10
        beq  s0, t0, on_ecall
        li   t0, 20
        beq  s0, t0, on_gpf
        li   t0, 21
        beq  s0, t0, on_gpf
        li   t0, 23
        beq  s0, t0, on_gpf
        SAY  t_other                    # any other trap is a bug here
        HEX  s0
        call newline
        li   a0, 2
        j    fail

hs_return:
        ld   ra, 0(sp)
        ld   t0, 8(sp)
        ld   t1, 16(sp)
        ld   t2, 24(sp)
        ld   t3, 32(sp)
        ld   t4, 40(sp)
        ld   t5, 48(sp)
        ld   t6, 56(sp)
        ld   a0, 64(sp)
        ld   a1, 72(sp)
        ld   a2, 80(sp)
        ld   a3, 88(sp)
        ld   a4, 96(sp)
        ld   a5, 104(sp)
        ld   a6, 112(sp)
        ld   a7, 120(sp)
        ld   s0, 128(sp)
        ld   s1, 136(sp)
        ld   s2, 144(sp)
        ld   s3, 152(sp)
        addi sp, sp, FRAME
        sret

on_gpf:                                 # cause 20, 21 or 23: the G stage said no
        la   t0, n_gpf
        ld   t1, 0(t0)
        addi t1, t1, 1
        sd   t1, 0(t0)
        call show_fault                 # print scause, SPV, GVA and the CSRs
        csrr s1, htval
        slli s1, s1, 2                  # GPA bits 63:2
        csrr t0, htinst
        andi t1, t0, 3
        bnez t1, 1f                     # a transformed instruction
        bnez t0, 2f                     # a pseudoinstruction: bits 1:0 are 0
1:      csrr t0, stval
        andi t0, t0, 3
        or   s1, s1, t0                 # bits 1:0 from the guest address
2:      li   t0, RAM_LO
        bltu s1, t0, bad_gpa
        li   t0, RAM_HI
        bgeu s1, t0, bad_gpa            # not guest RAM: a device, or a bug
        srli s2, s1, 21                 # chunk number
        slli t0, s2, 3
        la   t1, chunks
        add  t1, t1, t0
        ld   s3, 0(t1)                  # its host block, or 0
        bnez s3, swap_in                # backed already: a split chunk's page
        la   t0, pool_next
        ld   s3, 0(t0)
        li   t1, CHUNK
        add  t1, s3, t1
        sd   t1, 0(t0)                  # take the next 2 MiB host block
        mv   t2, s3
3:      sd   zero, 0(t2)                # zero it: it may hold old data
        addi t2, t2, 8
        bltu t2, t1, 3b
        li   t0, 20
        bne  s0, t0, 4f
        call load_image                 # a fetch: fill it from the image
4:      srli t0, s3, 2
        ori  t0, t0, LEAF
        la   t1, gl1
        slli t2, s2, 3
        add  t1, t1, t2
        sd   t0, 0(t1)                  # a 2 MiB leaf in the G stage
        la   t1, chunks
        add  t1, t1, t2
        sd   s3, 0(t1)                  # remember the block
        SAY  t_gpa
        HEX  s1
        SAY  t_chunk
        DEC  s2
        SAY  t_host
        HEX  s3
        call newline
        hfence.gvma zero, zero          # the hart must see the new leaf
        j    hs_return                  # sepc unchanged: the access runs again

swap_in:                                # chunk s2 was split: restore one page
        srli t0, s1, 12
        andi t0, t0, 511                # page number within the chunk
        slli t1, t0, 12
        add  t1, s3, t1                 # its frame, which kept its data
        srli t1, t1, 2
        ori  t1, t1, LEAF
        la   t2, l0_split
        slli t0, t0, 3
        add  t2, t2, t0
        sd   t1, 0(t2)                  # the 4 KiB leaf is back
        SAY  t_gpa
        HEX  s1
        SAY  t_page
        srli t5, s1, 12
        slli t5, t5, 12
        HEX  t5
        SAY  t_swapin
        call newline
        hfence.gvma zero, zero
        j    hs_return

load_image:                             # copy the guest's code into block s3
        la   t0, guest_lib
        lw   t1, 0(t0)
        sw   t1, 0(s3)
        lw   t1, 4(t0)
        sw   t1, 4(s3)
        fence.i                         # stores, then fetches of the same bytes
        ret

bad_gpa:
        SAY  t_bad
        HEX  s1
        call newline
        li   a0, 3
        j    fail

on_ecall:                               # cause 10: the guest calls us
        la   t0, n_ecall
        ld   t1, 0(t0)
        addi t1, t1, 1
        sd   t1, 0(t0)
        SAY  t_ecall
        ld   t5, 120(sp)
        DEC  t5
        SAY  t_a0
        ld   t5, 64(sp)
        HEX  t5
        SAY  t_a2
        ld   t5, 80(sp)
        HEX  t5
        call newline
        ld   t0, 120(sp)                # the guest's a7
        beqz t0, finish
        li   t1, 1
        beq  t0, t1, do_split
        li   t1, 2
        beq  t0, t1, do_hlv
next:   csrr t0, sepc
        addi t0, t0, 4
        csrw sepc, t0                   # unlike a fault: skip the ecall
        j    hs_return

do_split:                               # chunk 1 -> 512 leaves of 4 KiB
        la   t0, chunks
        ld   s3, 8(t0)                  # chunk 1's host block
        la   t1, l0_split               # a new G-stage table page
        li   t2, 0
1:      slli t3, t2, 12
        add  t3, s3, t3                 # frame i of the same block
        srli t3, t3, 2
        ori  t3, t3, LEAF               # same permissions as the big leaf
        slli t4, t2, 3
        add  t4, t1, t4
        sd   t3, 0(t4)
        addi t2, t2, 1
        li   t4, 512
        bltu t2, t4, 1b
        srli t3, t1, 2
        ori  t3, t3, 1                  # V only: a pointer to the new table
        la   t4, gl1
        sd   t3, 8(t4)                  # gl1[1]: the leaf becomes a pointer
        hfence.gvma zero, zero
        SAY  t_split
        la   t1, l0_split
        sd   zero, 144(t1)              # page 0x12 of chunk 1: GPA 0x212000
        hfence.gvma zero, zero          # before the frame could be reused
        SAY  t_swapout
        j    next

do_hlv:                                 # look at the guest's memory
        ld   s1, 64(sp)                 # the guest's a0, a GVA
        csrr s2, sepc                   # a fault below would overwrite sepc
        hlv.d s3, (s1)                  # load as the guest would
        SAY  t_hlv
        HEX  s1
        SAY  t_get
        HEX  s3
        call newline
        addi s3, s3, 1
        hsv.d s3, (s1)                  # store as the guest would
        SAY  t_hsv
        HEX  s1
        SAY  t_put
        HEX  s3
        call newline
        hlvx.wu s3, (s2)                # the instruction at the guest's sepc
        SAY  t_hlvx
        HEX  s3
        call newline
        li   s1, 0x6000
        hlv.d s3, (s1)                  # GPA 0xa00000 is not backed yet
        SAY  t_hlv
        HEX  s1
        SAY  t_get
        HEX  s3
        call newline
        csrw sepc, s2                   # undo what the nested trap changed
        li   t0, SPV
        csrs hstatus, t0
        li   t0, SPP
        csrs sstatus, t0
        j    next

finish:
        la   t0, n_gpf
        ld   t5, 0(t0)
        SAY  t_hs
        DEC  t5
        SAY  t_faults
        la   t0, n_ecall
        ld   t5, 0(t0)
        DEC  t5
        SAY  t_ecalls
        j    pass

show_fault:                             # the trap values, on two lines
        mv   a5, ra
        SAY  t_cause
        DEC  s0
        csrr a4, hstatus
        SAY  t_spv
        srli a1, a4, 7
        andi a1, a1, 1
        call putdec
        SAY  t_gva
        srli a1, a4, 6
        andi a1, a1, 1
        call putdec
        SAY  t_htinst
        csrr a4, htinst
        HEX  a4
        call newline
        SAY  t_stval
        csrr a4, stval
        HEX  a4
        SAY  t_htval
        csrr a4, htval
        HEX  a4
        call newline
        mv   ra, a5
        ret

puts:                                   # the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

newline:
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

putdec:                                 # a1 in decimal, 0 to 99
        li   t0, UART
        li   t2, 10
        divu t1, a1, t2
        remu t2, a1, t2
        beqz t1, 1f
        addi t1, t1, '0'
        sb   t1, 0(t0)
1:      addi t2, t2, '0'
        sb   t2, 0(t0)
        ret

puthex:                                 # a1 in hex, no leading zeros
        li   t0, UART
        li   t1, '0'
        sb   t1, 0(t0)
        li   t1, 'x'
        sb   t1, 0(t0)
        li   t2, 60                     # shift of the current digit
        li   t3, 0                      # 1 once a digit is printed
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f                     # a leading zero: skip it
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

        .include "exit.S"

        .section .data
        .balign 8
pool_next:  .dword 0x80400000           # host blocks for guest RAM
chunks:     .zero 8 * 6                 # host block of each chunk, or 0
n_gpf:      .dword 0
n_ecall:    .dword 0

        .section .rodata
t_mtrap:    .asciz "M: unexpected trap, mcause "
t_other:    .asciz "HS: unexpected trap, scause "
t_bad:      .asciz "HS: not guest RAM: GPA "
t_cause:    .asciz "HS: cause "
t_spv:      .asciz " SPV "
t_gva:      .asciz " GVA "
t_htinst:   .asciz " htinst "
t_stval:    .asciz "    stval "
t_htval:    .asciz " htval "
t_gpa:      .asciz "    GPA "
t_chunk:    .asciz ", chunk "
t_host:     .asciz " -> host "
t_page:     .asciz ", page "
t_swapin:   .asciz " swapped in"
t_ecall:    .asciz "HS: ecall a7 "
t_a0:       .asciz ", a0 "
t_a2:       .asciz " a2 "
t_split:    .asciz "HS: chunk 1 split into 512 pages\n"
t_swapout:  .asciz "HS: page 0x212000 swapped out\n"
t_hlv:      .asciz "HS: hlv.d at "
t_get:      .asciz " -> "
t_hsv:      .asciz "HS: hsv.d at "
t_put:      .asciz " <- "
t_hlvx:     .asciz "HS: hlvx.wu at sepc -> "
t_hs:       .asciz "HS: "
t_faults:   .asciz " guest-page faults, "
t_ecalls:   .asciz " ecalls\n"

        .section .bss
        .balign 16384
groot:      .zero 16384                 # Sv39x4 root: 2048 entries, 16 KiB
gl1:        .zero 4096                  # level 1 for GPA 0 to 1 GiB
gl1_img:    .zero 4096                  # level 1 for GPA 2 GiB to 3 GiB
l0_split:   .zero 4096                  # level 0 for chunk 1 after the split
```

</details>

<Quiz id="q4" />

<Quiz id="q5" />

## Splitting a megapage {#split}

A 2 MiB leaf is cheap, but it maps 512 pages as one unit, and several things a hypervisor does need single pages. It may reclaim memory from a guest by swapping out a page the guest has not used for a while, or accept single pages back from a balloon driver in the guest. It may write-protect every page to learn which ones the guest modifies, which is how live migration finds the pages to copy again. It may merge identical pages of two guests into one read-only frame. Each of these changes the mapping of one 4 KiB page, which a single 2 MiB leaf cannot express.

So the hypervisor **splits** the chunk. It takes a fresh page for a level-0 G-stage table and fills its 512 entries with 4 KiB leaves for the 512 consecutive frames of the same block, frame $i$ at the block's address plus $i \times 4096$, with the same permissions as the big leaf. Then it replaces the level-1 leaf with a pointer to the new table, an entry with V = 1 and R = W = X = 0, and runs [`hfence.gvma`](/two-stage-translation#hfence). No data moves, and the guest sees the same bytes at the same guest physical addresses:

```asm id="split-code"
do_split:                               # chunk 1 -> 512 leaves of 4 KiB
        la   t0, chunks
        ld   s3, 8(t0)                  # chunk 1's host block
        la   t1, l0_split               # a new G-stage table page
        li   t2, 0
1:      slli t3, t2, 12
        add  t3, s3, t3                 # frame i of the same block
        srli t3, t3, 2
        ori  t3, t3, LEAF               # same permissions as the big leaf
        slli t4, t2, 3
        add  t4, t1, t4
        sd   t3, 0(t4)
        addi t2, t2, 1
        li   t4, 512
        bltu t2, t4, 1b
        srli t3, t1, 2
        ori  t3, t3, 1                  # V only: a pointer to the new table
        la   t4, gl1
        sd   t3, 8(t4)                  # gl1[1]: the leaf becomes a pointer
        hfence.gvma zero, zero
        la   t1, l0_split
        sd   zero, 144(t1)              # page 0x12 of chunk 1: GPA 0x212000
        hfence.gvma zero, zero          # before the frame could be reused
```

![Top, before the split: the level-1 G-stage entry for chunk 1 is a leaf that maps GPA 0x200000 to 0x3fffff onto the 2 MiB host block at 0x80400000 in one piece. Bottom, after: the same level-1 entry is a pointer (V = 1, R = W = X = 0) to a new level-0 table of 512 leaves; leaf 0 maps the frame at 0x80400000, leaf 1 the next frame 4 KiB higher, and so on up to leaf 511, the same block one frame at a time. Leaf 0x12, for GPA 0x212000, is drawn empty: that page has been swapped out. Nothing was copied.](figures/split.svg)

*Figure 4. A split changes how the block is mapped and leaves the memory where it is.*

**Fences.** Between the store and the fence, the hart may still use a cached 2 MiB translation or already use the new 4 KiB ones. Both map the same bytes with the same permissions, so either choice is correct, and the split alone is harmless even before the fence. Taking a page away is stricter. After clearing a leaf, the hypervisor must make sure that no hart can still reach the frame through an old translation before it gives the frame to anyone else; otherwise a vCPU on another hart could keep writing into memory that now belongs to someone else. `hfence.gvma` acts only on the hart that executes it, so a hypervisor that runs the guest on several harts asks each of them to fence (with an interprocessor interrupt, or the [SBI remote-fence call](/riscv-boot-sbi-and-device-trees#sbi-extensions) when it runs under firmware) and waits for all of them before reusing the frame.

A split costs one extra 4 KiB table per chunk, and G-stage walks for that chunk take three levels again.

The program splits chunk 1 at the guest's first `ecall`, then swaps out page 0x12 of the chunk, the page at GPA 0x212000, by clearing its leaf. In the program the frame keeps its contents, so swapping the page back in only restores the leaf; a real hypervisor would write the page to disk and later read it into whatever frame is free. The hypervisor picked the page without looking inside it, and the page happens to hold the guest's last-level page table: before that `ecall` the guest wrote an Sv39 root table at GPA 0x210000, a level-1 table at 0x211000 and a level-0 table at 0x212000, mapping GVA 0x5000 to GPA 0x205000 and GVA 0x6000 to GPA 0xa00000 with supervisor pages (U = 0). After the `ecall` the guest turns its translation on and loads from GVA 0x5008, and the output continues:

```text id="out-split"
HS: chunk 1 split into 512 pages
HS: page 0x212000 swapped out
HS: cause 21 SPV 1 GVA 1 htinst 0x3000
    stval 0x5008 htval 0x8480a
    GPA 0x212028, page 0x212000 swapped in
HS: ecall a7 2, a0 0x5008 a2 0x2a
```

This is an implicit-access fault. The cause is 21 because the guest was loading, and `stval` holds 0x5008, the load's GVA. `htval` shifted left gives 0x212028: the level-0 table at 0x212000 plus 5 × 8, the PTE for VPN[0] = 5 of GVA 0x5008, which the walk tried to read. `htinst` holds the pseudoinstruction 0x3000, an RV64 read for VS-stage translation, so the handler took the low 2 bits as zero instead of copying them from `stval`. The guest's root and level-1 tables on pages 0x210000 and 0x211000 stayed mapped, so its instruction fetches never faulted. After the swap-in, the load ran again, walked all three levels and read the 42 that the guest stored at the start, reported as `a2 0x2a`.

<Quiz id="q6" />

## Reaching into the guest: HLV, HLVX and HSV {#hlv}

A hypervisor often needs guest memory at a guest *virtual* address. The guest may pass a pointer to a buffer in a register when it [calls the hypervisor](/hypervisor-sbi-and-virtual-instructions#hypervisor-as-sbi); the hypervisor may need the instruction at `sepc`, because [`htinst` may be zero](/trap-and-emulate-mmio#fetch); or it may emulate an instruction that reads or writes memory. Translating such an address in software means walking the guest's page tables by hand, with every table address itself translated through the G stage. The H extension does this in hardware with the **hypervisor virtual-machine load and store instructions**:

| Group | Instructions | Like |
|---|---|---|
| HLV | `hlv.b`, `hlv.bu`, `hlv.h`, `hlv.hu`, `hlv.w`, `hlv.wu`, `hlv.d` | `lb` to `ld` |
| HLVX | `hlvx.hu`, `hlvx.wu` | `lhu`, `lwu`, with execute permission |
| HSV | `hsv.b`, `hsv.h`, `hsv.w`, `hsv.d` | `sb` to `sd` |

Each performs one memory access as though V were 1: through the VS stage with `vsatp`, then through the G stage with `hgatp`, with the privilege that `hstatus.SPVP` selects, VS when SPVP = 1 and VU when SPVP = 0. The hypervisor's own `sstatus.SUM` is ignored, since the access is checked as the guest's. The make-executable-readable bit MXR ([SUM and MXR](/riscv-satp-tlb-and-page-faults#sum-mxr)) works at two levels: `vsstatus.MXR` affects only the VS stage, while HS-mode's `sstatus.MXR` makes execute-only pages readable in both stages.

**HLVX** reads like `hlv.hu` or `hlv.wu`, except that execute permission takes the place of read permission in both stages: the page must be executable, and it need not be readable. The physical memory attributes and PMP must still allow both reading and execution. HLVX exists to read guest instructions, including instructions on pages the guest made execute-only. It is still a load, so a failing HLVX raises a load page fault or a load guest-page fault (13 or 21), never a fetch exception.

**Where they may run.** These instructions are valid in M-mode and HS-mode, and in U-mode when `hstatus.HU` is 1. In U-mode with HU = 0 they raise an illegal-instruction exception. In VS-mode or VU-mode they raise a virtual-instruction exception (cause 22), so a guest cannot use them, and a hypervisor that runs another hypervisor as its guest emulates them.

**Faults.** An HLV runs at V = 0, so a failing HLV is a trap from HS-mode, routed by `medeleg` with `hedeleg` playing no part. A VS-stage failure raises an ordinary page fault (13 or 15) and a G-stage failure a guest-page fault (21 or 23). `stval` holds the GVA and `hstatus.GVA` is 1, but `hstatus.SPV` is 0, because the trap came from V = 0. Among traps that report an address in `stval`, this is the one case in which GVA and SPV differ. The handler has to recognise the fault as its own: if the guest passed a bad pointer, the hypervisor reports an error to the guest or injects a fault into it, and the host carries on.

HLV uses whatever `vsatp` and `hgatp` hold at that moment. A hypervisor that runs several guests must therefore use it while that guest's `vsatp`, `hgatp` and `vsstatus` are loaded, normally in the trap handler before the hart switches to another guest.

The program's hypervisor answers the guest's second `ecall` like this, with the printing left out:

```asm id="hlv-code"
do_hlv:                                 # look at the guest's memory
        ld   s1, 64(sp)                 # the guest's a0, a GVA
        csrr s2, sepc                   # a fault below would overwrite sepc
        hlv.d s3, (s1)                  # load as the guest would
        addi s3, s3, 1
        hsv.d s3, (s1)                  # store as the guest would
        hlvx.wu s3, (s2)                # the instruction at the guest's sepc
        li   s1, 0x6000
        hlv.d s3, (s1)                  # GPA 0xa00000 is not backed yet
        csrw sepc, s2                   # undo what the nested trap changed
        li   t0, SPV
        csrs hstatus, t0
        li   t0, SPP
        csrs sstatus, t0
        j    next
```

> [!REALRUN] On a real machine
> The rest of the program's output on QEMU's virt machine with the CPU `rv64,h=true`:
>
> ```text id="out-hlv"
> HS: hlv.d at 0x5008 -> 0x2a
> HS: hsv.d at 0x5008 <- 0x2b
> HS: hlvx.wu at sepc -> 0x73
> HS: cause 21 SPV 0 GVA 1 htinst 0x6c0049f3
>     stval 0x6000 htval 0x280000
>     GPA 0xa00000, chunk 5 -> host 0x80a00000
> HS: hlv.d at 0x6000 -> 0x0
> HS: ecall a7 0, a0 0x5008 a2 0x2b
> HS: 5 guest-page faults, 3 ecalls
> ```

The first `hlv.d` translated GVA 0x5008 through the guest's three levels to GPA 0x205008 and through the split G stage to offset 0x5008 of chunk 1's host block at 0x80400000, and read the guest's 42. The `hsv.d` wrote 43 back, and the guest's final load reports `a2 0x2b`. The `hlvx.wu` at `sepc` read 0x73, the encoding of `ecall`; the guest's code page is executable in both stages, as HLVX requires. The second `hlv.d` went to GVA 0x6000, which the guest maps to GPA 0xa00000 in chunk 5, never touched. It faulted inside the hypervisor: cause 21 with SPV = 0 and GVA = 1, as described above. Its `htinst` is the `hlv.d` itself with the rs1 field cleared, the same transformation as for the guest's `sd`. The same first-touch handler backed chunk 5, the `sret` returned to the `hlv.d` in HS-mode, and the retry read 0 from the fresh block.

That nested trap is the subtle part of the code. It overwrote `sepc`, it set `hstatus.SPV` to 0, and its `sret` set `sstatus.SPP` to 0, as every `sret` does. Before its own `sret`, the `ecall` handler restores all three, or it would return to the wrong address with V = 0 or in VU-mode. In total the run took 5 guest-page faults, three for first touches, one for the swapped-out table and one for the hypervisor's own `hlv.d`, and 3 `ecall` exits.

![The hypervisor in HS-mode executes hlv.d at GVA 0x5008 with hstatus.SPVP = 1. The access goes right through the VS stage (vsatp, the guest's three-level Sv39 tables, checked with VS privilege) to GPA 0x205008, then through the G stage (hgatp, the split chunk 1) to offset 0x5008 of the host block at 0x80400000, and returns 42. A second path below: hlv.d at GVA 0x6000 reaches GPA 0xa00000, which has no G-stage leaf; the fault comes back to HS-mode as cause 21 with SPV = 0, GVA = 1, stval 0x6000 and htval 0x280000, the handler backs chunk 5, and the hlv.d runs again and returns 0.](figures/hlv-path.svg)

*Figure 5. One hlv.d through both stages, and one that faults back into the hypervisor.*

<Quiz id="q7" />

## SPVP and HU {#spvp-hu}

**SPVP** is set on every trap from V = 1 to the guest's privilege at the time of the trap, so by default an HLV is checked exactly as the guest's own access would have been. A trap from V = 0 leaves SPVP alone, which is why it was still 1 when the hypervisor's `hlv.d` faulted and returned. The hypervisor may also write SPVP itself. With SPVP = 0 the access is checked as a VU access, which suits a pointer that came from a guest user process: if the program's hypervisor had cleared SPVP before its first `hlv.d`, the access to GVA 0x5008 would have failed with a load page fault, cause 13, because that page is a supervisor page with U = 0 in the guest's table.

**HU** (bit 9) lets a part of the hypervisor run in U-mode, for example a device model kept in an ordinary process for protection against its own bugs, and still use HLV, HLVX and HSV on the guest's memory. This is also why SPVP is a separate field. HLV could have taken its privilege from `sstatus.SPP`, but an `sret` into U-mode always leaves SPP = 0, so a U-mode device model could then never access guest memory with VS privilege. SPVP is untouched by transitions between HS-mode and U-mode. HU covers only these three groups: `hfence.vvma` and `hfence.gvma` in U-mode raise an illegal-instruction exception whatever HU is.

<Quiz id="q8" />

## Exercise: a hart that writes zero to htval {#exercise}

The program relied on QEMU reporting the GPA in `htval`. Suppose instead that the hart writes zero to `htval` and to `htinst` on every guest-page fault, as the specification allows. The guest has Sv39 on, with the tables of the split section, and its load at GVA 0x5008 faults with cause 21. How can the hypervisor find the GPA it must back, and how does it tell an implicit-access fault from a fault on the data page?

> [!SOLUTION] Show solution
>
> 1. The hypervisor walks the guest's tables in software, as the hart did. It reads `vsatp` to find the guest's root table, GPA 0x210000, and splits GVA 0x5008 into its three indices: VPN[2] = 0, VPN[1] = 0 and VPN[0] = 5, with 0x008 as the page offset.
> 2. Each step needs one guest PTE, whose GPA is the table's GPA plus 8 times the index: 0x210000, then 0x211000, then 0x212028 for the last level. Before reading a PTE, the hypervisor looks the PTE's GPA up in its own G-stage records. If that page has no G-stage leaf, the walk would fail there, so this GPA is the one to back, and the fault was an implicit access.
> 3. If the PTE's page is mapped, the hypervisor reads the PTE through its own mapping of the host frame and moves on to the next level. At the leaf it computes the data GPA, the leaf's PPN times 4096 plus the page offset:
>
>    $$
>    \text{0x205} \times 4096 + \text{0x008} = \text{0x205008}.
>    $$
>
>    If that page has no G-stage leaf, it is the one to back, and the fault was on the data access itself.
> 4. If every page along the way is mapped, another vCPU's handler has backed the page in the meantime, or the hart used an empty entry it had cached before a fence; the hypervisor runs `hfence.gvma` and returns, and the instruction runs again.
> 5. The result is a hint. Another vCPU of the same guest can change the guest's tables while the hypervisor walks them, so the hypervisor backs the page it found and retries; if it guessed wrong, the guest faults again and the walk is repeated. In the run of this chapter, the walk would stop at step 2 on PTE address 0x212028, the address QEMU reported in `htval`.

When the GPA is not guest RAM at all, the fault is a device access, and the [next chapter](/trap-and-emulate-mmio) decodes the trapping instruction from `htinst` and emulates the device.

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, the Hypervisor Extension chapter (version 1.0): the trap cause codes, `htval`, `htinst`, `hstatus`, `hedeleg`, two-stage address translation, guest-page faults, and the hypervisor virtual-machine load and store instructions.
- The same volume's Supervisor-Level ISA chapter: Sv39, superpages and `sfence.vma`.
