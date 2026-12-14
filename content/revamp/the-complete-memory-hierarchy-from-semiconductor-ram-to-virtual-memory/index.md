---
title: "Semiconductor RAM: SRAM Cells, DRAM Chips, Synchronous DRAM and Interleaving"
slug: "the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory"
date: "2026-01-07T05:07:42.341Z"
updated: "2026-12-13"
description: "Caches are built from static RAM, main memory from dynamic RAM, and firmware lives in ROM and flash. This chapter opens the chips: how cells hold a bit, how rows and columns are addressed, why DRAM delivers bursts, and how interleaving makes several modules work at once."
tags: ["computer-architecture", "memory", "sram", "dram", "sdram", "ddr", "rom", "flash", "interleaving"]
series: "coa"
series_order: 26
teaches: ["memory-chip-organization", "row-column-addressing", "access-vs-cycle-time", "sram-6t-cell", "dram-cell-and-refresh", "ras-cas", "fast-page-mode", "sdram-burst", "ddr", "latency-vs-bandwidth", "rom-prom-eprom-eeprom", "nand-nor", "low-high-order-interleaving", "bank-conflicts"]
mentions: ["memory-hierarchy", "byte-addressability", "waiting-for-memory-mfc", "memory-controller", "static-memory-systems", "dynamic-memory-systems", "refresh-overhead", "flash-memory", "cache-block", "hardware-prefetching", "tlb", "little-endian", "address-decoder", "tri-state-output", "multibanked-caches"]
prerequisites: ["memory-and-io-around-the-processor", "numbers-in-a-computer"]
merged_from: ["the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory"]
---

Below the registers, the memory hierarchy is made of semiconductor chips: caches of static RAM, main memory of dynamic RAM, and start-up code in read-only memory or flash. This chapter opens those chips, from the cell that holds one bit to the ideas that make dynamic RAM fast enough for main memory (multiplexed rows and columns, fast page mode, synchronous bursts, double data rate), and ends with nonvolatile memories and interleaving.

**Prerequisites:** [Memory and I/O around the processor](/memory-and-io-around-the-processor) for the memory hierarchy, and [Numbers in a computer](/numbers-in-a-computer) for binary and hexadecimal.

## Memory as the processor sees it {#processor-view}

A processor that issues $k$-bit addresses can name $2^k$ locations, the size of its **address space**. In memory sizes, K, M, G and E stand for $2^{10}$, $2^{20}$, $2^{30}$ and $2^{60}$:

| Address bits | Locations |
|---|---|
| 16 | $2^{16} = 65{,}536$, written 64K |
| 20 | $2^{20}$ = 1M |
| 24 | $2^{24}$ = 16M |
| 32 | $2^{32}$ = 4G |
| 64 | $2^{64}$ = 16E, about $1.8 \times 10^{19}$ |

Each extra address bit doubles the space.

**Words and bytes.** Memory is byte addressable. With 4-byte words, the low 2 bits of an address pick the byte inside a word and the upper bits are the word number, the address divided by 4. Address 0x127 is binary 1 0010 0111: the upper bits 100 1001 = 0x49 make it word 73, and the low bits 11 say byte 3. Word 73 starts at $73 \times 4 = 0\text{x}124$ and holds bytes 0x124 to 0x127; a word address always ends in binary 00.

**The connection.** Processor and memory are joined by $k$ address lines, $n$ data lines that carry an $n$-bit word in either direction, and control lines that say read or write, byte or word, carry the timing and let the memory report completion. That report makes the processor's memory interface assert MFC (Memory Function Completed), the signal the step tables of [fetch and execution steps](/fetch-and-execution-steps#mfc) wait for.

