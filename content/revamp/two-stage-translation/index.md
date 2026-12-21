---
title: "The Hypervisor Extension II: Two-Stage Address Translation, hgatp and the G Stage"
slug: "two-stage-translation"
date: "2026-12-22"
updated: "2026-12-22"
description: "How the RISC-V hypervisor extension gives a guest memory of its own: guest virtual, guest physical and host physical addresses, the hgatp register and the x4 page-table formats, the rules for G-stage entries, the cost of a two-stage walk, and the HFENCE instructions. A bare-metal hypervisor on QEMU maps a guest's RAM and moves one of its pages."
tags: [risc-v, hypervisor, h-extension, virtualization, nested-paging, g-stage, hgatp, vmid, page-tables, tlb]
series: "riscv"
series_order: 33
teaches: [gpa-gva-hpa, g-stage-translation, hgatp-vmid, g-stage-pte-rules, two-dimensional-walk-cost, hfence-gvma-vvma]
mentions: [nested-paging, sv39-walk, sv39-pte-format, satp-format, riscv-satp-asid, tlb-and-sfence-vma, sv48-sv57, vs-csr-aliasing]
prerequisites: [h-extension-modes-and-csrs, riscv-satp-tlb-and-page-faults]
merged_from: []
---

The guest in [the previous chapter](/h-extension-modes-and-csrs) ran with V = 1, but every address it used reached host memory directly, the same memory the hypervisor itself used. A real guest kernel expects RAM of its own at the address where its board puts RAM, 0x80000000 on QEMU's virt machine. It builds page tables in that RAM and loads their root into `satp`, as any kernel does. The hypervisor, for its part, wants to place that RAM wherever host memory happens to be free, and it must keep the guest away from everything else.

The H extension provides this with a second page table that the guest cannot see. This chapter covers the three kinds of address involved, the `hgatp` register that points at the second table, the "x4" page-table formats, the rules for entries in the second table, what a TLB miss costs when two tables must be walked, and the fences that keep cached translations correct. A bare-metal hypervisor on QEMU gives its guest RAM at guest physical address 0x80000000, backed by host memory at 0x80400000, and then moves one of the guest's pages while the guest runs.

