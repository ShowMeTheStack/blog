---
title: "Memory Management Practice: Allocation, Translation, Page Tables, TLB and Segmentation"
slug: "memory-management-practice"
date: "2024-03-19T06:32:12.077Z"
updated: "2026-12-13"
description: "Graded practice for the first memory chapters: base and limit, fits and compaction, address translation, page-table sizing, multi-level splits, TLB access times, hashed and inverted tables and segmentation, each with a step-by-step solution."
tags: [operating-systems, memory-management, paging, page-tables, tlb, segmentation, practice-problems]
series: "Operating Systems"
series_order: 39
teaches: [address-bit-split, page-table-sizing, multi-level-split, emat-numericals, segment-translation, fit-strategies]
mentions: [base-limit-registers, address-binding, first-best-worst-fit, external-vs-internal-fragmentation, compaction, page-number-offset-split, page-table-lookup, tlb, emat-derivation, asid, page-protection-bits, valid-invalid-bit, ptlr, two-level-paging, multi-level-paging-x86-64, hashed-page-table, inverted-page-table, segmentation, segment-table-stbr-stlr]
prerequisites: [understanding-memory-in-computing-from-physical-to-virtual, paging-and-the-tlb, page-table-structures-and-sharing, segmentation-and-swapping]
merged_from: [problems-in-virtual-memory]
---

Memory questions in exams and interviews look routine until one detail changes: the page size is not a power of two, the hit ratio is a share of the misses rather than of all accesses, or a segment limit is a length on one machine and the last legal offset on another. This chapter collects such problems for allocation, address translation, page tables, the TLB and segmentation, in the order the chapters taught them. Page faults, replacement, working sets and frame allocation are practised in [Virtual memory practice](/virtual-memory-practice), which continues from Problem 50. Each problem states what is given, and the solution works it step by step and then names the trap. Try each one before opening the solution.

**Prerequisites:** the memory chapters from [Addresses, protection and contiguous allocation](/understanding-memory-in-computing-from-physical-to-virtual) to [Segmentation and swapping](/segmentation-and-swapping).

## Conventions used in every problem {#conventions}

- **Units.** 1 KiB is $2^{10}$ bytes, 1 MiB is $2^{20}$, 1 GiB is $2^{30}$, 1 TiB is $2^{40}$ and 1 PiB is $2^{50}$. Where a problem says MB or GB for memory sizes it means the same binary units, except for copy and transfer speeds, which are decimal.
- **Hex.** A number written with `0x` or followed by "hex" is hexadecimal, and each hex digit is exactly 4 bits: 6 is 0110 and B is 1011. Long hex values are grouped in fours, as in 2A40 1800 hex.
- **Division.** For an address $a$ and page size $P$, the page number is $p = \lfloor a/P \rfloor$, the offset is $d = a \bmod P$, and the physical address is $f \cdot P + d$ when page $p$ sits in frame $f$. When $P = 2^n$, the offset is simply the low $n$ bits. Translation never changes the offset.
- **Two different counts.** The number of entries in a page table comes from the page-number bits. The width of one entry comes from the frame-number bits plus the flag bits. Mixing the two is the most common error in sizing problems.

## Base, limit and contiguous allocation {#contiguous}