> [!REALRUN] On a real machine
> On a desktop with an Intel Core i9-13900K, `lscpu` reports the address widths:
>
> ```text
> Address sizes:                           46 bits physical, 48 bits virtual
> Model name:                              13th Gen Intel(R) Core(TM) i9-13900K
> L3 cache:                                36 MiB (1 instance)
> ```
>
> and `free -g` reports the memory in GiB:
>
> ```text
>                total        used        free      shared  buff/cache   available
> Mem:             123           3          32           0          88         119
> ```
>
> The processor can form 46-bit physical addresses, so it could address $2^{46}$ bytes, 64 TiB, where a TiB is $2^{40}$ bytes. Programs hold their addresses in 64-bit registers, but only 48 bits are used, for $2^{48}$ bytes or 256 TiB of virtual address space; [virtual memory](/virtual-memory#why-virtual-memory) explains the difference. The 123 GiB of RAM the machine actually has is far below either limit.

## Access time, cycle time and random access {#access-and-cycle-time}

The **memory access time** is the time from the start of an operation on one word to its completion; for a read, until the data is ready. The **memory cycle time** is the minimum time between the starts of two successive operations. It is usually a little longer, because after delivering the data the memory must restore its internal lines. Access time is how long one request waits; cycle time sets how many requests per second the memory can serve.

**Problem.** A memory has an access time of 8 ns and a cycle time of 10 ns, and a word is 4 bytes. Reads arrive back to back. When is the data of the third read ready? How many words and megabytes per second can the memory deliver? How long do 1000 reads take?

> [!SOLUTION] Show solution
>
> 1. Read 1 starts at 0 and its data is ready at 8 ns. Read 2 cannot start until one cycle time has passed, so it starts at 10 ns. Read 3 starts at 20 ns, and its data is ready at
>
>    $$
>    20 + 8 = 28 \text{ ns}.
>    $$
>
> 2. One read starts every 10 ns, so the rate is $10^9 / 10 = 10^8$ words per second, 100 million words. At 4 bytes per word that is 400 MB/s, where a rate in MB/s counts $10^6$ bytes.
>
> 3. 1000 reads take $1000 \times 10 = 10{,}000$ ns $= 10\ \mu\text{s}$. The last data arrives at $999 \times 10 + 8 = 9998$ ns, practically the same.
>
> 4. The common mistake is $1000 \times 8 = 8\ \mu\text{s}$. A new read cannot begin before the cycle time has passed, so the cycle time, and not the access time, decides the rate.

**Random access.** In a **random-access memory** (RAM) every location takes the same time to reach, whatever its address; semiconductor chips work this way. Disks are serial or partly serial, so their access time depends on where the data lies ([secondary storage](/protection-and-secondary-storage)). Between cache, main memory and disk, data moves in blocks, so for main memory the time to move a whole block matters too.

<Quiz id="q1" />

## Inside a memory chip {#chip-organization}

A memory chip is an array of **memory cells**, one bit each. In a tiny 16 × 8 chip (16 words of 8 bits) each row of 8 cells is a word. The cells of a row share a **word line**, W0 to W15; the address decoder takes address bits A3 to A0 and activates exactly one word line. The cells of a column connect to two **bit lines**, $b$ and $b'$, which run to a **Sense/Write circuit** that senses the selected cell in a read and drives the bit lines in a write. The R/W̄ input selects read (1) or write (0), and CS (chip select) enables this chip among many.

For a read at address 1011, binary 11, only W11 is active, and row 11, say 0110 1001 = 0x69, reaches the data lines. To write 0x3C at 0101, R/W̄ = 0, only W5 is active, and the Sense/Write circuits drive 0011 1100 into row 5; no other row changes.

**Counting connections.** A chip needs address lines, data lines, R/W̄, CS, power and ground. The 16 × 8 chip needs $4 + 8 + 2 = 14$ signal connections, 16 with power. A chip of 1024 cells needs, as 128 × 8, $7 + 8 + 2 + 2 = 19$ connections, and as 1K × 1, $10 + 1 + 2 + 2 = 15$.

**Rows and columns.** A 1K × 1 chip has no 1024-way decoder. Its cells form a 32 × 32 array and its 10-bit address splits in two (Figure 1). The upper 5 bits, the **row address**, drive a 5-to-32 decoder, and all 32 cells of the chosen row reach the Sense/Write circuits at once. The lower 5 bits, the **column address**, steer a 32-to-1 multiplexer that connects one column to the data line; in a write, a demultiplexer steers the input bit to that column.

![A 1K by 1 chip. The address 710 is split into row bits 10110, which is 22, and column bits 00110, which is 6. The row bits drive a 5-to-32 row decoder that activates word line W22 of a 32 by 32 cell array, so all 32 cells of row 22 reach the Sense/Write circuits. The column bits drive a 32-to-1 multiplexer that connects only the bit of column 6 to the data line. R/W and CS also enter at the multiplexer.](figures/chip-1kx1.svg)

*Figure 1. A 1K × 1 chip reading address 710: the row bits choose word line 22, and the column bits choose bit 6 of that row.*

Address 710 is 10110 00110. The upper half is $16 + 4 + 2 = 22$, so W22 is activated; the lower half is 6, so column 6 is passed. Check: $22 \times 32 + 6 = 710$. The chip read 32 bits to deliver one, which matters for DRAM. Large chips work the same way: a 1 Gbit chip organized as 256M × 4 needs 28 address bits ($256\text{M} = 2^{28}$) and 4 data lines.

**Problem.** A 4 Mbit chip can be made as 4M × 1, 1M × 4 or 512K × 8. For each, how many address bits does it need, and how many connections including power and ground? If the 4M × 1 version uses a square array, how is its address split?

> [!SOLUTION] Show solution
>
> 1. 4M × 1 has $4\text{M} = 2^{22}$ words, so 22 address bits and $22 + 1 + 2 + 2 = 27$ connections.
> 2. 1M × 4 has $2^{20}$ words: 20 address bits and $20 + 4 + 2 + 2 = 28$ connections.
> 3. 512K × 8 has $2^{19}$ words: 19 address bits and $19 + 8 + 2 + 2 = 31$ connections.
> 4. A square array of $2^{22}$ cells is $2048 \times 2048$, and $2048 = 2^{11}$, so 11 bits select the row and 11 bits the column.
> 5. The trap is to take 22 address bits for every version because each holds 4 Mbit. The address width counts words, whatever their width.

<Quiz id="q2" />

## Static RAM: the six-transistor cell {#sram}

A **static** memory keeps its contents as long as power is applied. The static RAM (SRAM) cell (Figure 2, top) is two **inverters**, circuits whose output is the opposite of their input, cross-connected: one drives Y from X, the other X from Y. This **latch** holds itself: if X is 1, Y becomes 0, which makes X 1 again. X = 1, Y = 0 is the stored 1. Transistors T1 and T2, controlled by the word line, act as switches to the bit lines $b$ and $b'$; with the word line at ground they are open and the latch is undisturbed.

![Top: the SRAM cell. Two inverters are cross-coupled between points X and Y. T1 connects X to bit line b and T2 connects Y to bit line b-prime; the word line runs across the top to both. Six transistors per bit. Bottom: the DRAM cell. A word line runs across the top to transistor T, which connects the bit line on the left to a capacitor C whose other plate is grounded. The charge on C is the bit.](figures/cells.svg)

*Figure 2. Top: an SRAM cell, a latch and two switches. Bottom: a DRAM cell, one transistor and one capacitor.*

**Read.** The word line closes T1 and T2 and the latch drives the bit lines: $b$ high and $b'$ low for a 1, the reverse for a 0. The Sense/Write circuit compares the complementary pair and outputs the bit. The cell is unchanged.

**Write.** The Sense/Write circuit drives the lines instead: for a 0, $b = 0$ and $b' = 1$. When the word line is activated, the strongly driven bit lines force the latch to X = 0, Y = 1, which it keeps after the word line drops.

**The CMOS cell.** In CMOS (complementary metal-oxide-semiconductor), the technology of today's chips, each inverter is two transistors, one to the supply and one to ground. In either state one transistor of each inverter is off, so no path joins supply and ground, and an idle cell draws almost no current apart from small leakage. Two inverters plus T1 and T2 make **six transistors per bit**.

So SRAM is **volatile** (at power-up each latch settles into some arbitrary state), **fast** (a few nanoseconds on commercial chips, less inside a processor, because the latch drives the bit lines actively) and **costly per bit**. Caches in [the memory hierarchy](/memory-and-io-around-the-processor#hierarchy) are SRAM; main memory needs a much smaller cell.

> [!DEEPER] Going deeper
> The six transistors are not equal. The ground-side transistors of the latch are made stronger than the access switches, so that a read, which connects a precharged bit line to the node holding 0, cannot flip the cell; the access switches in turn are stronger than the supply-side transistors, so that a write can overpower the latch. Register files are not built from this plain cell: a register file must deliver two or three operands and accept a result in the same cycle, so it uses multi-ported cells with extra read and write transistors or arrays of flip-flops. Some low-voltage caches use eight-transistor cells with a separate read port for the same reason, read stability.

## Dynamic RAM: a capacitor that leaks {#dram-cell}

The dynamic RAM (DRAM) cell (Figure 2, bottom) is one transistor T, used as a switch, and one capacitor C; the bit is the charge on C. To write, the word line turns T on and the bit line charges C high or low. Once T is off, a leakage current of femtoamperes still drains C; the weakest cells, especially when hot, keep a readable charge for only tens of milliseconds, so every row must be **refreshed** periodically, hence "dynamic".

**Read.** With T on, a **sense amplifier** compares the bit line with a threshold. Connecting C to the long bit line shares its small charge with the line, so the read itself destroys the stored value. Above the threshold, the amplifier drives the line fully high, which recharges C to a full 1; below it, the line goes to ground and the cell is a clean 0 again. A 1 left too long leaks below the threshold and is read, and rewritten, as 0.

Reading therefore restores the cell, and because the word line spans the row, reading one cell refreshes the whole row. Refresh reads every row within the retention period, 64 ms for DDR4 and 32 ms for DDR5, and the chip cannot serve requests meanwhile. With $N$ refresh operations of time $t$ per period $P$, the time lost is

$$
\text{overhead} = \frac{N \times t}{P},
$$

which ranges from under a percent on small old chips to several percent on today's large ones, since every refresh takes longer as rows multiply. A 16 Gbit DDR4 chip makes $N = 8192$ refreshes of 550 ns every 64 ms, about 7% ([memory systems](/memory-systems-and-cache-basics#refresh-overhead) works it out for modules). With its capacitor built in a deep trench or a tall stack, a DRAM cell takes an order of magnitude less area than a six-transistor cell. It is slower, because a tiny charge shared with a long bit line must be amplified, but far cheaper per bit: the technology of main memory.

<Quiz id="q3" />

## A DRAM chip: rows, columns, RAS and CAS {#ras-cas}

A 256 Mbit DRAM chip organized as 32M × 8 has a 16K × 16K cell array: 16,384 rows of 16,384 cells, or 2048 bytes per row. A byte address splits into a row and a byte within the row:

$$
\begin{aligned}
\text{row}: &\ 16384 = 2^{14} \Rightarrow 14 \text{ bits},\\
\text{column}: &\ 2048 = 2^{11} \Rightarrow 11 \text{ bits},
\end{aligned}
$$

25 address bits in all, matching $32\text{M} = 2^{25}$.

**Multiplexed address pins.** To save pins, row and column arrive one after the other over the same 14 pins, caught by a **row address latch** and a **column address latch**:

1. The **[memory controller](/memory-systems-and-cache-basics#memory-controller)**, the circuit between processor and DRAM, puts the 14 row bits on the pins and drops **RAS** (Row Address Strobe). The row is latched and activated, and all 16,384 of its cells are read, and so refreshed, into the sense amplifiers.
2. It puts the 11 column bits on the low pins and drops **CAS** (Column Address Strobe). The column is latched and 8 Sense/Write circuits are selected.
3. In a read their outputs drive the 8 data lines; in a write the data lines are stored into those cells.

RAS and CAS are **active low** (drawn with a bar): the address is caught as the strobe falls from 1 to 0. Multiplexing cuts the address pins from 25 to 14. Access time is measured from RAS to data. Such a chip has no clock; the controller times RAS and CAS, and the chip answers after fixed delays, so it is an **asynchronous DRAM**.

**Problem.** In this 32M × 8 chip, which row and column hold the byte at address 0x13579BD, and what goes on the pins with RAS and with CAS?

> [!SOLUTION] Show solution
>
> 1. A row holds $2048 = 2^{11}$ bytes, so address $=$ row $\times 2048 +$ column: the low 11 bits are the column and the upper 14 bits the row.
> 2. Written as 25 bits, 0x13579BD is 1 0011 0101 0111 1001 1011 1101 (the leading 1 is a single bit).
> 3. The upper 14 bits are 10 0110 1010 1111 = 0x26AF, row 9903.
> 4. The low 11 bits are 001 1011 1101 = 0x1BD, column 445.
> 5. Check:
>
>    $$
>    \begin{aligned}
>    &9903 \times 2048 + 445\\
>    &= 20{,}281{,}789 = 0\text{x}13579\text{BD}.
>    \end{aligned}
>    $$
>
> 6. With RAS the 14 pins carry 9903; with CAS the low 11 pins carry 445.

## Fast page mode {#fast-page-mode}

After RAS the whole row has been sensed, though only one byte left the chip. Each sense amplifier is also a latch, so the row stays there, in what is now called the **row buffer**. Another byte of that row needs only a new column address and a CAS: after byte 445 of row 9903, further CAS pulses deliver bytes 446, 447, 448, each much faster than a full access. This is **fast page mode**.

**Problem.** A random byte takes 60 ns, and the next byte of an open row takes 15 ns. How long do 8 bytes take if they lie in 8 different rows, and if they lie in one row?

> [!SOLUTION] Show solution
>
> 1. In 8 different rows, every byte opens its own row: $8 \times 60 = 480$ ns.
> 2. In one row, the row is opened once and 7 more CAS pulses follow: $60 + 7 \times 15 = 165$ ns.
> 3. $480 / 165 \approx 2.9$, so fast page mode is about 2.9 times faster here, entirely because consecutive bytes share a row.

A DRAM chip is divided into several **banks**, independent cell arrays each with its own row buffer, so modern controllers see three cases, built from activate (tRCD), column access (CL) and precharge (tRP). A **row hit** finds its row in the buffer and needs only the column access. A request to a bank with no open row needs an activate first. A **row conflict** finds another row open and must close it (precharge), activate the new row and then read. Arkitek's model sets tRCD, CL and tRP to 11 cycles each, with a 4-cycle burst and a read arriving every 4 cycles. Eight reads of consecutive 64-byte blocks of one row give one activate and seven row hits. The first read takes 11 + 11 + 4 = 26 cycles; a row hit needs only 11 + 4 = 15, but its burst must follow the previous one on the data pins, so every read finishes 26 cycles after it arrives and a block leaves the chip every 4 cycles, as fast as the pins allow:

<ArkitekReplay input="verify/arkitek/dram-stream.json" label="Replay eight reads of one row in Arkitek" />

Eight reads switching among three rows of one bank give seven row conflicts, each waiting for the one before, and average 148.5 cycles from arrival to the last byte:

<ArkitekReplay input="verify/arkitek/dram-rows.json" label="Replay eight reads that conflict in one bank" />

> [!DEEPER] Going deeper
> A fourth time decides row conflicts: a row must stay open at least **tRAS** after its activate before it can be precharged, so that the sense amplifiers finish restoring its cells (28 cycles in Arkitek's model). In the replay above, the second read arrives at cycle 4 and finds row 0, activated at cycle 0, still open. Its precharge waits until cycle 28; precharge, activate and column access then take 11 cycles each, so its burst fills cycles 61 to 65. A datasheet quotes the four times in clock cycles in the order CL-tRCD-tRP-tRAS; Arkitek writes CL as tCL.

<Quiz id="q4" />

## Synchronous DRAM and bursts {#sdram}

In the early 1990s came DRAMs synchronized with a clock, **synchronous DRAMs** (SDRAMs). The cell array is unchanged, but the clock lets control circuits move onto the chip: a **refresh counter** that supplies the row addresses, so the controller need only issue a short refresh command every few microseconds (in a low-power self-refresh mode the chip times them itself), a **column address counter**, a **mode register** that holds settings such as the **burst length** (how many consecutive words one column command delivers), and **data input and output registers**, so a new access can start while data is still moving.

A burst read needs a single CAS (Figure 3). In cycle 1 RAS goes low with the row address, and the row is activated during cycles 1 and 2 (real chips take more). In cycle 3 CAS goes low with the column address, cycle 4 is a delay, and D0 to D3 come out in cycles 5 to 8, one per rising edge, as the column counter advances.

![Timing of an SDRAM burst over eight numbered clock cycles. RAS is low in cycle 1 while the address lines carry the row. CAS is low in cycle 3 while the address lines carry the column. The data lines carry D0, D1, D2 and D3 in cycles 5, 6, 7 and 8. A bracket from the start of cycle 1 to the end of cycle 5 is labelled latency: 5 cycles to D0, followed by one word per cycle.](figures/sdram-burst.svg)

*Figure 3. A burst read of length 4: five cycles to the first word, then one word per cycle.*

**Latency and bandwidth.** Block transfers need two numbers. The **memory latency** is the time to transfer the first word; later words come much faster. The **memory bandwidth** is the bytes (or bits) transferred per second, set by the access rate and the number of bits moved in parallel. At 500 MHz a cycle is 2 ns, so a 5-cycle latency is 10 ns, followed by a word every 2 ns, provided the connection to the processor keeps up.

**Problem.** A **module** is a small board of chips that together supply 64 bits at a time. An SDRAM module runs at 400 MHz, has a latency of 5 cycles and an 8-byte data path. How long does a burst of 8 words take, and what rate in GB/s does it achieve? What is the peak rate, and what if the burst length is 4?

> [!SOLUTION] Show solution
>
> 1. The clock period is $1 / 400\text{ MHz} = 2.5$ ns.
> 2. The first word arrives after 5 cycles, $5 \times 2.5 = 12.5$ ns.
> 3. The other 7 words take one cycle each, so the burst takes $5 + 7 = 12$ cycles, $12 \times 2.5 = 30$ ns.
> 4. It delivers $8 \times 8 = 64$ bytes in 30 ns:
>
>    $$
>    \frac{64 \text{ B}}{30 \text{ ns}} \approx 2.13 \text{ GB/s}.
>    $$
>
> 5. Streaming without pause, 8 bytes arrive every 2.5 ns, the peak of 3.2 GB/s.
> 6. With bursts of 4, a burst takes $5 + 3 = 8$ cycles, 20 ns, for 32 bytes, only 1.6 GB/s. The latency is paid once per burst, so longer bursts come closer to the peak.

<Quiz id="q5" />

## Double data rate {#ddr}

Inside the chip a whole row is available at once; the bottleneck is the pins. A plain SDRAM transfers on the rising clock edge only; a **double-data-rate SDRAM** (DDR SDRAM) transfers on both edges. Through DDR2 to DDR5 the rates rose step by step: a DDR2 module with a 400 MHz clock makes 800 million transfers per second (MT/s), a DDR3 module at 800 MHz makes 1600 MT/s, and with 8 bytes per transfer the latter gives

$$
1600 \times 10^6 \times 8 \text{ B} = 12.8 \text{ GB/s}.
$$

Modules are named by transfer rate: DDR4-3200 makes 3200 MT/s with a 1600 MHz clock, 25.6 GB/s per 64-bit path. Processors use several such independent paths, **channels**, side by side. **Rambus** chose a narrow path with a very fast clock instead, since pins are expensive, using low-swing signalling, small voltage swings around a reference voltage, instead of full supply-to-ground levels. DDR is an open standard; Rambus is proprietary and licensed.

> [!DEEPER] Going deeper
> The column access latency of a DDR chip, CL, is quoted in clock cycles, which hides how little it has changed. The JEDEC DDR4-3200 grade with CL22 runs a 1600 MHz clock, so CL22 is $22 / 1.6 = 13.75$ ns; the JEDEC DDR5-6400 grade with CL46 runs at 3200 MHz, and CL46 is $46 / 3.2 \approx 14.4$ ns, about 14 ns in both. Common retail (XMP) kits run a lower CL at the same rates, and their latency in nanoseconds is just as flat across generations. Over the generations the bandwidth per pin has grown many times while the time to open a row and read from it has stayed roughly constant, because it is set by the analog work of sensing tiny charges on long lines. The higher rates come from fetching more bits per column access in parallel inside the chip (a burst of 8 transfers for DDR3 and DDR4, 16 for DDR5) and from more internal banks, independent arrays each with its own row buffer: DDR4 chips have 16 banks in 4 bank groups and DDR5 chips 32 banks in 8 groups, so that while one bank activates a row another can stream data.

## Latency and bandwidth on a real machine {#real-latency}

Two loops over one large array measure the two numbers. For latency, each entry holds the index of the next entry to visit, in a random cycle through the whole array, and the loop `p = a[p]` cannot start a load before the previous one returns, since that value is the next address. With 8 entries holding the cycle 0, 3, 6, 1, 5, 2, 7, 4, the loop reads $a[0] = 3$, $a[3] = 6$, $a[6] = 1$, and so on. For bandwidth, a second loop reads the array in order; every address is known in advance, so many block transfers can be in flight at once. The array is 512 MiB (64 Mi entries of 8 bytes; 1 MiB is $2^{20}$ bytes), about 14 times the 36 MiB L3 cache, so the data comes from DRAM:

```c title="dramlat.c" id="dramlat-core"
    for (long k = 0; k < steps; k++)
        p = a[p];                                 /* the next address is the value just loaded */
    double latency = (now_ns() - t0) / steps;

    size_t sum = 0;
    t0 = now_ns();
    for (int r = 0; r < 4; r++)
        for (size_t i = 0; i < n; i++)
            sum += a[i];                          /* every address is known in advance */
    double gbps = 4.0 * bytes / (now_ns() - t0);  /* bytes per ns = GB/s */
```

<details><summary>Full program</summary>

```c title="dramlat.c"
/* dramlat.c: DRAM latency (dependent loads) against bandwidth (a sequential sweep) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>

static double now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

int main(void) {
    size_t n = (size_t)64 << 20;                  /* 64 Mi entries of 8 bytes = 512 MiB */
    size_t bytes = n * sizeof(size_t);
    size_t *a = aligned_alloc((size_t)1 << 21, bytes);
    if (a == NULL) return 1;
    madvise(a, bytes, MADV_HUGEPAGE);             /* large pages: fewer address translations */
    for (size_t i = 0; i < n; i++) a[i] = i;
    unsigned long long x = 88172645463325252ULL;  /* xorshift random numbers */
    for (size_t i = n - 1; i > 0; i--) {          /* Sattolo: one cycle through every entry */
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        size_t j = x % i, t = a[i];
        a[i] = a[j]; a[j] = t;
    }

    const long steps = 20000000;
    size_t p = 0;
    double t0 = now_ns();
    for (long k = 0; k < steps; k++)
        p = a[p];                                 /* the next address is the value just loaded */
    double latency = (now_ns() - t0) / steps;

    size_t sum = 0;
    t0 = now_ns();
    for (int r = 0; r < 4; r++)
        for (size_t i = 0; i < n; i++)
            sum += a[i];                          /* every address is known in advance */
    double gbps = 4.0 * bytes / (now_ns() - t0);  /* bytes per ns = GB/s */

    printf("array            : %zu MiB\n", bytes >> 20);
    printf("random chase     : %.1f ns per load\n", latency);
    printf("sequential read  : %.1f GB/s\n", gbps);
    printf("64 bytes, random : %.1f ns\n", latency);
    printf("64 bytes, in seq : %.1f ns\n", 64 / gbps);
    printf("checksum         : %zu %zu\n", sum, p);
    free(a);
    return 0;
}
```

</details>

Large pages keep address-translation cost small ([virtual memory](/virtual-memory#tlb-time)).

> [!REALRUN] On a real machine
> One performance core of an Intel Core i9-13900K, compiled with gcc at `-O2`, the first of three runs:
>
> ```text output-of="dramlat"
> array            : 512 MiB
> random chase     : 88.6 ns per load
> sequential read  : 44.3 GB/s
> 64 bytes, random : 88.6 ns
> 64 bytes, in seq : 1.4 ns
> checksum         : 9007199120523264 63491734
> ```
>
> The other two runs gave 88.8 and 89.3 ns and 44.0 and 44.3 GB/s. A random 64-byte block costs about 89 ns, while in a sequential sweep 64 bytes arrive every 1.4 ns, about 60 times faster from the same DRAM. The same source compiled with clang read sequentially at 27.6 GB/s with the same 89.5 ns latency: one core's bandwidth also depends on how quickly its instructions consume the data, while the latency is the memory's.

Only part of the 89 ns is spent in the DRAM: the load first misses in every cache level and crosses the chip to the memory controller, and the block travels back the same way. Bandwidth comes from overlap: channels, banks and outstanding requests working at once, and prefetching of the next blocks ([advanced cache optimizations](/advanced-cache-optimizations#hardware-prefetching)).

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [DRAM: banks, rows and the row buffer](arkitek:topic/mem-dram) lets you switch between row hits, row conflicts and banks taken in turn, with refresh on or off.
> - [Inside DRAM: banks and the row buffer](arkitek:lesson/m16-dram) walks through activate, column access and precharge with timings.
> - [Two reads in one row](arkitek:exercise/m16-x-dram-hit) gives two reads of one row and asks for the outcome of each and the cycle its data finishes.
> - [Back to a closed row](arkitek:exercise/m16-x-dram-conflict) gives three reads that leave a row and come back to it, and asks for each outcome and finishing cycle.

## Read-only memories {#rom}

SRAM and DRAM are volatile, yet at power-on a **bootstrap** program must run to load the operating system, and embedded systems keep all their software permanently. They need **nonvolatile** memory, read normally but written specially or never: **read-only memory** (ROM). A ROM cell is a transistor T between a bit line, pulled up through a resistor, and a point P. When the word line turns T on, a P connected to ground pulls the bit line low (0); an unconnected P leaves it high (1). In a mask ROM the maker sets these connections during manufacture. The variants:

| Type | Written by | Erased |
|---|---|---|
| ROM (mask) | the maker, during manufacture | never |
| PROM | the user, once, by blowing fuses at P with current pulses | never |
| EPROM | the user, by trapping charge in a special transistor | whole chip, by ultraviolet light through a quartz window |
| EEPROM | the user, electrically, in the circuit | electrically, in the circuit, cell by cell |
| Flash | the user, electrically, in the circuit | electrically, a whole block at a time |

A PROM starts as all 0s, and each blown fuse makes a permanent 1. An **EPROM** cell's transistor keeps charge trapped on an electrically isolated electrode, which decides whether it conducts; ultraviolet light lets the charge escape, so erasing means removing the chip and exposing all of it for many minutes. An **EEPROM** (electrically erasable PROM) is erased and rewritten in the circuit, selectively, though it needs separate voltages and tolerates a limited number of erase cycles; it has replaced the EPROM. A **flash** cell is the same charge-trapping transistor, but cells are erased a whole block at a time before rewriting. Giving up selective erasure makes flash denser, cheaper and lower in power, the storage of phones, cards and solid-state drives ([memory systems](/memory-systems-and-cache-basics#flash)).

## NOR and NAND flash {#nor-nand}

Flash comes in two organizations named after the logic gates their connections resemble (Figure 4). In **NOR flash** each cell sits between the bit line and ground, in parallel with the others, like the pull-down transistors of a NOR gate. Any cell can be read alone and quickly, so code can execute straight from it: the usual home of boot code and firmware. The price is a contact per cell.

In **NAND flash** the cells form a series **string**, dozens of cells long, like the pull-down chain of a NAND gate. One contact per string makes it much denser and cheaper. Reading a cell requires driving the rest of its string to conduct, so NAND is read and written in **pages** of a few kilobytes and erased in **blocks** of many pages, with random reads of tens of microseconds. It is the bulk storage of cards, USB drives and solid-state drives.

![Left, NOR flash: a vertical bit line with four cells W0 to W3 branching off it, each connected to its own ground, with a contact per cell. Right, NAND flash: four cells W0 to W3 stacked in series between the bit line at the top and ground at the bottom, one contact per string.](figures/nor-nand.svg)

*Figure 4. NOR flash puts cells in parallel, so each can be read alone; NAND flash chains them in series, which is denser.*

In both, a cell must be erased before rewriting, erasure works on blocks, and every erase wears the cell, so controllers spread writes evenly (wear leveling) and correct bit errors with error-correcting codes.

<Quiz id="q7" />

## From chips to a memory {#chips-to-memory}

A memory is a grid of chips. Chips side by side share the address and each supplies part of the word; rows of chips add capacity. The high-order address bits feed a decoder that drives the CS inputs, so one row responds while the others keep their outputs **tri-state**, disconnected from the data lines, and the low-order address bits go to every chip to pick a location inside it. [Memory systems](/memory-systems-and-cache-basics#static-memory-systems) works this out for a 4M × 32 memory of 1M × 8 chips and adds the controller and modules.

## Interleaving {#interleaving}

Memory **modules** with their own address and data buffers can work at the same time, if the address split lets them (Figure 5). In **high-order interleaving** the top $k$ bits choose one of $2^k$ modules, as in the chip grid above. Consecutive words share a module, so a block transfer occupies one module while the rest idle; but memory can grow a module at a time, and the processor and a DMA device can use different modules at once. In **low-order interleaving** the low $k$ bits of the word address choose the module (with 4-byte words, the bits just above the 2 byte bits), so consecutive words go to consecutive modules and a block transfer keeps them all busy. All $2^k$ modules must be present.

![Top: two address layouts. High-order interleaving puts the module field at the top of the address and the word in module below it. Low-order interleaving puts the word in module at the top and the module field at the bottom. Bottom: two time bars for filling an 8-word block. One module: 1 cycle to send the address, 8 cycles for the first word, then seven steps of 4 cycles, then 1 cycle, 38 cycles in all. Four modules: 1 cycle, 8 cycles, then 4 cycles for words 0 to 3 and 4 cycles for words 4 to 7, 17 cycles in all. A scale runs from 0 to 38 cycles.](figures/interleaving.svg)

*Figure 5. High-order and low-order interleaving, and the time to fill an 8-word block from one module and from four low-order interleaved modules.*

**Problem.** A cache miss must bring in a block of 8 words. Sending the address to memory takes 1 cycle. A module takes 8 cycles to access its first word and 4 cycles for each further word, and moving a word to the cache takes 1 cycle on a bus that carries one word at a time. How long does the block take from one module, and from four low-order interleaved modules?

> [!SOLUTION] Show solution
>
> 1. One module. After the address cycle, the first word takes 8 cycles. Each later word takes 4 cycles, and its predecessor moves to the cache during that time. The last word then needs 1 more cycle:
>
>    $$
>    1 + 8 + 7 \times 4 + 1 = 38 \text{ cycles}.
>    $$
>
> 2. Four modules. Words 0 to 3 lie in modules 0 to 3, which access them in parallel in 8 cycles. The bus moves them one per cycle in the next 4 cycles, and during those 4 cycles each module accesses its second word, words 4 to 7, which then take 4 more bus cycles:
>
>    $$
>    1 + 8 + 4 + 4 = 17 \text{ cycles}.
>    $$
>
> 3. Interleaving more than halves the time. Eight modules would still need 17 cycles, because the bus moves only one word per cycle; at that point the bus is the limit.

Interleaving does not shorten a single access. With 4 banks of 100 ns and a new access every 25 ns, accesses finish at 100, 125, 150 ns and so on: eight are done by 275 ns instead of 800 ns.

## Bank conflicts {#bank-conflicts}

Low-order interleaving helps only if successive accesses reach different modules, here called banks. With $n$ banks and a stride of $s$ words, accesses reach only

$$
\frac{n}{\gcd(s, n)}
$$

banks: on 8 banks, stride 2 uses 4, stride 4 uses 2 and stride 8 only one. When a bank is needed again before it has finished, the request waits: a **bank conflict**. The program issues 32 reads, at most one per cycle, to banks busy for 8 cycles per access:

```c title="banks.c"
/* banks.c: 32 reads with a stride on low-order interleaved banks */
#include <stdio.h>
#define BUSY 8      /* a bank is busy for 8 cycles per access */
#define READS 32

static void run(int banks, int stride) {
    int free_at[8] = {0}, used[8] = {0}, nused = 0, t = 0, last = 0;
    for (int k = 0; k < READS; k++) {
        int b = (k * stride) % banks;          /* word number mod banks picks the bank */
        if (!used[b]) { used[b] = 1; nused++; }
        if (free_at[b] > t) t = free_at[b];    /* bank conflict: wait for that bank */
        free_at[b] = t + BUSY;
        last = t;
        t++;                                   /* at most one new read per cycle */
    }
    printf("%d banks, stride %d: banks in use %d, done at cycle %d\n",
           banks, stride, nused, last + BUSY);
}

int main(void) {
    int strides[] = {1, 2, 3, 4, 8};
    for (int i = 0; i < 5; i++) run(8, strides[i]);
    run(7, 8);
    return 0;
}
```

```text output-of="banks"
8 banks, stride 1: banks in use 8, done at cycle 39
8 banks, stride 2: banks in use 4, done at cycle 67
8 banks, stride 3: banks in use 8, done at cycle 39
8 banks, stride 4: banks in use 2, done at cycle 129
8 banks, stride 8: banks in use 1, done at cycle 256
7 banks, stride 8: banks in use 7, done at cycle 43
```

Strides 1 and 3 use all 8 banks and finish in 39 cycles, one read per cycle plus the last read's 8. Stride 2 halves the rate, stride 4 quarters it, and stride 8 serializes everything on one bank: 256 cycles. Power-of-two strides are common (walking down a matrix column, for instance), so a prime number of banks helps: on 7 banks, stride 8 touches all 7 and finishes in 43 cycles, a few cycles over the full rate because each bank comes round every 7 reads but stays busy for 8. Dividing by 7 is costly in hardware, so real controllers scramble the bank bits with higher address bits instead. The same reasoning applies to banks inside DRAM chips, [multibanked caches](/advanced-cache-optimizations#multibanked) and [vector processors](/data-level-parallelism#memory-banks). In Arkitek, eight reads that visit a chip's four banks in turn overlap their activates and then hit the open rows, each finishing 26 cycles after it arrives:

<ArkitekReplay input="verify/arkitek/dram-banks.json" label="Replay reads spread over four banks" />

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [Four banks](arkitek:exercise/m16-x-dram-banks) gives four reads that fall in four different banks and asks for the outcome and finishing cycle of each.
> - [Closed-page policy](arkitek:exercise/m16-x-dram-closed) asks what the second of two reads in one row costs when each access closes its row afterwards.
> - [SRAM against DRAM](arkitek:exercise/m16-x-tech-sram) asks how many times faster SRAM is than DRAM on the memory ladder.

## Practice: chips, pins and modules {#practice}

**Problem 1.** A DRAM chip has 15 address pins, shared by row and column, and 16 data pins. A row of its cell array has 16,384 cells, and the row address uses all 15 pins. How many words does a row hold, and how many column bits are there? How many rows, what capacity and organization, and how wide is a word address? Which row and column hold word 0x1234567?

> [!SOLUTION] Show solution
>
> 1. 16 data pins mean 16-bit words. A row holds $16384 / 16 = 1024 = 2^{10}$ words, so the column address has 10 bits.
> 2. The row address uses 15 bits, so there are $2^{15} = 32{,}768$ rows.
> 3. Capacity: $2^{15} \times 2^{14} = 2^{29}$ bits, 512 Mbit. Divided into 16-bit words that is 32M words, so the chip is 32M × 16, and a word address has $15 + 10 = 25$ bits.
> 4. Word 0x1234567 in 25 bits: the upper 15 bits are 100 1000 1101 0001 = 0x48D1, row 18,641; the low 10 bits are 01 0110 0111 = 0x167, column 359. Check: $18641 \times 1024 + 359 = 19{,}088{,}743 =$ 0x1234567.
> 5. The trap is to give the column 14 bits because a row has $2^{14}$ cells. The column selects a 16-bit word, so it counts words.

**Problem 2.** An 8M × 64 memory, addressed by word, is to be built either from 1M × 16 chips (design A) or from 2M × 8 chips (design B). For each, find the number of chips, rows of chips, address bits per chip and the decoder size, and locate word 0x5A0F3C.

> [!SOLUTION] Show solution
>
> 1. Design A: a row needs $64 / 16 = 4$ chips, and 8M words need $8\text{M} / 1\text{M} = 8$ rows, so $4 \times 8 = 32$ chips. A word address has 23 bits; 20 go to every chip and the top 3 to a 3-to-8 decoder.
> 2. In 23 bits, 0x5A0F3C has top bits 101, so row 5 is selected, and the chips see address 0xA0F3C.
> 3. Design B: a row needs $64 / 8 = 8$ chips and there are $8\text{M} / 2\text{M} = 4$ rows, again 32 chips. 21 bits go to every chip and the top 2 to a 2-to-4 decoder.
> 4. The top 2 bits of 0x5A0F3C are 10, row 2, and the chips see 0x1A0F3C.
> 5. Both designs use 32 chips, because both chips hold 16 Mbit; only the shape changes.

**Problem 3.** A memory of identical static chips has 64 chips, a decoder with 2 inputs whose 4 outputs are all used, 64-bit words, and 22 address inputs on each chip. What is the chip organization, how many words and bytes does the memory hold, and how wide are its word and byte addresses?

> [!SOLUTION] Show solution
>
> 1. A 2-input decoder with all outputs used selects $2^2 = 4$ rows, so each row has $64 / 4 = 16$ chips.
> 2. 16 chips supply 64 bits, so each chip supplies 4 bits. With 22 address inputs a chip has $2^{22}$ = 4M words: it is 4M × 4, 16 Mbit.
> 3. The memory holds $4 \times 4\text{M} = 16\text{M}$ words of 8 bytes, 128 MB. Check: $64 \times 16$ Mbit $= 1024$ Mbit $= 128$ MB.
> 4. A word address has $22 + 2 = 24$ bits, and a byte address 3 more, 27 bits.

**Problem 4.** An embedded board has 16-bit byte addresses and 8-bit data. Its ROM, 16 KB at 0x0000 to 0x3FFF, is made of 8K × 8 EPROMs; its RAM, 32 KB at 0x8000 to 0xFFFF, of 8K × 8 SRAMs. One decoder produces all the chip selects. How many chips are there, what are the decoder inputs and outputs, where are 0x9A3C and 0x3F00, and what happens on a read of 0x5000?

> [!SOLUTION] Show solution
>
> 1. There are 2 EPROMs and 4 SRAMs, 6 chips. A chip holds $8\text{K} = 2^{13}$ bytes, so A12 to A0 go to every chip and A15 to A13 drive a 3-to-8 decoder whose outputs each cover an 8K slot.
> 2. Outputs 0 and 1 select the EPROMs, outputs 2 and 3 are unused, and outputs 4 to 7 select SRAM 0 to SRAM 3.
> 3. 0x9A3C = 100 1 1010 0011 1100: the top bits 100 select output 4, SRAM 0, at internal address 0x1A3C.
> 4. 0x3F00 has top bits 001: output 1, EPROM 1, internal address 0x1F00.
> 5. 0x5000 has top bits 010: output 2, which selects no chip. No chip drives the data lines, so the value read is undefined. Using only A15 and A14 would be wrong, because the chips are 8K and the slots must be 8K.

**Problem 5.** An 8 GB byte-addressable, little-endian memory with 64-bit words is built from 2 Gbit DRAM chips organized as 256M × 8, 16 chips per DIMM (a dual in-line memory module, a small board of chips). Each chip has 32,768 rows. How many chips, rows of chips and DIMMs are there, how does a byte address divide into fields, and where is the byte at address 0x1_6F3C_2A9D?

> [!SOLUTION] Show solution
>
> 1. 8 GB is 64 Gbit, so $64 / 2 = 32$ chips. A row of chips supplies 64 bits, so it has 8 chips, and there are 4 rows; at 16 chips per DIMM there are 2 DIMMs of 2 rows each.
> 2. $8\text{ GB} = 2^{33}$ bytes, so the address has 33 bits. The low 3 bits pick the byte in the word, the next 28 bits ($256\text{M} = 2^{28}$) go to every chip, and the top 2 bits pick the row of chips. Inside a chip, 32,768 rows take 15 bits and the column 13: $2 + 15 + 13 + 3 = 33$.
> 3. Chip $j$ of a row drives data lines $D_{8j+7}$ to $D_{8j}$. In little-endian order the byte with the lowest address is the least significant byte of the word, on $D_7$ to $D_0$, so the byte whose low 3 address bits equal $j$ comes from chip $j$. The low 3 address bits never reach a chip; they only pick one of the 8 byte lanes.
> 4. For 0x1_6F3C_2A9D the low bits are 101, byte 5, chip 5 on lines $D_{47}$ to $D_{40}$. The top bits are 10, row of chips 2, the first row on DIMM 1. The middle 28 bits give DRAM row 28,476 (sent with RAS) and column 1363 (sent with CAS).
> 5. Check: $2 \times 2^{31} + (28476 \times 8192 + 1363) \times 8 + 5$ is 0x1_6F3C_2A9D.

Next, [memory systems](/memory-systems-and-cache-basics) puts these chips under a memory controller and places a small SRAM cache between the processor and the DRAM.

## Sources {#sources}

- Carl Hamacher, Zvonko Vranesic, Safwat Zaky and Naraig Manjikian, *Computer Organization and Embedded Systems*, chapter on the memory system: semiconductor RAM, read-only memories and memory interleaving.
- John L. Hennessy and David A. Patterson, *Computer Architecture: A Quantitative Approach*, chapter on memory hierarchy design, section on memory technology.
- JEDEC standards for DDR4 and DDR5 SDRAM, for bank counts, burst lengths, refresh timings and speed grades.
