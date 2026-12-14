---
title: "Watching a Computer Work: Using the Arkitek Workbench"
slug: "arkitek-the-architecture-workbench"
date: "2026-12-13"
updated: "2026-12-13"
description: "Arkitek is a computer-organization workbench in the browser that runs the machines of this series one step at a time. This chapter shows how to use its topics, labs, lessons, exercises, challenges and courses next to the chapters, and explains why the series teaches RISC-V."
tags: [computer-architecture, arkitek, risc-v, simulator, instruction-set, pipeline, cache, locality]
series: "coa"
series_order: 3
teaches: [arkitek-workbench, arkitek-labs, arkitek-exercises, risc-v-as-teaching-isa]
mentions: [fetch-execute-cycle, processor-registers-pc-ir-mar-mdr, register-transfer-notation, stored-program-concept, temporal-locality, spatial-locality, cache-hit-miss, assembly-line-idea, operand-forwarding, stall-and-bubble, r-i-j-formats, risc-vs-cisc, load-store, condition-codes-vs-compare-and-branch, fixed-vs-variable-length, x86-64-variable-length, mips-registers, delayed-branch, twos-complement, c-to-machine-code]
prerequisites: [introduction-to-computer-organization-and-architecture, memory-and-io-around-the-processor]
merged_from: []
---

The first two chapters described a computer in still pictures: a program counter that points at the next instruction, an instruction register that holds the current one, a cache that keeps recently used data close to the processor. A still picture shows one moment. The interesting part of a machine is what happens over the next forty cycles, or what changes when one mechanism is switched off.

Arkitek is a workbench in the web browser, written by the author of this series, that runs those machines a step at a time and draws every value as it moves. This chapter shows how its topics, labs, lessons, exercises, challenges and courses fit next to the chapters ahead, runs one small program through three of its machines, and explains why this series, like Arkitek, teaches the RISC-V instruction set.

**Prerequisites:** [What a Computer Is](/introduction-to-computer-organization-and-architecture) for the processor registers and the fetch-execute cycle, and [Memory and I/O Around the Processor](/memory-and-io-around-the-processor) for locality and caches.

## Arkitek in one page {#what-arkitek-is}

Open https://arkitek.jyotiprakash.org in a desktop browser, a tablet or a phone. Arkitek is one web page. There is nothing to install and no account, and nothing you type is sent anywhere: your programs, setups, answers and progress stay in the browser's own storage.

The bar along the top has five entries. **Topics** lists every idea the workbench can play, **Learn** holds the lessons and exercises, **Courses** the guided paths, **Labs** the machines you set up yourself, and **Challenges** the design problems. A projector mode (Shift+P) enlarges the type for a classroom. On a phone the picture fits the screen, and the setup and the definitions fold away under it.

Under the page are engines, small programs that each model one part of a computer and record every step they take:

- a RISC-V assembler, disassembler and instruction-set simulator for the 64-bit base instructions and the multiply, atomic and floating-point extensions, with the privileged modes that exceptions and virtual memory need;
- every common adder, multiplier and divider as a logic circuit, and IEEE 754 floating point in every format and rounding mode;
- datapaths built from one, two or three internal buses, the single-cycle and multicycle datapaths, and control units as tables, equations, logic circuits or microprograms;
- the five-stage pipeline with forwarding, hazard detection and branch prediction, a dual-issue pipeline, and a dynamically scheduled machine with a reorder buffer;
- caches of any shape and policy, page tables and translation buffers, snooping multiprocessors, a vector unit and a model of a GPU;
- the performance equation, Amdahl's law, power and the cost of a chip.

Every picture is drawn from an engine's record of what it did, so a sentence under the picture such as "the branch is taken" quotes values the engine computed. The same input always gives the same run. The engines are tested against outside references: the encodings against the GNU assembler, whole programs instruction by instruction against spike (the reference RISC-V simulator), the official RISC-V test suite, and floating point against TestFloat, so the values on the screen are those a correct machine computes.

