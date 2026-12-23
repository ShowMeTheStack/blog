---
title: "Three Ways to Check a Memory Access: MPU, PMP, MMU and Compartmentalisation Designs"
slug: "isolation-primitives-mpu-pmp-mmu"
date: "2026-12-23"
updated: "2026-12-23"
description: "Region tables (the Arm MPU and the RISC-V PMP) and page tables (the MMU) answer the same question about every memory access with very different costs. This chapter compares them on one worked policy, follows two research systems that split firmware into compartments on an eight-region MPU, prices a compartment switch in instructions, and lists what no table of this kind can stop."
tags: [hardware-security, memory-isolation, mpu, pmp, mmu, compartmentalisation, risc-v, cortex-m, least-privilege]
series: "Hardware Security"
series_order: 28
teaches: [hws-region-vs-page-checking, hws-compartmentalisation, hws-compartment-switch-cost, hws-isolation-coverage-gaps]
mentions: [pmpcfg-pmpaddr, sv39-pte-format, hws-armv8m-mpu, principle-of-least-privilege, acls-vs-capabilities]
prerequisites: [trustzone-m, riscv-pmp, riscv-sv39-page-tables]
merged_from: []
---

A memory access is a load, a store or an instruction fetch, and before it reaches memory something decides whether it may. On a microcontroller that something is a small table of regions, the Arm MPU or the RISC-V PMP. On an application processor it is the page table behind the MMU. Earlier chapters read each mechanism register by register; this chapter treats them as tools for expressing a policy. It asks how many entries a policy costs, how exactly a table can express it, what a switch between two policies costs, and which threats no table of this kind addresses. The second half follows two research systems, ACES and MINION, that split firmware into compartments on an eight-region MPU, and holds their choices against Saltzer and Schroeder's 1975 design principles.

