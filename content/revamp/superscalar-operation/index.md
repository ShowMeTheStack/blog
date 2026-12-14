---
title: "Superscalar Operation, Out-of-Order Completion and Speculation"
slug: "superscalar-operation"
date: "2026-12-13"
updated: "2026-12-13"
description: "A superscalar processor starts several instructions in each clock cycle in separate execution units, so its CPI can fall below 1. This chapter builds one step by step: two instructions per cycle, speculation past branches, results that complete out of order, precise exceptions, register renaming and in-order commitment, and then measures the instructions per cycle of a real core."
tags: ["computer-architecture", "pipelining", "superscalar", "out-of-order-execution", "speculation", "vliw", "risc-v"]
series: "coa"
series_order: 22
teaches: ["multiple-issue", "out-of-order-completion", "precise-vs-imprecise-exceptions", "speculative-execution", "vliw-vs-superscalar", "cisc-pipelines-micro-ops", "measured-ipc"]
mentions: ["reservation-stations", "register-renaming", "reorder-buffer", "in-order-commit", "dynamic-scheduling", "static-scheduling", "raw-war-waw", "two-bit-saturating-counter", "misprediction-cpi", "split-cycle-register-file", "autoincrement-autodecrement", "condition-codes-vs-compare-and-branch", "risc-vs-cisc", "performance-equation", "word-alignment"]
prerequisites: ["branch-prediction", "pipeline-performance", "delving-deeper-into-the-mips-pipeline"]
merged_from: []
---

Every pipeline in the chapters so far starts at most one instruction per clock cycle, so even with perfect forwarding and prediction its CPI cannot fall below 1. A processor with several execution units can start several instructions in the same cycle and break that limit.

This chapter builds such a processor step by step, following Hamacher's textbook: two instructions per cycle, speculation past branches, late operands, results that complete out of order, the trouble this makes for exceptions, and the in-order commitment that repairs it. It then measures a real core and looks at CISC pipelines. The examples are RISC-V, with MIPS noted where it differs, and the stages F, D, C, M and W are those of the earlier pipeline chapters.

