---
title: "satp, the TLB, sfence.vma and Page Faults"
slug: "riscv-satp-tlb-and-page-faults"
date: "2026-12-22"
updated: "2026-12-22"
description: "How a RISC-V hart is pointed at its page tables through satp, why writing satp flushes nothing and when sfence.vma is needed, what ASIDs save, which page faults a failed translation raises, and what SUM, MXR, Sv48 and Sv57 change. A bare-metal program on QEMU shows every case, and a lab maps a missing page on demand."
tags: [risc-v, virtual-memory, satp, tlb, sfence-vma, asid, page-faults, sum, mxr, sv48, sv57, privileged-architecture]
series: "RISC-V"
series_order: 25
teaches: [satp-format, page-fault-causes, sum-and-mxr, tlb-and-sfence-vma, riscv-satp-asid, sv48-sv57, demand-fault-handler-bare]
mentions: [tlb, asid, page-fault-handling-steps, sv39-walk, sv39-pte-format, superpages, pte-a-d-bits, stvec-sepc-scause-stval, mcause-scause-codes, mprv-and-tsr, pmpcfg-pmpaddr, demand-paging, copy-on-write]
prerequisites: [riscv-sv39-page-tables]
merged_from: []
---

[The previous chapter](/riscv-sv39-page-tables) built Sv39 page tables: three levels of 512 entries, leaves that carry the R, W, X and U bits, and [a walk](/riscv-sv39-page-tables#walk) that turns a 39-bit virtual address into a physical one. A page table in memory does nothing until a register points the hart at it, and once the hart uses it, the hart also remembers what it found there.

This chapter covers that register, `satp`, the instruction `sfence.vma` that tells the hart when cached translations may be stale, address-space identifiers, page faults, the `sstatus` bits SUM and MXR, and the larger Sv48 and Sv57 schemes. A bare-metal program on QEMU shows every case, and the closing lab maps a missing page on demand.

**Prerequisites:** [Sv39 page tables](/riscv-sv39-page-tables) for the walk and the PTE bits; [supervisor mode](/riscv-supervisor-mode#trap-csrs) for `scause`, `stval` and `sepc`; the [TLB](/paging-and-the-tlb#tlb) and [ASIDs](/paging-and-the-tlb#asid) as the operating-systems course teaches them.

## satp turns translation on {#satp}

The walk starts at the root table, and the hart learns where that table is, and whether to translate at all, from one CSR: `satp`, supervisor address translation and protection. A kernel writes it once to turn paging on and again whenever it moves to another address space.

On RV64, `satp` has three fields (Figure 1):

- **MODE**, bits 63 to 60, picks the scheme. 0 is Bare, where addresses are not translated at all; 8 is Sv39, 9 is Sv48 and 10 is Sv57. Value 11 is set aside for a future Sv64, and the other values are reserved or left for custom use.
- **ASID**, bits 59 to 44, is the address-space identifier, a tag for cached translations that [a later section](#asid) explains.
- **PPN**, bits 43 to 0, is the physical page number of the root table: its physical address divided by 4096. A 44-bit page number and a 12-bit offset give the 56-bit physical addresses of Sv39.

![The 64-bit satp register drawn as three boxes. MODE in bits 63 to 60 is 4 bits and selects the scheme: 0 Bare, 8 Sv39, 9 Sv48, 10 Sv57. ASID in bits 59 to 44 is 16 bits. PPN in bits 43 to 0 is 44 bits and holds the root table's physical address shifted right by 12. Below, the example: satp = (8 << 60) | (0 << 44) | 0x80001 for a root table in physical page 0x80001, which gives MODE 8, ASID 0 and PPN 0x80001, the page number itself.](figures/satp.svg)

*Figure 1. The fields of satp on RV64, filled in for the root table at page number 0x80001 of the example.*

A kernel builds the value by shifting each field into place and ORing them together. On QEMU's `virt` board RAM starts at 0x80000000, page number 0x80000, so a root table in the next page up has page number 0x80001; with ASID 0,

$$
\text{satp} = 8 \cdot 2^{60} + 0 \cdot 2^{44} + \text{0x80001}.
$$

In hex, MODE is the leading digit and the PPN fills the last five digits, with zeros between. A common mistake is to put the table's address into the PPN field instead of its page number, which points the hart at a table 4096 times too high in memory.

`satp` takes effect only in S-mode and U-mode, where the specification calls it active. M-mode uses physical addresses whatever `satp` holds (unless MPRV says otherwise, as [the chapter on trap entry](/riscv-trap-entry-and-return#mprv-tsr) showed), so firmware can prepare `satp` without disturbing itself.

Two rules about writing `satp` are easy to miss. First, if the MODE written is one the hart does not implement, the whole write is ignored and every field of `satp` keeps its old value. A kernel can therefore ask for Sv57, read `satp` back, and fall back to Sv48 or Sv39 if the MODE did not change. Second, to select Bare, software must write zeros into the other 60 bits as well. A Bare value with any of them set is reserved for future use, and its effect is unspecified.

**Problem.** A kernel puts a root table in physical page 0x81000 and wants Sv39 with ASID 5. What does it write to `satp`?

> [!SOLUTION] Show solution
>
> 1. MODE is 8 for Sv39, placed at bit 60: $8 \cdot 2^{60}$.
> 2. ASID 5 is placed at bit 44: $5 \cdot 2^{44}$.
> 3. PPN is the page number itself, 0x81000, in bits 43 to 0. Putting the address there instead, the page number times 4096, is the common mistake.
> 4. The fields do not overlap, so adding them is the same as ORing them:
>
>    $$
>    \text{satp} = 8 \cdot 2^{60} + 5 \cdot 2^{44} + \text{0x81000},
>    $$
>
>    which C writes as `(8UL << 60) | (5UL << 44) | 0x81000`.

<Quiz id="q1" />

## Writing satp flushes nothing {#tlb}

An Sv39 walk reads three page-table entries before the access itself can happen, so a hart keeps recent translations in a TLB, as the [operating-systems chapter on paging](/paging-and-the-tlb#tlb) describes. The privileged specification calls it an address-translation cache and says nothing about its size or organisation. What it does say is when software must assume that the cache is out of date.

The rule has two halves. Writing `satp` does not invalidate any cached translation, and it does not order the hart's earlier stores to the page tables before the walks that follow. In the specification's words, a hart may use any translation for an address that was valid at any time since the most recent `sfence.vma` covering that address. So right after a `satp` write the hart may still use a translation cached from the old table, and it may walk the new table before the stores that built it are visible to the walker.

`sfence.vma` handles both halves. It orders this hart's earlier stores to the page tables before its later reads of them during walks, and it invalidates the cached translations it covers, on this hart only. Turning paging on therefore takes a fence on each side of the write. The bare-metal program of this chapter does it like this:

```asm id="satp-on"
        li   s1, (8 << 60) | ((RAM + 0x1000) >> 12)
        sfence.vma zero, zero
        csrw satp, s1                   # Sv39, ASID 0, root at RAM + 0x1000
        sfence.vma zero, zero
```

The first fence makes the stores that built the table visible to the walker before it needs them, and the second drops anything cached before the switch. A kernel written in C issues the same instruction from inline assembly with a `"memory"` clobber, which stops the compiler from keeping a new PTE in a register and storing it after the fence. The hardware fence and the compiler barrier are separate guarantees, and page-table code needs both.

Some changes take effect at once, with no fence for the change itself: a change of SUM or MXR in `sstatus`, a switch of `satp`'s MODE between Bare and a paged scheme, and a change of the ASID. The fences around the write above are for the page-table stores and the stale entries.

What a missing fence looks like depends on the implementation. The program in [the bare-metal section](#bare-metal) loads from virtual address 0x4000, rewrites that page's PTE to point at a different physical page, and loads again without a fence. On QEMU the second load still returns the old page's value, because QEMU keeps using the translation it cached. After `sfence.vma` the third load sees the new page. Another implementation might show the new value at once. The specification allows both, which is why code that changes a PTE must fence before it relies on the change.

<Quiz id="q2" />

## The four forms of sfence.vma {#sfence-forms}

Flushing every translation is always correct, but it throws away entries that were still good, and each one costs a walk to rebuild. `sfence.vma rs1, rs2` therefore takes two register operands that narrow what it covers: rs1 holds a virtual address and rs2 an ASID, and `zero` in either place means all of them. Figure 2 shows the four combinations.

![A two-by-two grid. Rows: rs1 is zero (every address) or holds a virtual address. Columns: rs2 is zero (every address space) or holds an ASID. sfence.vma zero, zero covers every translation of every address space, global ones included, and is always correct. sfence.vma zero, a1 covers every address of the address space whose ASID is in a1 and leaves global mappings alone. sfence.vma a0, zero covers the leaf entries for the address in a0 in every address space, global ones included. sfence.vma a0, a1 covers the address in a0 in address space a1 only and leaves global mappings alone. Every form acts on this hart only.](figures/sfence.svg)

*Figure 2. What each form of sfence.vma covers. The narrower the form, the more of the TLB survives it.*

Four details are easy to miss.

- **Global mappings.** A PTE with the [G bit](/riscv-sv39-page-tables#rwx) set maps the same thing in every address space, which suits the kernel mappings that every process shares. A fence that names an ASID leaves global translations alone, because they belong to no single address space. A kernel that changes a global mapping must put `zero` in rs2.
- **Leaf entries only.** A fence with an address covers only the leaf entry that maps it. After changing a non-leaf entry, the cached upper steps of the walk may be stale as well, and the kernel must put `zero` in rs1.
- **Only this hart.** `sfence.vma` acts on the hart that runs it. When a kernel changes a mapping that another hart may have cached, it must make that hart run its own fence, usually by sending it an interprocessor interrupt. The exchange is called a TLB shootdown.
- **Invalid entries can be cached.** The specification allows a hart to cache a PTE whose V bit is clear, so a kernel that turns an invalid entry into a valid one cannot assume that the walker sees the change.

The last point has an exception that kernels rely on. When a change only adds permission, by turning an invalid entry into a valid leaf or by setting more of R, W and X on a leaf, the fence may be done lazily. Until it runs, the hart uses either the old entry or the new one. If it uses the old one, the access faults, and the handler then fences and lets the access run again. A kernel that maps pages on demand can therefore skip the fence on the common path and pay for it only when a stale entry causes a second fault.

Two smaller rules complete the picture. A fence whose rs1 holds an invalid virtual address does nothing and raises no exception. And a PTE should be written with one 8-byte store, because the walker may read it at any moment, including between two narrower stores.

**Problem.** A kernel uses ASIDs and has just changed the PTE for one user page at virtual address `va` in the address space with ASID 5. The page is not global. Which fence covers the change and keeps as much of the TLB as possible?

> [!SOLUTION] Show solution
>
> 1. Only one leaf entry changed, so rs1 can hold the address: put `va` in a register, say `a0`.
> 2. Only address space 5 can have cached that translation, so rs2 can hold the ASID: put 5 in `a1`.
> 3. The page is not global, so the ASID form does not miss it. The answer is `sfence.vma a0, a1`.
> 4. `sfence.vma zero, zero` would also be correct. It would discard every other cached translation of every address space as well, and the hart would have to walk again for each of them.

> [!DEEPER] Going deeper
>
> - The Svinval extension splits `sfence.vma` into cheaper parts for kernels that invalidate many pages at once: `sfence.w.inval` orders the earlier page-table stores, a run of `sinval.vma` instructions (same operands as `sfence.vma`) invalidates the entries, and `sfence.inval.ir` orders the invalidations before later accesses.
> - The Svvptc extension promises that a store which marks a PTE valid becomes visible to the hart's own walks within a bounded time. A kernel on such a hart can drop the fence after an invalid-to-valid change altogether and accept an occasional extra page fault.
> - A kernel running on SBI firmware can ask it to fence other harts: the RFENCE extension's remote `sfence.vma` call takes a mask of harts, an address range and optionally an ASID, and the firmware sends the interrupts. [The boot chapter](/riscv-boot-sbi-and-device-trees#sbi-extensions) introduces the SBI.

<Quiz id="q3" />

## ASIDs: several address spaces in one TLB {#asid}

A kernel that always uses ASID 0 must flush the TLB on every switch of address space, because a cached translation carries no mark saying which page table it came from. The ASID field of `satp` is that mark. When a kernel gives each process its own ASID, the hart tags every translation it caches with the ASID in `satp` at that moment and uses only entries whose tag matches the current one, or that are global. ASID and PPN sit in one register so that one `csrw` changes both together. Switching processes then needs only that write: the old process's entries stay in the TLB, harmless, and are still there if it runs again soon. The [paging chapter](/paging-and-the-tlb#asid) compares the two approaches in general terms.

A fence is still needed when the kernel recycles an ASID for a different page table. The specification's recipe is to write `satp` with the new table and the recycled ASID first, and then run `sfence.vma` with `zero` in rs1 and the ASID in rs2, so the new process cannot use the old one's translations. A changed PTE of a process is fenced by address and ASID as before. ASIDs are also private to a hart: the same number may name different address spaces on two harts.

A kernel that does not use ASIDs follows a simpler recipe: after every `satp` write it runs `sfence.vma` with `zero` in rs1. If no global mapping changed, it puts in rs2 a register that holds zero, rather than `zero` itself. The fence then covers ASID 0 only, and the global kernel mappings survive the switch.

The field has room for 16 bits on RV64, but a hart may implement fewer, down to none. The implemented bits are the low ones, and software counts them by writing ones into the field and reading `satp` back; the bits that read back as ones are the ones the hart keeps. Linux does exactly this at boot, and uses ASIDs only when there are more than twice as many as harts; otherwise it flushes on every switch. QEMU keeps all 16 bits, as the program below shows.

<Quiz id="q4" />

## Page faults: causes 12, 13 and 15 {#page-faults}

When the walk or a permission check fails, the access does not happen. The hart raises a page fault, and the trap machinery of [the trap chapters](/riscv-trap-causes#cause-codes) takes over: `scause` gets a cause code, `sepc` the address of the instruction, and `stval` the virtual address that failed.

The cause code names the kind of access:

| Access | Exception | Cause |
|---|---|---|
| Instruction fetch | instruction page fault | 12 |
| Load | load page fault | 13 |
| Store or AMO | store/AMO page fault | 15 |

Code 14 is reserved. The reason for the failure does not change the code: a store to a page with W clear, a store to an unmapped address and a store from S-mode to a user page all give cause 15, and the kernel learns the reason only by looking at the page table. An AMO reports as a store, since it writes.

Figure 3 follows the checks in the order the specification gives them.

![A column of eight checks for one access to a virtual address, from top to bottom, each with a no arrow to the fault it raises. 1: are bits 63 to 39 copies of bit 38? If not, page fault. 2: does physical memory protection allow each page-table read? If not, access fault. 3: the walk: V must be 1, W = 1 with R = 0 is reserved, and a leaf (R or X set) must be reached by level 0; if not, page fault. 4: is a superpage leaf aligned? If not, page fault. 5: does the U bit allow the mode: U mode needs U = 1, S mode needs U = 0 except loads and stores with SUM = 1? If not, page fault. 6: a fetch needs X, a load R (or X with MXR = 1), a store W; if not, page fault. 7: is A set, and D for a store, or does the hart set them itself? If not, page fault. 8: do physical memory protection and the memory itself allow the access? If not, access fault. Then the access happens. Page faults: 12 fetch, 13 load, 15 store or AMO. Access faults: 1 fetch, 5 load, 7 store or AMO.](figures/fault-flow.svg)

*Figure 3. Where a translation can fail. Six checks raise the page fault of the access type; the two about physical memory raise access faults.*

Most of these checks belong to [the walk of the previous chapter](/riscv-sv39-page-tables#walk). The [A and D check](/riscv-sv39-page-tables#a-d-bits) faults only on a hart that leaves those bits to software; a hart with hardware updating enabled sets them instead.

The two green checks give a different exception, an **access fault**: 1 for a fetch, 5 for a load, 7 for a store or AMO. The page table allowed the access, but physical memory protection forbids the physical address, or the memory there does not allow that kind of access. The same happens when a page-table entry itself cannot be read during the walk. A page fault says the translation refused the access, and an access fault says the physical memory did.

The cause codes are fixed, but what lands in `stval` is partly up to the platform. The specification lets a platform write zero there, and promises only that a nonzero value is the faulting virtual address. QEMU writes the exact address, byte offset included, so a load from 8 bytes into an unmapped page at 0x5000 reports 0x5008 in `stval`. For a fetch of an instruction that straddles two pages and fails on the second, `sepc` points to the start of the instruction while `stval` holds the address in the second page.

What happens next is up to the kernel. A handler may fix the page table and return with `sret` to the same instruction, which then runs again; that is how [demand paging and copy-on-write](/demand-paging-and-copy-on-write#page-fault-steps) work, and [the lab](#lab) builds such a handler. Or it may decide that the access was a bug and stop the program, or panic if the kernel itself faulted.

**Problem.** For each access, give the `scause` value, or say that it succeeds. The page is mapped by a valid, aligned leaf with A and D set in every case.

1. U-mode loads from a page with R = 1, W = 0, X = 0, U = 0.
2. S-mode stores to a page with R = 1, W = 1, X = 0, U = 1, while SUM = 0.
3. S-mode fetches an instruction from a page with R = 0, W = 0, X = 1, U = 0.
4. U-mode loads from a page with R = 0, W = 0, X = 1, U = 1, while MXR = 1.
5. S-mode runs an AMO on a page with R = 1, W = 0, X = 0, U = 0.

> [!SOLUTION] Show solution
>
> 1. U-mode may touch only pages with U = 1, so the load fails: a load page fault, cause 13.
> 2. S-mode may load from and store to a U page only when SUM = 1. The store fails: cause 15.
> 3. A fetch needs X, which is set, and S-mode may run code from pages with U = 0. It succeeds. An execute-only page is legal: R = 0 with X = 1 is a leaf, and only W = 1 with R = 0 is reserved.
> 4. MXR lets loads read executable pages, in U-mode as well as S-mode, and U-mode may use a U page. It succeeds.
> 5. An AMO reads and writes, and W is clear. AMOs report their faults as stores: cause 15.

<Quiz id="q5" />

## SUM and MXR {#sum-mxr}

The U bit separates user pages from kernel pages in both directions. U-mode can touch only pages with U = 1, and by default S-mode can touch only pages with U = 0. The second rule catches a dangerous bug. A system call receives pointers from user code, and a kernel that follows one by accident may read or write memory that the caller chose. With S-mode locked out of user pages, such a stray dereference faults at once instead of quietly working. x86 has the same protection under the name SMAP.

Two bits in `sstatus` relax the rules on purpose (Figure 4):

- **SUM**, permit supervisor user memory access, bit 18. With SUM = 1, loads and stores from S-mode to pages with U = 1 are allowed. Instruction fetches stay forbidden: S-mode cannot run code from a page with U = 1 whatever SUM holds, so an attacker who places code in a user buffer cannot get the kernel to jump into it.
- **MXR**, make executable readable, bit 19. With MXR = 1, a load succeeds on a page that has X = 1 even if R = 0. It affects loads only, in S-mode and U-mode alike. It exists for code that must read instructions as data, such as a handler that emulates an instruction fetched from an execute-only page.

Both bits take effect at once, without a fence, and both mean nothing while `satp` is Bare. On a hart without paging, SUM is hardwired to 0.

![A table of accesses against the page's U bit. S-mode load or store with SUM = 0: allowed on a U = 0 page, page fault on a U = 1 page. S-mode load or store with SUM = 1: allowed on both. S-mode instruction fetch, either SUM: allowed on U = 0, always a page fault on U = 1. U mode, any access: page fault on U = 0, allowed on U = 1. Below, a second table for a load from a page with R = 0 and X = 1: a page fault when MXR = 0, allowed when MXR = 1, in any mode. The table assumes the R, W and X bits allow the access.](figures/sum-matrix.svg)

*Figure 4. What S-mode may do with user pages, with SUM clear and set, and what MXR adds for loads.*

Kernels use SUM in one of two designs. A kernel that maps user memory into the address space it runs in, as Linux does, keeps SUM clear almost all the time and sets it only inside the few routines that copy to and from user memory, clearing it again on the way out. A bug anywhere else in the kernel still faults. A kernel that runs on a page table of its own, with no user mappings at all, never needs SUM. To read a user buffer it walks the process's page table in software, finds each physical page, and copies through its own mapping of physical memory. In that design a direct dereference of a user pointer goes through the kernel's own table, where that address is usually unmapped, and setting SUM would not help, because the process's mappings are not in that table.

<Quiz id="q6" />

## Every case on a bare machine {#bare-metal}

The program in this section runs on QEMU's `virt` board with no firmware, so it starts in M-mode at 0x80000000 with nothing set up. M-mode first probes `satp`, then [delegates](/riscv-privilege-levels#delegation) the load access fault and the three page faults to S-mode, sets up physical memory protection and drops to S-mode. S-mode turns on Sv39 with a small page table of its own and makes one access after another. Its trap handler prints `scause` and `stval` and steps over the failing instruction.

The page tables are plain data at fixed offsets from the start of RAM. The macro `pte` makes an entry for the page at a given offset: it shifts the physical address right by 2, which moves the page number of an aligned address into bits 53 to 10 of the entry, and ORs in the flags.

```asm id="faults-tables"
        .org 0x1000                     # the root table, PPN 0x80001
root:   pte  0x2000, V                  # [0] VA 0-1 GiB: table l1
        .dword 0
        pte  0, V | R | W | X | A | D   # [2] VA 2-3 GiB: itself, 1 GiB
        .org 0x2000
l1:     pte  0x3000, V                  # [0] VA 0-2 MiB: table l0
        .org l1 + 128 * 8
        .dword (UART >> 2) | V | R | W | A | D   # [128] the UART, 2 MiB
        .org 0x3000
l0:     .dword 0                        # [0] VA 0x0000: unmapped
        pte  0x4000, V | R | A          # [1] VA 0x1000: read only
        pte  0x5000, V | R | X | U | A  # [2] VA 0x2000: a user page
        pte  0x6000, V | X | A          # [3] VA 0x3000: execute only
        pte  0x7000, V | R | W | A | D  # [4] VA 0x4000: changed later
        .dword 0                        # [5] VA 0x5000: unmapped
        pte  0x9000, V | R | W | A | D  # [6] VA 0x6000: PMP says no
        .org l0 + 256 * 8
        .dword (0x100000 >> 2) | V | R | W | A | D   # the power-off device
```

Root entry 2 is a 1 GiB leaf that maps the program's own gigabyte of RAM to itself, so the code, the tables and the stack keep working after `satp` is written. Root entry 0 leads to a level-1 table, whose entry 128 maps the UART at 0x10000000 as one 2 MiB page and whose entry 0 leads to the level-0 table of test pages. Entry 256 of that table maps the device that powers the board off. Figure 5 draws the test pages. Every leaf has A set, and D as well where W is set, so the program behaves the same whether or not the hart updates those bits itself.

![The test machine's virtual address space. On the left, virtual pages 0x1000 to 0x6000 with their PTE flags; on the right, the physical pages they map to, all in RAM above 0x80000000: VA 0x1000, R: page 0x80004 holding 42. VA 0x2000, R X U: page 0x80005 holding 7. VA 0x3000, X only: page 0x80006 holding one ret instruction. VA 0x4000, R W: page 0x80007 holding 1, and after the change page 0x80008 holding 2. VA 0x5000: no mapping. VA 0x6000, R W: page 0x80009, which physical memory protection forbids. Below, the 1 GiB leaf maps 0x80000000 to itself and a 2 MiB leaf maps the UART at 0x10000000 to the same address.](figures/test-map.svg)

*Figure 5. The test pages of the bare-metal program and the physical pages behind them.*

M-mode also sets up physical memory protection, which [a later chapter](/riscv-pmp#check) covers in full: one entry forbids S-mode every access to physical page 0x80009, and a second allows everything else. The tests, after paging is on, are straight-line code:

```asm id="faults-tests"
        li   s0, 0x1000
        say  m_ld1000
        ld   a0, 0(s0)                  # a read-only page: fine
        call hexln
        say  m_sd1000
        li   s3, 43
        sd   s3, 0(s0)                  # a store to it faults
        say  m_ld1000
        ld   a0, 0(s0)                  # and memory is unchanged
        call hexln
        li   s0, 0x5000
        say  m_ld5008
        ld   a0, 8(s0)                  # no mapping at all
        li   s0, 0x1000
        say  m_jr1000
        jalr s0                         # no X on that page
        li   s0, 0x6000
        say  m_ld6000
        ld   a0, 0(s0)                  # mapped, but PMP says no
```

`say` prints a label and `hexln` prints `a0` in hex. The handler adds 4 to `sepc` after a failed load or store, so the next test runs; after a failed fetch it returns to the address in `ra`, just after the `jalr`.

<details><summary>Full program</summary>

```asm id="faults-full"
# Sv39 on QEMU's virt machine: satp, a stale TLB entry, the ASID field,
# page faults, an access fault, SUM and MXR. M mode probes satp, hands the
# faults to S mode and drops to S; S turns translation on with the small
# page table at the end of this file and tries one access after another.
        .equ RAM,  0x80000000
        .equ UART, 0x10000000
        .equ V, 1
        .equ R, 2
        .equ W, 4
        .equ X, 8
        .equ U, 0x10
        .equ A, 0x40
        .equ D, 0x80
        .equ SUM, 1 << 18
        .equ MXR, 1 << 19

        .macro say msg                  # print a string
        la   a0, \msg
        call puts
        .endm

        .macro pte off, flags           # a PTE for the page at RAM + off
        .dword ((RAM + \off) >> 2) | (\flags)
        .endm

        .option norvc                   # every instruction is 4 bytes
        .option norelax                 # and stays where .org put it
        .section .text
        .globl _start
_start:                                 # M mode
        la   t0, m_trap
        csrw mtvec, t0
        la   sp, stack_top
        li   t0, (10 << 60) | ((RAM + 0x1000) >> 12)
        csrw satp, t0                   # ask for Sv57; M mode ignores satp
        say  m_sv57
        csrr a0, satp
        srli a0, a0, 60
        call hexln
        li   t0, (1 << 60) | ((RAM + 0x1000) >> 12)
        csrw satp, t0                   # MODE 1 is reserved
        say  m_mode1
        csrr a0, satp
        srli a0, a0, 60
        call hexln
        csrw satp, zero                 # back to Bare
        li   t0, ((RAM + 0x9000) >> 2) | 0x1ff
        csrw pmpaddr0, t0               # entry 0: the 4 KiB at RAM + 0x9000
        li   t0, -1
        csrw pmpaddr1, t0               # entry 1: all memory
        li   t0, 0x1f18                 # entry 0 no access, entry 1 RWX
        csrw pmpcfg0, t0
        li   t0, (1 << 5) | (1 << 12) | (1 << 13) | (1 << 15)
        csrw medeleg, t0                # these faults go to S mode
        li   t0, 3 << 11
        csrc mstatus, t0
        li   t0, 1 << 11
        csrs mstatus, t0                # MPP = S
        la   t0, s_main
        csrw mepc, t0
        mret

m_trap: li   a0, 3                      # nothing should trap to M mode
        j    fail

s_main:                                 # S mode, satp still Bare
        la   sp, stack_top
        la   t0, s_trap
        csrw stvec, t0
        li   s1, (8 << 60) | ((RAM + 0x1000) >> 12)
        sfence.vma zero, zero
        csrw satp, s1                   # Sv39, ASID 0, root at RAM + 0x1000
        sfence.vma zero, zero
        csrr s1, satp
        say  m_satp
        srli a0, s1, 60                 # MODE, bits 63-60
        call puthex
        say  m_asid
        slli a0, s1, 4
        srli a0, a0, 48                 # ASID, bits 59-44
        call puthex
        say  m_ppn
        slli a0, s1, 20
        srli a0, a0, 20                 # PPN, bits 43-0
        call hexln

        li   s0, 0x4000
        say  m_ld4000
        ld   a0, 0(s0)                  # the TLB now holds VA 0x4000
        call hexln
        la   t0, l0
        li   t1, ((RAM + 0x8000) >> 2) | V | R | W | A | D
        sd   t1, 4*8(t0)                # l0[4] now names another frame
        say  m_stale
        ld   a0, 0(s0)                  # no fence yet
        call hexln
        sfence.vma s0, zero             # forget VA 0x4000, all ASIDs
        say  m_fenced
        ld   a0, 0(s0)
        call hexln

        li   t0, (8 << 60) | (0xffff << 44) | ((RAM + 0x1000) >> 12)
        csrw satp, t0                   # the same table, ASID all ones
        csrr s2, satp
        csrw satp, s1                   # back to ASID 0
        sfence.vma zero, zero
        say  m_probe
        slli a0, s2, 4
        srli a0, a0, 48
        call hexln

        li   s0, 0x1000
        say  m_ld1000
        ld   a0, 0(s0)                  # a read-only page: fine
        call hexln
        say  m_sd1000
        li   s3, 43
        sd   s3, 0(s0)                  # a store to it faults
        say  m_ld1000
        ld   a0, 0(s0)                  # and memory is unchanged
        call hexln
        li   s0, 0x5000
        say  m_ld5008
        ld   a0, 8(s0)                  # no mapping at all
        li   s0, 0x1000
        say  m_jr1000
        jalr s0                         # no X on that page
        li   s0, 0x6000
        say  m_ld6000
        ld   a0, 0(s0)                  # mapped, but PMP says no

        li   s0, 0x2000
        say  m_ld2000
        ld   a0, 0(s0)                  # a U page, SUM = 0
        li   t0, SUM
        csrs sstatus, t0
        say  m_sum_ld
        ld   a0, 0(s0)                  # SUM = 1: allowed
        call hexln
        say  m_sum_jr
        jalr s0                         # S mode never runs U code
        li   t0, SUM
        csrc sstatus, t0

        li   s0, 0x3000
        say  m_jr3000
        jalr s0                         # execute only: runs the ret
        say  m_back
        say  m_lw3000
        lw   a0, 0(s0)                  # but cannot be read
        li   t0, MXR
        csrs sstatus, t0
        say  m_mxr_lw
        lw   a0, 0(s0)                  # MXR = 1: readable
        call hexln
        j    pass

        .balign 4
s_trap:                                 # S mode: a fault from s_main
        mv   s9, ra
        csrr s10, scause
        csrr s11, stval
        say  m_scause
        mv   a0, s10
        call puthex
        say  m_stval
        mv   a0, s11
        call hexln
        mv   ra, s9
        li   t0, 12
        beq  s10, t0, 1f
        li   t0, 5
        bltu s10, t0, 2f
        li   t0, 15
        bgtu s10, t0, 2f
        csrr t0, sepc
        addi t0, t0, 4                  # skip the load or store
        csrw sepc, t0
        sret
1:      csrw sepc, ra                   # a failed fetch: back after the jalr
        sret
2:      li   a0, 2                      # an interrupt or another cause
        j    fail

puts:   li   t1, UART                   # print the string at a0
1:      lbu  t2, 0(a0)
        beqz t2, 2f
        sb   t2, 0(t1)
        addi a0, a0, 1
        j    1b
2:      ret

puthex: li   t1, UART                   # print a0 as 0x... without leading zeros
        li   t2, '0'
        sb   t2, 0(t1)
        li   t2, 'x'
        sb   t2, 0(t1)
        li   t3, 60
        li   t4, 0
1:      srl  t2, a0, t3
        andi t2, t2, 15
        or   t4, t4, t2
        bnez t4, 2f
        bnez t3, 3f
2:      li   t5, 10
        bltu t2, t5, 4f
        addi t2, t2, 'a' - '0' - 10
4:      addi t2, t2, '0'
        sb   t2, 0(t1)
3:      addi t3, t3, -4
        bgez t3, 1b
        ret

hexln:  addi sp, sp, -16                # puthex, then a newline
        sd   ra, 0(sp)
        call puthex
        li   t1, UART
        li   t2, '\n'
        sb   t2, 0(t1)
        ld   ra, 0(sp)
        addi sp, sp, 16
        ret

m_sv57:   .string "M mode, Sv57 written, mode read back: "
m_mode1:  .string "M mode, mode 1 written, mode read back: "
m_satp:   .string "satp: mode "
m_asid:   .string " asid "
m_ppn:    .string " ppn "
m_ld4000: .string "ld 0x4000: "
m_stale:  .string "new PTE, ld 0x4000: "
m_fenced: .string "sfence.vma, ld 0x4000: "
m_probe:  .string "asid ones written, read back: "
m_ld1000: .string "ld 0x1000: "
m_sd1000: .string "sd 0x1000: "
m_ld5008: .string "ld 0x5008: "
m_jr1000: .string "jalr 0x1000: "
m_ld6000: .string "ld 0x6000: "
m_ld2000: .string "ld 0x2000: "
m_sum_ld: .string "SUM=1, ld 0x2000: "
m_sum_jr: .string "SUM=1, jalr 0x2000: "
m_jr3000: .string "jalr 0x3000: "
m_back:   .string "returned\n"
m_lw3000: .string "lw 0x3000: "
m_mxr_lw: .string "MXR=1, lw 0x3000: "
m_scause: .string "scause "
m_stval:  .string " stval "

        .org 0x1000                     # the root table, PPN 0x80001
root:   pte  0x2000, V                  # [0] VA 0-1 GiB: table l1
        .dword 0
        pte  0, V | R | W | X | A | D   # [2] VA 2-3 GiB: itself, 1 GiB
        .org 0x2000
l1:     pte  0x3000, V                  # [0] VA 0-2 MiB: table l0
        .org l1 + 128 * 8
        .dword (UART >> 2) | V | R | W | A | D   # [128] the UART, 2 MiB
        .org 0x3000
l0:     .dword 0                        # [0] VA 0x0000: unmapped
        pte  0x4000, V | R | A          # [1] VA 0x1000: read only
        pte  0x5000, V | R | X | U | A  # [2] VA 0x2000: a user page
        pte  0x6000, V | X | A          # [3] VA 0x3000: execute only
        pte  0x7000, V | R | W | A | D  # [4] VA 0x4000: changed later
        .dword 0                        # [5] VA 0x5000: unmapped
        pte  0x9000, V | R | W | A | D  # [6] VA 0x6000: PMP says no
        .org l0 + 256 * 8
        .dword (0x100000 >> 2) | V | R | W | A | D   # the power-off device

        .org 0x4000
        .dword 42
        .org 0x5000
        .dword 7
        .org 0x6000
        ret
        .org 0x7000
        .dword 1
        .org 0x8000
        .dword 2
        .org 0x9000
        .dword 99
        .org 0xb000
stack_top:

pass:   li   t0, 0x100000               # QEMU's test device: power off
        li   t1, 0x5555
        sw   t1, 0(t0)
1:      j    1b
fail:   li   t0, 0x100000               # power off with exit code a0
        slli a0, a0, 16
        li   t1, 0x3333
        or   t1, t1, a0
        sw   t1, 0(t0)
2:      j    2b
```

</details>

It prints:

```text id="faults-out"
M mode, Sv57 written, mode read back: 0xa
M mode, mode 1 written, mode read back: 0xa
satp: mode 0x8 asid 0x0 ppn 0x80001
ld 0x4000: 0x1
new PTE, ld 0x4000: 0x1
sfence.vma, ld 0x4000: 0x2
asid ones written, read back: 0xffff
ld 0x1000: 0x2a
sd 0x1000: scause 0xf stval 0x1000
ld 0x1000: 0x2a
ld 0x5008: scause 0xd stval 0x5008
jalr 0x1000: scause 0xc stval 0x1000
ld 0x6000: scause 0x5 stval 0x6000
ld 0x2000: scause 0xd stval 0x2000
SUM=1, ld 0x2000: 0x7
SUM=1, jalr 0x2000: scause 0xc stval 0x2000
jalr 0x3000: returned
lw 0x3000: scause 0xd stval 0x3000
MXR=1, lw 0x3000: 0x8067
```

Line by line:

- The first two lines come from M-mode, where `satp` is not active, so writing it does not change how the running code is fetched. The Sv57 value sticks (MODE reads back as 0xa, which is 10), so QEMU's default hart implements Sv57. The write of the reserved MODE 1 is ignored as a whole, and `satp` still holds the Sv57 value. M-mode then writes 0 for Bare before it drops to S-mode.
- The third line reads `satp` back after S-mode turned paging on: MODE 8, ASID 0 and PPN 0x80001, the value of [the worked example](#satp).
- The next three lines are the stale translation of [the section on writing satp](#tlb). The first load of VA 0x4000 reads 1 and leaves the translation in the TLB. The program then points entry 4 of the level-0 table at the page holding 2, without a fence, and the second load still reads 1. After `sfence.vma` with VA 0x4000 in rs1, the third load walks the table again and reads 2.
- The next line is the ASID probe of [the ASID section](#asid). The program wrote ones into all 16 bits of the field and read 0xffff back, so QEMU implements every ASID bit.
- The read-only page at VA 0x1000 reads 42 (0x2a). The store to it is a store page fault, cause 15, with the exact address in `stval`, and memory still holds 42 afterwards because the store never happened.
- The load from VA 0x5008 is a load page fault, cause 13, and `stval` holds 0x5008, the byte the load wanted, rather than the start of the page.
- The jump to VA 0x1000 is an instruction page fault, cause 12: the page is valid and readable, but X is clear.
- The load from VA 0x6000 passes every page-table check and is stopped by physical memory protection, so it is a load access fault, cause 5.
- The user page at VA 0x2000 faults for S-mode with cause 13 while SUM is 0, reads 7 once SUM is set, and still refuses an instruction fetch with cause 12, although its PTE has X set.
- The execute-only page at VA 0x3000 runs its `ret` and returns, refuses a load with cause 13, and with MXR set gives up its contents: 0x8067 is the encoding of `ret`, an instruction read as data.

## Sv48 and Sv57 {#sv48-sv57}

Sv39 gives each address space 512 GiB. That is plenty for most programs, but not for a server with terabytes of memory or a program that maps huge files. Sv48 and Sv57 add one and two levels on top of the same design. Every level still indexes a 4 KiB table of 512 eight-byte entries with 9 bits of the address, the PTE format is unchanged, and physical addresses stay 56 bits wide.

| | Sv39 | Sv48 | Sv57 |
|---|---|---|---|
| satp MODE | 8 | 9 | 10 |
| Virtual address bits | 39 | 48 | 57 |
| Levels in a walk | 3 | 4 | 5 |
| Address space | 512 GiB | 256 TiB | 128 PiB |
| Largest leaf | 1 GiB | 512 GiB | 256 TiB |

Each extra level multiplies the address space by 512 and adds one memory read to every TLB miss. As in Sv39, the bits above the top of the virtual address must all copy its highest bit, so each address space splits into a low half, usually for user programs, and a high half that kernels usually keep for themselves. The new leaf sizes are called terapages (Sv48 and Sv57) and petapages (Sv57 only), and like every superpage they must be aligned to their own size.

A hart that implements Sv57 must also implement Sv48, and one that implements Sv48 must implement Sv39, so software written for Sv39 runs on every RV64 hart with paging. A kernel finds the largest scheme its hart offers with the write-and-read-back test of [the satp section](#satp). It needs a page table that maps the probing code itself, because a write that succeeds turns translation on at once. Linux, for example, tries Sv57 first, then Sv48, and settles for Sv39 if neither sticks.

> [!DEEPER] Going deeper
>
> RV32 has its own scheme, Sv32, with a 32-bit `satp` (a 1-bit MODE, a 9-bit ASID and a 22-bit PPN), two levels of 1024 four-byte entries, 4 MiB megapages and 34-bit physical addresses. Each table still fills one 4 KiB page, since $1024 \cdot 4 = 4096$.

<Quiz id="q7" />

## mstatus, complete {#mstatus}

[The chapter on trap entry](/riscv-trap-entry-and-return#mstatus) drew `mstatus` and followed its trap stack. With the translation fields explained, the register is complete for this part of the series; Figure 6 shows every RV64 field.

![The RV64 mstatus register in four rows of bit fields, from the high bits to the low bits. Row one, bits 63 to 36: SD 63, MDT 42, MPELP 41, MPV 39, GVA 38, MBE 37, SBE 36. Row two, bits 35 to 19: SXL 35-34, UXL 33-32, SDT 24, SPELP 23, TSR 22, TW 21, TVM 20, MXR 19. Row three, bits 18 to 7: SUM 18, MPRV 17, XS 16-15, FS 14-13, MPP 12-11, VS 10-9, SPP 8, MPIE 7. Row four, bits 6 to 0: UBE 6, SPIE 5, MIE 3, SIE 1. The four translation fields MPRV, SUM, MXR and TVM are highlighted; SUM and MXR are also visible in sstatus. The bits not drawn are reserved.](figures/mstatus.svg)

*Figure 6. Every field of RV64 mstatus. The four translation fields are highlighted.*

- **MPRV**, bit 17, makes M-mode's loads and stores translate and check as if they ran in the mode held in MPP. With MPP set to S and SUM set, firmware can read a buffer that an S-mode kernel passed it by virtual address.
- **SUM**, bit 18, and **MXR**, bit 19, are the two bits of [the SUM and MXR section](#sum-mxr). They are the only translation fields that `sstatus` shows, so S-mode can change them itself.
- **TVM**, bit 20, trap virtual memory. When M-mode sets it, an S-mode read or write of `satp` and an S-mode `sfence.vma` or `sinval.vma` raise an illegal-instruction exception, so M-mode can watch or emulate every change of address space. Firmware that emulates a hypervisor on a hart without the hypervisor extension uses it to keep shadow copies of a guest's page tables.

The remaining new fields belong to other extensions. MPV and GVA come with the hypervisor extension of [Part V](/h-extension-modes-and-csrs). MDT and SDT catch a trap taken inside a trap handler, as [the trap-entry chapter](/riscv-trap-entry-and-return) described. SPELP and MPELP keep the landing-pad state of the control-flow-integrity extension Zicfilp across a trap.

## Lab: a fault handler that maps the page {#lab}

**Objective.** Turn the program's handler, which skips a faulting instruction, into one that maps a missing page on demand and lets the faulting load run again. This is the core of demand paging.

**Start.** Save the full program of [the bare-metal section](#bare-metal) as `faults.S`. Build it and run it with `-bios none` exactly as [the setup chapter](/riscv-toolchain-and-qemu-setup#system-mode) builds and runs its bare-metal program, and check that you get the output shown above. The program powers the board off when it finishes, so QEMU exits by itself.

**Change the test.** Replace the three lines of the test at VA 0x5000 with these, which print the loaded value and then store and load again:

```asm id="lab-tests"
        li   s0, 0x5000
        say  m_ld5008
        ld   a0, 8(s0)                  # faults once, then reads 0
        call hexln
        li   s3, 5
        sd   s3, 8(s0)                  # the page is there now
        say  m_ld5008
        ld   a0, 8(s0)
        call hexln
```

**Change the handler.** For a load or store page fault, cause 13 or 15, whose level-0 entry is zero, the handler should take a free physical page, fill it with zeros, write a leaf PTE for it with V, R, W, A and D set into the level-0 entry, fence that address, and return with `sret` without touching `sepc`. Every other fault keeps the old behaviour. The program uses nothing above RAM + 0xb000, so the page at RAM + 0x10000 is free. Add a message `m_mapped` that says what happened.

**Hints.** For an address below 2 MiB, VPN[0] is the address shifted right by 12, and its level-0 entry is at `l0 + 8 * VPN[0]`. The handler calls `puts` and `hexln`, which change `ra`, so restore `ra` from `s9` before `sret`. Keep using the `s` registers in the tests: the handler overwrites the temporaries, and the retried instruction runs with whatever its registers then hold.

**Check.** Build and run again. In place of the single fault line for VA 0x5008 you should see these four lines, and the rest of the output stays the same:

```text id="lab-out"
ld 0x5008: scause 0xd stval 0x5008
mapped a page for 0x5008
0x0
ld 0x5008: 0x5
```

The fault is reported once. The retried load reads 0 from the freshly zeroed page, and the store and the load after it run without a fault, because the page is mapped now.

> [!SOLUTION] Show solution
>
> 1. In `s_trap`, just after the line that prints `stval`, send causes 13 and 15 to the new code, and give the old dispatch a label so the new code can fall back to it:
>
>    ```asm id="lab-dispatch"
>            li   t0, 13
>            beq  s10, t0, 3f
>            li   t0, 15
>            beq  s10, t0, 3f
>    4:      mv   ra, s9
>    ```
>
> 2. Add the repair after the `j fail` at label 2. It finds the level-0 entry from `stval`, falls back to label 4 if the address is outside that table or the entry is already valid, and otherwise zeroes the page, maps it and fences:
>
>    ```asm id="lab-repair"
>    3:      srli t1, s11, 12                # a load or store page fault
>            li   t2, 512
>            bgeu t1, t2, 4b                 # not in table l0: skip it
>            slli t1, t1, 3
>            la   t0, l0
>            add  t0, t0, t1                 # t0 = the l0 entry for stval
>            ld   t2, 0(t0)
>            bnez t2, 4b                     # valid: a real fault, skip it
>            li   t1, FREE
>            li   t2, 512
>    5:      sd   zero, 0(t1)                # zero the free page
>            addi t1, t1, 8
>            addi t2, t2, -1
>            bnez t2, 5b
>            li   t1, (FREE >> 2) | V | R | W | A | D
>            sd   t1, 0(t0)                  # map it
>            sfence.vma s11, zero            # drop what is cached for stval
>            say  m_mapped
>            mv   a0, s11
>            call hexln
>            mv   ra, s9
>            sret                            # sepc unchanged: try again
>    ```
>
> 3. Define the page and the message: `.equ FREE, RAM + 0x10000` beside the other constants, and `m_mapped: .string "mapped a page for "` beside the other strings.
>
> The store fault on the read-only page at VA 0x1000 still takes the old path, because its entry is valid. A copy-on-write kernel handles that case with the same shape: it copies the shared page to a new one, points the entry at the copy with W set, fences and returns.

**Without the fence.** Delete the `sfence.vma` from the repair and run the program again. On QEMU the output does not change: the retried load sees the new entry. The specification promises less. This is the lazy fence of [the sfence.vma section](#sfence-forms): the hart may still hold the invalid entry, and the retried load may fault a second time. A handler that relies on the lazy fence must recognise that second fault, find the entry already valid, fence and return. This handler would instead treat the second fault as a real one and skip the load, so on such a hart it needs its fence.

<Quiz id="q8" />

[The next chapter](/riscv-plic) leaves memory for the other source of traps: interrupts that devices raise through the platform-level interrupt controller.