**Prerequisites:** [Sv39 page tables](/riscv-sv39-page-tables) and [satp, the TLB and sfence.vma](/riscv-satp-tlb-and-page-faults) for one-stage translation; [the H extension's modes and CSRs](/h-extension-modes-and-csrs) for V = 1, the VS CSRs and how a hypervisor enters a guest; and [nested paging](/protection-virtual-everything#nested-paging) for the general idea.

## Three kinds of address {#three-addresses}

A program or kernel inside a guest issues **guest virtual addresses** (GVAs). The guest's page tables translate them into **guest physical addresses** (GPAs), which the guest takes to be RAM and device registers. The hypervisor's page tables translate GPAs into **host physical addresses** (HPAs), which reach real memory; the privileged specification calls these supervisor physical addresses. The H extension names the two translations the **VS stage** and the **G stage**, G for guest physical. Together they are [nested paging](/protection-virtual-everything#nested-paging), the scheme x86 calls EPT or NPT, in its RISC-V form.

Each stage has its own root register. The VS stage is rooted in `vsatp`. When V = 1 an instruction that names `satp` reaches `vsatp` instead, as [the previous chapter](/h-extension-modes-and-csrs#vs-csrs) showed, so a guest kernel installs its page table in `vsatp` without knowing it. The G stage is rooted in `hgatp`, which only HS-mode and M-mode can access; an attempt from VS-mode raises a virtual-instruction exception. Whatever the guest writes into its own tables yields only a GPA, and every GPA then passes through tables that the hypervisor owns. Memory isolation between guests, and between a guest and the host, rests on that.

Figure 1 follows one load from the program later in this chapter. The guest kernel loads from GVA 0x40200000, and its own tables map that address to GPA 0x80200000, and the hypervisor's G stage maps the GPA to HPA 0x80600000, where the bytes really are. The bits below the page boundary pass through both stages unchanged, so a byte 8 bytes past the GVA is 8 bytes past the HPA.

![Three boxes from top to bottom. The guest kernel loads from the guest virtual address 0x40200000; the VS stage, the guest's own page tables with their root in vsatp, translates it into the guest physical address 0x80200000, which the guest takes for RAM. The G stage, the hypervisor's page tables with their root in hgatp, translates that into the host physical address 0x80600000, where the bytes really are. A note at the bottom says that the TLB may cache the whole translation from guest virtual to host physical in one entry.](figures/two-stage.svg)

*Figure 1. One guest load, translated twice. The guest owns the first stage and the hypervisor the second.*

Two-stage translation is always in effect when V = 1, and there is no bit that turns it off. Either stage can still be made trivial. A guest that leaves `vsatp` in Bare mode uses its GPAs directly as virtual addresses, which is how the guest of the previous chapter ran. An `hgatp` in Bare mode makes every GPA equal to the HPA and gives no protection beyond [physical memory protection](/riscv-pmp), which checks the final physical address whatever the value of V. When V = 0, `vsatp` affects nothing, apart from the special hypervisor loads and stores of [the next chapter](/guest-page-faults-and-hlv#hlv) and M-mode loads and stores made with `mstatus.MPRV` as though V were 1.

One rule is easy to miss. When V = 1, memory accesses that would normally bypass translation still go through the G stage. The most important of these are the hardware's own reads and writes of the guest's page tables during a VS-stage walk. The guest's tables live in guest RAM, at GPAs, so every read of a guest page-table entry is itself translated by the G stage. This is where the cost discussed later in the chapter comes from.

<Quiz id="q1" />

## hgatp: the root of the G stage {#hgatp}

`hgatp`, the hypervisor guest address translation and protection register, does for the G stage what `satp` does for one-stage translation (Figure 2). MODE, in bits 63:60, selects the scheme: 0 for Bare, 8 for Sv39x4, 9 for Sv48x4 and 10 for Sv57x4, with the other values reserved. VMID, in bits 57:44, is a **virtual machine identifier**. PPN, in bits 43:0, is the physical page number of the G-stage root table, its host physical address shifted right by 12. Bits 59:58 are zero.

![Two 64-bit registers drawn as rows of fields, high bits first, with bit numbers above and field widths below. hgatp: MODE in bits 63 to 60, 4 bits; two zero bits, 59 and 58; VMID in bits 57 to 44, 14 bits; PPN in bits 43 to 0, 44 bits. satp for comparison: MODE in bits 63 to 60, ASID in bits 59 to 44, 16 bits, and PPN in bits 43 to 0. Below, the hgatp MODE values: 0 Bare, 8 Sv39x4, 9 Sv48x4 and 10 Sv57x4.](figures/hgatp.svg)

*Figure 2. hgatp next to satp. The VMID is 2 bits narrower than the ASID, and the bits between it and MODE are zero.*

**The VMID.** A TLB may cache whole translations from GVA to HPA, and two guests can use the same GVA, and even the same guest ASID, for different memory. The VMID keeps them apart, in the way the [ASID](/riscv-satp-tlb-and-page-faults#asid) keeps two processes apart. Cached guest translations belong to the VMID that was in `hgatp` when they were made, and the effective tag of a guest translation is the VMID combined with the guest's own ASID. How many VMID bits exist is up to the hardware. That number, VMIDLEN, is at most 14 on RV64 and may be 0, and the low bits are implemented first. Software finds it by writing ones to every VMID bit and reading back which of them stayed. A hypervisor with more guests than VMIDs can still run them all: it reuses VMIDs and flushes the translations of a VMID before giving it to another guest, and with VMIDLEN = 0 it flushes on every switch between guests.

**Writing hgatp.** A write to `satp` with an unsupported MODE is ignored entirely. The specification says explicitly that `hgatp` behaves differently: its fields are WARL ("write any, read legal"), so after any write the register holds some legal value. An implementation also need not support every defined mode. A hypervisor therefore writes the mode it wants and reads `hgatp` back, and if MODE reads back as something else, that mode is not available. Two further rules mirror `satp`. Selecting Bare requires zeros in all the other fields. And writing `hgatp` neither discards cached translations nor orders earlier stores to the page tables before later walks, so when a guest's tables have changed, or a VMID is reused, the hypervisor runs `hfence.gvma` before or after the write ([fences](#hfence)). M-mode can also set `mstatus.TVM` to make HS-mode's accesses to `hgatp` trap as illegal instructions, as TVM does for `satp`.

**Problem.** A hypervisor puts the G-stage root of a guest at host physical 0x80100000 and gives the guest VMID 1 and Sv39x4. What goes in each field of `hgatp`?

> [!SOLUTION] Show solution
>
> 1. MODE is 8, for Sv39x4, in bits 63:60.
> 2. VMID is 1, in bits 57:44. Bits 59:58 are 0.
> 3. PPN is the root's address shifted right by 12:
>
>    $$\text{0x80100000} \gg 12 = \text{0x80100}.$$
>
> 4. The two low bits of that PPN are 0, as the next section requires of a G-stage root, which must be aligned to 16 KiB.

<Quiz id="q2" />

## The x4 formats: a root four times larger {#x4}

Each G-stage format is the one-stage format of the same name with the incoming address widened by 2 bits. Sv39x4 translates 41-bit GPAs, Sv48x4 50-bit ones and Sv57x4 59-bit ones. The 2 extra bits all go to the top index, which for Sv39x4 is VPN[2] in bits 40:30 and grows from 9 bits to 11 (Figure 3). An 11-bit index selects one of 2048 entries, and at 8 bytes per entry the root table takes 16 KiB. It must be aligned to 16 KiB, which is why the two low bits of the PPN in `hgatp` always read as zero. Only the root grows. Every table below it is an ordinary 4 KiB table of 512 entries, and every entry has the [Sv39 format](/riscv-sv39-page-tables#pte). A GPA with any bit set above the top of the format, any of bits 63:41 for Sv39x4, cannot be translated and raises a guest-page fault.

![Top: an Sv39 virtual address of 39 bits splits into VPN[2] in bits 38 to 30, VPN[1] in bits 29 to 21 and VPN[0] in bits 20 to 12, 9 bits each, and a 12-bit page offset. Below it, an Sv39x4 guest physical address of 41 bits splits the same way, except that VPN[2] has 11 bits, bits 40 to 30. Bottom: the Sv39 root table has 512 entries of 8 bytes, 4 KiB; the Sv39x4 root table, drawn four times as tall, has 2048 entries, 16 KiB, and must be aligned to 16 KiB. The tables below the root have 512 entries and 4 KiB in both schemes.](figures/x4-root.svg)

*Figure 3. Sv39 and Sv39x4 split an address the same way below bit 30. Only the root index, and with it the root table, is larger.*

The reason for the 2 bits lies in RV32. Sv32 has 32-bit virtual addresses but 34-bit physical addresses, so a G stage limited to 32-bit guest physical addresses could not virtualize an RV32 machine that uses its full physical range. Sv32x4 adds the 2 bits, and making only the root four times larger is the cheapest way to do it. The specification remarks that the 12 KiB wasted when a guest does not need the larger space hardly matters. The 64-bit formats follow the same pattern, which lets a hart that implements only Sv39 still give its guests a 41-bit guest physical space without falling back to shadow page tables.

**Problem.** Under Sv39x4, which entries does a walk for GPA 0x80200000 read? Which root entry serves GPA $2^{40}$?

> [!SOLUTION] Show solution
>
> 1. Write the address as powers of two: 0x80200000 is $2^{31} + 2^{21}$.
> 2. VPN[2] is bits 40:30, here $2^{31} \gg 30 = 2$. VPN[1] is bits 29:21, here $2^{21} \gg 21 = 1$. VPN[0] and the offset are 0.
> 3. The walk reads root entry 2 and then entry 1 of the level-1 table. If that entry is a 2 MiB leaf the walk ends there; otherwise it goes on to entry 0 of a level-0 table.
> 4. $2^{40}$ has only bit 40 set, so VPN[2] is $2^{40} \gg 30 = 1024$. An Sv39 root has entries 0 to 511 only, so this GPA, at 1 TiB, is reachable only through the extra 2 bits of the x4 root.

<Quiz id="q3" />

## G-stage page-table entries {#g-stage-ptes}

G-stage tables use the Sv39 entry bit for bit: V in bit 0, R, W and X in bits 1 to 3, U in bit 4, G in bit 5, A in bit 6, D in bit 7, and the PPN above them. The G-stage walk is the [Sv39 walk](/riscv-sv39-page-tables#walk) with `hgatp` in place of `satp` and with guest-page faults in place of page faults. A few rules are specific to the G stage:

- **Every G-stage access counts as a user-mode access.** When the G stage checks the U bit, the current mode is always taken to be U-mode, whether the access came from the guest kernel in VS-mode or a guest program in VU-mode. A G-stage leaf therefore needs U = 1, and a leaf with U = 0 faults for every access the guest makes. The U bit in the guest's own VS-stage entries keeps its usual meaning inside the guest.
- **R, W and X are checked as in the VS stage.** A guest store needs W at both stages, and a fetch needs X at both. The guest can grant itself anything in its own tables, and the G stage still has the last word.
- **The guest's page-table accesses are implicit loads and stores.** When the hardware reads a guest page-table entry during the VS-stage walk, the G stage checks that read as a load, whatever the original instruction was, and an update of A or D in a guest entry as a store. The pages that hold the guest's tables therefore need R in the G stage, and W as well if the hardware updates A and D. A failure is still reported for the original access type: a fetch that fails while the hardware reads a guest page-table entry is an instruction guest-page fault.
- **A and D.** When hardware updating is off, a G-stage leaf with A = 0, or with D = 0 on a store, raises a guest-page fault instead of being updated. Updating is off unless the Svadu extension is present and M-mode has set `menvcfg.ADUE`, so a hypervisor that does not track its guests' accesses sets A and D in every G-stage leaf it writes.
- **G is reserved.** The global bit has no meaning in G-stage entries; software should clear it, and hardware ignores it.

Faults in the G stage are guest-page faults: cause 20 for an instruction fetch, 21 for a load and 23 for a store or AMO. They always reach the hypervisor and never the guest's own handler, and [the next chapter](/guest-page-faults-and-hlv#which-stage) is about them.

The program in the next section writes two kinds of G-stage leaf, and the guest writes two kinds of VS-stage leaf:

- `0xdf` is binary 1101 1111: V, R, W, X, U, A and D. It maps the guest's code.
- `0xd7` is binary 1101 0111: the same without X. It maps the guest's data.
- `0xcf` and `0xc7`, the guest's own leaves, are `0xdf` and `0xd7` with U clear, because the guest kernel's pages are supervisor pages inside the guest.

> [!DEEPER] Going deeper
>
> - G-stage entries have a U bit at all because the specification did not want to rule out a hypervisor that shares some page tables between its G stage and its own HS-level translation, where U matters.
> - `vsstatus.MXR` (make executable readable) affects only the VS stage. A guest that sets it can load from its own execute-only pages, but G-stage execute-only pages stay unreadable to it. MXR set in HS-mode's `sstatus` overrides execute-only permission at both stages, which matters for the [hypervisor loads of the next chapter](/guest-page-faults-and-hlv#hlv).
> - With Svadu, `menvcfg.ADUE` turns hardware A/D updating on for HS-level and G-stage translation, and `henvcfg.ADUE` does the same for the guest's VS-stage entries.

<Quiz id="q4" />

## A hypervisor with a G stage {#program}

The program for this section is one bare-metal ELF on QEMU's virt machine with the H extension turned on. M-mode opens physical memory protection, delegates the guest's `ecall` (cause 10) to HS-mode and drops to HS-mode, as in [the previous chapter](/h-extension-modes-and-csrs#enter-guest). The program's own link script puts the hypervisor at host physical 0x80000000 and the guest's image at 0x80400000, which gives this plan:

| What | GVA | GPA | HPA |
|---|---|---|---|
| guest code | 0x80000000 | 0x80000000 | 0x80400000 |
| guest data | 0x40200000 | 0x80200000 | 0x80600000 |
| guest data, moved | 0x40200000 | 0x80200000 | 0x80800000 |
| hypervisor | none | none | 0x80000000 |

The guest believes that its RAM starts at 0x80000000, as on a real virt board, and no GPA leads to the hypervisor's memory at all.

HS-mode first probes `hgatp`. It writes ones to every VMID bit and counts the ones that stay, then writes MODE 8, 9 and 10 in turn and prints each mode that reads back unchanged. Then it builds the G stage and installs it:

```asm id="gstage-build"
        la   t0, groot                  # build the G stage
        la   t1, gl1
        srli t1, t1, 2
        ori  t1, t1, 1
        sd   t1, 16(t0)                 # groot[2]: pointer to gl1
        la   t0, gl1
        li   t1, (0x80400000 >> 2) | LEAF_RWX
        sd   t1, 0(t0)                  # gl1[0]: GPA 0x80000000 -> 0x80400000
        li   t1, (0x80600000 >> 2) | LEAF_RW
        sd   t1, 8(t0)                  # gl1[1]: GPA 0x80200000 -> 0x80600000
        li   t0, 0x80600000
        li   t1, 42
        sd   t1, 0(t0)                  # what the guest will find
        li   t0, 0x80800000
        li   t1, 99
        sd   t1, 0(t0)                  # a second page, for later
        la   t0, groot
        srli t0, t0, 12
        li   t1, (SV39X4 << 60) | (1 << 44)
        or   t0, t0, t1
        csrw hgatp, t0                  # Sv39x4, VMID 1, root groot
        hfence.gvma zero, zero
```

The root `groot` is 16 KiB of zeros aligned to 16 KiB, and `gl1` is one ordinary 4 KiB table. GPA 0x80000000 has VPN[2] = 2, so root entry 2, at byte offset 16, points to `gl1`; a pointer has only V set. An entry holds the next address shifted right by 12 and then left by 10, which for an aligned address is a single shift right by 2. In `gl1`, entry 0 maps the 2 MiB at GPA 0x80000000 to HPA 0x80400000 with `0xdf`, and entry 1 maps the 2 MiB at GPA 0x80200000 to HPA 0x80600000 with `0xd7`. Both are level-1 leaves, 2 MiB [megapages](/riscv-sv39-page-tables#superpages), and both host addresses are 2 MiB aligned, as a megapage requires. HS-mode then stores 42 at HPA 0x80600000 and 99 at HPA 0x80800000, composes `hgatp` from MODE 8, VMID 1 and the root's page number, and fences. It enters the guest with `vsatp` = 0, `hstatus.SPV` = 1, `sstatus.SPP` = 1 and `sepc` set to 0x80000000, a guest physical address, followed by `sret`.

The guest starts without a VS stage, so its first addresses are GPAs. It builds a small Sv39 table of its own and turns it on:

```asm id="guest-code"
guest:                                  # VS-mode, no VS stage yet
        la   t0, gpt                    # pc-relative: a guest physical address
        li   t1, (0x80000000 >> 2) | 0xcf
        sd   t1, 16(t0)                 # gpt[2]: GVA 0x80000000 -> GPA same
        li   t1, (0x80000000 >> 2) | 0xc7
        sd   t1, 8(t0)                  # gpt[1]: GVA 0x40000000 -> GPA 0x80000000
        srli t0, t0, 12
        li   t1, 8 << 60
        or   t0, t0, t1
        csrw satp, t0                   # V = 1, so this writes vsatp
        sfence.vma
        li   s0, 0x40200000             # a guest virtual address
        ld   a1, 0(s0)                  # GVA -> GPA 0x80200000 -> HPA
        li   t0, 7
        sd   t0, 0(s0)                  # replace it, for the host to find
        li   a0, 1
        ecall                           # report 1
        ld   a1, 0(s0)                  # the same GVA, after the move
        li   a0, 2
        ecall                           # report 2
```

`la` computes an address relative to the pc, so `gpt` comes out as a guest physical address, although the bytes sit 4 MiB higher in host memory. Entry 2 of the guest's table maps the 1 GiB at GVA 0x80000000 to the same GPAs, so the code keeps running after the switch, and entry 1 maps the 1 GiB at GVA 0x40000000 to GPA 0x80000000, readable and writable. Both are gigapages. `csrw satp` writes `vsatp`, and `sfence.vma` at V = 1 flushes the guest's own translations. The guest then loads from GVA 0x40200000, which its table turns into GPA 0x80200000 and the G stage into HPA 0x80600000, and it replaces the value with 7 and reports with `ecall`. After the hypervisor has answered, it loads from the same GVA again and reports once more.

The hypervisor's trap handler prints the value the guest read. This toy hypervisor saves no guest registers, so it reads the guest's `a1` directly; [the first hypervisor lab](/build-a-tiny-hypervisor-1#world-switch) builds a proper world switch. It also reads HPA 0x80600000 itself. Then it moves the guest's data:

```asm id="remap"
        la   t0, gl1
        li   t1, (0x80800000 >> 2) | LEAF_RW
        sd   t1, 8(t0)                  # gl1[1]: GPA 0x80200000 -> 0x80800000
        li   t0, 0x80200000 >> 2        # the GPA, shifted right by 2
        li   t1, 1                      # the VMID
        hfence.gvma t0, t1
        csrr t0, sepc
        addi t0, t0, 4
        csrw sepc, t0                   # resume after the ecall
        sret
```

The store changes `gl1[1]` so that GPA 0x80200000 now leads to HPA 0x80800000, where the 99 is. The hart may still hold the old translation in its TLB, so the hypervisor runs `hfence.gvma` with the GPA shifted right by 2 in rs1 and VMID 1 in rs2, which discards the G-stage translations of that one GPA in that one virtual machine. Then it advances `sepc` past the `ecall` and returns to the guest.

<details><summary>Full program</summary>

```asm id="twostage-full"
# Two-stage translation on QEMU's virt machine. M-mode drops to HS-mode.
# HS probes hgatp, builds an Sv39x4 G stage that maps guest physical
# 0x80000000 to host physical 0x80400000 (code) and 0x80200000 to
# 0x80600000 (data), and enters the guest. The guest turns on its own
# Sv39 VS stage, reads through both stages, writes, and reports back by
# ecall. HS then moves the data page and fences one GPA of one VMID.
        .equ UART,     0x10000000
        .equ LEAF_RWX, 0xdf             # V R W X U A D
        .equ LEAF_RW,  0xd7             # V R W U A D
        .equ SV39X4,   8

        .option norvc
        .section .text.init
        .globl _start
_start:                                 # M-mode
        la   t0, m_trap
        csrw mtvec, t0
        li   t0, -1
        csrw pmpaddr0, t0
        li   t0, 0x1f
        csrw pmpcfg0, t0                # HS, VS and VU may reach all memory
        li   t0, 1 << 10
        csrw medeleg, t0                # ecall from VS-mode goes to HS
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S, MPV = 0: mret enters HS
        la   t0, hs_main
        csrw mepc, t0
        mret

hs_main:                                # HS-mode
        la   t0, hs_trap
        csrw stvec, t0
        li   t0, (SV39X4 << 60) | (0x3fff << 44)
        csrw hgatp, t0                  # ones in every VMID bit
        csrr t0, hgatp
        slli t0, t0, 6
        srli t0, t0, 50                 # VMID, bits 57:44
        li   a1, 0
1:      andi t1, t0, 1                  # count the ones that stayed
        add  a1, a1, t1
        srli t0, t0, 1
        bnez t0, 1b
        la   a0, m_vmid
        call show
        li   s2, 8                      # try MODE 8, 9 and 10
2:      slli t0, s2, 60
        csrw hgatp, t0
        csrr t0, hgatp
        srli t0, t0, 60
        bne  t0, s2, 3f                 # it did not stick: unsupported
        la   a0, m_mode
        mv   a1, s2
        call show
3:      addi s2, s2, 1
        li   t0, 11
        blt  s2, t0, 2b
        csrw hgatp, zero

        la   t0, groot                  # build the G stage
        la   t1, gl1
        srli t1, t1, 2
        ori  t1, t1, 1
        sd   t1, 16(t0)                 # groot[2]: pointer to gl1
        la   t0, gl1
        li   t1, (0x80400000 >> 2) | LEAF_RWX
        sd   t1, 0(t0)                  # gl1[0]: GPA 0x80000000 -> 0x80400000
        li   t1, (0x80600000 >> 2) | LEAF_RW
        sd   t1, 8(t0)                  # gl1[1]: GPA 0x80200000 -> 0x80600000
        li   t0, 0x80600000
        li   t1, 42
        sd   t1, 0(t0)                  # what the guest will find
        li   t0, 0x80800000
        li   t1, 99
        sd   t1, 0(t0)                  # a second page, for later
        la   t0, groot
        srli t0, t0, 12
        li   t1, (SV39X4 << 60) | (1 << 44)
        or   t0, t0, t1
        csrw hgatp, t0                  # Sv39x4, VMID 1, root groot
        hfence.gvma zero, zero
        csrw vsatp, zero                # the guest starts with no VS stage
        li   t0, 1 << 7
        csrs hstatus, t0                # SPV = 1
        li   t0, 1 << 8
        csrs sstatus, t0                # SPP = 1: sret enters VS-mode
        li   t0, 0x80000000
        csrw sepc, t0                   # the guest's first instruction (GPA)
        sret

hs_trap:                                # HS-mode: an ecall from the guest
        mv   s1, a1                     # what the guest read
        mv   s3, a0                     # which report this is
        la   a0, m_guest
        mv   a1, s1
        call show
        li   t0, 2
        beq  s3, t0, done
        li   t0, 0x80600000
        ld   a1, 0(t0)                  # what the guest wrote, seen by host
        la   a0, m_host
        call show
        la   t0, gl1
        li   t1, (0x80800000 >> 2) | LEAF_RW
        sd   t1, 8(t0)                  # gl1[1]: GPA 0x80200000 -> 0x80800000
        li   t0, 0x80200000 >> 2        # the GPA, shifted right by 2
        li   t1, 1                      # the VMID
        hfence.gvma t0, t1
        csrr t0, sepc
        addi t0, t0, 4
        csrw sepc, t0                   # resume after the ecall
        sret
done:   j    pass

m_trap:                                 # anything reaching M-mode is a bug
        la   a0, m_mtrap
        csrr a1, mcause
        call show
        li   a0, 3
        j    fail

show:                                   # print the string at a0, a1 in decimal
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      la   t2, digits + 20            # digits[20] stays 0
        li   t3, 10
3:      remu t1, a1, t3
        divu a1, a1, t3
        addi t1, t1, '0'
        addi t2, t2, -1
        sb   t1, 0(t2)
        bnez a1, 3b
4:      lbu  t1, 0(t2)
        beqz t1, 5f
        sb   t1, 0(t0)
        addi t2, t2, 1
        j    4b
5:      li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
m_vmid:  .asciz "HS: VMIDLEN "
m_mode:  .asciz "HS: hgatp MODE accepted: "
m_guest: .asciz "HS: the guest read "
m_host:  .asciz "HS: at 0x80600000 the host reads "
m_mtrap: .asciz "M: unexpected trap, mcause "

        .bss
        .balign 16384
groot:  .zero 16384                     # Sv39x4 root: 2048 entries, 16 KiB
gl1:    .zero 4096                      # an ordinary 512-entry table
digits: .zero 21

        .section .guest, "awx"          # guest physical 0x80000000
guest:                                  # VS-mode, no VS stage yet
        la   t0, gpt                    # pc-relative: a guest physical address
        li   t1, (0x80000000 >> 2) | 0xcf
        sd   t1, 16(t0)                 # gpt[2]: GVA 0x80000000 -> GPA same
        li   t1, (0x80000000 >> 2) | 0xc7
        sd   t1, 8(t0)                  # gpt[1]: GVA 0x40000000 -> GPA 0x80000000
        srli t0, t0, 12
        li   t1, 8 << 60
        or   t0, t0, t1
        csrw satp, t0                   # V = 1, so this writes vsatp
        sfence.vma
        li   s0, 0x40200000             # a guest virtual address
        ld   a1, 0(s0)                  # GVA -> GPA 0x80200000 -> HPA
        li   t0, 7
        sd   t0, 0(s0)                  # replace it, for the host to find
        li   a0, 1
        ecall                           # report 1
        ld   a1, 0(s0)                  # the same GVA, after the move
        li   a0, 2
        ecall                           # report 2

        .balign 4096
gpt:    .zero 4096                      # the guest's own Sv39 root table
```

</details>

The guest's code and its page table sit in a section of their own, `.guest`, which the link script places at 0x80400000; the rest of the program starts at 0x80000000 as usual.

<details><summary>The link script</summary>

```ld id="twostage-ld"
/* twostage.ld: the hypervisor at 0x80000000, the guest's RAM image at 0x80400000 */
OUTPUT_ARCH("riscv")
ENTRY(_start)
SECTIONS
{
  . = 0x80000000;                          /* the hart starts here in M-mode */
  .text : { *(.text.init) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) *(.srodata .srodata.*) }
  .data : { *(.data .data.*) *(.sdata .sdata.*) }
  .bss : { *(.bss .bss.*) *(.sbss .sbss.*) *(COMMON) }
  . = 0x80400000;
  .guest : { *(.guest) }                   /* host physical home of guest physical 0x80000000 */
}
```

</details>

It prints:

```text id="twostage-out"
HS: VMIDLEN 14
HS: hgatp MODE accepted: 8
HS: hgatp MODE accepted: 9
HS: hgatp MODE accepted: 10
HS: the guest read 42
HS: at 0x80600000 the host reads 7
HS: the guest read 99
```

- QEMU implements all 14 VMID bits and all three G-stage modes. Both are allowed choices: hardware may implement fewer VMID bits, or none, and need not support Sv48x4 or Sv57x4.
- The guest's load from GVA 0x40200000 found the 42 that the hypervisor had stored at HPA 0x80600000, so both stages translated as planned.
- The guest's store of 7 reached the same host address, where the hypervisor reads it.
- After the remap and the fence, the same guest load found 99. The guest's virtual and physical addresses had not changed; only the hypervisor's table had.

## What a TLB miss costs {#walk-cost}

On a TLB hit a guest access costs no more than a native one, since the TLB may hold the composed translation from GVA to HPA. On a miss the hardware walks the guest's tables, and every pointer in them is a GPA. Before it can read the guest's root table, it must translate the root's GPA, taken from `vsatp`, through the whole G stage. The guest's root entry names the next table by its GPA, which needs another G-stage walk, and so on down the levels. At the end, the GPA of the data itself needs one more G-stage walk (Figure 4).

![A grid of four rows and four columns. Each row is a guest physical address that must be translated: the guest root table named by vsatp, the guest level-1 table, the guest level-0 table, and the data page. The first three columns are the G-stage levels root, L1 and L0; the fourth is the read of the guest's own page-table entry. The reads are numbered row by row: 1, 2 and 3, then guest read 4; 5, 6 and 7, then 8; 9, 10 and 11, then 12; and for the data page 13, 14 and 15, after which the data access itself happens and is not counted. In all, 15 reads, against 3 for Sv39 without a hypervisor.](figures/walk-grid.svg)

*Figure 4. The worst-case walk for Sv39 over Sv39x4. Every guest table pointer needs its own G-stage walk.*

With $n$ levels in the VS stage and $m$ in the G stage, each VS level costs a G-stage walk of $m$ reads plus one read of the guest's entry, and the final GPA costs $m$ more:

$$n(m+1) + m = (n+1)(m+1) - 1.$$

For Sv39 over Sv39x4, $n = m = 3$ and the walk takes $4 \times 4 - 1 = 15$ reads, against 3 without a hypervisor. The program below counts the reads step by step for equal schemes and for two G stages that use large pages.

```c title="walk2d.c"
#include <stdio.h>

/* Worst-case memory reads of one two-stage walk, counted step by step. */
static int walk(int vs_levels, int g_levels)
{
    int reads = 0;
    for (int level = vs_levels; level >= 1; level--) {
        reads += g_levels;  /* G-stage walk for this table's GPA */
        reads += 1;         /* read the guest's own PTE */
    }
    reads += g_levels;      /* G-stage walk for the final GPA */
    return reads;
}

int main(void)
{
    int cases[][2] = { {3, 3}, {4, 4}, {5, 5}, {3, 2}, {3, 1} };
    printf("VS levels  G levels  reads  native\n");
    for (int i = 0; i < 5; i++) {
        int n = cases[i][0], g = cases[i][1];
        printf("%9d %9d %6d %7d\n", n, g, walk(n, g), n);
    }
    return 0;
}
```

```text id="walk2d-out"
VS levels  G levels  reads  native
        3         3     15       3
        4         4     24       4
        5         5     35       5
        3         2     11       3
        3         1      7       3
```

The first three rows are Sv39, Sv48 and Sv57 on their x4 counterparts: 15, 24 and 35 reads, 5, 6 and 7 times the native count. These are worst cases, for a hart that has nothing useful cached. Real processors keep partial results, such as recent G-stage translations and upper-level entries, so a full walk is rare. The count shows why those caches exist.

**Large G-stage pages.** A G-stage walk ends at the first leaf it finds. When the hypervisor maps guest RAM with 2 MiB megapages, as the program does, every G-stage walk into guest RAM ends after 2 reads, and since the guest's page tables live in guest RAM too, the whole miss takes $4 \times 3 - 1 = 11$ reads, the fourth row. With 1 GiB leaves it takes 7. The program's own load is cheaper still. The guest maps GVA 0x40200000 with a gigapage, a VS stage of 1 level, on top of 2 MiB G-stage leaves, so a miss costs at most $(1 + 1)(2 + 1) - 1 = 5$ reads: 2 to translate the GPA of the guest's root table, 1 for the guest's entry and 2 for the GPA of the data.

Large G-stage pages alone do not make TLB entries cover more memory. A composed entry can cover no more than the smaller of the two pages behind it, so a guest that maps 4 KiB pages gets 4 KiB entries whatever the G stage uses, and only when both stages use 2 MiB pages can one entry cover 2 MiB.

**Problem.** A workload makes 1000 memory accesses, and 10 of them miss in the TLB. At most how many page-table reads does it add natively with Sv39, under a hypervisor with Sv39 over Sv39x4, and with 2 MiB G-stage leaves?

> [!SOLUTION] Show solution
>
> 1. Natively each miss costs at most 3 reads: $10 \times 3 = 30$.
> 2. With Sv39 over Sv39x4 each miss costs at most 15: $10 \times 15 = 150$.
> 3. With 2 MiB G-stage leaves each miss costs at most 11: $10 \times 11 = 110$.
>
> Per access that is 0.03, 0.15 and 0.11 extra reads. A high hit rate keeps all three small, which is why a guest with a good TLB hit rate runs close to native speed despite the larger walks.

<Quiz id="q5" />

<Quiz id="q6" />

## Fences for two stages {#hfence}

[`sfence.vma`](/riscv-satp-tlb-and-page-faults#sfence-forms) keeps one-stage translations correct. With two stages, three instructions share the work, depending on who changed which table:

| Instruction | rs1 | rs2 | What it invalidates |
|---|---|---|---|
| `sfence.vma` at V = 1 | GVA | guest ASID | VS-stage translations of the current VM |
| `hfence.vvma` | GVA | guest ASID | the same, for the VMID in `hgatp` |
| `hfence.gvma` | GPA >> 2 | VMID | G-stage translations, and composed ones that used that GPA |

In every form, `x0` in rs1 means all addresses and `x0` in rs2 means all address spaces or all VMIDs.

**The guest changes its own tables.** The guest runs `sfence.vma` as it would on a real machine. At V = 1 its address is a GVA and its ASID is a guest ASID, and it applies only to the current virtual machine, the one whose VMID is in `hgatp`. The hypervisor does nothing.

**The hypervisor needs a guest's VS-stage translations flushed.** `hfence.vvma` works as if the hypervisor briefly entered VS-mode and ran `sfence.vma` there, for the VMID currently in `hgatp`. One case is moving a vCPU to another hart: the guest's earlier `sfence.vma` instructions ran on the old hart, and the new hart may still hold older translations for that VMID. Another is a guest's [SBI remote-fence call](/hypervisor-sbi-and-virtual-instructions#hypervisor-as-sbi).

**The hypervisor changes the G stage.** `hfence.gvma` takes a GPA shifted right by 2 in rs1, the same encoding [`htval` uses for guest-page faults](/guest-page-faults-and-hlv#trap-values), because on RV32 a GPA has 34 bits and must fit a 32-bit register. A hart that caches composed GVA-to-HPA entries must discard every entry whose GPA matches. The program used this form with one GPA and one VMID. After changing `hgatp.MODE` for a VMID, the hypervisor must run `hfence.gvma` with rs1 = `x0`, even if the old or the new mode is Bare.

Both hypervisor fences belong to HS-mode and M-mode. At V = 1 they raise a virtual-instruction exception, and in U-mode an illegal-instruction exception. `hfence.gvma` in HS-mode also raises an illegal-instruction exception when `mstatus.TVM` = 1, but neither TVM nor `hstatus.VTVM` affects `hfence.vvma`. Both are SYSTEM instructions in the R-type layout, with rd = 0 and funct3 = 0, told apart by funct7: 0010001 for `hfence.vvma` and 0110001 for `hfence.gvma`. A simple implementation may ignore the operands and flush everything, which is always correct.

**Switching between guests.** No instruction changes `vsatp` and `hgatp` together, and a hart may translate speculatively at any moment. If it wrote the new guest's `hgatp` while the old guest's `vsatp` was still loaded, it could cache the old guest's VS-stage translations under the new guest's VMID. The specification therefore recommends this order for a world switch: write zero to `vsatp`, swap `hgatp`, and write the new guest's `vsatp` last.

> [!DEEPER] Going deeper
>
> - The specification describes two ways to build the caches. A hart could keep one cache from GVA to GPA and another from GPA to HPA; then `hfence.gvma` need only flush the second. More often a hart caches GVA to HPA directly, and since tagging each entry with its GPA is costly, a common technique is to flush every entry of the given VMID whatever the address.
> - When M-mode changes PMP settings that affect memory used by guests or their tables, `hfence.gvma` with both operands `x0` flushes every G-stage and VS-stage entry that cached the old settings; `hfence.vvma` is not needed. The same fence covers a change of `menvcfg.PBMTE`, while a change of `henvcfg.PBMTE` needs `hfence.vvma` with both operands `x0`.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: smaller pages for the guest's data {#exercise}

**Problem.** Change the hypervisor so that the guest's data is mapped with a 4 KiB G-stage page instead of a 2 MiB leaf, still from GPA 0x80200000 to HPA 0x80600000 and for the first 4 KiB only. What must the hypervisor add, how many reads does the guest's load take on a TLB miss, and which fence does the later move need?

> [!SOLUTION] Show solution
>
> 1. A level-0 table: one more 4 KiB table of 512 entries, aligned to 4 KiB. `gl1[1]` becomes a pointer to it (V only), and its entry 0, the GPA's VPN[0], becomes a leaf `0xd7` for HPA 0x80600000; the rest of that table stays zero, so the other 511 pages of the 2 MiB are unmapped.
> 2. The walk: 2 G-stage reads translate the GPA of the guest's root table, which still lies in the code's 2 MiB leaf; 1 read fetches the guest's gigapage entry; 3 G-stage reads translate the data's GPA, which now ends at level 0. In all, $2 + 1 + 3 = 6$ reads, one more than before.
> 3. The move changes only the level-0 leaf, so the same `hfence.gvma` with the GPA shifted right by 2 and VMID 1 is enough.

The program never let the guest touch a GPA that the G stage does not map. When a guest does, the result is a guest-page fault, and the hypervisor learns the guest virtual address in `stval` and, on most implementations, the guest physical address, shifted right by 2, in `htval`. [The next chapter](/guest-page-faults-and-hlv#first-touch) uses those faults to give a guest its RAM only when it first touches it, and introduces the instructions with which a hypervisor reads guest memory through the guest's own translation.