**Prerequisites:** [Branch prediction](/branch-prediction) for predictors and [the cost of a wrong guess](/branch-prediction#misprediction-cpi), [Pipeline performance](/pipeline-performance#cpi-with-stalls) for CPI with stalls, and [Data dependencies](/delving-deeper-into-the-mips-pipeline#forwarding) for forwarding and the RAW, WAR and WAW hazards named in [Pipelining: the basic idea](/towards-pipelining#raw-war-waw).

## Beyond one instruction per cycle {#multiple-issue}

A single pipeline is like one checkout lane: several customers can be at different points of the lane, but only one leaves per minute. To serve more, a shop opens more lanes.

A processor does the same with **multiple issue**: it has several execution units and can start several instructions in one cycle, each in a different unit. A processor that picks at run time, from an ordinary instruction stream, which instructions start together is called **superscalar**. Its throughput can exceed one instruction per cycle, so its CPI can be below 1.

For such machines **IPC**, instructions per cycle, is the more natural number; it is $1/\text{CPI}$, so a CPI of 0.25 is an IPC of 4. A processor that can start at most $n$ instructions per cycle is **$n$-wide**, and its ideal CPI is $1/n$. The sum loop measured in [the CPU performance equation](/the-cpu-performance-equation#measured-cpi) ran at a CPI of 0.143, about 7 instructions per cycle, on a core of this kind.

## A processor with two execution units {#organization}

Figure 1 shows the smallest interesting superscalar processor.

- The **instruction fetch unit** fetches two or more instructions per cycle into an **instruction queue**, so fetch can run ahead of execution.
- The **dispatch unit** takes instructions from the front of the queue, decodes them and sends each to a unit that can run it. Some textbooks call this step issue.
- The **arithmetic unit** executes an arithmetic or logic instruction in 1 cycle.
- The **load/store unit** has two stages: one computes the address, the next accesses the data cache.
- The **write stage** writes results into the register file.

So the processor can start one arithmetic instruction and one load or store in the same cycle.

![A block diagram from top to bottom: the instruction fetch unit fills an instruction queue of six slots; the dispatch unit sends instructions to an arithmetic unit taking 1 cycle and to a load/store unit with an address stage and a memory stage; both units feed the write stage, which writes the register file through 2 write ports; a line from the register file back to the dispatch unit is labelled 4 read ports.](figures/organization.svg)

*Figure 1. A superscalar processor with one arithmetic unit and one load/store unit, after Hamacher's textbook.*

### Register-file ports {#ports}

A **port** is a path through which one register value leaves or enters the register file in a cycle. The single pipeline needs 2 read ports, for the two source operands of one instruction, and 1 write port.

Two instructions dispatched together need two source operands each, so the register file of Figure 1 needs $2 \times 2 = 4$ read ports. Two results can arrive in the same cycle, one from each unit, so it needs 2 write ports. In general, an $n$-wide processor whose instructions read two registers needs $2n$ read ports and $n$ write ports.

If two instructions would write the same register in the same cycle, the dispatch unit holds back the later one, so that the writes happen in program order and the register ends with the later value.

> [!DEEPER] Going deeper: why ports are expensive
>
> Each port adds a word line and a bit line to every cell of the register file, so a cell grows in both directions as ports are added, and its area grows roughly with the square of the number of ports. Wide processors therefore split the register file into copies or banks, or limit how many operands can be read in one cycle, rather than build one file with every port the width would suggest.

<Quiz id="q1" />

## Two instructions per cycle {#two-per-cycle}

Take four instructions in which arithmetic and memory instructions alternate:

```asm
sub  x5, x6, x7      # arithmetic
lw   x8, 20(x9)      # load
addi x18, x19, 12    # arithmetic
sw   x20, 8(x21)     # store
```

An arithmetic instruction goes through F, D, C and W. A load or store goes through F, D, C, M and W, where C computes the address and M accesses memory; a store's W has nothing to write. Two instructions are fetched per cycle.

- **Cycle 1.** `sub` and `lw` are fetched.
- **Cycle 2.** They are decoded, and `addi` and `sw` are fetched.
- **Cycle 3.** `sub` computes and `lw` computes its address.
- **Cycle 4.** `sub` writes x5 and `lw` reads memory. `sw` computes its address in the same cycle, because the load/store unit is pipelined.
- **Cycle 5.** `lw` writes x8, `addi` writes x18, and `sw` writes memory.
- **Cycle 6.** `sw` passes through W.

The four instructions finish in 6 cycles, where a single five-stage pipeline needs $5 + (4 - 1) = 8$. Once full, this pipeline completes two instructions per cycle. In cycle 5, x8 and x18 are different registers, so the two write ports handle both results.

![Two grids of cycles against sub, lw, addi and sw. Top grid, all accesses hit: sub F D C W in cycles 1 to 4, lw F D C M W in cycles 1 to 5, addi F D C W in cycles 2 to 5, sw F D C M W in cycles 2 to 6, with the W cells of lw and addi in cycle 5 outlined. Bottom grid, the load misses: lw is in M in cycles 4, 5 and 6 and writes in cycle 7; addi still writes in cycle 5; sw computes its address in cycle 4, waits in cycles 5 and 6, accesses memory in cycle 7 and ends in cycle 8.](figures/two-wide-timing.svg)

*Figure 2. The four instructions on the two-unit processor. Top: every access hits. Bottom: the load misses in the cache, which the section on out-of-order completion uses.*

**Register-file convention.** As in [Data dependencies](/delving-deeper-into-the-mips-pipeline#split-cycle), this chapter follows Hamacher's convention: a result written in W can be read in D no earlier than the next cycle. Arkitek's pipeline writes in the first half of WB and reads in the second half of ID. None of the timing examples in this chapter has a dependence between instructions in flight, so both conventions give the same cycle counts.

In MIPS the four instructions are written `sub $5, $6, $7`, `lw $8, 20($9)`, `addi $18, $19, 12` and `sw $20, 8($21)`, and their flow is identical, because the timing depends only on which unit each instruction needs.

## Branches and speculative execution {#speculation}

To keep fetching two or more instructions per cycle, the fetch unit must know whether each branch is taken and [where it goes](/branch-prediction#btb), but the outcome often depends on an instruction still waiting in the queue. In this loop, which adds up an array, the branch tests x11, which the instruction just before it decrements:

```asm
loop: lw   x5, 0(x10)      # next element
      add  x6, x6, x5      # add it to the sum
      addi x10, x10, 4     # next address
      addi x11, x11, -1    # one fewer to go
      bnez x11, loop       # needs the new x11
```

When `bnez` reaches the queue, the new x11 is not yet known. Stopping fetch until the branch resolves would waste two instruction slots in every waiting cycle, and this loop has a branch in every five instructions.

Instead, the processor predicts the branch, as in [Branch prediction](/branch-prediction), and keeps fetching, and even executing, along the predicted path. This is **speculative execution**: executing instructions before it is known that they should run at all. If `bnez` is predicted taken, `lw` and `add` from `loop` are fetched and may execute, each carrying a label that marks it as speculative.

- If the prediction was correct, the label is removed and the results are kept.
- If it was wrong, the speculative instructions and their results are discarded, and fetch restarts at the correct address.

Extra hardware must make sure that no speculative instruction changes a register or memory until its branch is confirmed. The section on [commitment](#commitment) shows how.

> [!DEEPER] Going deeper: what discarded instructions leave behind
>
> Discarding a wrong path restores registers and memory, but not everything. A speculative load still brings its block into the cache, and the cache's state can be measured afterwards by timing other loads. The Spectre attacks, published in 2018, use this to read data that the program would never have loaded on the correct path. Speculation also costs energy on every wrong guess, and the cost grows with width: a wrong prediction resolved $k$ cycles late discards up to $n k$ instruction slots on an $n$-wide machine.

## Waiting for operands: reservation stations {#reservation-stations}

Suppose `lw x5, 0(x10)` goes to the load/store unit and the next instruction, `add x6, x5, x7`, goes to the arithmetic unit. The add needs x5, and since the units work independently, nothing says when x5 will be ready.

A buffer in front of each unit, a **reservation station**, holds the instructions dispatched to that unit with their operands, or with a note of which operand is missing. Each unit sends its result to every station with a **tag** that identifies it; in this simple form the tag is the destination register's name. A station waiting for that tag copies the value, and an instruction starts executing only when all its operands have arrived.

With friendly numbers: x7 holds 7, and the word that the load reads holds 40.

| Moment | Operand 1 | Operand 2 | Ready? |
|:--|:--|:--|:--|
| `add` dispatched | waiting for tag x5 | 7, copied from x7 | no |
| load sends (x5, 40) | 40, tag matched | 7 | yes |

At dispatch x7 was available, so its value was copied; x5 was not, so the station kept its tag. When the load sent 40 with the tag x5, the tag matched and the add became ready. It computes $40 + 7 = 47$ and sends 47 with the tag x6.

A register name works as a tag only while one instruction in flight writes that register. Tomasulo's algorithm uses the number of the station or buffer entry that will produce the value instead, which is the subject of [Dynamic scheduling](/instruction-level-parallelism#tomasulo).

## The compiler's part: pairing instructions {#compiler-pairing}

The dispatch unit of Figure 1 dispatches in program order, at most two instructions per cycle and one per unit, and it stops at the first instruction that cannot go in the current cycle. So the order of the instructions matters.

Take eight independent instructions, four arithmetic (`add`, `sub`, `and`, `or`) and four memory (`lw`, `lw`, `sw`, `sw`), in two orders.

- **Grouped.** The four arithmetic instructions come first. Each is followed by another arithmetic instruction, which needs the same unit, so the first three go alone in cycles 1, 2 and 3. In cycle 4, `or` and the first `lw` go together, because they use different units. The remaining three memory instructions go one per cycle, for 7 cycles in all.
- **Interleaved.** Arithmetic and memory instructions alternate, so every cycle dispatches one pair and the eight instructions take 4 cycles.

![Two tables of dispatch cycles with an arithmetic column and a load/store column. Left, grouped order: add, sub and and go alone in cycles 1 to 3, or and lw go together in cycle 4, and lw, sw and sw go alone in cycles 5 to 7, for 7 cycles. Right, interleaved order: each of cycles 1 to 4 dispatches one arithmetic and one memory instruction, for 4 cycles.](figures/dispatch-pairs.svg)

*Figure 3. The same eight independent instructions dispatched in two orders.*

A tempting shortcut is to divide 8 instructions by a width of 2 and answer 4 cycles. That is a lower bound, reached only when every pair needs two different units. This is why the compiler should interleave arithmetic and memory instructions: scheduling code for a superscalar processor is still [the compiler's job](/instruction-level-parallelism#static-scheduling), although the hardware decides at run time what to dispatch.

The program below counts the dispatch cycles for any order. `A` stands for an arithmetic instruction and `M` for a load or store.

```python title="dispatch.py"
def dispatch(seq, width=2):
    """In-order dispatch from the queue: at most
    `width` per cycle, one per execution unit."""
    cycles, i = [], 0
    while i < len(seq):
        used = ""
        while (i < len(seq) and len(used) < width
               and seq[i] not in used):
            used += seq[i]
            i += 1
        cycles.append(used)
    return cycles

for order in ["AAAAMMMM", "AMAMAMAM", "AAMMAM"]:
    c = dispatch(order)
    print(order, len(c), c)
```

```text output-of="dispatch.py"
AAAAMMMM 7 ['A', 'A', 'A', 'AM', 'M', 'M', 'M']
AMAMAMAM 4 ['AM', 'AM', 'AM', 'AM']
AAMMAM 4 ['A', 'AM', 'MA', 'M']
```

Arkitek's dual-issue pipeline has a memory slot and an arithmetic slot in each issue packet, which is this pairing rule. Its programs need one more packet to set the loads' base register and two to stop, so it counts 10 packets for the grouped order and 7 for the interleaved one.

<ArkitekReplay input="verify/arkitek/grouped.json" label="Replay the grouped order in Arkitek" />

<ArkitekReplay input="verify/arkitek/interleaved.json" label="Replay the interleaved order in Arkitek" />

**Problem.** Six independent instructions arrive in the order A, M, M, M, A, A. How many cycles does the dispatch unit need, and what is the fewest any order of the same six can take?

> [!SOLUTION] Show solution
>
> 1. Cycle 1 takes A and M, which use different units. The next instruction is M again, so the cycle ends there.
> 2. Cycle 2 takes the second M alone, because the third M needs the same unit.
> 3. Cycle 3 takes the third M and the following A.
> 4. Cycle 4 takes the last A alone. The order needs 4 cycles.
> 5. Three instructions use each unit, and each unit accepts one per cycle, so no order can take fewer than 3 cycles. The order A, M, A, M, A, M reaches that bound:
>
>    $$
>    \frac{6 \text{ instructions}}{2 \text{ per cycle}} = 3 \text{ cycles}.
>    $$

<Quiz id="q2" />

## Out-of-order completion {#ooo-completion}

Run the four instructions of Figure 2 again, but now `lw` misses in the cache: its memory stage takes cycles 4 to 6, and it writes x8 in cycle 7. The `sw` behind it computed its address in cycle 4, waits in cycles 5 and 6 for the busy memory stage, and finishes in cycle 8, as the bottom grid of Figure 2 shows.

The arithmetic unit is not affected. `addi` writes x18 in cycle 5, two cycles before `lw` writes x8, although it comes after `lw` in the program: the instructions **complete out of order**. Nothing goes wrong, because `addi` does not need x8; without a dependence, the order of completion changes no value.

It does go wrong in two situations.

- **Two writes to the same register.** If `addi` also wrote x8, the late load would overwrite it, leaving the older instruction's value. This WAW hazard cannot occur while instructions complete in program order; [out-of-order completion makes it possible](/exceptions-and-long-latency-pipelines#fp-hazards), so the dispatch unit must hold the second writer back, or the processor must rename registers as described [below](#renaming).
- **Exceptions**, the subject of the next section.

<Quiz id="q3" />

## Exceptions: imprecise and precise {#exceptions}

Suppose the load's address is not a multiple of 4, for example 1002 for a 4-byte word, and this processor treats such a misaligned access as illegal. The load/store unit discovers this during the memory access, when `addi` has already written x18.

The processor knows which instruction caused the exception, but a later instruction has already changed a register. The state matches no point in sequential execution: `addi` has completed, but `lw`, which comes before it, never will. Such an exception is **imprecise**.

An exception is **precise** if every instruction before the faulting one has completed, no instruction after it has changed a register or memory, and the saved PC points at the faulting instruction. The handler then sees the state of a one-instruction-at-a-time processor, and the program can be restarted after the cause is fixed.

To get precise exceptions here, results must be written to the register file in program order. `addi`'s result waits in a temporary register until `lw` has written x8, and only then is it copied into x18. If `lw` raises an exception instead, `addi` and every later instruction are discarded with their temporary results.

Whether a misaligned load faults depends on the ISA. MIPS32 always raises an address-error exception for a misaligned `lw`. RISC-V lets each implementation either perform the access in hardware or raise an address-misaligned exception for software to handle. The pipeline problem is the same for any instruction that faults late, such as a load that causes a page fault.

**External interrupts** are easier, because the processor may choose where to stop. The dispatch unit stops taking new instructions and discards the queue, to be fetched again later; the instructions already dispatched complete, and then the interrupt is serviced, with the saved PC pointing at the first discarded instruction.

[Precise exceptions in the five-stage pipeline](/exceptions-and-long-latency-pipelines#five-stage-precise), exception status vectors and [the history and future files](/exceptions-and-long-latency-pipelines#out-of-order-completion) are treated in [Exceptions and long-latency pipelines](/exceptions-and-long-latency-pipelines).

> [!ARKITEK] Practice in Arkitek
> - [Multiply and divide units, and out-of-order completion](arkitek:topic/pipe-multicycle) shows a quick add finishing before a slower multiply that started earlier.
> - [Precise exceptions in the pipeline](arkitek:topic/hz-exception) follows a faulting instruction to the point where the exception is taken in program order.

<Quiz id="q4" />

## Out-of-order execution and commitment {#commitment}

The temporary register of the last section allows a bolder design: let each unit run any instruction in its reservation station whose operands are ready, even while an older instruction waits. This is **out-of-order execution**.

Every result goes first into a temporary register and is then copied into the permanent register, the one the program names, strictly in program order. This copy is the **commitment** step; after it, the effect cannot be undone. On an exception, the results of the instructions after the faulting one are still in temporary registers and are thrown away. Results bound for memory wait in a buffer in the same way until their store commits.

### Register renaming {#renaming}

A temporary register that holds the result meant for a permanent register takes over that register's role: later instructions read the value from the temporary register. This is **register renaming**, which [Dynamic scheduling](/instruction-level-parallelism#register-renaming) develops.

In the next example x5 starts at 33, x10 holds the address 2000, the word at address 2000 holds 50, and x11, x12, x13 and x14 hold 10, 9, 4 and 100. The load I1 misses in the cache. The results get the temporary registers T1 to T4.

```asm
lw   x5, 0(x10)      # I1, misses in the cache
add  x6, x5, x11     # I2
sub  x5, x12, x13    # I3
add  x7, x5, x14     # I4
```

The dispatch unit renames in program order:

| Instruction | Reads | Result in | x5 now means |
|:--|:--|:--|:--|
| I1 | x10 | T1 | T1 |
| I2 | T1, x11 | T2 | T1 |
| I3 | x12, x13 | T3 | T3 |
| I4 | T3, x14 | T4 | T3 |

I3 and I4 need nothing from I1, so they can run while the load waits for memory. The name x5 stands for two values at once: T1 is the 50 that I2 needs, and T3 is the 5 that I4 needs. Without renaming, I3 could not write x5 until I1 had written it (a WAW hazard) and I2 had read it (a WAR hazard). Renaming removes both, because WAR and WAW are name dependences: they come from reusing a register name, while no value passes between the instructions.

### The reorder buffer {#reorder-buffer}

In-order commitment is the job of the **commitment unit**, which keeps a queue called the **reorder buffer**. Each instruction enters at the tail when it is dispatched, so the buffer holds the instructions in program order, oldest at the head. When the head has completed, its result is copied into the permanent register, its temporary register is freed, and it **retires**. Only the head can retire, so execution may complete in any order while retirement stays in program order. A mispredicted branch is handled like a faulting instruction. When the branch resolves wrong, every entry younger than it is discarded with its temporary register and any buffered store, the renaming of register names is restored to what it was at the branch, and fetch restarts at the correct target. None of these instructions has committed, so registers and memory are untouched; the speculative label of the [speculation section](#speculation) is simply an entry's place behind an unresolved branch.

Run the renaming example through the reorder buffer:

1. I3 executes first: $9 - 4 = 5$ goes into T3. The head, I1, has not completed, so nothing retires.
2. I4 executes: $5 + 100 = 105$ goes into T4. Still nothing retires.
3. The load completes, and T1 receives 50. I1 is at the head, so it retires and x5 becomes 50.
4. I2 executes: $50 + 10 = 60$ goes into T2. I2, I3 and I4 now retire in order: x6 becomes 60, x5 becomes 5 and x7 becomes 105.

![Four rows, one per completion event, showing the reorder-buffer entries I1 to I4 and the register x5. After I3 completes, only I3 is done and x5 is 33. After I4, I3 and I4 are done and x5 is 33. After I1 completes, I1 has retired, I3 and I4 are done and x5 is 50. After I2 completes, all four have retired and x5 is 5.](figures/reorder-buffer.svg)

*Figure 4. The reorder buffer as the instructions complete in the order I3, I4, I1, I2. Entries marked out have retired.*

The instructions completed in the order I3, I4, I1, I2 and retired in the order I1, I2, I3, I4. The final x5 is 5, the value that program order gives.

If the results were written straight into the registers as they completed, x5 would receive 5 and then 50 and end at 50, which is wrong. If I1 raised an exception instead, T2, T3 and T4 would be discarded and x5 would still hold 33, a precise exception.

The program below replays the example: it renames at dispatch, executes in completion order and retires from the head.

```python id="rob-core"
for k in [3, 4, 1, 2]:      # the order they complete in
    op, s = prog[k - 1][1], srcs[k - 1]
    if op == "lw":
        v = mem[val(s[0])]
    elif op == "add":
        v = val(s[0]) + val(s[1])
    else:
        v = val(s[0]) - val(s[1])
    tmp["T%d" % k] = v
    out = []
    while rob and "T%d" % rob[0] in tmp:
        h = rob.pop(0)      # retire the head
        reg[prog[h - 1][0]] = tmp["T%d" % h]
        out.append("I%d" % h)
    print("I%d done, T%d = %d, retire" % (k, k, v), out)
```

<details><summary>Full program</summary>

```python title="rob.py"
# I1..I4 in program order: (destination, operation, sources)
prog = [("x5", "lw", ["x10"]),
        ("x6", "add", ["x5", "x11"]),
        ("x5", "sub", ["x12", "x13"]),
        ("x7", "add", ["x5", "x14"])]
reg = {"x5": 33, "x6": 0, "x7": 0, "x10": 2000,
       "x11": 10, "x12": 9, "x13": 4, "x14": 100}
mem = {2000: 50}

table, srcs = {}, []        # rename at dispatch
for k, (d, op, s) in enumerate(prog, 1):
    srcs.append([table.get(r, r) for r in s])
    table[d] = "T%d" % k
print("renamed sources:", srcs)

tmp, rob = {}, [1, 2, 3, 4]  # I1 at the head

def val(r):
    return tmp[r] if r in tmp else reg[r]

for k in [3, 4, 1, 2]:      # the order they complete in
    op, s = prog[k - 1][1], srcs[k - 1]
    if op == "lw":
        v = mem[val(s[0])]
    elif op == "add":
        v = val(s[0]) + val(s[1])
    else:
        v = val(s[0]) - val(s[1])
    tmp["T%d" % k] = v
    out = []
    while rob and "T%d" % rob[0] in tmp:
        h = rob.pop(0)      # retire the head
        reg[prog[h - 1][0]] = tmp["T%d" % h]
        out.append("I%d" % h)
    print("I%d done, T%d = %d, retire" % (k, k, v), out)
print("x5 =", reg["x5"], "x6 =", reg["x6"],
      "x7 =", reg["x7"])
```

```text output-of="rob.py"
renamed sources: [['x10'], ['T1', 'x11'], ['x12', 'x13'], ['T3', 'x14']]
I3 done, T3 = 5, retire []
I4 done, T4 = 105, retire []
I1 done, T1 = 50, retire ['I1']
I2 done, T2 = 60, retire ['I2', 'I3', 'I4']
x5 = 5 x6 = 60 x7 = 105
```

</details>

Arkitek's dynamically scheduled machine runs the same four instructions with a 10-cycle load. The replay opens at the cycle in which `sub` puts 5 on the result bus while the load is outstanding; stepping on, the load finishes in cycle 16 and the four commit in cycles 17, 18, 18 and 19. Arkitek shows ABI register names, so x5 appears as t0.

<ArkitekReplay input="verify/arkitek/rename.json" label="Replay the renaming example in Arkitek" />

**Problem.** In the same example, suppose the instructions complete in the order I3, I1, I4, I2. After each completion, which instructions retire, and what does x5 hold?

> [!SOLUTION] Show solution
>
> 1. I3 completes. The head is I1, which has not completed, so nothing retires and x5 holds 33.
> 2. I1 completes. It is the head, so it retires and x5 becomes 50. The new head is I2.
> 3. I4 completes. The head, I2, has not completed, so nothing retires, although I3 and I4 are both done. x5 still holds 50.
> 4. I2 completes. I2, I3 and I4 retire in order, and x5 becomes 5.

> [!ARKITEK] Practice in Arkitek
> - [Speculation by the hardware](arkitek:topic/ilp-spec-hw) shows, cycle by cycle, which reorder-buffer entries lie past a branch that is not yet resolved.
> - [Work thrown away](arkitek:exercise/ilp15-x-spec-waste) asks how many instructions mispredicted branches discard in that run.
> - [Why hardware speculation is safe](arkitek:exercise/ilp15-x-spec-safe) asks what keeps a wrong guess from doing harm.

## Dispatching safely {#dispatch}

Before an instruction is dispatched, every resource it will need must be reserved:

1. a temporary register for its result,
2. a free entry in the reservation station of the right unit, and
3. a free entry in the reorder buffer.

If any is missing, dispatch stalls.

Could the dispatch unit skip a stalled instruction? Suppose the load/store station is full, so a `lw` cannot go, but the `add` behind it could. Sending the `add` first is allowed only if all of the load's resources are reserved first.

Otherwise a deadlock can occur. Suppose there is only one temporary register, T1, and the `add` goes ahead of the `lw` and takes it. The `lw` needs a temporary register, but T1 is freed only when the `add` retires, and the `add` cannot retire before the older `lw`. Each waits for the other, so neither can proceed.

In-order dispatch avoids this complication. Program order is then kept at both ends, at dispatch and at retirement, and only execution in between runs out of order.

<Quiz id="q5" />

## Static and dynamic multiple issue: VLIW and superscalar {#vliw}

So far the hardware decides at run time which instructions start together. The alternative is to let the compiler decide. In a **very long instruction word** (VLIW) processor, the compiler packs independent operations into one long instruction with one slot per execution unit. The hardware issues the whole word at once without checking its operations against each other; the compiler guarantees independence and fills unusable slots with no-ops. The packets of Arkitek's dual-issue pipeline are such words.

| | Superscalar (dynamic issue) | VLIW (static issue) |
|:--|:--|:--|
| Who finds the parallelism | hardware, at run time | compiler, before the run |
| Dependence checks | in hardware, every cycle | none within a word |
| Same binary on a wider model | runs, and may run faster | must be recompiled |
| Unpredictable delays, such as a cache miss | other instructions can go on | the whole word waits |
| Empty slots | cost nothing in the code | stored as no-ops |

A superscalar core spends area and energy on dependence checks, renaming and the reorder buffer, which grow quickly with width. A VLIW design moves that work into the compiler, but its code is tied to one machine's width and latencies and cannot react to delays known only at run time.

Intel's Itanium used EPIC, a descendant of VLIW with 128-bit bundles of three instructions and template bits marking which may run in parallel, so that the code did not fix the machine's width; it has been discontinued. VLIW remains common in digital signal processors such as Texas Instruments' C6000 family, which issues up to 8 instructions per cycle from code with predictable latencies. General-purpose processors are almost all superscalar, and compilers still schedule code for them.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Static and dynamic multiple issue](arkitek:topic/ilp-static-dynamic) runs the same program on both kinds of machine.
> - [The dual-issue pipeline, packet by packet](arkitek:topic/ilp-dual-packets) steps through packets and their empty slots.
> - [Pack a loop](arkitek:exercise/ilp15-x-pack-loop) asks you to form the packets yourself and checks them.
> - [The Multiple-issue lab](arkitek:lab/multiissue) runs your own code on a dual-issue or a dynamically scheduled machine.

## Measuring IPC on a real core {#measured-ipc}

How close does a real core come to its width, and how much does that depend on the code? Three loops answer this. Each executes 10 instructions per iteration, 8 adds or moves, a decrement and a branch, written in x86-64 assembly inside a C program, because the measured machine is a desktop x86 core and the compiler must not change them.

- **dep**: eight adds into one register, each reading the sum the previous add wrote: one dependence chain.
- **ind**: the same eight adds spread over four registers, two per register: four chains of length 2.
- **ren**: four pairs, each a move of 3 into the register and an add of 5. All eight instructions write the same register, but each move starts a fresh value without reading the old one, so only the name is shared between pairs.

The listing uses the AT&T syntax of GCC's inline assembly, with the destination last: `add %1, %0` adds operand 1 into operand 0.

```c id="k-dep"
/* one chain: every add needs the add before it */
__attribute__((noinline)) long k_dep(long n)
{
    long a = 0, d = 3;
    __asm__ volatile(
        "1:\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "dec %2\n\tjne 1b"
        : "+r"(a), "+r"(d), "+r"(n));
    return a;
}
```

<details><summary>Full program</summary>

```c title="ssloops.c"
/* Three loops with the same 10 x86-64 instructions per iteration
   (8 adds or moves, dec, jne), written in inline assembly so that
   the compiler cannot change them.
   ./ssloops          times all three loops, 300 million iterations
   ./ssloops K n      runs only loop K (dep, ind or ren), n times */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* one chain: every add needs the add before it */
__attribute__((noinline)) long k_dep(long n)
{
    long a = 0, d = 3;
    __asm__ volatile(
        "1:\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "add %1, %0\n\tadd %1, %0\n\t"
        "dec %2\n\tjne 1b"
        : "+r"(a), "+r"(d), "+r"(n));
    return a;
}

/* four chains of two adds, in four registers */
__attribute__((noinline)) long k_ind(long n)
{
    long a = 0, b = 0, c = 0, e = 0, d = 3;
    __asm__ volatile(
        "1:\n\t"
        "add %4, %0\n\tadd %4, %1\n\t"
        "add %4, %2\n\tadd %4, %3\n\t"
        "add %4, %0\n\tadd %4, %1\n\t"
        "add %4, %2\n\tadd %4, %3\n\t"
        "dec %5\n\tjne 1b"
        : "+r"(a), "+r"(b), "+r"(c), "+r"(e),
          "+r"(d), "+r"(n));
    return a + b + c + e;
}

/* four pairs that all reuse one register, but no pair
   needs the value another pair computed */
__attribute__((noinline)) long k_ren(long n)
{
    long a = 0, d = 3, c = 5;
    __asm__ volatile(
        "1:\n\t"
        "mov %1, %0\n\tadd %2, %0\n\t"
        "mov %1, %0\n\tadd %2, %0\n\t"
        "mov %1, %0\n\tadd %2, %0\n\t"
        "mov %1, %0\n\tadd %2, %0\n\t"
        "dec %3\n\tjne 1b"
        : "+r"(a), "+r"(d), "+r"(c), "+r"(n));
    return a;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static long one(const char *k, long n)
{
    if (!strcmp(k, "dep"))
        return k_dep(n);
    if (!strcmp(k, "ind"))
        return k_ind(n);
    return k_ren(n);
}

int main(int argc, char **argv)
{
    const char *name[] = {"dep", "ind", "ren"};
    long n = argc > 2 ? atol(argv[2]) : 300000000L;
    long sink = 0;
    for (int i = 0; i < 3; i++) {
        if (argc > 1 && strcmp(argv[1], name[i]))
            continue;
        double t0 = now();
        sink += one(name[i], n);
        printf("%s  n = %ld  T = %.3f s\n",
               name[i], n, now() - t0);
    }
    return sink == 42;   /* use the sums */
}
```

</details>

**Predictions.** An add takes 1 cycle and cannot start before the result it needs exists. So dep needs at least 8 cycles per iteration, whatever the width, and ind at least 2, the length of each chain. In ren no chain is longer than 2 or crosses into the next pair, so only the core's width limits it, provided the core renames the register.

**From time to IPC.** A loop of $n$ iterations of 10 instructions executes $N = 10n$ instructions, plus a handful once per call. Running for $T$ seconds at $f$ cycles per second takes $T \times f$ cycles, so

$$
\text{IPC} = \frac{N}{T \times f}.
$$

> [!REALRUN] On a real machine
>
> A performance core of an Intel Core i9-13900K, with the program compiled by `gcc -O2`. The disassembly of the ren loop shows the 10 instructions, in Intel syntax with the destination first:
>
> ```text
> 0000000000001410 <k_ren>:
>     1410:	endbr64
>     1414:	xor    eax,eax
>     1416:	mov    edx,0x3
>     141b:	mov    ecx,0x5
>     1420:	mov    rax,rdx
>     1423:	add    rax,rcx
>     1426:	mov    rax,rdx
>     1429:	add    rax,rcx
>     142c:	mov    rax,rdx
>     142f:	add    rax,rcx
>     1432:	mov    rax,rdx
>     1435:	add    rax,rcx
>     1438:	dec    rdi
>     143b:	jne    1420 <k_ren+0x10>
>     143d:	ret
> ```
>
> The loop runs from address 1420 to the `jne`. The dep and ind loops have the same shape: 8 adds, `dec rdi` and `jne`.

> [!REALRUN] On a real machine
>
> The program ran on one performance-core thread with the clock at 5.5 GHz, read from the processor's frequency counter during the runs. It printed
>
> ```text
> dep  n = 300000000  T = 0.437 s
> ind  n = 300000000  T = 0.132 s
> ren  n = 300000000  T = 0.085 s
> ```
>
> Over six runs the times stayed within 0.437 to 0.444 s, 0.131 to 0.132 s and 0.085 to 0.087 s. With $N = 3 \times 10^{9}$ instructions per loop:
>
> | Loop | Cycles per iteration | IPC |
> |:--|:--|:--|
> | dep | 8.01 | 1.25 |
> | ind | 2.42 | 4.13 |
> | ren | 1.56 | 6.42 |
>
> This core accepts up to six internal operations per cycle into its out-of-order part, and it fuses `dec` with the `jne` after it into one operation, so a ren iteration is 9 operations, or 5.78 per cycle. The same ren loop compiled into a slightly different program, which placed it at another address, took 1.93 to 1.98 cycles per iteration, a reminder that a loop this tight is also limited by how the front end fetches it.

The three loops execute the same number of instructions, yet ren runs about 5.1 times as fast as dep. The dep loop meets its bound almost exactly: 8 dependent adds take about 8 cycles however many units are idle. The ind loop is close to its bound of 2 cycles, so the core starts adds from different chains in the same cycle. The ren loop reuses one register throughout and is still the fastest, because the core renames it: each pair writes its own physical register, so the pairs run in parallel as I3 and I4 ran ahead of the load in the [renaming example](#renaming). Width helps only when instructions are independent; a dependence chain runs at one instruction per latency on any core.

<Quiz id="q7" />

## Pipelining CISC instructions {#cisc}

RISC instructions are easy to pipeline: each is one word long, and only loads and stores access memory. CISC instructions, described in [RISC, CISC and the load-store discipline](/demystifying-instruction-set-architecture#risc-vs-cisc), complicate every stage.

- **Variable length.** An x86-64 instruction is 1 to 15 bytes long, so the next instruction's start is unknown until the current one is partly decoded, which makes fetching and decoding several per cycle hard.
- **Memory operands.** One instruction can need several memory accesses.
- **Side effects.** Some addressing modes change a register other than the destination.
- **Condition codes.** Arithmetic instructions set flags, and branches read them.

Three cases in Hamacher's CISC notation, destination first, show what this means for a superscalar processor:

```text
Add      R3, (R9)+     ; R3 <- [R3] + [[R9]], then R9 <- [R9] + 4
Add      R5, R5, R9    ; needs the new R9

Compare  R4, R5        ; sets the condition codes
Branch>0 TARGET        ; reads them

Move     (R6), (R7)    ; a memory read and a memory write
Move     R8, (R10)     ; one memory read
```

1. **Autoincrement.** The first `Add` reads the word at the address in R9 and then adds the word size, 4, to R9. It has two destinations, the next `Add` depends on the new R9, and a superscalar processor must rename R9 as well as R3.
2. **Condition codes.** The branch depends on the flags that `Compare` sets. If several arithmetic instructions execute per cycle, each may set the flags, so the flags need temporary copies and renaming like any register. RISC-V has no flags: `blt x4, x5, target` compares and branches in one instruction, and MIPS uses `beq`, `bne` and `slt`.
3. **Two memory accesses.** The first `Move` copies memory to memory and needs the memory stage twice, so the second `Move` must stall until the stage is free.

Pipelined and superscalar CISC processors exist all the same. The ColdFire family, descended from the Motorola 68000, has two pipelines joined by a FIFO (first in, first out) buffer, one fetching and one executing, and an instruction with a memory operand passes through the execution stages twice. Later versions have longer pipelines and superscalar issue.

Intel's Core 2 and first Core i7 issue 4 instructions per cycle into a pipeline of about 14 stages. The front end translates each x86 instruction into one or more RISC-like **micro-operations**, which the out-of-order core renames, schedules and retires through a reorder buffer, as in this chapter. It can also fuse a compare and the branch after it into one micro-operation; the measured loops end with such a pair, `dec` and `jne`, which later Intel cores fuse too.

<Quiz id="q8" />

## Where this model stops {#next}

This chapter's processor dispatches in order, uses register names as tags and has one unit of each kind. [Dynamic scheduling](/instruction-level-parallelism) removes those simplifications with [loop unrolling](/instruction-level-parallelism#static-scheduling), [the CDC 6600 scoreboard](/instruction-level-parallelism#scoreboarding), [Tomasulo's algorithm](/instruction-level-parallelism#tomasulo) of the IBM 360/91 and [the reorder buffer](/instruction-level-parallelism#reorder-buffer) for speculation. [Exceptions and long-latency pipelines](/exceptions-and-long-latency-pipelines) covers [precise exceptions in a single pipeline](/exceptions-and-long-latency-pipelines#five-stage-precise) and [units that take many cycles](/exceptions-and-long-latency-pipelines#multicycle).

**A last exercise.** On the measured core, a loop adds an array into one register, one add per element. Unrolling it by four with four partial-sum registers, added after the loop, keeps the instruction count about the same. Which measured loop does each version resemble, and roughly how much faster should the unrolled one run if the loads always hit?

> [!SOLUTION] Show solution
>
> 1. The rolled loop chains every add through one register, like dep, so it runs at about one element per cycle, the latency of one add.
> 2. The unrolled loop has four independent chains, like ind. Each chain needs one add per four elements, so the bound drops to a quarter of a cycle per element, provided the core can start the loads and adds that fast.
> 3. The expected gain is therefore up to about 4 times. The measured ind loop ran at 2.42 cycles per iteration against a bound of 2, so in practice it comes somewhat short of the ideal.

## Sources {#sources}

- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, McGraw-Hill, 2012, sections 6.9 (superscalar operation) and 6.10 (pipelining in CISC processors). The processor of Figure 1, the flow of Figure 2 and the renaming and dispatch discussions follow these sections.
- J. L. Hennessy and D. A. Patterson, *Computer Architecture: A Quantitative Approach*, 6th edition, Morgan Kaufmann, 2019, chapter 3, for static and dynamic multiple issue, VLIW and the Intel Core i7 pipeline.
- P. Kocher and others, "Spectre Attacks: Exploiting Speculative Execution", IEEE Symposium on Security and Privacy, 2019.
- Intel 64 and IA-32 Architectures Optimization Reference Manual, for macro-fusion of compare and decrement instructions with conditional branches.