**Prerequisites:** [TrustZone-M](/trustzone-m) and [the Cortex-M MPU](/cortex-m-exceptions-and-mpu#mpu) for the Arm side, [Physical Memory Protection](/riscv-pmp) for the PMP registers and matching modes, and [Sv39](/riscv-sv39-page-tables) for the page-table entry format.

## What a check decides {#what-a-check-decides}

Every mechanism in this chapter answers one question about every access: given its address, width, kind (read, write or fetch) and the privilege mode of the initiator, may it proceed? The answer is one bit. A denial is a precise trap: the faulting instruction is reported and nothing after it has taken effect.

![A core issues an access with four inputs, address, width, kind and privilege mode, into a check box. The check consults its rules and produces one of two outputs, allow or trap. Two kinds of rule store are drawn beside it: a small register table labelled regions, and a tree of pages in memory labelled page table, with a TLB cache between the tree and the check.](figures/check-inputs.svg)

*Figure 1. The inputs of an access check and the two places its rules can live: a register table of regions, or a page table in memory with a TLB in front of it.*

Where the rules live decides nearly everything else.

- A **region table** keeps its rules in registers. The Armv7-M MPU has 8 regions on Cortex-M3 and Cortex-M4 (Cortex-M7 may implement 16), the Armv8-M MPU up to 16 per security state, and a RISC-V hart has 0, 16 or 64 PMP entries under the current specification (older cores, such as the SiFive E31 behind the measurement below, have 8). Each entry names an address range and the rights inside it. The hardware compares the address against every entry at once, so a check costs no memory read, and the number of rules is fixed when the chip is made.
- A **page table** keeps its rules in memory. The upper bits of the address index a tree of tables, and the leaf entry holds a physical page number together with permission bits. The number of rules is bounded by memory, so a process can have thousands of them, but a lookup needs memory reads, three of them for a full Sv39 walk, which is why a TLB caches recent leaves.

Two more differences follow. A region table checks the address the program issued, so it cannot move memory: two tasks cannot both see their stack at the same address. A page table translates, which is where shared libraries and copy-on-write come from. And the smallest unit differs by three orders of magnitude: 4 bytes for PMP at its finest grain and 32 bytes for either Arm MPU, against a 4 KiB page.

In 1975 Saltzer and Schroeder published a survey of protection in the Proceedings of the IEEE whose eight design principles are still the standard yardstick; four recur in this chapter. **Complete mediation**: every access to every object is checked, with no path around the check. **Least privilege**: every component runs with the fewest rights that let it do its job. **Economy of mechanism**: the protection mechanism is small enough to be inspected and verified. **Fail-safe defaults**: when no rule speaks, the answer is no.

| | Armv7-M MPU | Armv8-M MPU | RISC-V PMP | Sv39 MMU |
|---|---|---|---|---|
| Rules live in | registers | registers | CSRs | memory, cached in a TLB |
| Number of rules | 8 (16 on Cortex-M7) | up to 16 | 0, 16 or 64 (older cores: 8) | bounded by memory |
| Smallest unit | 32 B | 32 B | 4 B | 4 KiB page |
| Shape of a rule | power of two, aligned to its size | base and limit | power of two (NAPOT) or any 4-byte range (TOR) | one page, or a 2 MiB or 1 GiB superpage |
| Translates | no | no | no | yes |
| Overlap | highest number wins | a fault | lowest number wins | one mapping per page |
| Nothing matches | fault; privileged code may use a default map | the same | M-mode passes, S and U fault | page fault |
| Programmed by | privileged code | privileged code | M-mode only | the kernel |

<Quiz id="q1" />

## Regions or pages: what granularity costs {#granularity}

Take one object, a buffer of 4100 bytes, a 4 KiB page plus one word, placed at 0x8020_3000. How much memory does each mechanism have to grant to cover it?

- **One Armv7-M region.** The size must be a power of two and the base a multiple of the size. The smallest power of two above 4100 is 8192, but 0x8020_3000 is a multiple of 4096 and not of 8192, so an 8 KiB region cannot start there. An 8 KiB region starting at 0x8020_2000 ends before the last four bytes. Where the buffer sits, the smallest region that contains it is 32 KiB, starting at 0x8020_0000, which grants 28668 bytes that are not the buffer. If the linker may move the buffer to an 8 KiB boundary, one 8 KiB region does, and the excess falls to 4092 bytes. The ACES authors call this a circular dependency between a region's location and its size.
- **Armv7-M sub-regions.** A region of 256 bytes or more splits into eight equal parts that can be switched off one by one. With the buffer on an 8 KiB boundary and 1024-byte sub-regions, five enabled parts cover 5120 bytes, 1020 more than needed, and all five carry the same rights.
- **An Armv8-M region.** Base and limit are both 32-byte aligned, so the region runs from 0x8020_3000 to 0x8020_4020 exclusive: 4128 bytes, an excess of 28.
- **PMP.** A NAPOT entry needs a power of two, so it fails for the same reason as the Armv7-M region. A TOR entry takes any 4-byte-aligned range and covers the buffer exactly, with no excess, at the price of a second entry to hold its bottom address.
- **Pages.** The buffer touches two 4 KiB pages, 8192 bytes, an excess of 4092 that the second page grants along with the four bytes that were wanted. The pages need not be adjacent in physical memory.

![Five horizontal bars drawn to the same scale, one per scheme, each with the 4100-byte buffer shaded and the granted excess hatched. Armv7-M where the buffer sits: 32 KiB. Armv7-M with the buffer moved to an 8 KiB boundary and sub-regions: 5120 bytes. Armv8-M base and limit: 4128 bytes. PMP TOR: 4100 bytes, no excess. Two 4 KiB pages: 8192 bytes.](figures/granularity.svg)

*Figure 2. The same 4100-byte buffer under five rules. Bars show how much memory each rule has to grant.*

For an object the linker has aligned to the rule's unit (its rounded size for a power-of-two region, a page for paging, the grain for a base-and-limit rule), the excess is bounded. A single power-of-two region of size $2^{\lceil \log_2 s \rceil}$ for an object of $s$ bytes grants an excess of

$$
2^{\lceil \log_2 s \rceil} - s,
$$

which can approach half the region. Pages grant $\lceil s / 4096 \rceil \cdot 4096 - s$, at most 4095 bytes however large the object. A base-and-limit rule with grain $g$ grants at most $g - 1$ bytes, 31 for the Armv8-M MPU and 3 for PMP in TOR mode at the finest grain. An unaligned object loses up to that much again at its far end under a page or base-and-limit rule, and far more under a power-of-two rule, as the 32 KiB case showed. Granularity is a least-privilege question: every byte granted beyond the object is a byte the compartment did not need.

## Worked example: a U-mode task on PMP {#worked-pmp}

A small RISC-V core runs a driver as a U-mode task under an M-mode kernel. The task's code occupies the 4 KiB page at 0x8020_0000 and must be readable and executable. It reads a 4 KiB constant table at 0x8020_1000 and reads and writes the 4100-byte buffer at 0x8020_3000. The page in between, at 0x8020_2000, belongs to the kernel. The PMP chapter explains [how pmpaddr and pmpcfg encode a range](/riscv-pmp#modes); here only the resulting values matter. The table and the code page are naturally aligned powers of two, so each takes one NAPOT entry. The buffer is neither, so it takes a TOR entry whose bottom is held in the entry below it. The rights bits are R in bit 0, W in bit 1 and X in bit 2, and the mode field A sits in bits 4 and 3, with 1 for TOR and 3 for NAPOT.

| Entry | Mode | pmpaddr | cfg | Covers | Rights |
|---|---|---|---|---|---|
| 0 | NAPOT | 0x2008_05FF | 0x19 | 0x8020_1000 to 0x8020_1FFF | R |
| 1 | OFF | 0x2008_0C00 | 0x00 | holds the bottom of entry 2 | |
| 2 | TOR | 0x2008_1001 | 0x0B | 0x8020_3000 to 0x8020_4003 | R W |
| 3 | NAPOT | 0x2008_01FF | 0x1D | 0x8020_0000 to 0x8020_0FFF | R X |

Three regions cost four entries, because TOR spends one on its lower bound. Now six accesses, decided by the [rules of the PMP chapter](/riscv-pmp#check): the lowest-numbered entry that matches any byte of the access decides, it must match every byte, and when no entry matches, S-mode and U-mode fail while M-mode passes.

- **a.** U load 4 B at 0x8020_1FFC: allowed. Entry 0 matches all four bytes and grants R.
- **b.** U store 4 B at 0x8020_1010: store access fault. Entry 0 matches but W is clear.
- **c.** U store 4 B at 0x8020_4000: allowed. Entry 2 covers bytes 0x8020_4000 to 0x8020_4003.
- **d.** U store 8 B at 0x8020_4000: store access fault. Entry 2 matches the first four bytes only: a partial match fails.
- **e.** U load 4 B at 0x8020_2000: load access fault. No entry matches and the mode is U.
- **f.** M load 4 B at 0x8020_2000: allowed. No entry matches and the mode is M.

![A memory map from 0x8020_0000 to 0x8020_5000 drawn as a vertical column with addresses increasing upward. From the bottom: the code page (entry 3, R X), the table page (entry 0, R), the kernel page with no entry, the buffer (entry 2, R W) ending four bytes above 0x8020_4000, and empty space above. Six arrows labelled a to f point at the addresses of the six accesses; a, c and f carry a tick, and b, d and e carry a cross.](figures/pmp-map.svg)

*Figure 3. The task's memory map, its four PMP entries and the six accesses. Access d starts inside the buffer and ends outside it.*

Access d is the common mistake: [a matching entry must cover the whole access](/pmp-as-a-security-boundary#rules), and the last four bytes of the 8-byte store lie above the top of the buffer, so the core raises a store access fault and nothing is written. Access f is the other trap: without a locked entry, PMP never restricts M-mode's own accesses (MPRV, which lets M-mode load and store as a lower mode, is the one exception, taken up in [the next chapter](/pmp-as-a-security-boundary#mprv)), so the kernel's own bugs pass this table. [The lock bit](/riscv-pmp#lock) and the Smepmp extension, [covered there](/pmp-as-a-security-boundary#lock) and in [the chapter after it](/smepmp-machine-mode-lockdown#mml), change that.

The program behind these values converts the policy into PMP entries and, for the next section, page-table entries, then decides the six accesses both ways; these are its two decision functions.

```python id="policy-key"
def pmp_decide(entries, mode, kind, size, addr):
    for _, c, lo, hi, rights, _ in entries:     # lowest-numbered match decides
        if c >> 3 & 3 == OFF:
            continue
        if lo <= addr < hi or lo <= addr + size - 1 < hi:
            if not (lo <= addr and addr + size <= hi):
                return "fault: partial match"
            if mode == "M" and not c >> 7:      # no lock bit: M-mode passes
                return "ok"
            return "ok" if kind in rights else "fault: no " + kind
    return "ok" if mode == "M" else "fault: no entry"

def page_decide(ptes, mode, kind, size, addr):
    if mode == "M":
        return "ok: not translated"
    for vpn in range(addr // PAGE, (addr + size - 1) // PAGE + 1):
        if vpn not in ptes:
            return "page fault: not mapped"
        if kind not in ptes[vpn]:
            return "page fault: no " + kind
    return "ok"
```

<details><summary>Full program</summary>

```python id="policy.py"
# One U-mode task's memory policy, expressed twice: as RISC-V PMP entries and as Sv39
# page-table entries (identity mapped, U = 1). Six accesses are decided both ways.
PAGE = 4096
CODE, TABLE, BUF, BUF_SIZE = 0x8020_0000, 0x8020_1000, 0x8020_3000, 4100
POLICY = [("table", TABLE, PAGE, "r"), ("buffer", BUF, BUF_SIZE, "rw"),
          ("code", CODE, PAGE, "rx")]
ACCESSES = [("a", "U", "r", 4, TABLE + PAGE - 4), ("b", "U", "w", 4, TABLE + 0x10),
            ("c", "U", "w", 4, BUF + PAGE), ("d", "U", "w", 8, BUF + PAGE),
            ("e", "U", "r", 4, TABLE + PAGE), ("f", "M", "r", 4, TABLE + PAGE)]
OFF, TOR, NAPOT = 0, 1, 3

def cfg(mode, rights):
    return mode << 3 | ("x" in rights) << 2 | ("w" in rights) << 1 | ("r" in rights)

def to_pmp(policy):
    """entries (pmpaddr, cfg, lo, hi, rights, name) in the order the hardware consults them"""
    entries = []
    for name, base, size, rights in policy:
        if size >= 8 and size & (size - 1) == 0 and base % size == 0:
            entries.append(((base >> 2) | (size >> 3) - 1, cfg(NAPOT, rights),
                            base, base + size, rights, name))
        else:                                   # not a power of two: TOR, two entries
            entries.append((base >> 2, cfg(OFF, ""), 0, 0, "", name + " bottom"))
            entries.append(((base + size) >> 2, cfg(TOR, rights),
                            base, base + size, rights, name))
    return entries

def pmp_decide(entries, mode, kind, size, addr):
    for _, c, lo, hi, rights, _ in entries:     # lowest-numbered match decides
        if c >> 3 & 3 == OFF:
            continue
        if lo <= addr < hi or lo <= addr + size - 1 < hi:
            if not (lo <= addr and addr + size <= hi):
                return "fault: partial match"
            if mode == "M" and not c >> 7:      # no lock bit: M-mode passes
                return "ok"
            return "ok" if kind in rights else "fault: no " + kind
    return "ok" if mode == "M" else "fault: no entry"

def to_pages(policy):
    """leaf PTEs as {vpn: rights}: every page a region touches, whole"""
    ptes = {}
    for _, base, size, rights in policy:
        for vpn in range(base // PAGE, (base + size - 1) // PAGE + 1):
            ptes[vpn] = rights
    return ptes

def page_decide(ptes, mode, kind, size, addr):
    if mode == "M":
        return "ok: not translated"
    for vpn in range(addr // PAGE, (addr + size - 1) // PAGE + 1):
        if vpn not in ptes:
            return "page fault: not mapped"
        if kind not in ptes[vpn]:
            return "page fault: no " + kind
    return "ok"

entries = to_pmp(POLICY)
ptes = to_pages(POLICY)
print("PMP entries, lowest number first")
for i, (a, c, lo, hi, rights, name) in enumerate(entries):
    span = "" if not rights else f" {lo:#_x}-{hi - 1:#_x} {rights}"
    print(f" {i}  pmpaddr {a:#_x}  cfg {c:#04x}  {name}{span}")
print(f"{len(POLICY)} regions need {len(entries)} entries")
granted = sum(PAGE for _ in ptes) - sum(size for _, _, size, _ in POLICY)
levels = {vpn >> 9 for vpn in ptes}
print(f"Sv39: {len(ptes)} leaf PTEs in {len(levels)} level-0 table(s), "
      f"{3 * PAGE // 1024} KiB of tables, {granted} bytes granted beyond the policy")
print("access                     PMP                  paging")
for tag, mode, kind, size, addr in ACCESSES:
    name = {"r": "load", "w": "store"}[kind]
    print(f"{tag} {mode} {name:5} {size} B {addr:#_x}  "
          f"{pmp_decide(entries, mode, kind, size, addr):20} "
          f"{page_decide(ptes, mode, kind, size, addr)}")
```

</details>

```text id="out-policy"
PMP entries, lowest number first
 0  pmpaddr 0x2008_05ff  cfg 0x19  table 0x8020_1000-0x8020_1fff r
 1  pmpaddr 0x2008_0c00  cfg 0x00  buffer bottom
 2  pmpaddr 0x2008_1001  cfg 0x0b  buffer 0x8020_3000-0x8020_4003 rw
 3  pmpaddr 0x2008_01ff  cfg 0x1d  code 0x8020_0000-0x8020_0fff rx
3 regions need 4 entries
Sv39: 4 leaf PTEs in 1 level-0 table(s), 12 KiB of tables, 4092 bytes granted beyond the policy
access                     PMP                  paging
a U load  4 B 0x8020_1ffc  ok                   ok
b U store 4 B 0x8020_1010  fault: no w          page fault: no w
c U store 4 B 0x8020_4000  ok                   ok
d U store 8 B 0x8020_4000  fault: partial match ok
e U load  4 B 0x8020_2000  fault: no entry      page fault: not mapped
f M load  4 B 0x8020_2000  ok                   ok: not translated
```

> [!REALRUN] On a real machine
>
> The same four entries were written into a RISC-V hart emulated by QEMU, whose RAM begins at 0x8000_0000, which is why the example lives there. A bare-metal program in M-mode copies three tiny probe routines into the task's code page, programs the entries, and uses `mret` to enter U-mode (or M-mode for access f) at the probe that performs one access and then executes `ecall`. Either the `ecall` or the fault returns to M-mode, which prints the outcome. The emulated hart agrees with the model on all six accesses and reports `mtval`, the faulting address, for each fault.
>
> ```text id="out-six"
> entry 0  NAPOT R   table    pmpaddr0 0x200805ff
> entry 1  OFF       bottom   pmpaddr1 0x20080c00
> entry 2  TOR   RW  buffer   pmpaddr2 0x20081001
> entry 3  NAPOT RX  code     pmpaddr3 0x200801ff
> pmpcfg0 0x1d0b0019
> a  U load  4 B  table, last word:  ok
> b  U store 4 B  into the table:    mcause 7, mtval 0x80201010
> c  U store 4 B  buffer, last word: ok
> d  U store 8 B  buffer, last word: mcause 7, mtval 0x80204000
> e  U load  4 B  the page between:  mcause 5, mtval 0x80202000
> f  M load  4 B  the page between:  ok
> ```
>
> Cause 7 is a store or AMO access fault and cause 5 a load access fault. The value of `pmpcfg0` packs the four configuration bytes, entry 0 in the lowest byte.
>
> <details><summary>Full program</summary>
>
> ```asm id="pmp_six.S"
> # The worked policy on QEMU's virt machine: four PMP entries for one U-mode task,
> # then the six accesses of the chapter. M-mode prints each decision.
>         .equ UART,  0x10000000
>         .equ CODE,  0x80200000          # the task's code page, 4 KiB, R X
>         .equ TABLE, 0x80201000          # the constant table, 4 KiB, R
>         .equ BUF,   0x80203000          # the buffer, 4100 bytes, R W
>         .equ TOP,   BUF + 4100
>
>         .macro probe label, mode, off, addr
>         la   a0, \label
>         li   a1, \mode                  # 0 = U, 3 = M
>         li   a2, CODE + \off            # which probe routine, inside the code page
>         li   a3, \addr
>         call run
>         .endm
>
>         .macro show label, csr
>         la   a0, \label
>         call puts
>         csrr a1, \csr
>         call puthex
>         call newline
>         .endm
>
>         .option norvc
>         .section .text.init
>         .globl _start
> _start:                                 # M mode
>         la   t0, back
>         csrw mtvec, t0
>         la   t0, probes                 # copy the three probe routines (24 bytes)
>         li   t1, CODE                   # into the task's code page
>         li   t2, 24
> 1:      ld   t3, 0(t0)
>         sd   t3, 0(t1)
>         addi t0, t0, 8
>         addi t1, t1, 8
>         addi t2, t2, -8
>         bnez t2, 1b
>         fence.i
>
>         li   t0, (TABLE >> 2) | 0x1ff   # entry 0: NAPOT, the 4 KiB table
>         csrw pmpaddr0, t0
>         li   t0, BUF >> 2               # entry 1: OFF, holds the bottom of the buffer
>         csrw pmpaddr1, t0
>         li   t0, TOP >> 2               # entry 2: TOR, the top of the buffer
>         csrw pmpaddr2, t0
>         li   t0, (CODE >> 2) | 0x1ff    # entry 3: NAPOT, the code page
>         csrw pmpaddr3, t0
>         li   t0, 0x1d0b0019             # cfg3 NAPOT RX, cfg2 TOR RW, cfg1 OFF, cfg0 NAPOT R
>         csrw pmpcfg0, t0
>         sfence.vma zero, zero
>
>         show m_e0, pmpaddr0
>         show m_e1, pmpaddr1
>         show m_e2, pmpaddr2
>         show m_e3, pmpaddr3
>         show m_cfg, pmpcfg0
>
>         probe m_a, 0, 0,  TABLE + 0xffc # U load  4 B, last word of the table
>         probe m_b, 0, 8,  TABLE + 0x10  # U store 4 B into the table
>         probe m_c, 0, 8,  BUF + 0x1000  # U store 4 B, last word of the buffer
>         probe m_d, 0, 16, BUF + 0x1000  # U store 8 B at the same address
>         probe m_e, 0, 0,  TABLE + 0x1000 # U load 4 B from the page between
>         probe m_f, 3, 0,  TABLE + 0x1000 # M load 4 B from the same page
>         j    pass
>
> run:                                    # a0 label, a1 mode, a2 code, a3 address
>         mv   s1, ra
>         mv   s2, a1
>         call puts
>         li   t0, 3 << 11
>         csrc mstatus, t0                # MPP = 0
>         slli t0, s2, 11
>         csrs mstatus, t0                # MPP = mode
>         csrw mepc, a2
>         mv   a0, a3
>         mret                            # enter the mode at the probe routine
>
>         .balign 4
> back:                                   # M mode, after the ecall or the fault
>         csrr s3, mcause
>         csrr s4, mtval
>         li   t0, 8                      # ecall from U is 8, from M is 11
>         beq  s3, t0, 1f
>         li   t0, 11
>         beq  s3, t0, 1f
>         la   a0, m_fault
>         call puts
>         mv   a1, s3
>         call puthex
>         la   a0, m_mtval
>         call puts
>         mv   a1, s4
>         call puthex
>         call newline
>         mv   ra, s1
>         ret
> 1:      la   a0, m_ok
>         call puts
>         call newline
>         mv   ra, s1
>         ret
>
> puts:                                   # print the string at a0
>         li   t0, UART
> 1:      lbu  t1, 0(a0)
>         beqz t1, 2f
>         sb   t1, 0(t0)
>         addi a0, a0, 1
>         j    1b
> 2:      ret
>
> puthex:                                 # print a1 in hex, no leading zeros
>         li   t0, UART
>         li   t2, 60
>         li   t3, 0
> 3:      srl  t1, a1, t2
>         andi t1, t1, 15
>         bnez t1, 4f
>         bnez t3, 4f
>         bnez t2, 6f
> 4:      li   t3, 1
>         li   t4, 10
>         blt  t1, t4, 5f
>         addi t1, t1, 'a' - '0' - 10
> 5:      addi t1, t1, '0'
>         sb   t1, 0(t0)
> 6:      addi t2, t2, -4
>         bgez t2, 3b
>         ret
>
> newline:
>         li   t0, UART
>         li   t1, '\n'
>         sb   t1, 0(t0)
>         ret
>
>         .balign 8
> probes:                                 # copied to CODE: offsets 0, 8 and 16
>         lw   t0, 0(a0)                  # load 4 bytes
>         ecall
>         sw   zero, 0(a0)                # store 4 bytes
>         ecall
>         sd   zero, 0(a0)                # store 8 bytes
>         ecall
>
>         .include "exit.S"
>
>         .section .rodata
> m_e0:    .asciz "entry 0  NAPOT R   table    pmpaddr0 0x"
> m_e1:    .asciz "entry 1  OFF       bottom   pmpaddr1 0x"
> m_e2:    .asciz "entry 2  TOR   RW  buffer   pmpaddr2 0x"
> m_e3:    .asciz "entry 3  NAPOT RX  code     pmpaddr3 0x"
> m_cfg:   .asciz "pmpcfg0 0x"
> m_a:     .asciz "a  U load  4 B  table, last word:  "
> m_b:     .asciz "b  U store 4 B  into the table:    "
> m_c:     .asciz "c  U store 4 B  buffer, last word: "
> m_d:     .asciz "d  U store 8 B  buffer, last word: "
> m_e:     .asciz "e  U load  4 B  the page between:  "
> m_f:     .asciz "f  M load  4 B  the page between:  "
> m_ok:    .asciz "ok"
> m_fault: .asciz "mcause "
> m_mtval: .asciz ", mtval 0x"
> ```
>
> </details>

<Quiz id="q2" />

## The same policy as page tables {#same-policy-pages}

Now give the same task an Sv39 address space, identity-mapped so that the two tables compare directly, with the U bit set in every leaf. The [Sv39 entry format](/riscv-sv39-page-tables#pte) carries R, W, X and U bits, so the rights translate one to one. The code page and the table page need one leaf entry each and the buffer two, because it touches two pages: four leaf entries in all. All four virtual page numbers share their upper fields, so they sit in a single level-0 table, which hangs from one level-1 table, which hangs from the root: three 4 KiB tables, 12 KiB of memory, to hold four rules whose useful content is 32 bytes. The PMP version of the same policy occupies four address registers and four configuration bytes, 36 bytes of CSR state on a 64-bit hart.

The decisions differ in two places.

- **Access d passes.** Page granularity grants the whole second page of the buffer, so the 4092 bytes from 0x8020_4004 to 0x8020_4FFF become writable along with the four that were wanted, and the 8-byte store that PMP refused lands without complaint. Region checks are exact; page checks round up to the page.
- **Access f passes for a different reason.** The `satp` register governs S-mode and U-mode only. M-mode is not translated unless it sets MPRV to borrow a lower mode's view, so in the ordinary case no page table can constrain it, just as no PMP entry without the lock bit can.

Everything else agrees, with page faults instead of access faults for b and e.

Two costs come with the page-table version. A TLB miss walks the three tables, up to three memory reads, before the access can be checked. And the table itself lives in memory the task must not reach, which the kernel arranges by leaving the table's pages out of the task's mappings; on RISC-V, PMP also checks the walker's own reads. For a four-region task the page table is the heavier tool. The balance tips when a process has hundreds of mappings or needs translation, where region tables stop being an option.

<Quiz id="q3" />

## Compartments on a microcontroller {#compartments}

Firmware on a microcontroller traditionally runs as one program at one privilege level, so one memory-safety bug in a network stack, a parser or a driver gives an attacker the whole address space. A **compartment** is a piece of code together with the data, peripherals and control transfers it is allowed to use, and **compartmentalisation** splits the firmware into such pieces so that a bug in one stays inside it. The policy says which code may touch what; the hardware table holds the current compartment's regions while it runs; a switch between compartments reloads the table.

On a device with a real-time operating system the natural compartment unit is the task: the kernel already runs privileged and saves and restores registers at a context switch, so reloading the region table there adds little to an event that happens anyway. MINION, published by Kim and colleagues at NDSS in 2018, is the clean example. An offline static analysis of the firmware computes, for every process, the set of memory regions it can reach, which the authors call its memory view. At run time the RTOS and all processes run unprivileged; a small privileged module, the view switcher, is entered at each context switch and reprograms the MPU with the next process's view.

The prototype ran on a Pixhawk flight controller with a Cortex-M4 and 8 MPU regions, so a view had to be clustered down to 8 regions, which widens it. Across 49 processes the reachable memory shrank by 76% against a baseline of 2.9 MB of mapped memory with the 8-region limit, and would have shrunk by 93% with unlimited regions. The average extra latency over 31 real-time tasks was 2%, the worst-case execution time analysis gave 6.13%, and one view switch cost 15 microseconds. The threat model is a memory-corruption bug in one process; the defence confines it to that process's view; the limit is that the view may still contain the target, and in the paper's attack cases between zero and five of the 49 processes still held each attack surface.

ACES, published by Clements, Almakhdhub, Bagchi and Payer at USENIX Security in 2018, solves the harder case of bare-metal firmware, with no operating system and so no task boundary to reuse. The compiler draws the boundaries. An LLVM analysis builds a graph whose vertices are code, data and peripherals and whose edges say which code touches which data; a developer-chosen policy then colours the graph; the authors implemented three. Filename puts everything defined in one source file in one compartment, which the authors call naive; Peripheral groups code by the peripheral it drives, so an attack has to cross compartments to reach another device; Optimized Filename starts from Filename and merges compartments to reduce transitions.

The graph is then lowered to the hardware. Their Armv7-M target has 8 MPU regions: two are spent on global settings (all memory readable, the default code region executable), one protects the stack and one makes the current compartment's code executable, which leaves four for data and peripherals. Any code vertex with more than four data or peripheral neighbours has neighbours merged until four remain. Merging is where least privilege is traded away: code that needed one variable in a merged region now reaches the whole region. With 16 regions, 12 of them available after lowering, their Animation application kept 28 data regions instead of 3.

A compartment transition in ACES is a call across a boundary, which the compiler replaces with a supervisor call; the handler authenticates source and destination, rewrites the MPU registers and returns into the callee, and a store that the current regions forbid can be emulated by the fault handler after a check. The costs the paper reports range widely with the policy: 13% runtime overhead on its largest application under the Peripheral policy, 15.7% on average for the strongest policy, but up to 5.7 times the baseline run time for LCD-uSD and Animation under the Filename policy, with about 60 instructions of instrumentation per event; on one application with over 6.8 million entries, exits and emulated stores, that instrumentation alone is significant. The memory side is favourable: 59% less flash and 84% less RAM than Mbed µVisor, the comparable earlier system. Reachable return-oriented-programming gadgets fell by between 32.5% and 85.3% relative to the unprotected binary. One application, PinLock, executed over 12,000 compartment entries and exits with no measurable increase in run time, because it spends its time waiting on a slow serial port; an overhead figure has to say what the baseline was doing.

The two systems make the same trade from opposite ends. MINION starts from a process boundary and shrinks each process's view as far as 8 regions allow; ACES starts from a fine-grained policy and merges until 8 regions suffice. In both, the number of hardware regions sets the granularity of the policy, and fewer regions mean more over-privilege. On an application-class core with an MMU the budget disappears, since each compartment can be an address space with thousands of pages, and the cost moves to the TLB and the page-table walks. [CHERIoT](/cheriot-for-microcontrollers#rtos) removes the table altogether and lets each pointer carry its own bounds and rights, the capability side of the [access-list versus capability](/protection-and-the-access-matrix) distinction.

<Quiz id="q4" />

## What a compartment switch costs {#switch-cost}

Price a switch on a small RISC-V core with $N$ PMP entries. The trap (a timer interrupt, or an `ecall` from the task) enters the kernel. The kernel saves the task's 31 general registers with 31 stores, chooses the next compartment, and rewrites the table: $N$ writes to `pmpaddr` registers plus the packed `pmpcfg` registers, $\lceil N/4 \rceil$ of them on a 32-bit hart and $\lceil N/8 \rceil$ on a 64-bit hart. A CSR write needs the value in a register first, so count two instructions per CSR write: a load from the compartment's saved table and the `csrw`. Then 31 loads restore the next task's registers and `mret` enters it.

For $N = 8$ on a 32-bit hart the table costs 8 + 2 = 10 CSR writes, 20 instructions, against 62 instructions of register traffic. A full rewrite is therefore a quarter of the floor of 82 instructions, before any bookkeeping. If every compartment's entries are programmed once and a switch only flips the A fields in `pmpcfg` to turn entries on and off, the table costs 2 CSR writes, 4 instructions, which saves 16.

```python id="switch_cost.py"
# Instructions a compartment switch spends on N PMP entries, RV32 and RV64.
SAVED = 31                      # general registers saved and restored (all but one)
MEASURED = (446, 479)           # cycles per domain switch reported by Pinto et al.

def rewrite(n, xlen):
    """full rewrite: every pmpaddr, then the packed pmpcfg registers"""
    cfg_writes = -(-n // (xlen // 8))          # 4 entries per CSR on RV32, 8 on RV64
    csr_writes = n + cfg_writes
    return csr_writes, 2 * csr_writes          # load the value, then csrw

def toggle(n, xlen):
    """entries stay programmed; only the A fields in pmpcfg change"""
    cfg_writes = -(-n // (xlen // 8))
    return cfg_writes, 2 * cfg_writes

print(f"registers: {SAVED} stores + {SAVED} loads = {2 * SAVED} instructions")
print("xlen  N  rewrite csr/instr  toggle csr/instr  saved")
for xlen in (32, 64):
    for n in (4, 8, 16, 64):
        rw, tg = rewrite(n, xlen), toggle(n, xlen)
        print(f"{xlen:4} {n:2}  {rw[0]:9}/{rw[1]:<6} {tg[0]:9}/{tg[1]:<6} {rw[1] - tg[1]:5}")
saved = rewrite(8, 32)[1] - toggle(8, 32)[1]
for cycles in MEASURED:
    print(f"{saved} cycles of {cycles} is {100 * saved / cycles:.1f}%")
```

```text id="out-switch"
registers: 31 stores + 31 loads = 62 instructions
xlen  N  rewrite csr/instr  toggle csr/instr  saved
  32  4          5/10             1/2          8
  32  8         10/20             2/4         16
  32 16         20/40             4/8         32
  32 64         80/160           16/32       128
  64  4          5/10             1/2          8
  64  8          9/18             1/2         16
  64 16         18/36             2/4         32
  64 64         72/144            8/16       128
16 cycles of 446 is 3.6%
16 cycles of 479 is 3.3%
```

The model can be checked against a measurement. Pinto and colleagues built a trusted execution environment on a 32-bit RISC-V microcontroller whose older core has 8 PMP entries and reported, in a 2025 Springer LNCS paper, 446 cycles for a switch from the untrusted into the trusted domain and 479 cycles for the way back, each including a full save and restore of 31 registers and a complete rewrite of the PMP entries. They remark that toggling preconfigured entries instead of rewriting them would save 16 instructions, about 16 cycles on their core, which is exactly the 20 − 4 of the model. They put the saving at about 7%; against their own cycle counts, 16 cycles is 3.6% of 446 and 3.3% of 479. On a small table, then, the register traffic and the trap dominate and the PMP rewrite is a minor term. Rewriting 64 entries on a 64-bit hart takes 72 CSR writes, 144 instructions, more than the register traffic, which is one reason large PMP tables are programmed once and toggled, as [a later chapter](/pmp-in-practice-reconfiguration-and-limits#toggle) works out.

![A timeline of one compartment switch from task A to task B, left to right. Segments: task A runs; trap entry; 31 stores save A's registers; 10 CSR writes with their 10 loads rewrite the PMP table; 31 loads restore B's registers; mret; task B runs. Each segment is labelled with its instruction count, and the three kernel segments add up to 82 instructions.](figures/switch-timeline.svg)

*Figure 4. One compartment switch on a 32-bit hart with 8 PMP entries, counted in instructions. The table rewrite is the shortest of the three kernel segments.*

The Arm MPUs are programmed through memory-mapped registers rather than CSRs, so a switch is a run of stores: at least two per region, base and limit (or base and attributes on Armv7-M), 16 for 8 regions, plus the region-number writes that select which region the pair addresses. MINION's 15 microseconds per view switch includes finding the view in its table before any store. The MMU inverts the shape of the cost. A switch is one write to `satp` and, without address-space identifiers, a TLB flush; the price is paid later, one page-table walk of up to three memory reads per TLB miss, spread over the task's run rather than concentrated at the switch.

<Quiz id="q5" />

## What region checks do not cover {#coverage-gaps}

A correctly programmed region table stops a U-mode task's own loads, stores and fetches from leaving its regions. These threats pass it untouched; each has a later chapter.

- **Other initiators.** The MPU and the PMP sit between the core and the bus. A DMA engine, an accelerator or a debug port writes memory without passing them, so a task that may program a DMA controller can copy any memory anywhere. This breaks complete mediation outright. The answers are a check on the other initiator's path, the [IOMMU](/dma-attacks-and-iommus#core-side) or the [IOPMP](/iopmp-protection-for-bus-initiators), or a software rule such as the one in D-Box (Mera and colleagues, NDSS 2022), where only a privileged DMA service may program the controller and it checks each request against the requesting task's rights.
- **Timing.** The table decides whether an access may happen; how long it takes is outside its view. Compartments that share a cache, a bus or a DRAM bank still see each other's timing, covered by [the cache chapters](/caches-for-attackers) and [bus contention on microcontrollers](/bus-contention-and-dma-timing-channels).
- **Faults.** The whole policy is a few hundred bits in flip-flops, written by a handful of instructions. A voltage or clock glitch during the write of a configuration register, or a bit flip in the register afterwards, rewrites the policy without any software bug. [Faults against isolation](/faults-against-pmp-and-isolation) covers the published cases.
- **The most privileged mode.** PMP does not check M-mode unless an entry is locked, and the Armv7-M MPU gives privileged code a default map; a bug in the kernel or the firmware is a bug in the code the table itself obeys. The lock bit and [Smepmp](/smepmp-machine-mode-lockdown#mmwp) exist to close this, and the practice is poor: in the 2024 Cortex-M survey by Tan and colleagues (USENIX WOOT), only 10 of 1,797 firmware images ran any code unprivileged and 1,773 of them did not use the MPU at all.
- **Shared peripherals.** A region grants a peripheral's whole register block. Two compartments that share one UART share its control registers, and one can reconfigure the device under the other. The region grain of 32 bytes (Arm) or 4 bytes (PMP) is often coarser than the register map's security boundaries, and even when it is fine enough, the budget of 8 or 16 entries rarely stretches to one entry per register.
- **The configuring code.** Whoever writes the table is in the [trusted computing base](/threat-models-and-the-tcb); MINION's view switcher and ACES's transition handler are trusted exactly because the table trusts them.

![A core on the left issues accesses through a check box into memory and peripherals on the right. Five paths bypass or threaten the check: a dashed path labelled privileged or M-mode passes over it; a glitch bolt strikes the check box's configuration registers; a DMA engine below writes straight into memory; a cache under memory leaks timing to a second core, core B; and two compartments, A and B, both point at one shared UART block. Below the check box sits a box labelled trusted configuration code.](figures/coverage-gaps.svg)

*Figure 5. What a region table checks, and the five paths around it.*

Adoption data make the same point. Zhou, Guan and Jiang surveyed 30 popular microcontroller operating systems in 2023 and found the MPU rarely used, blaming complexity, incompatibility across chips and fragmented programming interfaces; they also showed working attacks on the MPU configurations of FreeRTOS-MPU and RIoT.

<Quiz id="q6" />

## Saltzer and Schroeder as a yardstick {#yardstick}

Hold the designs of this chapter against the four principles of the first section.

- **Complete mediation** is where region tables are weakest: they mediate the core's accesses only, and the DMA gap above is a hole in the principle itself, which no configuration closes.
- **Least privilege** is what compartmentalisation buys and what the region budget sells back: MINION's gap between 76% and 93% of memory removed from reach is the price of 8 regions, and ACES's merging to four data regions per compartment grants every merged variable to code that needed one. Granularity belongs here too: the 4092 bytes a page grants beyond a 4100-byte buffer are a least-privilege loss that a TOR entry avoids.
- **Economy of mechanism** favours the region table. A PMP check unit is a row of comparators on a few registers, small enough that [a later lab](/lab-pmp-checker-in-systemverilog#what-it-decides) writes one and tests it against a model, while a page-table walker with its TLB and its memory accesses is a far larger thing to get right.
- **Fail-safe defaults** split the mechanisms down the middle. For S-mode and U-mode, PMP denies whatever no entry allows, which is the principle exactly; for M-mode it allows whatever no locked entry forbids, which is the opposite default, and the Armv7-M background region does the same for privileged code. [Smepmp's machine-mode allowlist policy](/smepmp-machine-mode-lockdown#mmwp) exists to turn M-mode's default around.

Two further principles from the same paper describe the adoption problem. **Least common mechanism** warns against shared state, and the shared caches, buses and peripherals of the previous section are exactly that. **Psychological acceptability** asks that a mechanism be easy to use correctly; the fragmented MPU interfaces that Zhou and colleagues found, and the 1,773 firmware images that never turned the MPU on, show what happens when it is not.

<Quiz id="q7" />

## Exercise: a second task {#exercise}

A second task on the same core needs a 64-byte read-write buffer at 0x8020_5040 and 100 bytes of code at 0x8020_6000, which it must read and execute. Write its PMP entries, count the Sv39 leaf entries the same policy would need and the bytes they grant beyond the policy, and decide three U-mode accesses: an 8-byte load at 0x8020_6060, a 4-byte fetch at 0x8020_6060 and a 4-byte fetch at 0x8020_6064.

> [!SOLUTION] Show solution
>
> 1. The buffer is 64 bytes, a power of two, and 0x8020_5040 is a multiple of 64, so one NAPOT entry covers it. The address field is the base shifted right by two, 0x2008_1410, with the size encoded as trailing ones, 0x7 for 64 bytes, so pmpaddr is 0x2008_1417 and the configuration byte is 0x1B (NAPOT with R and W).
>
> 2. The code is 100 bytes, which is no power of two, so it takes a TOR pair. The lower entry is OFF and holds 0x8020_6000 shifted right by two, 0x2008_1800; the upper entry holds the top, 0x8020_6064 shifted right by two, 0x2008_1819, with configuration byte 0x0D (TOR with R and X). Two regions cost three entries.
>
> 3. As pages, each region touches one page, so two leaf entries suffice. The pages grant
>
>    $$
>    \begin{aligned}
>    4096 - 64 &= 4032,\\
>    4096 - 100 &= 3996
>    \end{aligned}
>    $$
>
>    bytes beyond the buffer and beyond the code, 8028 bytes in all.
>
> 4. The 8-byte load at 0x8020_6060 covers 0x8020_6060 to 0x8020_6067, and the code region ends at 0x8020_6063. The TOR entry matches the first four bytes only, so the load faults on a partial match, although R is set.
>
> 5. The 4-byte fetch at 0x8020_6060 lies entirely inside the code region, which grants X: allowed.
>
> 6. The 4-byte fetch at 0x8020_6064 matches no entry, and the mode is U: an instruction access fault. Under paging the same fetch succeeds, because the whole page is mapped with X; those four bytes are part of the 3996 granted beyond the policy.

The next chapter, [PMP as a security boundary](/pmp-as-a-security-boundary), asks how each rule this chapter used, priority, the partial match, the lock bit, the grain and the read-back behaviour of the registers, can be misused when the table is the only thing between an attacker and machine mode.

## Sources {#sources}

- J. H. Saltzer and M. D. Schroeder, "The Protection of Information in Computer Systems", Proceedings of the IEEE 63(9), 1975.
- A. A. Clements, N. S. Almakhdhub, S. Bagchi and M. Payer, "ACES: Automatic Compartments for Embedded Systems", USENIX Security 2018.
- C. H. Kim, T. Kim, H. Choi, Z. Gu, B. Lee, X. Zhang and D. Xu, "Securing Real-Time Microcontroller Systems through Customized Memory View Switching" (MINION), NDSS 2018.
- S. Pinto, L. Cunha, D. Oliveira, M. Grisafi, E. Beozzo and B. Crispo, "Bridging the Interoperability Gaps Among Trusted Architectures in MCUs", Springer LNCS, 2025.
- A. Mera, Y. H. Chen, R. Sun, E. Kirda and L. Lu, "D-Box: DMA-enabled Compartmentalization for Embedded Applications", NDSS 2022.
- W. Zhou, L. Guan and Z. Jiang, "Understanding MPU Usage in Microcontroller-based Systems in the Wild", Workshop on Binary Analysis Research (BAR) 2023.
- X. Tan and colleagues, "SoK: Where's the 'up'?! A Comprehensive (bottom-up) Study on the Security of Arm Cortex-M Systems", USENIX WOOT 2024.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture (physical memory protection, Sv39, trap causes).
- Arm, Armv8-M Memory Model and Memory Protection User Guide; Arm, Cortex-M4 Devices Generic User Guide (the MPU and its sub-regions).