![Arkitek's material as a diagram. A course is a path through one part, made of lessons. A lesson runs topics, opens labs and ends with exercises. Challenges use the same machines.](figures/arkitek-map.svg)
*Figure 1. How Arkitek's material fits together, with the number of each kind.*

## Topics: one idea, played a step at a time {#topics}

A topic is one picture of one idea, with inputs you can change. There are 308 of them in 91 families, grouped into 23 parts that follow the usual order of a course in computer organization: computers and performance first, then instructions, numbers and arithmetic, datapaths and control, pipelines, memory, and parallel machines.

A topic page has a short description, a row of inputs with a **Run** button, the stage with the picture, a sentence under the picture saying what the current step did, and controls to step, play (Space) and scrub. The panel beside the stage has two tabs, **Definition**, which defines the idea and links to the topics around it, and **Steps**. With predictions on, the topic stops before some steps and asks what comes next before it shows you. **Quiz** (Q) asks a few questions on the topic, and **Share** copies a link that opens the topic with your inputs.

### Worked example: the fetch, step by step {#fetch-example}

[The first chapter](/introduction-to-computer-organization-and-architecture#fetch-execute) described the fetch in register-transfer notation: the program counter goes to the memory address register, memory returns the word into the memory data register, and the word moves into the instruction register while the program counter advances by 4. The topic "The fetch, step by step" plays exactly that on a processor whose registers share one internal bus, so only one value can travel at a time.

Its default input fetches the second instruction of a small program, at address 4, from a memory that needs one extra cycle to answer (one wait state). The steps are named T1, T2 and T3, as the control unit counts them:

| Step | Transfer | What happens |
|---|---|---|
| T1 | `MAR ← [PC]`, Read, `Z ← [PC] + 4` | PC (4) goes out to MAR and a read starts; the ALU computes 8 into its output register Z |
| T2, held | wait for MFC | memory has not answered, so the step is held and nothing is written |
| T2 | `PC ← [Z]`, `Y ← [Z]`, MDR ← the word | memory signals that it is done (MFC); PC becomes 8 and MDR takes the word |
| T3 | `IR ← [MDR]` | the instruction `Add R2, R1, R1` lands in IR |

The fetch takes 4 cycles: 3 steps and 1 held cycle. When it ends, IR holds the add and PC already points at the next instruction, 8. Y and Z are the temporary registers that a one-bus processor needs around its ALU, since the ALU's two inputs and its output cannot all use the bus in the same cycle; [the chapter on bus datapaths](/datapath-and-control#one-bus) explains them.

<ArkitekReplay input="verify/arkitek/fetch.json" label="Replay this fetch in Arkitek" />

Play it, then step back and forth over T2. The held cycle is the point of the example: a slower memory adds held cycles to every fetch, and the step counter waits on the memory's "done" signal instead of on a fixed count. Change **Wait states** and press **Run** to see the fetch stretch.

This machine runs Arka, a small instruction set the author designed in the classic register-transfer style for Arkitek's bus machines. The section [Arka for the bus machines](#arka) explains why it exists; everywhere else Arkitek runs RISC-V.

> [!ARKITEK] Practice in Arkitek
> - [The fetch, step by step](arkitek:topic/bus-fetch1): set three wait states and count the cycles before you press play.
> - [Under the covers: the five components](arkitek:topic/five-components) shows which part of the machine works at each step of a tiny program.
> - [The fetch in three steps](arkitek:lesson/bus11-fetch) is the lesson around this topic, with a prediction at each step.
> - [Held cycles](arkitek:exercise/bus11-x-wait-held) asks for the held cycles of a fetch and checks your answer.

<Quiz id="q1" />

## Labs: a machine you set up yourself {#labs}

A topic plays prepared inputs. A lab gives you the whole machine. There are 21 labs, one for each machine of the course, and they share one layout. On the left, the **Setup** panel holds the presets (ready-made examples), the program or numbers to run, and the options of the machine, with **Run** at the bottom (R, or Ctrl+Enter in the program editor). On the right is the stage, narrated step by step like a topic, and under it the results in tabs such as **Tables** and **Metrics**. **Share** copies a link that carries the whole setup inside it.

| Lab | What you set up | Chapters it goes with |
|---|---|---|
| [Instruction lab](arkitek:lab/instruction) | a RISC-V program, run instruction by instruction | instruction sets and addressing |
| [Toolchain lab](arkitek:lab/toolchain) | two or three source files, assembled, linked and loaded | instruction sets |
| [Number lab](arkitek:lab/numbers) | a number in every representation at any width | numbers and signed arithmetic |
| [Performance bench](arkitek:lab/performance) | the performance equation, Amdahl's law, power and chip cost | performance |
| [Bus datapath lab](arkitek:lab/bus) | an Arka program on one, two or three buses | datapaths and control |
| [Multi-stage lab](arkitek:lab/multistage) | the five-step Arka machine with its stage registers | datapaths and control |
| [Control-unit studio](arkitek:lab/studio) | your own control unit, tested against a reference | hardwired and microprogrammed control |
| [Datapath lab](arkitek:lab/datapath), [Control lab](arkitek:lab/control) | control signals set by hand, control in six forms | the single-cycle datapath |
| [Pipeline lab](arkitek:lab/pipeline) | forwarding, hazard detection, branch handling, latencies | pipelining and hazards |
| [Multiple-issue lab](arkitek:lab/multiissue) | dual-issue packets, or a dynamically scheduled machine | instruction-level parallelism |
| [Cache lab](arkitek:lab/cache) | one to three levels of cache, fed by a program or a trace | caches |
| [Virtual memory lab](arkitek:lab/vm), [Dependability lab](arkitek:lab/dependability) | page tables, a TLB and faults; Hamming codes and RAID | virtual memory and storage |
| [Adder lab](arkitek:lab/adder), [Multiplier lab](arkitek:lab/multiplier), [Divider lab](arkitek:lab/divider), [Floating-point lab](arkitek:lab/float) | any algorithm at any width or format | computer arithmetic |
| [Coherence lab](arkitek:lab/coherence), [Parallel lab](arkitek:lab/parallel), [GPU lab](arkitek:lab/gpu) | cores with MSI states, SIMD and vectors, warps | parallel machines |

### Worked example: adding four numbers {#instruction-lab}

The program used for the rest of this chapter adds four numbers kept in memory. In C it is a loop over an array:

```c title="sum.c"
#include <stdio.h>

int sum(const int *a, int n)
{
    int s = 0;

    for (int i = 0; i < n; i++)
        s += a[i];
    return s;
}

int main(void)
{
    int nums[4] = {3, 5, 7, 9};

    printf("sum = %d\n", sum(nums, 4));
    return 0;
}
```

```text output-of="sum.c"
sum = 24
```

Here is the same loop written by hand in RISC-V assembly. You do not need to know RISC-V yet; the comments say what each line does, and [the instruction set chapters](/demystifying-instruction-set-architecture#first-program) teach the instructions properly.

```asm title="sum.s"
# add up four numbers kept in memory
        .data
nums:   .word   3, 5, 7, 9
        .text
        .globl  main
main:   la      t0, nums        # t0 = address of nums
        li      t1, 4           # t1 = how many are left
        li      a0, 0           # a0 = running sum
loop:   lw      t2, 0(t0)       # t2 = the next number
        add     a0, a0, t2      # add it to the sum
        addi    t0, t0, 4       # step to the next word
        addi    t1, t1, -1      # one fewer left
        bnez    t1, loop        # repeat while any are left
        ret                     # return a0 = 24 to the caller
```

The names `t0`, `t1`, `t2` and `a0` are registers. `lw` (load word) copies 4 bytes from memory into a register, `add` and `addi` add two registers or a register and a constant, and `bnez` (branch if not equal to zero) jumps back to `loop` while `t1` is not zero. A function returns its result in `a0`, so the program ends with the sum there.

Paste it into the Instruction lab, or open the replay below, and press **Run**. The stage shows the instruction about to run with its 32 bits coloured by field, all 32 registers with their values, the stack and a console. Step through it and watch `t0` advance by 4, `t1` count down and `a0` grow: 3, then 8, 15 and 24.

<ArkitekReplay input="verify/arkitek/sum.json" label="Run this program in the Instruction lab" />

![The Instruction lab at step 10 of 26: the bnez instruction's 32 bits coloured by field, the registers with t0, t1, t2 and a0 holding their values after one pass, the stack, and the narration saying that 3 is not 0 so the branch is taken.](figures/arkitek-instruction-lab.png)
*Figure 2. The Instruction lab after the first pass of the loop: `t1` is 3, so `bnez` jumps back. Screenshot from Arkitek, arkitek.jyotiprakash.org.*

Figure 2 stops at step 10, just after the first pass. `a0` and `t2` hold 3, `t1` holds 3 numbers still to add, and `t0` points 4 bytes past the start of `nums`. The registers are shown 64 bits wide because Arkitek runs the 64-bit version of RISC-V; a small value has many leading zeros.

The **Metrics** tab sums up the run: 25 instructions executed, 4 loads, 3 of the 4 branches taken, and the exit code 24, which is the value in `a0` when `main` returns. The count is easy to check by hand. The three setup lines are four instructions, because `la` is a pseudoinstruction the assembler expands into two. The loop body is 5 instructions and runs 4 times, which makes 20, and `ret` is one more:

$$
4 + 5 \times 4 + 1 = 25 .
$$

The **Tables** tab breaks the 25 instructions into classes: 11 immediate ALU instructions (44%), 4 register ALU instructions, 4 loads and 4 branches (16% each), and one `auipc` and one `jalr` (4% each), the halves of `la` and `ret`. An instruction mix like this is the starting point of [the performance equation](/the-cpu-performance-equation).

In the setup, **Machine** chooses a simple machine, which ends the program when `main` returns, or a bare one that starts in the most privileged mode, as a real board does. **Check the calling convention** flags a function that breaks the rules on saved registers or the stack.

> [!REALRUN] On a real machine
> GCC compiled the `sum` function of `sum.c` for 64-bit RISC-V at `-O1`. With the assembler directives removed, this is its whole output for `sum`:
>
> ```asm
> sum:
> 	ble	a1,zero,.L4
> 	mv	a5,a0
> 	slli	a1,a1,2
> 	add	a3,a0,a1
> 	li	a0,0
> .L3:
> 	lw	a4,0(a5)
> 	addw	a0,a4,a0
> 	addi	a5,a5,4
> 	bne	a5,a3,.L3
> 	ret
> .L4:
> 	li	a0,0
> 	ret
> ```
>
> The loop at `.L3` is the hand-written loop with one change: instead of counting down, the compiler computes the address just past the last element (`a0 + 4n`, with `n` shifted left by 2) and loops until the pointer reaches it. It also uses `addw`, a 32-bit add, because `int` is 32 bits wide even on a 64-bit processor. Run on the same machine under an emulator, the program printed `sum = 24`.

<Quiz id="q2" />

<Quiz id="q3" />

## Switching a mechanism off: the Pipeline lab {#compare-runs}

The most useful thing a workbench can do is run the same program twice with one difference. A real processor does not let you switch off one of its parts, but Arkitek's labs do.

A pipelined processor overlaps instructions the way an assembly line overlaps cars: while one instruction executes, the next is being decoded and the one after that fetched. The textbook pipeline has five stages, fetch (IF), decode and register read (ID), execute (EX), memory access (MEM) and write-back (WB). Overlap causes a problem when an instruction needs a value that an instruction one or two places ahead of it has computed but not yet written to its register. In our loop, `add` needs the `t2` that `lw` has only just loaded, and `bnez` needs the `t1` that `addi` has only just decremented. The pipeline must then hold the waiting instruction back for a cycle or two; such a lost cycle is a stall. *Forwarding* shortens the wait: extra wires pass a result straight from a later stage back to the ALU's inputs, before it reaches the register file.

Run `sum.s` in the Pipeline lab with its default setup, which has forwarding on:

<ArkitekReplay input="verify/arkitek/sum-pipe-fwd.json" label="Run the loop on the pipeline in Arkitek" />

Then switch off the two forwarding paths in the setup and press **Run** again. The lab draws the pipeline diagram, one row per instruction and one column per cycle, and the Metrics tab gives the totals:

| | Forwarding on | Forwarding off |
|---|---|---|
| Instructions | 25 | 25 |
| Cycles | 42 | 56 |
| Data stalls | 4 | 18 |
| Cycles per instruction | 1.68 | 2.24 |

The program and its 25 instructions are the same; only the waiting changes. With forwarding, the only data stall in each pass is the `add` waiting one cycle for its load, 4 stalls in all. Without forwarding, both `add` and `bnez` wait two cycles in every pass, which is 16, and the second half of `la` waits two cycles at the start, which makes 18. In the first pass `add` also needs the `a0` written by `li`, and the same two stall cycles cover that wait. The other 13 cycles are the same in both runs: filling the pipeline at the start, the instructions fetched after each taken branch and then thrown away, and the end of the program. In both cases

$$
\text{cycles} = 25 + \text{data stalls} + 13 ,
$$

and dividing by the 25 instructions gives the cycles per instruction, $42/25 = 1.68$ and $56/25 = 2.24$. Without forwarding this loop takes a third longer.

You do not need to follow every stall yet. [Pipelining: the basic idea](/towards-pipelining) builds the pipeline, [Data Dependencies](/delving-deeper-into-the-mips-pipeline#forwarding) derives exactly these stalls, and [Memory and Branch Delays](/memory-and-branch-delays#static-schemes) explains the thrown-away instructions. When you reach those chapters, this run will be waiting for you with its diagram.

> [!DEEPER] Going deeper
> Stall counts depend on a convention about the register file. Arkitek's pipeline writes a register in the first half of the WB cycle and reads registers in the second half of ID, so an instruction can read in ID a value written in that same cycle. Some textbooks draw the register file without [this split](/delving-deeper-into-the-mips-pipeline#split-cycle) and count one more stall for some dependences. Where a later chapter follows such a convention, it says so and gives Arkitek's count beside its own, so that the replay and the page can be compared.

<Quiz id="q4" />

## Watching locality in the Cache lab {#cache-locality}

[The second chapter](/memory-and-io-around-the-processor#locality) argued that caches work because programs have locality: they reuse data they touched recently (temporal locality) and touch data next to what they touched before (spatial locality). The Cache lab shows it hit by hit.

Take an array of 16 four-byte words starting at address `0x1000`, and read all of it twice, in order, as a loop that sums the array twice would. Feed those 32 addresses to a small cache: 256 bytes, direct-mapped, with blocks of 16 bytes, so each block holds 4 words. In Arkitek's default timing, a hit costs 1 cycle and a miss costs 100 cycles more to fetch the block from memory, 101 in all.

<ArkitekReplay input="verify/arkitek/locality.json" label="Replay this trace in Arkitek's Cache lab" />

The first read of each block misses, because the cache has never seen it, and brings in the whole block. The next three reads in that block hit: that is spatial locality. In the second pass every read hits, because all 4 blocks are still in the cache: that is temporal locality. Of the 32 reads, 4 miss and 28 hit, a hit rate of 87.5%. Arkitek labels the 4 misses [*compulsory*](/caching-and-performance-of-cpus#three-cs), the misses no cache can avoid on first use.

![Two rows of 16 cells for the two passes over the array. In the first pass, reads 1, 5, 9 and 13 miss and the rest hit; in the second pass all 16 hit. Brackets group the cells into four blocks of 16 bytes.](figures/locality-trace.svg)
*Figure 3. The 32 reads: one miss per block in the first pass, then hits.*

The average time per read follows directly:

$$
\frac{28 \times 1 + 4 \times 101}{32} = \frac{432}{32} = 13.5 \text{ cycles}.
$$

Four misses out of 32 still cost far more than the 28 hits together, which is why the later chapters care so much about the miss rate. This average is the average memory access time of [the second chapter](/memory-and-io-around-the-processor#hits-and-misses). [Cache Mapping](/cache-mapping) explains how an address picks its place in the cache, and [Cache Performance](/caching-and-performance-of-cpus#two-levels) extends the formula to several levels.

Now change the access pattern. Suppose the loop reads one word out of every 16 bytes instead of every word: 16 reads from `0x1000` with a stride of 16 bytes, and then the same 16 reads again. How many reads hit, and what is the average time per read?

> [!SOLUTION] Show solution
> 1. Each read now falls in a different 16-byte block, so the first pass touches 16 different blocks. Every one of those reads is a first use, so all 16 miss.
> 2. The 16 blocks cover $16 \times 16 = 256$ bytes, exactly the size of the cache, and consecutive blocks go to consecutive places in a direct-mapped cache, so none of them pushes another out. All 16 reads of the second pass hit.
> 3. That makes 16 misses and 16 hits out of 32 reads, a hit rate of 50%.
> 4. The average time per read is
>
> $$
> \begin{aligned}
> \frac{16 \times 1 + 16 \times 101}{32} &= \frac{1632}{32} \\
> &= 51 \text{ cycles}.
> \end{aligned}
> $$
>
> The same number of reads takes almost four times as long, because spatial locality is gone: each block is fetched for one word. Arkitek's Cache lab reports the same 16 compulsory misses and 51 cycles.

> [!ARKITEK] Practice in Arkitek
> - [Locality, seen on a program](arkitek:topic/mem-locality) draws a RISC-V program's addresses over time, so the loops and array walks show up as bands and diagonals.
> - [Locality](arkitek:lesson/m16-locality) is the short lesson on both kinds of locality.
> - [Which locality?](arkitek:exercise/m16-x-loc-kind) asks you to name the locality an access pattern uses.
> - [A stride of one block](arkitek:exercise/m16-x-loc-stride) is the worked problem above with other numbers.

<Quiz id="q5" />

## Lessons, exercises, challenges and courses {#learning-material}

Topics and labs are the machines. The rest of Arkitek is teaching material built on them, organized as Figure 1 shows.

- **Lessons.** There are 236 lessons in 77 chapters, each a few minutes long. A lesson opens with a question, runs topics at the frames that matter, asks you to predict before it explains, opens a lab already set up where that helps, and ends with a recap and its exercises.
- **Exercises.** There are 809 exercises of 105 kinds, each checked the moment you answer: encode or decode an instruction, write a procedure that keeps the calling convention, give the flags of an addition, fill in a Booth step table, round a value in each mode, fill in a pipeline diagram, split an address into tag, index and offset, walk a page table, follow the states of a coherence protocol, and many more. Each exercise has three hints, the last of which is a worked answer, and a wrong answer gets a message saying what went wrong.
- **Challenges.** There are 39 challenges, each a target to reach within limits and scored on hidden cases: the smallest adder that meets a delay budget, a loop rescheduled to run in fewer cycles, a branch predictor in a fixed number of bits, a cache that brings the miss rate down. Scores are kept on your own device.
- **Courses and tours.** There are 23 courses, one per part, each a path through the part's topics with lessons and exercises on the way, and 23 guided tours.

The chapters of this series link into Arkitek in three ways, and each later chapter uses all three.

1. A **replay button**, like the four in this chapter, opens a worked example of the chapter in Arkitek with exactly the chapter's inputs. The numbers the chapter prints are the numbers Arkitek computes for that input.
2. A **Practice in Arkitek** box at the end of a major section lists two to four topics, lessons, exercises or labs, each with what to do there.
3. At most one **screenshot** per chapter, like Figure 2, where seeing Arkitek's own picture helps. The chapter's own figures do the teaching.

<Quiz id="q6" />

A good routine per section is replay, change one input, practise, then answer the questions; the challenges fit best after the design chapters.

### How Arkitek's parts line up with the chapters {#series-map}

Arkitek follows the order of the common textbook course, which starts with performance and instructions. This series starts with numbers and the instruction set and puts arithmetic after memory. The table maps one onto the other.

| Chapters of this series | Arkitek parts | Labs |
|---|---|---|
| [Numbers](/numbers-in-a-computer), [signed arithmetic](/signed-number-arithmetic) | 5, 6 | Number, Adder |
| [Instruction sets](/demystifying-instruction-set-architecture), [formats](/mips-instruction-set-architecture), [addressing modes](/addressing-modes) | 3, 4 | Instruction, Toolchain |
| [Performance](/the-cpu-performance-equation) | 2 | Performance bench |
| [Bus datapaths and control](/instruction-execution-and-the-datapath) | 11, 12, 13 | Bus datapath, Multi-stage, Control-unit studio |
| [The single-cycle datapath](/mips-single-cycle-datapath) | 14, 15 | Datapath, Control |
| [Pipelining](/towards-pipelining) to [dynamic scheduling](/instruction-level-parallelism) | 16, 17, 18 | Pipeline, Multiple-issue |
| [Memory](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory) to [virtual memory](/virtual-memory) | 19, 20, 21 | Cache, Virtual memory, Dependability |
| [Arithmetic units](/computer-arithmetic-from-fast-adders-to-floating-point) to [floating point](/floating-point-arithmetic) | 6 to 10 | Adder, Multiplier, Divider, Floating-point |
| [Parallel machines](/data-level-parallelism) | 22, 23 | Coherence, Parallel, GPU |

Two groups of chapters have little in Arkitek. For buses, interfaces and I/O standards it has the interrupt sequence on the bus machines but no model of USB or PCI Express, and the embedded-systems and Verilog chapters have no Arkitek part at all.

> [!ARKITEK] Practice in Arkitek
> - [Computers and their abstractions](arkitek:course/abs1-course) is the first course; follow it to see how a course strings topics, lessons and exercises together.
> - [The five components, and a look inside](arkitek:lesson/abs1-parts) is a lesson on the ground of the first chapter.
> - [Measure the message](arkitek:challenge/isa3-ch-strlen) asks for a string-length routine in as few instructions as you can manage; try it after the instruction-set chapters.

## Why this series uses RISC-V {#why-risc-v}

To show real instructions, a course has to pick one instruction set. Instruction sets differ in details that matter a great deal on an exam and in an interview: how long an instruction is, how many registers there are, how a branch decides. This series uses RISC-V, the instruction set Arkitek runs, so that every example of assembly, encoding, datapath and pipeline in the chapters can be replayed.

RISC-V was designed at the University of California, Berkeley, starting in 2010, as a clean instruction set for research and teaching that could also be used in real products. Several properties make it a good teaching choice.

1. **It is open.** Anyone may implement RISC-V without a licence or a royalty, so the free tools are complete: GCC and LLVM compile for it, QEMU and spike simulate it, and real chips range from microcontrollers to application processors.
2. **The base is small.** The 32-bit base integer set, RV32I, has 40 instructions. Everything else comes in named extensions: M for multiply and divide, A for atomic operations, F and D for floating point, C for 16-bit compressed instructions, V for vectors. A course can teach the base completely and add extensions where a chapter needs them. RV64I, the 64-bit base that Arkitek runs, keeps almost every RV32I encoding, widens the registers to 64 bits and adds a few instructions for 32-bit words, such as the `addw` in the compiled loop.
3. **Its encoding is regular.** Every base instruction is 32 bits long, in one of six formats, and the register fields [sit in the same bit positions](/mips-instruction-set-architecture#riscv-formats) in every format that has them (Figure 4). The hardware can therefore start reading registers before it has decoded which instruction it has. The sign bit of every constant is bit 31, so sign extension can also start early.
4. **It has none of the older complications.** There are no condition codes: a branch compares two registers itself, as `bnez t1, loop` does. There is no branch delay slot, the rule in older instruction sets that the instruction after a branch always runs. Register `x0` always reads as zero, which gives several pseudoinstructions for free: `li t1, 4` is really `addi t1, x0, 4`.
5. **It is [load-store](/demystifying-instruction-set-architecture#risc-vs-cisc).** Only loads and stores (and the atomic read-modify-write instructions of the A extension) touch memory; ordinary arithmetic works on registers. That is the discipline of every simple pipeline in this series.

![The six RISC-V instruction formats R, I, S, B, U and J, 32 bits each, with the rd, rs1 and rs2 fields shaded and lined up in the same columns in every format.](figures/riscv-formats.svg)
*Figure 4. The six RISC-V formats. The register fields and the opcode keep their places in every format.*

<Quiz id="q7" />

### Reading an encoding {#reading-an-encoding}

The Instruction lab shows the 32 bits of every instruction, and the bits are worth reading once now. Take `add a0, a0, t2` from the loop. It is an [R-format](/mips-instruction-set-architecture#encode-r) instruction, and `a0` and `t2` are the conventional names of registers 10 and 7. The fields, from bit 31 down, are funct7 = 0, rs2 = 7, rs1 = 10, funct3 = 0, rd = 10, and the opcode 0110011 (51), which means register-register arithmetic. Written out and grouped in fours, the bits read as the hexadecimal word `0x00750533`.

![The 32 bits of add a0, a0, t2: funct7 0000000, rs2 00111, rs1 01010, funct3 000, rd 01010, opcode 0110011, then grouped in fours as 0, 0, 7, 5, 0, 5, 3, 3, which is 0x00750533.](figures/add-encoding.svg)
*Figure 5. One instruction, field by field and as a hexadecimal word.*

One more is worth a look: `addi t1, t1, -1` is the word `0xfff30313`. Its 12-bit constant field is all ones, `111111111111`, which read as an unsigned number is 4095 and read in two's complement is $-1$. [The next chapter](/numbers-in-a-computer#reading-signed) explains why the same bits mean both.

> [!REALRUN] On a real machine
> The hand-written `sum.s`, assembled by the GNU assembler, linked and run under QEMU's 64-bit RISC-V emulator, exits with status 24. The GNU disassembler shows the same words as Arkitek for every instruction whose bits do not depend on where the program is loaded (only `auipc` and the `addi` after it, the two halves of `la`, differ, because `nums` sits at another address):
>
> ```text
> 00000000000104f4 <main>:
>    104f4:  00077297   auipc  t0,0x77
>    104f8:  b1428293   addi   t0,t0,-1260 # 87008 <__DATA_BEGIN__>
>    104fc:  00400313   li     t1,4
>    10500:  00000513   li     a0,0
>
> 0000000000010504 <loop>:
>    10504:  0002a383   lw     t2,0(t0)
>    10508:  00750533   add    a0,a0,t2
>    1050c:  00428293   addi   t0,t0,4
>    10510:  fff30313   addi   t1,t1,-1
>    10514:  fe0318e3   bnez   t1,10504 <loop>
>    10518:  00008067   ret
> ```

### RISC-V beside MIPS, ARM and x86 {#isa-comparison}

Many textbooks and courses teach MIPS, an older instruction set from the same family of designs, and three chapters of this series still carry MIPS in their titles because they set it beside RISC-V. The two are close: both have 32 registers with register 0 fixed at zero, fixed 32-bit instructions, load-store arithmetic, and branches that compare registers. Where they differ, RISC-V removed things that complicate a pipeline or an encoding.

| | RISC-V (RV64I) | MIPS32 | ARM (AArch64) | x86-64 |
|---|---|---|---|---|
| Instruction length | 32 bits (16 with C) | 32 bits | 32 bits | 1 to 15 bytes |
| Integer registers | 32, `x0` is zero | 32, `$zero` is zero | 31, plus a zero register | 16 |
| How a branch decides | compares two registers | compares two registers | condition flags | condition flags |
| Branch delay slot | no | yes | no | no |
| Base formats | R, I, S, B, U, J | R, I, J | many | variable |
| Licence | open | licensed | licensed | licensed |

The chapters convert the classic MIPS examples to RISC-V and say in a sentence where MIPS does something differently, for instance where it encodes a jump target or what [its delay slot](/memory-and-branch-delays#delayed-branch) changes in a pipeline. ARM and x86 appear the same way, as short comparisons.

<Quiz id="q8" />

### Arka for the bus machines {#arka}

One group of chapters needs something RISC-V deliberately lacks. The chapters on [bus datapaths and control](/instruction-execution-and-the-datapath) study processors in which an instruction runs as a sequence of control steps, one register transfer at a time, and in which an add may take its operand straight from memory through an addressing mode such as [autoincrement](/addressing-modes#autoincrement). RISC-V was designed for pipelines: its arithmetic instructions never take an operand from memory, and it has no addressing modes beyond register plus offset.

For those machines Arkitek uses Arka, a 32-bit teaching instruction set of its own in the classic register-transfer style. Its core is load-store like RISC-V, so every Arka machine can run it, and it adds memory operands and addressing modes that only the bus machines accept. The same Arka program runs on the one-, two- and three-bus machines, on a five-step machine with registers between the steps, and under a control unit you design yourself. The fetch earlier in this chapter was Arka; everything else in Arkitek is RISC-V.

> [!ARKITEK] Practice in Arkitek
> - [Six formats, and fields that never move](arkitek:lesson/isa3-formats) is the lesson behind Figure 4.
> - [One function in three instruction sets](arkitek:topic/tc-isa-compare) runs one function as RISC-V, as a load-store rival and as a register-memory machine, and compares their counts.
> - [Encode a subtraction](arkitek:exercise/isa3-x-enc-sub) asks for the 32 bits of a `sub` and checks them.
> - [An instruction set built for pipelines](arkitek:lesson/pip13-isa) shows what the fixed fields buy a pipeline.

## Where Arkitek differs from a real machine {#limits}

Arkitek's machines are teaching models, and a few differences are worth keeping in mind when its numbers are set beside a real computer.

- **Cycles are model cycles.** The pipeline is the textbook five-stage pipeline and the cache has a fixed 1-cycle hit and 100-cycle miss unless you change them. A laptop's processor issues several instructions per cycle, executes them out of order and has three levels of cache, so its timings for `sum.c` look nothing like 42 cycles. The chapters that measure real machines say so and show the measurement in a separate box.
- **Misaligned accesses trap.** A load of a word from an address that is not a multiple of 4 traps by default, as on many simple cores; the Instruction lab has a switch for it. Real RISC-V processors differ on this point.
- **Running at most a few thousand instructions.** The Instruction lab stops after 5000 instructions unless you raise the limit, so that a loop that never ends does not hang the page.

One exercise to finish. Change the loop to add six numbers, `3, 5, 7, 9, 11, 13`, by changing the data line and the count in `li t1, 4`. Work out by hand how many instructions the Instruction lab will report and what the exit code will be, then run it and check.

> [!SOLUTION] Show solution
> 1. The setup is still four instructions (`la` is two, then two `li`), and `ret` is still one.
> 2. The loop body of 5 instructions now runs 6 times:
>
> $$
> 4 + 5 \times 6 + 1 = 35 \text{ instructions}.
> $$
>
> 3. The exit code is the sum left in `a0`: $3 + 5 + 7 + 9 + 11 + 13 = 48$.
> 4. The Instruction lab reports 35 instructions executed and exit code 48.

The [next chapter](/numbers-in-a-computer) turns to how those numbers are stored, and the bits in the register display will start to make sense one by one.