The machines are those of [Addresses, protection and contiguous allocation](/understanding-memory-in-computing-from-physical-to-virtual). On a base-and-limit machine, the legal physical addresses run from base to base + limit − 1. On a machine with a relocation register, a logical address $x$ must first satisfy $x < \text{limit}$, and then the physical address is $x + \text{relocation}$. Holes are listed in address order, and when two holes tie, the one at the lower address wins. Next fit is [first fit](/understanding-memory-in-computing-from-physical-to-virtual#fits) that starts at the hole it used last (with that hole's leftover part checked first) and wraps around at the end of the list.

**Problem 1 (binding time).** When is the final address fixed in each case? (a) A boot program is assembled for address 7C00 hex, because PC firmware always copies it there; to run anywhere else it must be reassembled. (b) While copying a program into memory, the loader adds the load address to every address listed in the file's relocation table, the list of places in the code that hold addresses; afterwards the program cannot move. (c) The file's addresses count from 0; the OS copies it to 36000 without changing a byte and puts 36000 in the relocation register. (d) A process is swapped out, comes back at a different place and keeps running correctly.

> [!SOLUTION] Show solution
>
> 1. Ask one question each time: who adds the final address, and when? If code is written or patched once, the binding happens at compile or load time. If hardware adds a base on every access, it happens at execution time.
> 2. (a) The assembler wrote 7C00 hex into the code before the program existed: **compile time**.
> 3. (b) The loader patched the addresses once, and the code now holds absolute addresses: **load time**.
> 4. (c) The loader changed nothing. The MMU adds 36000 on every access: **execution time**.
> 5. (d) Moving a process in the middle of its run works only if addresses are formed at each access: **execution time**.
>
> The trap is (c). Addresses counted from 0 sound like relocatable code and therefore load time, but no byte was patched; the relocation register does the work on every access.

**Problem 2 (base and limit from traps).** A process on a base-and-limit machine tries addresses one by one. Below its range, the address that traps is 21535; above it, the address that traps is 27680. Every address in between works. Find the base, the limit and the last legal address.

> [!SOLUTION] Show solution
>
> 1. Both trapping addresses lie outside the range. The base is the first address that works: $21535 + 1 = 21536$.
> 2. The last legal address is the one just below the upper trap: $27680 - 1 = 27679$.
> 3. The limit is the number of legal addresses, counting both ends:
>
>    $$
>    27679 - 21536 + 1 = 6144.
>    $$
>
> 4. Check: base + limit $= 21536 + 6144 = 27680$, the first address that fails the test address < base + limit.
>
> Taking 21535 as the base gives a limit of 6145, and both answers are wrong.

**Problem 3 (a kernel bug).** On the same machine P1 has base 21536 and limit 6144, P2 has base 27680 and limit 4096, and P3 has base 31776 and limit 10240. When switching from P1 to P2, a buggy kernel loads only the base register, so the limit keeps P1's value. Which addresses can P2 reach, and whose are they? What happens if the kernel loads only the limit instead?

> [!SOLUTION] Show solution
>
> 1. Base 27680 with limit 6144 allows 27680 to $27680 + 6144 - 1 = 33823$.
> 2. P2's own memory ends at $27680 + 4096 - 1 = 31775$. The addresses 31776 to 33823 are the first $33824 - 31776 = 2048$ bytes of P3, and P2 can read and write them without any trap.
> 3. In the reverse bug the base stays 21536 and the limit becomes 4096, so the legal range is 21536 to 25631, all inside P1. P2's first instruction fetch at 27680 is beyond $21536 + 4096 = 25632$ and traps at once.
>
> The first bug is silent and therefore the dangerous one. A larger limit gives P2 more than extra room of its own: whatever lies past P2's end belongs to someone else. This is why the kernel loads both registers on every switch, and why loading them is a privileged operation.

**Problem 4 (relocation register).** On a relocation-register machine, two observations are made: logical 2500 goes to physical 46500, and logical 8191 works while logical 8192 traps. Find the relocation value, the limit and the physical range of the process. After compaction, logical 100 goes to physical 30100. What are the registers now?

> [!SOLUTION] Show solution
>
> 1. Relocation $= 46500 - 2500 = 44000$.
> 2. The limit is compared with the logical address, and 8192 is the smallest logical address that traps, so the limit is 8192.
> 3. The process occupies $0 + 44000 = 44000$ to $8191 + 44000 = 52191$.
> 4. After compaction the relocation is $30100 - 100 = 30000$. The process has the same size, so the limit stays 8192, and it now occupies 30000 to 38191.
>
> The trap is to treat the limit as a physical boundary (52192) and change it when the process moves. On this machine the limit is a size checked before the addition, so only the relocation register changes.

**Problem 5 (internal or external).** Classify the waste in each case and give its size. (a) Fixed partitions: a 13 MB process in a 16 MB partition. (b) Variable partitions with holes of 9, 7 and 11 MB, and a 20 MB request that must wait. (c) Memory is handed out in 2048-byte blocks and a process asks for 9000 bytes. (d) A hole has 30724 bytes and the request is 30720; the OS hands over the whole hole because a 4-byte hole is not worth keeping on the list.

> [!SOLUTION] Show solution
>
> 1. One test decides: is the wasted space inside a block that belongs to a process? Then it is internal. If it is free but unusable, it is external.
> 2. (a) $16 - 13 = 3$ MB inside the partition: **internal, 3 MB**.
> 3. (b) $9 + 7 + 11 = 27$ MB free, but no hole holds 20: **external, 27 MB**.
> 4. (c) $9000 / 2048 = 4.39$, so 5 blocks of 2048, which is 10240 bytes: **internal, $10240 - 9000 = 1240$ bytes**.
> 5. (d) The 4 bytes now belong to the process: **internal, 4 bytes**.
>
> In (d) the leftover looks like a tiny hole, but the classification depends on who owns the waste; how it arose does not matter. In (c), 4 blocks give only 8192 bytes, so always round up.

**Problem 6 (fits in reverse).** Holes in address order are 16, $x$, 27 and 44 MB. A 19 MB request arrives. First fit places it in the hole of size $x$, best fit places it in 27 and worst fit in 44. For which whole numbers $x$ are all three statements true?

> [!SOLUTION] Show solution
>
> 1. **First fit.** The 16 MB hole is too small, so first fit takes $x$ only if $x \ge 19$.
> 2. **Best fit.** If $19 \le x \le 27$, the hole $x$ would be the smallest that fits (at $x = 27$ the tie goes to the lower address, which is $x$). So best fit picks 27 only if $x < 19$ or $x \ge 28$.
> 3. **Worst fit.** The 44 MB hole must be the largest, and at $x = 44$ the tie again goes to $x$. So $x \le 43$.
> 4. Together: $28 \le x \le 43$, which is 16 values.
>
> Both ends are decided by the tie rule. Best fit alone would also allow $x < 19$; only first fit excludes it.

**Problem 7 (four fits, one failure).** Holes in address order are 20, 32, 24 and 11 MB. Requests of 5, 24, 10 and 17 MB arrive in that order. Run first, next, best and worst fit. Exactly one of them fails. Which, and why?

> [!SOLUTION] Show solution
>
> Each cell shows the hole chosen and what is left of it.
>
> | Request | First fit | Next fit | Best fit | Worst fit |
> |:--|:--|:--|:--|:--|
> | 5 | 20, left 15 | 20, left 15 | 11, left 6 | 32, left 27 |
> | 24 | 32, left 8 | 32, left 8 | 24, left 0 | 27, left 3 |
> | 10 | 15, left 5 | 24, left 14 | 20, left 10 | 24, left 14 |
> | 17 | 24, left 7 | fails | 32, left 15 | 20, left 3 |
>
> 1. First fit and next fit agree for two requests. For the 10 MB request, first fit goes back to the 15 MB remainder at the start, while next fit starts from the hole it used last (8 MB left), moves on and cuts the 24 MB hole.
> 2. For 17 MB, next fit has holes of 15, 8, 14 and 11 and fails, although it has $15 + 8 + 14 + 11 = 48$ MB free, more than the 31 MB of first fit.
> 3. Best fit and worst fit both place all four.
>
> Next fit behaves differently from first fit, and here it spent the only hole that could hold 17 MB.

**Problem 8 (the cheapest compaction).** Memory is measured in MB. The OS occupies 0 to 16, P1 16 to 28, then a 12 MB hole, P2 40 to 52, a 16 MB hole, P3 68 to 76, an 8 MB hole, P4 84 to 132 (48 MB) and a 20 MB hole from 132 to 152. (a) How many MB must be copied, at the least, to merge all free memory into one hole? (b) How many to make room for a 30 MB process? (c) At a copy speed of 16.7 GB/s, how long does (a) take?

![Two memory bars from 0 to 152 MB. Before: OS 0 to 16, P1 16 to 28, hole 28 to 40, P2 40 to 52, hole 52 to 68, P3 68 to 76, hole 76 to 84, P4 84 to 132, hole 132 to 152, so 56 MB is free in four holes. After copying only P2 and P3 (20 MB) into the top hole: OS, P1, one 56 MB hole from 28 to 84, P4, then P2 at 132 to 144 and P3 at 144 to 152.](figures/compaction.svg)

*Figure 1. Moving the two small processes into the top hole makes one hole in the middle of memory.*

> [!SOLUTION] Show solution
>
> 1. Free memory is $12 + 16 + 8 + 20 = 56$ MB in four holes.
> 2. Sliding everything down towards the OS moves P2, P3 and P4: $12 + 8 + 48 = 68$ MB.
> 3. Leave the two large blocks, P1 and P4, where they are and move the small ones. P2 and P3 total $12 + 8 = 20$ MB, exactly the size of the top hole. After the move one hole runs from 28 to 84, as Figure 1 shows: **20 MB for (a)**.
> 4. For (b), the 16 MB hole, P3 and the 8 MB hole are adjacent and total $16 + 8 + 8 = 32$ MB. Moving only P3 into the 12 or 20 MB hole frees 52 to 84: **8 MB**.
> 5. For (c):
>
>    $$
>    \frac{20 \times 2^{20} \text{ bytes}}{16.7 \times 10^{9} \text{ bytes/s}} \approx 1.26 \text{ ms},
>    $$
>
>    against about 4.3 ms for the 68 MB slide.
>
> The cost is the size of what moves, so move small blocks, and the single hole need not be at either end. To fit one process, only one hole large enough is needed.

**Problem 9 (the [50-percent rule](/understanding-memory-in-computing-from-physical-to-virtual#fifty-percent-rule) backwards).** A first-fit system has 1800 MB of user memory. In the steady state there are on average 40 holes, holding 200 MB in total. (a) About how many processes are in memory? (b) How large are the average process and the average hole? (c) What fraction of memory is in holes, and why is it not the one third the rule is often quoted with?

> [!SOLUTION] Show solution
>
> 1. The 50-percent rule says that with $N$ allocated blocks there are about $N/2$ holes, so $N \approx 2 \times 40 = 80$ processes.
> 2. Processes hold $1800 - 200 = 1600$ MB, so the average process is $1600/80 = 20$ MB. The average hole is $200/40 = 5$ MB.
> 3. The fraction in holes is $200/1800 = 1/9$. The one-third figure assumes the average hole is as large as the average process; then the holes would hold $40 \times 20 = 800$ MB.
> 4. Check: $80 \times 20 + 40 \times 5 = 1800$.
>
> Applying the rule the wrong way round, $0.5 \times 40 = 20$ processes, is the common error.

**Problem 10 (blocks of fixed sizes).** Memory blocks of 100, 500, 200, 300 and 600 KB lie in address order. Requests of 212, 417, 112 and 426 KB arrive in that order, and the leftover part of a block stays available. Where does each request go under first, best and worst fit, and what is left?

> [!SOLUTION] Show solution
>
> | Request | First fit | Best fit | Worst fit |
> |:--|:--|:--|:--|
> | 212 | 500, left 288 | 300, left 88 | 600, left 388 |
> | 417 | 600, left 183 | 500, left 83 | 500, left 83 |
> | 112 | 288, left 176 | 200, left 88 | 388, left 276 |
> | 426 | waits | 600, left 174 | waits |
>
> 1. First fit ends with free pieces 100, 176, 200, 300 and 183 KB and cannot place 426.
> 2. Best fit places all four and ends with 100, 83, 88, 88 and 174 KB.
> 3. Worst fit ends with 100, 83, 200, 300 and 276 KB and cannot place 426.
>
> If each block could hold only one process (fixed partitions), first fit would put 112 into the 200 KB block, and first and worst fit would still leave 426 waiting. Neither strategy wins on every input; here best fit does.

<Quiz id="q1" />

> [!PROSES] Practice in Proses
> - [The four fits side by side](proses:topic/mem-fits-compare) runs all four fits on one request script.
> - [Allocation: best fit leaves slivers](proses:setup/memory/10) shows the small holes best fit leaves behind.
> - [The price of compaction](proses:exercise/mm-x-compact-moved) asks how much must be moved.

## Splitting and translating addresses {#translation}

These problems practise the split of [Paging and the TLB](/paging-and-the-tlb#address-split): the page number selects the entry, the entry gives the frame, and the offset is copied unchanged.

**Problem 11 (find the page size).** The page size $P$ is a power of two between 256 and 4096 bytes. Two translations are observed: logical 1500 goes to physical 3548, and logical 2100 goes to physical 6196. The page table maps pages 0 to 7 to frames 1, 3, 0, 8, 2, 4, 6 and 11. Find $P$.

> [!SOLUTION] Show solution
>
> 1. Since the offset is unchanged, physical − logical $= (f - p) \cdot P$ is a multiple of $P$. Here $3548 - 1500 = 2048$, so $P$ is 256, 512, 1024 or 2048.
> 2. Test logical 1500 against the table:
>
>    | $P$ | Page, offset | Frame | Physical |
>    |:--|:--|:--|:--|
>    | 256 | 5, 220 | 4 | 1244 |
>    | 512 | 2, 476 | 0 | 476 |
>    | 1024 | 1, 476 | 3 | 3548 |
>    | 2048 | 0, 1500 | 1 | 3548 |
>
> 3. Two candidates remain. Test logical 2100: with $P = 1024$ it is page 2, offset 52, frame 0, physical 52. With $P = 2048$ it is page 1, offset 52, frame 3, physical $3 \times 2048 + 52 = 6196$.
> 4. $P = 2048$ bytes.
>
> Stopping after the first translation leaves two answers. The difference rule only narrows the candidates, since every smaller power of two also divides 2048; the table decides.

<ProsesReplay topic="mem-paging" input="verify/proses/page-size.json" label="Replay both translations in Proses" />

**Problem 12 (a decimal page size).** An exam paper sets the page size to 1000 bytes, with page 5 in frame 12 and page 6 in frame 3. (a) Translate logical 6100. (b) A student takes the low 10 bits of 6100 as the offset. What does he get? (c) Why does no real MMU use 1000-byte pages?

> [!SOLUTION] Show solution
>
> 1. (a) $6100 = 6 \times 1000 + 100$: page 6, offset 100, frame 3, physical $3 \times 1000 + 100 = 3100$.
> 2. (b) Cutting the low 10 bits divides by 1024: $6100 = 5 \times 1024 + 980$. The student gets page 5, offset 980, frame 12 and physical $12 \times 1024 + 980 = 13268$, which is wrong from the page number on.
> 3. (c) With $P = 2^n$ the split is wiring: the low $n$ wires are the offset. A 1000-byte page needs a division on every memory access.
>
> The page size of 1000 is close to 1024, but 6100 lies between 6000 and 6144, so the two methods disagree. With a decimal page size, divide.

**Problem 13 (an offset that splits a hex digit).** Logical addresses have 16 bits and pages are 512 bytes. Translate 6B5E hex, given that page 06 hex is in frame 2F hex, page 35 hex in frame 1C hex and page 6B hex in frame 0A hex.

> [!SOLUTION] Show solution
>
> 1. $512 = 2^9$, so the offset is 9 bits, which is not a whole number of hex digits. Write the bits: 6B5E hex is 0110 1011 0101 1110.
> 2. The top 7 bits, 0110101, are the page: 35 hex, or 53. The low 9 bits, 1 0101 1110, are the offset: 15E hex, or 350.
> 3. Page 35 hex is in frame 1C hex, which is 28. The physical address is the 7 frame bits followed by the same 9 offset bits:
>
>    $$
>    28 \times 512 + 350 = 14686,
>    $$
>
>    which is 395E hex.
>
> Two entries in the table are traps. Taking the last two hex digits as the offset suggests page 6B hex and the wrong answer 0A5E hex. Gluing the frame and offset digits gives 1C15E hex, also wrong, because the frame number is shifted left by 9 bits, which is no whole number of hex digits.

**Problem 14 (virtual to physical).** Virtual memory is 16 GiB, physical memory 4 GiB and pages 4 KiB. How many bits do the page number, the offset and the frame number have? Map virtual address 0x3FF800 if the page that contains it sits in the frame that starts at physical address 0xFF000.

> [!SOLUTION] Show solution
>
> 1. 4 KiB is $2^{12}$, so the offset has 12 bits. 16 GiB is $2^{34}$ bytes, so virtual addresses have 34 bits, leaving 22 bits of page number. Physical addresses have 32 bits, leaving 20 bits of frame number.
> 2. 0x3FF800 splits into page 0x3FF (1023) and offset 0x800.
> 3. A frame that starts at 0xFF000 is frame 0xFF (255). The physical address is $\text{0xFF000} + \text{0x800} = \text{0xFF800}$.

**Problem 15 (a table bigger than memory).** Physical memory is 2 MiB, virtual addresses have 32 bits and pages are 1 KiB. How large is the page table? Translate 1A2B 3C4D hex if its page is in frame 200.

> [!SOLUTION] Show solution
>
> 1. The offset has 10 bits, so there are $2^{22} = 4194304$ entries.
> 2. Physical addresses have 21 bits, so a frame number has $21 - 10 = 11$ bits. With a valid bit and a few protection bits an entry fits in 2 bytes, giving $2^{22} \times 2 = 8$ MiB; with the usual 4-byte entries it is 16 MiB. Either way the flat table is larger than the 2 MiB of physical memory, which is why such machines use multi-level tables.
> 3. The page is 1A2B 3C4D hex shifted right by 10 bits, 68ACF hex (428751), and the offset is the low 10 bits, 4D hex (77).
> 4. The physical address is $200 \times 1024 + 77 = 204877$, or 3204D hex.

**Problem 16 (a page-table length register).** Pages are 1 KiB and the [page-table length register](/paging-and-the-tlb#valid-invalid) (PTLR) holds 5. Page 0 is in frame 3, page 1 is invalid, page 2 is in frame 5, page 3 is in frame 2 and page 4 is invalid. Translate 0x0004, 0x1F00, 0x2004 and 0x0A00.

> [!SOLUTION] Show solution
>
> 1. 0x0004 is page 0, offset 4: $3 \times 1024 + 4 = 3076$, or 0xC04.
> 2. 0x1F00 is 7936, page 7. Since $7 \ge 5$, the PTLR check fails and the hardware raises an addressing-error trap before reading any entry.
> 3. 0x2004 is page 8, which also fails the PTLR check.
> 4. 0x0A00 is 2560, page 2, offset 512: $5 \times 1024 + 512 = 5632$, or 0x1600.
>
> A PTLR violation is an addressing error. A page fault is the different trap raised when an entry inside the table is marked invalid.

**Problem 17 (a valid entry beyond the PTLR).** Pages are 512 bytes and the PTLR holds 3. Page 0 is in frame 4, page 1 in frame 1, page 2 is invalid and page 3 is in frame 7. Translate 0x0100, 0x05FF, 0x0A00 and 0x0700.

> [!SOLUTION] Show solution
>
> 1. 0x0100 is page 0, offset 256: $4 \times 512 + 256 = 2304$, or 0x900.
> 2. 0x05FF is 1535, page 2, offset 511. The entry is invalid, so the access traps to the OS, which either loads the page or reports an invalid access.
> 3. 0x0A00 is 2560, page 5, beyond the PTLR: addressing error.
> 4. 0x0700 is 1792, page 3, offset 256. Since $3 \ge 3$, the PTLR check fails, even though entry 3 holds frame 7. The hardware never reads that entry.

## Sizing page tables and entries {#table-sizing}

Each sizing problem has two separate counts, the number of entries and the size of one entry. The [flags that an entry carries](/paging-and-the-tlb#protection-bits) are summarised here, because several problems count them.

- **V, valid.** The OS sets it when the page is in a frame and clears it when the page leaves; an access with V = 0 traps.
- **R, W, X.** Read, write and execute rights, set by the OS per page and checked by the hardware on every access.
- **D, dirty.** The hardware sets it on any write; the OS clears it after writing the page to disk.
- **Ref, referenced.** The hardware sets it on any access; the OS clears it from time to time to see which pages were used since.
- **U, user.** Set when user-mode code may touch the page; with U = 0 the page belongs to the kernel.

**Problem 18 (more RAM than addresses).** Logical addresses have 32 bits, pages are 2 KiB and the machine has 32 GiB of RAM. (a) How many bits do the page number and the frame number have? (b) How much RAM can one process hold at once? (c) How many processes are needed, at the least, to fill the RAM?

> [!SOLUTION] Show solution
>
> 1. The offset is 11 bits on both sides. The page number has $32 - 11 = 21$ bits, so there are $2^{21} = 2097152$ pages.
> 2. 32 GiB is $2^{35}$ bytes, so physical addresses have 35 bits and the frame number has $35 - 11 = 24$ bits, for 16777216 frames. An entry is chosen by a 21-bit page number and holds a 24-bit frame number; nothing is wrong with that.
> 3. One process has $2^{21}$ entries, so it can hold at most $2^{21} \times 2^{11} = 2^{32}$ bytes, 4 GiB.
> 4. Filling 32 GiB takes at least $32/4 = 8$ processes, ignoring the kernel's own memory.
>
> Physical addresses can be longer than logical ones. An entry can name any frame, but one process has only $2^{21}$ entries, so a large RAM pays off only when different processes use different frames.

**Problem 19 (the bytes in one entry).** Logical addresses have 34 bits, pages are 8 KiB and the RAM is 2 GiB. Each entry holds a frame number, a valid bit and the three bits R, W and X. (a) What is the smallest entry in whole bytes? (b) How large is one process's flat page table? (c) How large if the hardware rounds each entry to 4 bytes?

> [!SOLUTION] Show solution
>
> 1. 8 KiB is $2^{13}$, so the offset has 13 bits and the table has $2^{34-13} = 2^{21}$ entries.
> 2. The frame number comes from the RAM: $2^{31}$ bytes gives $31 - 13 = 18$ bits. An entry needs $18 + 1 + 3 = 22$ bits, which is **3 bytes**.
> 3. The table takes $2^{21} \times 3$ bytes $= 6$ MiB, and with 4-byte entries $2^{21} \times 4 = 8$ MiB.
> 4. The page-table base register (PTBR) holds the table's start, and entry $p$ is at PTBR $+ 3p$. The page number is the index, so it is never stored in the entry. With 4-byte entries, $4p$ is a shift by 2 bits, while $3p = 2p + p$ costs an extra addition on every lookup, which is why real hardware rounds entries up.
>
> Storing the page number in the entry gives $21 + 18 + 4 = 43$ bits, 6 bytes and a 12 MiB table. Taking the frame bits from the 34-bit logical address is the other common mistake.

**Problem 20 (the RAM an entry can reach).** Pages are 8 KiB and page-table entries are 32 bits. Each entry spends 7 bits on V, R, W, X, D, Ref and U, and the rest is the frame number. How much RAM can this machine use?

> [!SOLUTION] Show solution
>
> 1. The frame number has $32 - 7 = 25$ bits, so entries can name $2^{25}$ frames.
> 2. Each frame is $2^{13}$ bytes, so the reach is $2^{25} \times 2^{13} = 2^{38}$ bytes, **256 GiB**. The physical address is the 25 frame bits followed by the 13 offset bits; flags never enter the address.
>
> Using all 32 bits as the frame number gives 32 TiB, and reading the entry as a byte address gives 4 GiB. Each flag bit taken from the frame number halves the reach.

The entry of x86-64 is 8 bytes. Bits 0 to 11 hold flags: bit 0 is P (present, the valid bit), bit 1 is R/W (write allowed), bit 2 is U/S (user allowed), bit 5 is A (accessed, the referenced bit) and bit 6 is D (dirty). Bits 12 to 51 hold a 40-bit frame number, which with the 12-bit offset allows 52-bit physical addresses, 4 PiB. Bit 63 is XD (execute disable, the NX bit), and bits 52 to 62 are left for the OS and other features. A CPU that implements only 46 physical address bits reaches 64 TiB and uses 34 bits of the frame field. Three limits apply, the entry format, the CPU and the installed RAM, and the smallest one wins.

**Problem 21 (flat tables for 48-bit addresses).** A machine has 48-bit virtual and 36-bit physical addresses, 8 KiB pages and 8-byte entries. How many pages and frames are there, and how large is a flat page table?

> [!SOLUTION] Show solution
>
> 1. The offset is 13 bits. There are $2^{48-13} = 2^{35} = 34359738368$ virtual pages and $2^{36-13} = 2^{23} = 8388608$ frames.
> 2. A flat table has one entry per virtual page: $2^{35} \times 8 = 2^{38}$ bytes, **256 GiB**, four times the whole 64 GiB physical memory. Flat tables are impossible here; the multi-level problems below show what replaces them.

**Problem 22 (an entry rounded to a power of two).** Virtual addresses have 48 bits, pages are 2 KiB and each entry needs 2 protection bits besides the valid bit and the frame number. Round one entry up to a power-of-two number of bytes and give the size of the whole table. As stated, the problem cannot be solved: the frame-number width depends on the physical address size. Solve it for 36-bit physical addresses.

> [!SOLUTION] Show solution
>
> 1. The offset is 11 bits, so the table has $2^{48-11} = 2^{37}$ entries.
> 2. The frame number has $36 - 11 = 25$ bits, and the entry needs $25 + 1 + 2 = 28$ bits, which rounds to 4 bytes.
> 3. The table takes $2^{37} \times 4 = 2^{39}$ bytes, **512 GiB**.
>
> With 48-bit physical addresses the entry would need $37 + 3 = 40$ bits, round to 8 bytes and double the table to 1 TiB, which shows why the physical size must be given.

**Problem 23 (how much of a large allocation fits).** A machine has 40-bit virtual and 28-bit physical addresses and 2 KiB pages, and a process has $2^{20}$ pages allocated. (a) How many virtual pages and frames are there? (b) What fraction of the virtual address space is allocated? (c) At most what fraction of the allocated pages can be resident at once?

> [!SOLUTION] Show solution
>
> 1. The offset has 11 bits, so there are $2^{29}$ virtual pages and $2^{28-11} = 2^{17} = 131072$ frames, 256 MiB of RAM.
> 2. $2^{20}$ pages of 2 KiB are 2 GiB, which is $2^{20}/2^{29} = 1/512$ of the address space, about 0.195%.
> 3. At most $2^{17}/2^{20} = 12.5\%$ of the allocated pages can be in frames at once, less once the kernel takes its share; the rest must wait on backing store.

**Problem 24 (savings from a shared library).** Processes A and B share a library of 10 pages of 8 KiB on a machine with 1 GiB of RAM. How much memory does sharing save compared with two private copies?

> [!SOLUTION] Show solution
>
> 1. One copy of $10 \times 8 = 80$ KiB is saved.
> 2. That is half of the 160 KiB two copies would take, and $80 \text{ KiB} / 1 \text{ GiB} \approx 0.0076\%$ of RAM. Sharing matters when hundreds of processes map the same large libraries, as with the C library on a desktop.

<Quiz id="q2" />

## Multi-level page tables {#multi-level}

When every table must fit in one page, each level indexes $\log_2(\text{page size}/\text{entry size})$ bits. Divide the page-number bits by that number and round up; the leftover bits go to the top level. The tables themselves are described in [Page-table structures and sharing](/page-table-structures-and-sharing#two-level-paging).

**Problem 25 (counting levels).** Virtual addresses have 44 bits, pages are 8 KiB and entries 8 bytes, and every table at every level must fit in one page. How many levels are needed, and how many bits does each index get?

> [!SOLUTION] Show solution
>
> 1. The offset is 13 bits, so the page number has $44 - 13 = 31$ bits.
> 2. A page holds $8192/8 = 1024 = 2^{10}$ entries, so each index has 10 bits.
> 3. $31/10 = 3.1$. With 3 levels the top index would need 11 bits, a table of $2^{11} \times 8$ bytes $= 16$ KiB, two pages, which breaks the rule.
> 4. So 4 levels with indices of **1, 10, 10 and 10 bits**, then the 13-bit offset. The top table has just 2 entries, 16 bytes.

**Problem 26 (levels with 16 KiB pages).** A 64-bit CPU uses 48-bit virtual addresses, 16 KiB pages and 8-byte entries, with each table in one page. How many levels are needed, and how many memory accesses does a TLB miss cost?

> [!SOLUTION] Show solution
>
> 1. 16 KiB is $2^{14}$, so the offset has 14 bits and the page number $48 - 14 = 34$ bits.
> 2. A page holds $16384/8 = 2048 = 2^{11}$ entries, so 11 bits per level. $34/11 = 3.09$, and three levels cover only 33 bits.
> 3. So 4 levels, split 1, 11, 11 and 11 bits; the top table has 2 entries. A TLB miss reads 4 entries and then the data, 5 accesses.
> 4. With 47-bit addresses the page number would have 33 bits, exactly 3 levels and 4 accesses per miss; ARMv8 offers both layouts with its 16 KiB granule.

**Problem 27 (a three-level split, repaired).** A three-level system has a 64 GiB virtual space, 8 GiB of physical memory and 4 KiB pages, and each table fits in one page. Split the virtual address F123 4500 hex. The entry size is not given, so the problem as stated has no single answer; use 4-byte entries, which fit the 21-bit frame number and 11 flag bits.

> [!SOLUTION] Show solution
>
> 1. Virtual addresses have 36 bits and the offset 12, so the page number has 24 bits. The frame number has $33 - 12 = 21$ bits.
> 2. A page holds $4096/4 = 1024$ entries, 10 bits per level. Three levels split 24 bits as 4, 10 and 10, with the leftover at the top.
> 3. The page number of F123 4500 hex is F1234 hex and the offset is 500 hex. Splitting F1234 hex gives top index 0, middle index 964 and low index 564.
> 4. With 8-byte entries each level would index 9 bits and the split would be 6, 9 and 9, giving 3, 393 and 52.

**Problem 28 (which indices change).** x86-64 splits a 48-bit address into four 9-bit indices for the [PML4, PDPT, PD and PT tables](/page-table-structures-and-sharing#x86-64-levels) and a 12-bit offset. A pointer holds 7F01 BFFF F800 hex. Which indices change if the pointer grows by 700 hex, by 800 hex, by 2 MiB or by 1 GiB?

![A table with columns PML4, PDPT, PD, PT and offset. Start: 254, 6, 511, 511, 800. Plus 700 hex: 254, 6, 511, 511, F00, only the offset changed. Plus 800 hex: 254, 7, 0, 0, 000, with PDPT, PD, PT and offset changed. Plus 2 MiB: 254, 7, 0, 511, 800, with PDPT and PD changed. Plus 1 GiB: 254, 7, 511, 511, 800, with only PDPT changed.](figures/x86-carry.svg)

*Figure 2. A 2 KiB step changes three indices, while a 1 GiB step changes one.*

> [!SOLUTION] Show solution
>
> 1. Cutting the 48 bits into 9, 9, 9, 9 and 12 gives PML4 254, PDPT 6, PD 511, PT 511 and offset 800 hex. 511 is nine 1 bits, so adding 1 to it gives 0 and a carry, as 999 + 1 does in decimal.
> 2. Adding 700 hex gives offset F00 hex, still below 1000 hex: only the offset changes.
> 3. Adding 800 hex gives offset 1000 hex, so the offset becomes 0 and a carry enters PT. PT and PD are both 511, so the carry runs on and PDPT goes from 6 to 7: three indices change.
> 4. 2 MiB is $2^{21}$, the lowest bit of PD. PD goes from 511 to 0 and PDPT to 7; PT and the offset stay.
> 5. 1 GiB is $2^{30}$, the lowest bit of PDPT, which goes to 7 and nothing else changes.
>
> The jump fixes which index receives the +1, and the indices at 511 decide how far the carry runs. The small step also lands in a new GiB, so the walk may need a PD page and a PT page that did not exist before.

**Problem 29 (tables for a sparse process).** On x86-64 with 4 KiB pages a process uses three regions: 3 MiB of code from 0x400000, 2 MiB of heap from 0x3FF00000 and the last 1 MiB just below 0x800000000000, the top of user space. How many page-table pages does each level need, and how many KiB in total?

> [!SOLUTION] Show solution
>
> 1. A PT page maps 512 pages, 2 MiB; a PD page maps 1 GiB; a PDPT page maps 512 GiB.
> 2. Code runs from 4 MiB to just under 7 MiB, which is 2 MiB slots 2 and 3: two PT pages, both in the first GiB.
> 3. The heap runs from 1023 MiB to 1025 MiB and crosses the 1 GiB line. It needs PT slot 511 of the first GiB and PT slot 0 of the second GiB, and the second GiB needs its own PD page. Both GiBs are under PML4 entry 0, so they share one PDPT page.
> 4. Just below $2^{47}$, bits 47 to 39 are 0 followed by eight 1 bits, PML4 index 255. The stack needs its own PDPT, PD and PT pages.
> 5. Totals: PML4 1, PDPT 2, PD 3 and PT 5, so 11 pages, 44 KiB, to map 1536 data pages.
>
> Counting by size suggests that the 2 MiB heap needs one PT page and no new PD. The tables needed depend on where a region sits as well as on its size.

**Problem 30 (hierarchical against inverted).** On x86-64 with 4 KiB pages, 8-byte entries and 32 GiB of RAM, every process uses three regions: 6 MiB of code and data from 0x400000 (4 MiB), 40 MiB of heap from 0x40000000 (1 GiB), and 1 MiB of stack ending at 7FFF FFFF F000 hex. (a) How much memory do the hierarchical tables of 200 such processes take? (b) How large is an inverted table with 8-byte entries? (c) From how many processes on is the inverted table smaller?

> [!SOLUTION] Show solution
>
> 1. Code covers 4 to 10 MiB, the 2 MiB blocks 2, 3 and 4: 3 PT pages. The heap starts on a 2 MiB boundary: $40/2 = 20$ PT pages. The stack lies inside the last 2 MiB block: 1 PT page.
> 2. The regions lie in three different GiBs (0, 1 and the top one): 3 PD pages. Code and heap share the first 512 GiB and the stack is in the last: 2 PDPT pages, plus 1 PML4.
> 3. One process needs $24 + 3 + 2 + 1 = 30$ pages, 120 KiB; 200 processes need 24000 KiB, about 23.4 MiB.
> 4. The inverted table has one entry per frame: $32 \text{ GiB}/4 \text{ KiB} = 8388608$ entries, 64 MiB, for any number of processes.
> 5. Break-even: $65536/120 \approx 546.1$, so from **547 processes** on the inverted table is smaller.
>
> Inverted tables are much smaller than flat tables, which would need 512 GiB per process here, but a hierarchical table holds only the regions in use. A hash anchor table and shared libraries shift the break-even point, so count before answering.

<Quiz id="q3" />

> [!DEEPER] Going deeper: a real three-level walk
>
> xv6 on RISC-V uses three levels of page-sized tables, and [walk()](xv6:kernel/vm.c#walk) descends them one level per loop turn. With its `alloc` flag set it allocates and clears a missing table page on the way down, so only the tables a mapped region needs exist, as in the two problems above.

> [!PROSES] Practice in Proses
> - [How much memory the tables take](proses:topic/mem-table-size) compares layouts for sparse, dense and scattered processes.
> - [An Sv39 address](proses:exercise/mm-x-split-sv39) splits an address into its three indices.
> - [Walk a two-level table](proses:exercise/mm-x-walk-16) follows an address through the tables to the frame.

## TLB and effective access time {#emat}

These problems use the effective access time (EAT) of [Paging and the TLB](/paging-and-the-tlb#emat). Multiply each case's fraction by its time and add; the fractions must sum to 1. With an $n$-level table a TLB miss costs $n$ entry reads and then the data, $n + 1$ memory accesses. A TLB searched first costs its lookup time on every access. For every percentage, ask whether it is a share of all accesses or only of the misses.

**Problem 31 (a four-level walk).** A memory access takes 70 ns, a TLB lookup 2 ns, the hit ratio is 98% and the page table has 4 levels. What is the EAT, and how much slower is it than memory without paging?

> [!SOLUTION] Show solution
>
> 1. A hit costs $2 + 70 = 72$ ns. A miss costs $2 + 4 \times 70 + 70 = 352$ ns.
> 2. Weighting:
>
>    $$
>    \begin{aligned}
>    0.98 \times 72 &= 70.56,\\
>    0.02 \times 352 &= 7.04,\\
>    \text{EAT} &= 77.6 \text{ ns}.
>    \end{aligned}
>    $$
>
> 3. $77.6/70 = 1.109$, about 11% slower. The misses are 2% of the accesses but 9% of the time, because one miss costs about five ordinary accesses.
>
> Charging a miss two accesses, the one-level formula, gives 73.4 ns. Each level adds one access to a miss.

<ProsesReplay topic="mem-eat" input="verify/proses/eat-four-level.json" label="Replay this EAT in Proses" />

The replay switches the page-walk cache off, so every miss costs the full walk, as here.

**Problem 32 (solve for the memory time).** A machine with two-level paging has a 6 ns TLB and a 90% hit ratio, and its measured EAT is 120 ns. What is the memory access time $m$?

> [!SOLUTION] Show solution
>
> 1. A hit costs $6 + m$; a miss costs $6 + 2m + m = 6 + 3m$.
> 2. $\text{EAT} = 0.9(6 + m) + 0.1(6 + 3m) = 6 + 1.2m$.
> 3. $6 + 1.2m = 120$ gives $m = 114/1.2 = 95$ ns.
> 4. Check: hit 101, miss 291, and $0.9 \times 101 + 0.1 \times 291 = 90.9 + 29.1 = 120$.
>
> Using two accesses per miss out of habit gives $6 + 1.1m = 120$ and $m \approx 103.6$ ns, which looks just as plausible. Always substitute the answer back.

**Problem 33 (serial or parallel lookup).** A one-level table, $m = 120$ ns, a 20 ns TLB and a 75% hit ratio. Design S searches the TLB first and reads the page table only on a miss. Design P starts the page-table read together with the TLB search and abandons it on a hit. Find both EATs. What does P save, and where?

> [!SOLUTION] Show solution
>
> 1. S: a hit is $20 + 120 = 140$ ns and a miss $20 + 120 + 120 = 260$ ns. $\text{EAT} = 0.75 \times 140 + 0.25 \times 260 = 105 + 65 = 170$ ns.
> 2. P: a hit is still 140 ns, because the data read must wait for the frame number from the TLB. On a miss the table read started at time 0, so the TLB's 20 ns is hidden: $120 + 120 = 240$ ns. $\text{EAT} = 105 + 0.25 \times 240 = 165$ ns.
> 3. P saves $0.25 \times 20 = 5$ ns, only on misses. At a 99% hit ratio the saving is 0.2 ns.
>
> Assuming P saves 20 ns on every access gives 150 ns.

**Problem 34 (a two-level TLB).** The L1 TLB takes 1 ns and hits on 90% of all accesses. The L2 TLB takes 6 ns, is searched only after an L1 miss, and finds 80% of those. When both miss, the hardware walks a 4-level table. With $m = 90$ ns, what is the EAT?

![A probability tree. An access hits L1 with probability 0.9, costing 91 ns and contributing 81.9 ns. With probability 0.1 it misses L1; L2 then hits with a fraction 0.1 × 0.8 = 0.08 of all accesses, costing 97 ns and contributing 7.76 ns, and both miss with 0.1 × 0.2 = 0.02, costing 457 ns and contributing 9.14 ns. EAT = 81.9 + 7.76 + 9.14 = 98.8 ns.](figures/tlb-tree.svg)

*Figure 3. The 80% applies only to the branch that missed L1, so the leaf fractions are products along each path.*

> [!SOLUTION] Show solution
>
> 1. Fractions (Figure 3): L1 hit 0.9; L2 hit $0.1 \times 0.8 = 0.08$; both miss $0.1 \times 0.2 = 0.02$. They sum to 1.
> 2. Times: $1 + 90 = 91$; $1 + 6 + 90 = 97$; $1 + 6 + 4 \times 90 + 90 = 457$ ns.
> 3. Weighting:
>
>    $$
>    \begin{aligned}
>    \text{EAT} &= 81.9 + 7.76 + 9.14\\
>    &= 98.8 \text{ ns}.
>    \end{aligned}
>    $$
>
> 4. Without the L2 TLB: $0.9 \times 91 + 0.1 \times (1 + 450) = 127$ ns, so L2 saves 28.2 ns per access.
>
> Using 0.9 and 0.8 directly makes the fractions sum to 1.7, which is impossible. And an L2 hit has already paid the L1 lookup.

**Problem 35 (flush or ASID).** A TLB with 4 entries uses LRU replacement and starts empty. Processes A and B alternate: A uses pages 1, 2, 1; B uses 1, 3; A uses 2, 1; B uses 3, 1. In case (a) the OS flushes the TLB at every context switch. In case (b) every entry carries an [address-space identifier](/paging-and-the-tlb#asid) (ASID) and nothing is flushed. How many of the 9 uses hit?

> [!SOLUTION] Show solution
>
> 1. (a) Every turn starts with an empty TLB. Only A's second use of page 1 hits: **1 hit**.
> 2. (b) A1 and A2 miss, A1 hits. B1 misses: page 1 is in the TLB, but its tag is A. B3 misses and the TLB is full with A1, A2, B1 and B3. The remaining four uses, A2, A1, B3 and B1, all hit: **5 hits**.
>
> Without a flush and without ASIDs, B's page 1 would "hit" A's entry, giving 6 hits and handing B the frame of A. Flushing is correct but slow, because it also discards entries A will need again.

**Problem 36 (the measured cost of a walk).** On one desktop, a load from RAM takes about 128 ns, and measurements show that a page walk adds only about 8 ns to the load that needs it. A program misses both TLB levels on 2% of its loads, and the table has 4 levels. (a) What extra time per load does the textbook model predict? (b) What does the measured walk give? (c) Why the difference?

> [!SOLUTION] Show solution
>
> 1. (a) Each level costs a memory access: $4 \times 128 = 512$ ns per walk, and $0.02 \times 512 = 10.24$ ns per load.
> 2. (b) $0.02 \times 8 = 0.16$ ns per load, 64 times less.
> 3. (c) The CPU keeps recent upper-level entries (PML4, PDPT and PD) in small paging-structure caches, so a walk usually reads only the last entry. Page-table entries are also ordinary memory and sit in the L1, L2 and L3 data caches: 16384 pages need $16384 \times 8$ bytes $= 128$ KiB of entries, far less than a 2 MiB L2 cache.
>
> The $n + 1$ model assumes every entry comes from RAM and is the worst case. For a real machine use the measured miss cost; a program whose page-table entries do not stay in the caches will see much slower walks.

**Problem 37 (an ambiguous lookup time).** The TLB hit ratio is 90%, the TLB lookup takes 10 ns and a memory access 100 ns, and "the page-table lookup time is 50 ns". As written, the 50 ns could be extra to or part of the 100 ns. Take it as the cost of the single page-table read on a miss. What is the EAT?

> [!SOLUTION] Show solution
>
> 1. Every access pays the TLB and the data access: $10 + 100 = 110$ ns.
> 2. A miss adds the table read: $0.1 \times 50 = 5$ ns.
> 3. $\text{EAT} = 115$ ns. If the table read instead costs an ordinary memory access, the EAT is $10 + 100 + 0.1 \times 100 = 120$ ns.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [Effective access time and TLB reach](proses:topic/mem-eat) lets you move the hit ratio and the number of levels.
> - [Hits and misses in a small TLB](proses:exercise/mm-x-tlb-table) asks for the hits of a reference string.
> - [Tagged entries](proses:exercise/mm-x-asid) counts the hits with and without flushing.

## Hashed and inverted page tables {#hashed-inverted}

**Problem 38 (chain lengths).** A [hashed page table](/page-table-structures-and-sharing#hashed-page-table) has 4096 buckets, and a process has 12288 mapped pages, which the hash spreads evenly and at random. Each chain element holds one page and costs one memory read. On a TLB miss, how many elements are read on average for (a) a mapped page and (b) an unmapped page? (c) Repeat for a clustered table in which one element holds 16 consecutive pages and pages come in whole aligned groups of 16.

> [!SOLUTION] Show solution
>
> 1. The load factor is $12288/4096 = 3$ elements per chain.
> 2. (b) An unmapped page matches nothing, so the whole chain is read: 3 on average.
> 3. (a) A mapped page's chain holds it and, on average, $12287/4096 \approx 3$ others, half of which lie ahead of it:
>
>    $$
>    1 + \frac{12287}{2 \times 4096} \approx 2.5.
>    $$
>
> 4. (c) There are $12288/16 = 768$ elements, a load factor of $768/4096 = 0.1875$. A mapped page costs $1 + 767/(2 \times 4096) \approx 1.09$ reads and an unmapped page 0.19, since most buckets are empty.
>
> The load factor is the cost only of a fault. Clustering helps only when pages come in groups; 12288 scattered pages still need 12288 elements.

**Problem 39 (an inverted table with a hash anchor table).** An [inverted table](/page-table-structures-and-sharing#inverted-page-table) has one entry per frame, 12 frames of 4 KiB. Each entry holds a process id (pid), a page and a next field that links the chain. A hash anchor table (HAT) gives the first frame of each chain, and the slot is (pid + page) mod 8.

| Frame | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 |
|:--|:--|:--|:--|:--|:--|:--|:--|:--|:--|:--|:--|:--|
| pid, page | 2, 3 | 7, 0 | 4, 6 | 4, 13 | 5, 2 | 2, 10 | 2, 7 | 7, 9 | 5, 6 | 4, 2 | 1, 12 | 4, 5 |
| next | 10 | 4 | none | none | none | none | 11 | none | none | none | none | 3 |

The HAT maps slots 0 to 7 to frames 7, 6, 2, 8, 5, 0, 9 and 1. Translate process 4, page 13, offset 3A8 hex. How many memory reads does the access take, data included?

> [!SOLUTION] Show solution
>
> 1. Slot: $(4 + 13) \bmod 8 = 1$. HAT slot 1 holds 6 (read 1).
> 2. Frame 6 holds (2, 7), no match; next is 11 (read 2).
> 3. Frame 11 holds (4, 5): the pid matches but the page does not, so the search continues to 3 (read 3).
> 4. Frame 3 holds (4, 13), a match (read 4).
> 5. The index of the match is the frame: $3 \times 4096 + \text{3A8 hex} = \text{33A8 hex}$.
> 6. Reads: 1 HAT, 3 entries and 1 data access, **5 in total**.
>
> An inverted entry holds no frame number at all. The frame is the entry's index, here 3; it is neither the page 13 nor the HAT value 6. And both pid and page must match before the search stops.

<Quiz id="q5" />

## Segmentation {#segmentation}

The limit has two meanings. In the textbook table of [Segmentation and swapping](/segmentation-and-swapping#segment-table) the limit is the segment's length, the legal offsets are 0 to limit − 1, and the check is $d < \text{limit}$. In an Intel descriptor the limit is the last legal offset and the check is $d \le \text{limit}$, so one 400-byte segment has limit 400 in the textbook and 399 on Intel. The problems in this section use lengths. The checks run in order: first $s < \text{STLR}$, then $d < \text{limit}$, then the base is added.

**Problem 40 (from physical back to logical).** A segment table has segment 0 at base 6200 with limit 1500 and rights read and execute (code), segment 1 at 3000 with limit 900, segment 2 at 7400 with limit 700 and rights read and write, segment 3 at 1200 with limit 1400 and segment 4 at 8800 with limit 350. Which addresses $(s, d)$ reach physical 7550, and which reach 3900? A write to $(2, 100)$ is allowed; what does it change?

> [!SOLUTION] Show solution
>
> 1. List the ranges, base to base + limit − 1: segment 0 is 6200 to 7699, segment 1 is 3000 to 3899, segment 2 is 7400 to 8099, segment 3 is 1200 to 2599 and segment 4 is 8800 to 9149.
> 2. Segments 0 and 2 overlap on 7400 to 7699, 300 bytes. So 7550 has two names: $(0, 1350)$ and $(2, 150)$.
> 3. Segment 1 ends at 3899, and no segment covers 3900; no $(s, d)$ reaches it.
> 4. $(2, 100)$ is $7400 + 100 = 7500$, which is byte 1300 of segment 0. The write changes code that was meant to be read and execute only.
>
> Stopping at the first match is the trap. The hardware never checks that entries do not overlap, so the code segment's rights do not protect bytes that a writable segment also covers. And $3000 + 900$ is the byte just after segment 1; its last byte is 3899.

**Problem 41 (rebuild the table).** Memory has 8000 bytes, and the OS uses 0 to 1199. A process has three segments, and only observations are available: $(0, 0)$ goes to 1200 and the last legal offset of segment 0 is 1499; $(1, 250)$ goes to 5450, $(1, 799)$ is legal and $(1, 800)$ traps; $(2, 1000)$ goes to 4300, and segment 2 ends where segment 1 begins. Fill in the table. How large can a fourth segment be?

> [!SOLUTION] Show solution
>
> 1. Segment 0: base 1200. Offsets 0 to 1499 are 1500 bytes, so the limit (a length) is 1500.
> 2. Segment 1: base $5450 - 250 = 5200$, and the last legal offset 799 gives length 800.
> 3. Segment 2: base $4300 - 1000 = 3300$, and its last byte is 5199, so its length is $5200 - 3300 = 1900$.
> 4. Memory map: OS 0 to 1199, segment 0 1200 to 2699, a 600-byte hole 2700 to 3299, segment 2 3300 to 5199, segment 1 5200 to 5999 and a 2000-byte hole 6000 to 7999.
> 5. A segment needs one contiguous range: **2000 bytes**, or 2600 after compaction joins the holes.
>
> Writing the limit as 1499 would be right only for an Intel descriptor.

**Problem 42 (shared code and segment numbers).** P1's table has segment 0 at 14000 (length 2000), segment 1 at 16500 (1000) and segment 2, a library, at 21500 (4000). P2's table has segment 0 at 9000 (1200), segment 1 at 10400 (800), segment 2, its stack, at 11300 with limit 64 and rights read and write, segment 3 at 12600 (1500), segment 4 at 18000 (300) and segment 5, the same library, at 21500 (4000). At library offset 600 there is an instruction "jump to $(2, 80)$", linked for P1. (a) Where do P1's $(2, 340)$ and P2's $(5, 340)$ go? (b) What happens when P2 executes the jump? (c) And if the target were $(2, 40)$?

> [!SOLUTION] Show solution
>
> 1. (a) Both are $21500 + 340 = 21840$: different numbers, the same entry contents, the same byte.
> 2. When P1 executes the jump, $(2, 80)$ is looked up in P1's table: $80 < 4000$, so it goes to 21580, inside the library.
> 3. (b) When P2 executes the same bytes, the CPU looks up segment 2 in the running process's table, P2's stack. $80 < 64$ is false: a limit trap (addressing error).
> 4. (c) $(2, 40)$ passes the limit check and gives $11300 + 40 = 11340$, inside P2's stack. The CPU fetches an instruction there, but the stack allows only read and write: a protection trap.
>
> The library does not know that it is segment 5 in P2; the number 2 is fixed in the instruction. Shared code that names its own segment needs the same segment number in every process, or jumps relative to the program counter, which name no segment at all.

**Problem 43 (paged segmentation).** Pages are 2048 bytes and each page-table entry is 4 bytes. Segments are code 13000 bytes, data 2100, stack exactly 4096 and constants 300. How many pages and entries are needed, and how much internal fragmentation results? Compare with pure paging of the same 19496 bytes laid out contiguously.

> [!SOLUTION] Show solution
>
> 1. Each segment has its own page table and starts at its own page 0, so each rounds up separately.
>
>    | Segment | Bytes / 2048 | Pages | Waste |
>    |:--|:--|:--|:--|
>    | code | 6.35 | 7 | 1336 |
>    | data | 1.03 | 2 | 1996 |
>    | stack | 2.00 | 2 | 0 |
>    | constants | 0.15 | 1 | 1748 |
>
> 2. Totals: 12 pages, 12 entries in 4 tables, 48 bytes of tables, and 5080 bytes of waste.
> 3. Pure paging: $19496/2048 = 9.52$, so 10 pages and only 984 bytes of waste.
> 4. With separate segments every segment has its own half-empty last page, about half a page each; four segments waste about two pages. In exchange there is no external fragmentation at all.
>
> Giving the stack 3 pages is wrong, since 4096 is exactly 2 pages. Adding the lengths first and dividing once is the pure-paging answer.

**Problem 44 (which trap comes first).** Limits are lengths, pages are 1024 bytes, the segment-table length register (STLR) holds 4 and segment 2 has limit 5000. Pages 1 and 4 of segment 2 are invalid (on disk). What happens at $(6, 100)$, $(2, 1200)$ and $(2, 5100)$?

> [!SOLUTION] Show solution
>
> 1. The checks run in order: $s < \text{STLR}$, then $d < \text{limit}$, then the page-table entry. The first that fails decides, and later checks never run.
> 2. $(6, 100)$: $6 < 4$ is false, a **segment-number trap**.
> 3. $(2, 1200)$: both checks pass. $1200 = 1 \times 1024 + 176$, page 1, which is invalid: a **page fault**. This is no error; the OS loads page 1, marks the entry valid and restarts the instruction.
> 4. $(2, 5100)$: $5100 < 5000$ is false, a **limit trap**. Offset 5100 would lie in page 4, which is also invalid, but the page fault never happens, and the OS does not read a page from disk for an address that is illegal anyway.

**Problem 45 (three segment tables).** Limits are lengths, and all numbers are hex. Table A has STLR 3: segment 0 at 4000 with limit 1000, segment 1 at 8000 with limit 2000, segment 2 at 2000 with limit 1500. Table B has STLR 4: segment 0 at 5000 with limit 0800, segment 1 at 1000 with limit 0400, segment 2 at 3000 with limit 0C00, segment 3 at 7000 with limit 1000. Table C has STLR 5: segment 0 at A000 with limit 5000, segment 1 at F000 with limit 1000, segment 2 at 8000 with limit 2000, segment 3 at 4000 with limit 0800, segment 4 at C000 with limit 0400. Translate $(0, 0500)$, $(1, 1F00)$, $(2, 1600)$ and $(3, 0200)$ with table A; $(0, 007F)$, $(1, 0500)$, $(2, 0BFF)$ and $(4, 0000)$ with table B; $(2, 1FFF)$, $(3, 0801)$, $(4, 0000)$ and $(5, 0100)$ with table C.

> [!SOLUTION] Show solution
>
> 1. Table A: $(0, 0500)$ goes to 4500; $(1, 1F00)$ is below 2000 and goes to 9F00; $(2, 1600)$ fails $1600 < 1500$, a limit trap; $(3, 0200)$ fails $3 < 3$, a segment-number trap.
> 2. Table B: $(0, 007F)$ goes to 507F; $(1, 0500)$ fails $0500 < 0400$, a limit trap; $(2, 0BFF)$ is the last legal offset of segment 2 and goes to 3BFF; $(4, 0000)$ fails $4 < 4$, a segment-number trap.
> 3. Table C: $(2, 1FFF)$ goes to 9FFF; $(3, 0801)$ fails $0801 < 0800$, a limit trap; $(4, 0000)$ goes to C000; $(5, 0100)$ is a segment-number trap.
> 4. In table C, segment 0 covers A000 to EFFF, which contains all of segment 4 (C000 to C3FF). As in Problem 40, the same byte has two names.

<Quiz id="q6" />

## Segments on x86 {#x86-segments}

An IA-32 segment descriptor is 8 bytes in the global or local descriptor table (GDT or LDT). The OS writes it, and the CPU reads it when a selector is loaded into a segment register and keeps a hidden copy. The 32-bit base is stored in three pieces and the limit in 20 bits. The G (granularity) bit selects the unit of the limit: bytes when G = 0, and 4 KiB blocks when G = 1, in which case the last legal offset is limit × 4096 + 4095. A selector holds a 13-bit index, a table indicator TI (0 for the GDT, 1 for the LDT) and a 2-bit requested privilege level (RPL). Segmentation runs first and produces a linear address, which paging then translates. A failed segment check raises a general-protection fault (#GP, exception 13), except through SS, where it raises a stack fault (#SS, exception 12); a failed paging check raises a page fault (exception 14).

**Problem 46 (granularity).** Offsets have 32 bits but the limit field has 20. What is the largest segment with G = 0 and with G = 1? With G = 1 and limit 00002 hex, which of the offsets 3, 2FFF and 3000 hex, read through DS, are legal?

> [!SOLUTION] Show solution
>
> 1. The largest limit is FFFFF hex. With G = 0 the last offset is FFFFF, a segment of $2^{20}$ bytes, 1 MiB.
> 2. With G = 1 the last offset is $\text{FFFFF} \times 4096 + 4095 = \text{FFFF FFFF}$ hex, all 32 bits, 4 GiB.
> 3. Limit 2 with G = 1 gives last offset $2 \times 4096 + 4095 = 12287$, which is 2FFF hex: three whole blocks.
> 4. Offsets 3 and 2FFF are legal, because Intel's check is $\le$. Offset 3000 hex raises a general-protection fault.
>
> In hex the rule is short: with G = 1, append FFF to the limit. Reading limit 2 as 2 bytes or as 2000 hex is the trap.

**Problem 47 (a full IA-32 translation).** A program reads offset 0003 F9A0 hex through DS, and DS holds the selector 4F hex. The LDT starts at 00F3 C000 hex. The descriptor has base 2A40 1800 hex, limit 5FFFF hex and G = 0. Paging uses 4 KiB pages and two levels (10, 10 and 12 bits) with 4-byte entries; CR3 holds 0031 B000 hex, the directory entry points to the page table at 07E6 C000 hex, and the table entry gives the frame 1B3F 7000 hex. Find the address of the descriptor, the linear address, the addresses of both page-table entries and the physical address.

> [!SOLUTION] Show solution
>
> 1. Selector 4F hex is 0000 0000 0100 1111: index 1001 = 9, TI = 1 (LDT), RPL = 3 (user mode).
> 2. Descriptor: $9 \times 8 = 72 = \text{48 hex}$, so it sits at 00F3 C048 hex.
> 3. Limit check (Intel, $\le$): 3F9A0 ≤ 5FFFF passes.
> 4. Linear address: 2A40 1800 + 3 F9A0 = 2A44 11A0 hex. In the last three digits, 800 + 9A0 = 11A0, and the carry moves into the page number.
> 5. In bits, 2A44 11A0 is 0010 1010 0100 0100 0001 0001 1010 0000. The top 10 bits, 0010101001, are directory index A9 hex = 169; the next 10, 0001000001, are table index 41 hex = 65; the offset is 1A0 hex.
> 6. Directory entry: $169 \times 4 = 676 = \text{2A4 hex}$, at 0031 B2A4 hex. Table entry: $65 \times 4 = 260 = \text{104 hex}$, at 07E6 C104 hex.
> 7. Physical address: 1B3F 7000 + 1A0 = **1B3F 71A0 hex**.
>
> Without the hidden descriptor copy and the TLB, this one load would need four memory reads: descriptor, directory entry, table entry and data. Splitting the offset 3F9A0 instead of the linear address gives table 63 and offset 9A0, both wrong; paging sees only the linear address, and here the base does not start on a page boundary.

**Problem 48 (PAE).** Physical address extension (PAE) uses 8-byte entries and splits a linear address 2, 9, 9 and 12. The linear address is B34E 9D6C hex and CR3 holds 01F3 A020 hex, the address of the 4-entry pointer table. The pointer entry gives the directory at 0A2B 5000 hex, the directory entry gives the table at 0C88 1000 hex, and the table entry gives the frame 3 6E0D 4000 hex. Find the indices, the entry addresses and the physical address. Could this frame be reached without PAE?

> [!SOLUTION] Show solution
>
> 1. In bits B34E 9D6C is 1011 0011 0100 1110 1001 1101 0110 1100. The first 2 bits, 10, give pointer index 2. The next 9, 110011010, give directory index 410. The next 9, 011101001, give table index 233. The offset is D6C hex. Nine bits per level because a 4 KiB page holds $4096/8 = 512 = 2^9$ entries.
> 2. Pointer entry: 01F3 A020 + $2 \times 8$ = 01F3 A030 hex.
> 3. Directory entry: $410 \times 8 = 3280 = \text{CD0 hex}$, at 0A2B 5CD0 hex.
> 4. Table entry: $233 \times 8 = 1864 = \text{748 hex}$, at 0C88 1748 hex.
> 5. Physical address: 3 6E0D 4D6C hex, a 34-bit address at about 13.7 GiB.
> 6. Without PAE a frame number has 20 bits and reaches only 4 GiB; with PAE an entry has room for at least 24 frame bits (36-bit physical addresses on the first PAE processors, and up to the CPU's physical-address width on later ones), so only PAE can map this frame.
>
> Multiplying by 4 out of habit gives $410 \times 4 = \text{668 hex}$, which is entry 205 of the directory, a wrong entry and no error. CR3 is not a multiple of 4096 here, because it points to a 32-byte table.

**Problem 49 (segments in 64-bit mode).** A 64-bit program builds a descriptor with base B and limit C7 hex (199), loads it into both DS and GS, and then reads offset 12C hex (300) once through DS and once through GS. Since 300 > 199, do both reads trap?

> [!SOLUTION] Show solution
>
> 1. In 32-bit mode both reads would fail the limit check with a general-protection fault.
> 2. In 64-bit mode the CPU performs no limit checks, and it treats the bases of CS, DS, ES and SS as 0 whatever the descriptor says.
> 3. The DS read therefore goes to linear address 12C hex, in the first page of memory, which Linux leaves unmapped: a **page fault**, from paging.
> 4. FS and GS still add their bases. The GS read goes to B + 12C hex, no limit is checked, and the read **succeeds** if that page is mapped.
>
> In 64-bit mode, protection is the page tables' job. Applying the 32-bit rule to a 64-bit program is the trap.

Page faults, replacement traces, working sets and kernel allocators are taught in [Demand paging and copy-on-write](/demand-paging-and-copy-on-write), [Page replacement](/page-replacement), [Frame allocation and thrashing](/frame-allocation-and-thrashing) and [Memory-mapped files and kernel memory](/memory-mapped-files-and-kernel-memory); a page that may be absent from memory is what those chapters add to the translation practised here. Their problems follow in [Virtual memory practice](/virtual-memory-practice).
