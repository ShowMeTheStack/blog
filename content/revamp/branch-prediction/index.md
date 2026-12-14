---
title: "Branch Prediction: Static Rules, Saturating Counters and the Branch Target Buffer"
slug: "branch-prediction"
date: "2026-12-13"
updated: "2026-12-13"
description: "A pipeline must choose the next instruction to fetch before it has decoded a branch. This chapter works through static rules, profile hints, the 1-bit predictor, the four-state machine and the 2-bit saturating counter, and the branch target buffer that removes the penalty of a correct guess, with traces and the cost of a misprediction in CPI."
tags: ["computer-architecture", "pipelining", "branch-prediction", "branch-target-buffer", "risc-v", "control-hazards"]
series: "coa"
series_order: 20
teaches: ["static-prediction-by-direction", "one-bit-predictor", "two-bit-saturating-counter", "hysteresis-fsm-vs-counter", "branch-history-table", "branch-target-buffer", "profile-based-prediction", "misprediction-cpi"]
mentions: ["conditional-branch-penalty", "branch-target-in-decode", "delayed-branch", "freeze-flush-predict-not-taken", "effective-cpi-with-stalls", "speculative-execution", "performance-equation", "canceling-branch"]
prerequisites: ["memory-and-branch-delays"]
merged_from: []
---

A five-stage pipeline fetches a new instruction every cycle, but it learns whether a branch is taken only after the branch has been decoded. Until then it has to fetch something, and every wrong choice costs cycles. The chapter on [memory and branch delays](/memory-and-branch-delays) measured that cost and reduced it by deciding branches early and by filling a delay slot. Branch prediction goes further: the processor guesses the outcome, fetches along the guessed path, and repairs the pipeline only when the guess was wrong.

This chapter starts with guesses fixed before the program runs, then builds predictors that learn from each branch's history, and ends with the branch target buffer, the small table that lets a correct guess cost nothing.

**Prerequisites:** [Memory and branch delays](/memory-and-branch-delays) for the branch penalty, deciding branches in ID, predict-not-taken and the delay slot, and [the CPU performance equation](/the-cpu-performance-equation) for CPI.

## The penalty that prediction attacks {#penalty}

The pipeline is the five-stage RISC-V pipeline of the earlier chapters, with stages IF, ID, EX, MEM and WB. Hamacher's textbook calls the same stages Fetch, Decode, Compute, Memory and Write. Recall the rules of [memory and branch delays](/memory-and-branch-delays#branch-penalty):

- If a branch's outcome and target are known at the end of EX, a taken branch costs 2 cycles, because the two instructions fetched behind it are discarded.
- If [a comparator and an adder in ID](/memory-and-branch-delays#target-in-decode) produce them at the end of ID, a taken branch costs 1 cycle.
- A branch that is not taken costs nothing, because the pipeline was already fetching the next instruction in sequence.
- An instruction in a [delay slot](/memory-and-branch-delays#delayed-branch) always executes. A useful one hides the penalty, and a NOP costs the full cycle.

None of the timing examples in this chapter has a data dependence, so the register-file convention does not change any count. For the record, Arkitek's pipeline writes a register in the first half of WB and reads it in the second half of ID.

**Problem.** A loop body has 5 instructions, and the last one is a conditional branch back to the start. The loop runs 100 times, so the branch is taken 99 times and falls through once. There are no other stalls. Count the cycles from the first fetch to the WB of the last instruction for four designs: (a) branch decided in EX, (b) decided in ID, (c) decided in ID with one delay slot filled by a useful instruction from the body, and (d) the same delay slot holding a NOP.

> [!SOLUTION] Show solution
>
> 1. Ideally the pipeline completes one instruction per cycle. There are $100 \times 5 = 500$ instructions, and the last one leaves WB 4 cycles after its fetch. Every instruction, the branch included, passes through all five stages, so the ideal count is $500 + 4 = 504$.
> 2. Design (a): each of the 99 taken branches adds 2 cycles:
>
>    $$
>    504 + 99 \times 2 = 702 .
>    $$
>
> 3. Design (b): each taken branch adds 1 cycle, so the total is $504 + 99 = 603$.
> 4. Design (c): one body instruction moves into the slot, so there are still 500 instructions and no penalty: 504 cycles.
> 5. Design (d): every pass now executes 6 instructions, the last pass included:
>
>    $$
>    100 \times 6 + 4 = 604 .
>    $$
>
> 6. The NOP version is 1 cycle slower than plainly deciding in ID, because the NOP also runs on the final pass, where the branch is not taken and design (b) loses nothing.

Design (b) still loses one cycle per taken branch, and the reason is visible in the top half of Figure 1. The branch $I_j$ is fetched in cycle 1. Its outcome and its target are known at the end of cycle 2, but in cycle 2 the fetch unit has already fetched $I_{j+1}$, the instruction after it in memory. If the branch is taken, $I_{j+1}$ is discarded and the target $I_k$ is fetched in cycle 3.

![Two pipeline diagrams over cycles 1 to 7. Top: the branch Ij is fetched in cycle 1 and decided in ID in cycle 2; Ij+1 is fetched in cycle 2 and discarded; the target Ik is fetched in cycle 3 and writes in cycle 7. Bottom: a branch target buffer hit in cycle 1 lets Ik be fetched in cycle 2, and it writes in cycle 6.](figures/penalty-timing.svg)

*Figure 1. A taken branch decided in ID costs one cycle (top). A correct prediction made in cycle 1, with the target taken from a branch target buffer, costs none (bottom).*

The choice of $I_{j+1}$ was made in cycle 1, while the branch was being fetched and the PC was being incremented by 4. To lose less than one cycle, the processor has to decide in cycle 1, before it has even seen the instruction, what to fetch in cycle 2. That decision is a **branch prediction**. A prediction has two parts: the direction (taken or not taken) and, for a taken guess, the target address.

<Quiz id="q1" />

## Static prediction: one guess per branch {#static-prediction}

The simplest prediction is the one [memory and branch delays](/memory-and-branch-delays#static-schemes) already used: assume that no branch is taken and keep fetching in sequence. If the branch is not taken, $I_{j+1}$ is the right instruction and nothing is lost. If it is taken, $I_{j+1}$ is discarded and the target arrives in cycle 3, which costs the full cycle. The guess is the same for every branch and every execution, so it is called **static prediction**. If branch outcomes were random, half of them would be taken and the guess would be right only 50 percent of the time.

**Guessing by direction.** Branches are far from random, and their direction gives a better static rule. Consider this RISC-V loop, which adds the non-negative values of an array:

```asm
loop:   lw   t1, 0(s0)
        bltz t1, skip       # forward branch
        add  a0, a0, t1     # add the non-negative values
skip:   addi s0, s0, 4
        addi t0, t0, -1
        bnez t0, loop       # backward branch
```

The branch `bnez t0, loop` at the end jumps to a lower address, so its offset is negative. Such a **backward branch** closes a loop, and it is taken on every pass except the last, so "taken" is the right guess for it. The branch `bltz t1, skip` jumps to a higher address. A **forward branch** like this one usually skips rarely needed work, such as an error path or a special case, and "not taken" is the better guess. The rule **backward taken, forward not taken** (BTFN) needs no memory of the past: the hardware looks at the sign bit of the branch offset in the instruction word. Some instruction sets instead give the compiler a hint bit in the branch encoding to set. Either way the guess for a given branch never changes while the program runs, so this is still static prediction.

**Problem.** The loop above runs 40 passes, and the forward branch is taken in 10 of them. A misprediction costs 1 cycle. Assume a correct guess costs nothing because the target of a taken guess is ready for the next fetch; the [branch target buffer](#btb) shows how hardware gets it early. Compare "always not taken" with BTFN: how many branch executions does each predict correctly, and how many penalty cycles does each lose?

> [!SOLUTION] Show solution
>
> 1. Both branches execute on every pass, so there are $2 \times 40 = 80$ predictions. The forward branch is taken 10 times and not taken 30 times. The backward branch is taken 39 times and not taken only on the last pass.
> 2. Always not taken is right exactly when a branch is not taken: $30 + 1 = 31$ of 80, which is 38.75 percent. The other 49 predictions are wrong, so 49 penalty cycles are lost.
> 3. BTFN is right on the 30 not-taken forward executions and on the 39 taken backward ones: $30 + 39 = 69$ of 80, or 86.25 percent. Only 11 predictions are wrong, so 11 cycles are lost.
> 4. The hardware is equally simple, and BTFN saves $49 - 11 = 38$ cycles.

Without such a buffer, the pipeline of Figure 1 makes a taken guess wait for the target computed in ID, so the 39 correct taken guesses would still cost a cycle each. A static taken guess pays off when the target is known before the outcome is.

A common mistake is to count only the loop-closing branch; the forward branch is predicted too.

Arkitek runs this loop on 40 values, 10 of them negative, with either rule. It reports 49 mispredictions out of 80 for predict-not-taken and 11 for BTFN. Its cycle counts differ from the 1-cycle model, since a taken guess redirects fetch from ID, but the misprediction counts agree.

<ArkitekReplay input="verify/arkitek/skip-not-taken.json" label="Replay predict-not-taken on this loop in Arkitek" />

<ArkitekReplay input="verify/arkitek/skip-btfn.json" label="Replay backward-taken, forward-not-taken in Arkitek" />

**In RISC-V and MIPS.** RISC-V branch encodings carry no hint bit. Instead, the RISC-V specification asks software to place the common path in sequence and the rare paths out of line, and to assume that backward branches are predicted taken and forward branches not taken, at least the first time they are met. MIPS II added ["branch likely" instructions](/memory-and-branch-delays#canceling-branch) such as `beql`, which cancel the delay-slot instruction when the branch is not taken; a compiler used them for branches it expected to be taken. MIPS32 deprecated them, and Release 6 removed them.

<Quiz id="q2" />

### Profile-based prediction and compiler hints {#profile-and-hints}

A better static guess comes from watching the program. In **profile-based prediction**, the program is first run on sample input with instrumentation that counts how often each branch is taken. The compiler then reads the profile and arranges each branch so that its common outcome matches what the hardware will assume. This works because most branches are strongly biased: an individual branch is usually taken nearly always or nearly never, so its behaviour in one run predicts its behaviour in the next run, even on different input. GCC and Clang do this with `-fprofile-generate` (build and run to collect the profile) followed by `-fprofile-use` (rebuild with it).

A programmer can state the same knowledge directly. GCC and Clang provide `__builtin_expect(expr, value)`, which tells the compiler that `expr` usually equals `value`. It is normally wrapped in a macro:

```c title="likely.c"
#include <stdio.h>

#define UNLIKELY(x) __builtin_expect(!!(x), 0)

__attribute__((noinline)) static void report(int i) {
    printf("negative value at index %d\n", i);
}

long sum_checked(const int *a, int n) {
    long s = 0;
    for (int i = 0; i < n; i++) {
        if (UNLIKELY(a[i] < 0)) {
            report(i);
            continue;
        }
        s += a[i];
    }
    return s;
}

int main(void) {
    int a[8] = {4, 8, 15, 16, -23, 42, 7, 1};
    printf("sum = %ld\n", sum_checked(a, 8));
    return 0;
}
```

```text output-of="likely.c"
negative value at index 4
sum = 93
```

The `!!` turns any nonzero value into 1, so the comparison with 0 or 1 is exact. The hint never changes the result. RISC-V and x86-64 branches have no hint bits, so there the compiler uses it only to lay out the code, keeping the expected path in a straight line and moving the rare path out of the way. The hardware predictor still sees ordinary branches and learns them at run time. Hints are worth adding only where a profile or a measurement shows the bias; a wrong hint moves the common path out of line.

> [!REALRUN] On a real machine
>
> Compiled for RISC-V with GCC 15 at `-O2`, the hot loop of `sum_checked` is six instructions:
>
> ```text
> .L20:
> 	addiw	a0,a0,1
> 	add	a3,a3,a4
> 	addi	a5,a5,4
> 	beq	a1,a0,.L17
> .L12:
> 	lw	a4,0(a5)
> 	bge	a4,zero,.L20
> 	addi	sp,sp,-48
> ```
>
> For a non-negative value, `bge` jumps backward to `.L20`, a backward branch that BTFN predicts taken. A negative value falls through to the code that builds a stack frame and calls `report`. With the hint removed (the macro defined as plain `(x)`), GCC builds the frame at function entry, saving `ra` and `s2` at once and `s0`, `s1` and `s3` whenever $n > 0$, although no value may ever be negative.

## Dynamic prediction with one bit {#one-bit}

A static rule cannot adapt. A forward branch that happens to be taken most of the time is mispredicted on almost every execution. **Dynamic prediction** lets the hardware record what each branch has done while the program runs and guess from that record.

The simplest record is one bit per branch. In Hamacher's names, the bit has two states: **LNT** (likely not taken) and **LT** (likely taken). The machine starts in LNT. A taken outcome moves it to LT and a not-taken outcome moves it to LNT. In LT it predicts taken and in LNT not taken, so it predicts that a branch will do what it did last time. The top half of Figure 2 draws this machine.

![Top: a two-state machine with LNT and LT; T moves to LT and N moves to LNT. Bottom: a four-state machine with SNT, LNT, LT and ST in a row; from LNT, T jumps to ST; from LT, N drops to SNT; from ST, N goes to LT; from SNT, T goes to LNT.](figures/one-bit-and-four-state.svg)

*Figure 2. The 1-bit predictor (top) and Hamacher's four-state predictor (bottom). T is a taken outcome and N a not-taken one.*

Take a loop that runs 4 passes and is entered twice. Its closing branch produces T, T, T, N each time, and its bit starts in LNT.

| Entry, pass | State | Prediction | Outcome | Result |
|:--|:--|:--|:--|:--|
| 1, 1 | LNT | N | T | miss |
| 1, 2 | LT | T | T | right |
| 1, 3 | LT | T | T | right |
| 1, 4 | LT | T | N | miss |
| 2, 1 | LNT | N | T | miss |
| 2, 2 | LT | T | T | right |
| 2, 3 | LT | T | T | right |
| 2, 4 | LT | T | N | miss |

Every run of the loop costs two misses: one on the last pass, where the loop exits, and one on the first pass of the next entry, because the exit flipped the bit to LNT. If a branch is taken nearly always, the 1-bit predictor still mispredicts it twice for each exception.

**The branch history table.** The bits live in a small memory called a **branch history table** (BHT), or branch-prediction buffer, indexed by the low bits of the branch's address. Instructions are 4 bytes, so the two lowest bits are always 0 and are skipped: a 1024-entry table uses address bits 11 to 2 as its index. The table has no tags, so two branches whose addresses agree in those bits share an entry and disturb each other's history. The bit is therefore only a hint, which is acceptable because a wrong hint costs a misprediction and never a wrong result: the branch is still checked when it executes. A history table alone gives only a direction. The target is still computed when the branch is decoded, and the section on [the branch target buffer](#btb) supplies it earlier.

<Quiz id="q3" />

## Four states: the hysteresis machine {#four-state}

The extra miss comes from changing the prediction after a single surprise. A predictor with more states can require stronger evidence before it changes its mind. Hamacher's four-state machine, in the bottom half of Figure 2, adds **SNT** (strongly likely not taken) and **ST** (strongly likely taken). Other textbooks call the four states strongly not taken, weakly not taken, weakly taken and strongly taken.

- It starts in LNT. A taken outcome sends it straight to ST, and a not-taken outcome to SNT.
- In ST, one not-taken outcome moves it only to LT, and from LT a taken outcome brings it back to ST.
- In LT, a not-taken outcome drops it to SNT.
- In SNT, a not-taken outcome keeps it there, and a taken outcome moves it to LNT.

It predicts taken in ST and LT, and not taken in SNT and LNT. The machine has **hysteresis**: once it is in ST, one contrary outcome does not change the prediction.

The same loop, 4 passes entered twice, starting in LNT:

| Entry, pass | State | Prediction | Outcome | Result |
|:--|:--|:--|:--|:--|
| 1, 1 | LNT | N | T | miss |
| 1, 2 | ST | T | T | right |
| 1, 3 | ST | T | T | right |
| 1, 4 | ST | T | N | miss |
| 2, 1 | LT | T | T | right |
| 2, 2 | ST | T | T | right |
| 2, 3 | ST | T | T | right |
| 2, 4 | ST | T | N | miss |

The exit on pass 4 drops the state only to LT, which still predicts taken, so the first pass of the second entry is predicted correctly. From the second entry on, each run of the loop costs one miss, on its last pass.

The gain depends on the loop length. For a loop of 4 passes entered 10 times, the branch executes 40 times. The 1-bit predictor misses twice per entry, 20 times, and is right 50 percent of the time. The four-state machine misses twice on the first entry and once on each of the other 9, which is 11 misses and 72.5 percent. For a loop of 100 passes entered 10 times, the branch executes 1000 times: the 1-bit predictor misses 20 times (98 percent right) and the four-state machine 11 times (98.9 percent). Long loops are predicted well by both; the extra state matters most for short loops that are entered often.

<Quiz id="q4" />

## The 2-bit saturating counter {#saturating-counter}

Four states need two bits per branch, and most processors encode them as a **2-bit saturating counter**: 00 is SNT, 01 is LNT, 10 is LT and 11 is ST. The counter predicts taken when it holds 10 or 11, which is when its high bit is 1. A taken outcome adds 1 and a not-taken outcome subtracts 1, except that the counter **saturates**: it stays at 11 on a taken outcome and at 00 on a not-taken one.

![Four states in a row, 00 SNT, 01 LNT, 10 LT and 11 ST. T arrows go one state right, N arrows one state left, with self-loops at 00 on N and at 11 on T. States 10 and 11 are shaded as predict taken. The arrows 01 to 10 on T and 10 to 01 on N are red: the four-state machine sends these to ST and SNT instead.](figures/saturating-counter.svg)

*Figure 3. The 2-bit saturating counter. The two red arrows are where it differs from the four-state machine of Figure 2.*

The counter and the four-state machine differ in exactly two arrows, drawn in red in Figure 3. From LNT, a taken outcome moves the counter one step, to LT, where the four-state machine jumps to ST. From LT, a not-taken outcome moves the counter one step back, to LNT, where the four-state machine drops to SNT.

On the 4-pass loop the difference does not show. The counter starts at 01, misses the first pass and climbs through 10 to 11. The exit miss takes it to 10, so the second entry starts with a taken prediction and misses only on its last pass. It makes the same predictions as the four-state machine and gives the same 11 misses over 10 entries.

The idea generalises to an $n$-bit counter, which counts from 0 to $2^n - 1$ and predicts taken when its value is at least $2^{n-1}$, the upper half of its range. A 3-bit counter, for example, counts from 0 to 7 and predicts taken from 4 up. Studies of real programs found that 2-bit counters do almost as well as wider ones, so 2 bits per entry became the usual choice.

The program below runs all three predictors on the same outcome strings. The states are numbered 0 (SNT) to 3 (ST) for all three machines, and each machine is a function from the state and the outcome to the next state; the 1-bit machine uses only states 1 and 2.

```c id="predict-core"
static int one_bit(int s, int t) { (void)s; return t ? 2 : 1; }

static int hysteresis(int s, int t) {
    static const int next[4][2] = {{0, 1}, {0, 3}, {0, 3}, {2, 3}};
    return next[s][t];                  /* next[state][outcome] */
}

static int counter(int s, int t) {
    if (t) return s < 3 ? s + 1 : 3;    /* saturate at 11 */
    return s > 0 ? s - 1 : 0;           /* saturate at 00 */
}

static int misses(int (*next)(int, int), int s, const char *seq) {
    int m = 0;
    for (; *seq; seq++) {
        int t = *seq == 'T';
        m += (s >= 2) != t;
        s = next(s, t);
    }
    return m;
}
```

<details><summary>Full program</summary>

```c title="predict.c"
#include <stdio.h>

/* States: 0 SNT, 1 LNT, 2 LT, 3 ST. Predict taken when s >= 2. */
static int one_bit(int s, int t) { (void)s; return t ? 2 : 1; }

static int hysteresis(int s, int t) {
    static const int next[4][2] = {{0, 1}, {0, 3}, {0, 3}, {2, 3}};
    return next[s][t];                  /* next[state][outcome] */
}

static int counter(int s, int t) {
    if (t) return s < 3 ? s + 1 : 3;    /* saturate at 11 */
    return s > 0 ? s - 1 : 0;           /* saturate at 00 */
}

static int misses(int (*next)(int, int), int s, const char *seq) {
    int m = 0;
    for (; *seq; seq++) {
        int t = *seq == 'T';
        m += (s >= 2) != t;
        s = next(s, t);
    }
    return m;
}

static void row(const char *name, const char *seq, int start) {
    printf("%-12s %6d %8d %8d\n", name, misses(one_bit, 1, seq),
           misses(hysteresis, start, seq), misses(counter, start, seq));
}

int main(void) {
    char loop10[41] = "";
    for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 4; j++) {
            loop10[4 * i + j] = j < 3 ? 'T' : 'N';
        }
    }
    printf("%-12s %6s %8s %8s\n", "outcomes", "1-bit", "4-state", "counter");
    row("loop 4x2", "TTTNTTTN", 1);
    row("loop 4x10", loop10, 1);
    row("alternating", "TNTNTNTN", 1);
    row("short loops", "TTNNTNTTN", 1);
    row("ten from 00", "TNTTNTNTTN", 0);
    return 0;
}
```

</details>

It prints the number of misses of each predictor:

```text output-of="predict.c"
outcomes      1-bit  4-state  counter
loop 4x2          4        3        3
loop 4x10        20       11       11
alternating       8        5        8
short loops       6        7        7
ten from 00       8        6        8
```

The first two rows repeat the loop traces above. The other three are outcome strings on which the machines part ways, and the next section traces them.

Arkitek's pipeline uses the same 1-bit and 2-bit counters, starting at not taken and at 01, behind a branch target buffer, with branches decided in ID. The RISC-V program below enters a 4-pass loop twice:

```asm
        li   s0, 2          # enter the inner loop twice
outer:  li   t0, 4          # 4 passes each time
        addi s0, s0, -1
inner:  addi t0, t0, -1
        addi a0, a0, 1      # the loop body
        bnez t0, inner      # T, T, T, N
        bnez s0, outer      # T, N
        li   a7, 10
        ecall
```

Arkitek counts 6 mispredictions with 1-bit entries and 5 with 2-bit counters: the inner branch contributes the 4 and 3 traced above, and the outer branch, taken once and then not taken, contributes 2 in both. The program finishes in 43 and 42 cycles, one cycle for each misprediction on top of 33 instructions and 4 cycles of pipeline fill.

<ArkitekReplay input="verify/arkitek/loop-1bit-btb.json" label="Replay the 1-bit predictor on this loop in Arkitek" />

<ArkitekReplay input="verify/arkitek/loop-2bit-btb.json" label="Replay the 2-bit counter on this loop in Arkitek" />

### When the counter and the hysteresis machine disagree {#fsm-vs-counter}

The two red arrows of Figure 3 matter when a branch changes direction often. Consider a branch that alternates: inside a loop over $i = 0, 1, \dots, 7$, the code `andi t2, t1, 1` keeps only bit 0 of $i$, and `beqz t2, even` is taken exactly when $i$ is even. The outcomes are T, N, T, N and so on, eight in all, and every machine starts at LNT (01).

- **1-bit:** each outcome is the opposite of the previous one, so all 8 predictions miss.
- **Counter:** 01 predicts N and misses, T moves it to 10. 10 predicts T and misses, N moves it back to 01. It oscillates between 01 and 10 forever and misses all 8.
- **Four-state machine:** the first T sends it from LNT to ST. The N that follows misses but drops it only to LT, and the next T is predicted correctly and returns it to ST. From then on it misses every N and predicts every T: 5 misses and 3 right.

On this branch the four-state machine beats the counter, and the counter is no better than one bit. The reverse also happens. The fourth row of the program output is a loop entered four times with 3, 1, 2 and 3 passes, whose closing branch gives T, T, N, N, T, N, T, T, N. The 1-bit predictor misses 6 times and both 2-bit machines 7 times. After an exit, the four-state machine still predicts taken from LT, and the entry with a single pass, whose branch falls through at once, is mispredicted. The rule "one miss per run of the loop" holds only for loops that run more than one pass per entry.

The last row starts both 2-bit machines in 00 on a sequence of ten outcomes, T, N, T, T, N, T, N, T, T, N. Traced with the four-state machine, it gives 4 right predictions, as the 6 misses in the output show. A true 2-bit saturating counter gives only 2 right out of 10, with the final state 10 in both cases. A trace has to name the machine it uses, because "2-bit predictor" alone does not say which of the two is meant.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [The 1-bit and 2-bit predictors on a loop](arkitek:topic/hz-predict) steps through the counters of a loop branch.
> - [A 1-bit predictor on a loop](arkitek:exercise/haz14-x-1bit) asks for each prediction, the bit afterwards and the misses.
> - [A 2-bit counter on an alternating branch](arkitek:exercise/haz14-x-2bit-alt) asks the same for a counter that starts strongly taken.

## The branch target buffer {#btb}

A direction is not enough to fetch from. In cycle 1 the branch has not been decoded, so the processor does not yet know that the word being fetched is a branch, let alone its target. Predicting taken without the target gains nothing in this pipeline: the target is computed in ID, at the end of cycle 2, so the target instruction can be fetched only in cycle 3, which is the same one-cycle loss as a wrong not-taken guess.

The **branch target buffer** (BTB) solves this with a small, fast memory that is searched with the PC in the fetch cycle, in parallel with the instruction fetch. Each entry holds three things:

- the address of a branch, which acts as the tag that identifies it,
- 1 or 2 state bits for its direction,
- the branch's target address.

In Figure 4 the PC holds 0x1048. While that word is fetched, the PC is looked up in the table and matches an entry, so the processor knows in cycle 1 that this word is a branch. The entry's state is ST, so the prediction is taken, and the stored target 0x1010 becomes the fetch address for cycle 2. If no entry matches, the word is either not a branch or a branch not seen recently, and fetch continues at PC + 4 as usual.

![A PC box holding 0x1048 above a table with columns branch address, state and target. The highlighted row is 0x1048, ST, 0x1010. Below, a box says: match, state ST: predict taken; next fetch from 0x1010. A last line says: no match: next fetch from PC + 4 = 0x104C.](figures/btb-lookup.svg)

*Figure 4. A BTB lookup in the fetch cycle. A matching entry that predicts taken supplies the target for the next fetch.*

The bottom half of Figure 1 shows the timing. The branch is fetched and looked up in cycle 1, and the predicted target $I_k$ is fetched in cycle 2. If the prediction is right, no cycle is lost, and the one-cycle penalty of deciding in ID falls to zero. If ID finds that the branch is in fact not taken, $I_k$ is discarded and $I_{j+1}$ is fetched in cycle 3, which costs one cycle. In cycle 2, ID also computes the real outcome and updates the entry's state bits. A branch that is not in the buffer gets a new entry when it is decoded.

The buffer keeps only recently executed branches. Hamacher gives about 1024 entries as a typical size. Because each entry is tagged with its branch address, a BTB never applies one branch's prediction to another, which an untagged history table can do. Some designs keep both: a large untagged table of 2-bit counters for the direction and a smaller tagged BTB for targets. Others attach the prediction bits to each block of the instruction cache.

A predicted taken branch from the BTB costs nothing only when both the direction and the target are right. An indirect jump such as `jalr` can go to a different target each time, and a BTB that predicts the old target is wrong even though the jump was taken.

> [!DEEPER] Going deeper: how far 2-bit tables go
>
> For profile-based prediction, Hennessy and Patterson found on SPEC92 an average misprediction rate of 9 percent for floating-point programs and 15 percent for integer programs, which also branch more often (branch frequency ranged from 3 to 24 percent), so static prediction is weakest where branches are most common. They also measured a 4096-entry table of 2-bit counters on the SPEC89 benchmarks. The floating-point kernels nasa7, matrix300 and tomcatv were mispredicted at most 1 percent of the time, while the integer program eqntott was mispredicted 18 percent of the time. An unlimited table did hardly better than 4096 entries, so capacity was not the limit: each counter sees only its own branch's past. Modern predictors therefore also use the outcomes of the branches that ran just before (global history), as correlating predictors, gshare and TAGE do, and combine several predictors with a chooser. These designs belong with [superscalar operation](/superscalar-operation#speculation), where a misprediction throws away many more instructions.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [The branch target buffer](arkitek:topic/hz-btb) steps through a nested loop with the table of entries beside the pipeline and compares the run without a BTB.
> - [When the BTB is read](arkitek:exercise/haz14-x-btb-when) asks in which stage the lookup happens.

## The cost of mispredictions in CPI {#misprediction-cpi}

Predictions affect performance only through the cycles lost on mispredictions. Let $f_b$ be the fraction of executed instructions that are branches, $m$ the fraction of branches mispredicted and $p$ the penalty of one misprediction in cycles. With an ideal CPI of 1 and no other stalls,

$$
\text{CPI} = 1 + f_b \times m \times p .
$$

The product $m \times p$ is the average loss per branch that [memory and branch delays](/memory-and-branch-delays#branch-cost) called $p$. The three factors are independent. A program with few branches gains little from any predictor, and a deep pipeline, where branches resolve many stages after fetch, multiplies every misprediction by a large $p$. The formula $\text{CPI} = 1 + (1 - x)$ for accuracy $x$ is the special case in which every instruction is a branch and $p = 1$, and it overstates the cost when $f_b \times p < 1$ but understates it on a deep pipeline, where $f_b \times p > 1$. The general way to add stall cycles to CPI is in the chapter on [pipeline performance](/pipeline-performance#cpi-with-stalls).

For a predictor that only guesses not taken, the misprediction rate is the fraction of branches that are taken.

**Problem.** In a program, 22 percent of the executed instructions are branches, and 70 percent of the branches are taken. Processor A always predicts not taken and loses 1 cycle on every taken branch. Processor B has a BTB and loses 1 cycle on every misprediction. Both have the same clock. (a) What is A's accuracy, and what accuracy must B reach to be at least as fast as A? (b) If B is right 92 percent of the time, what is its speedup over A?

> [!SOLUTION] Show solution
>
> 1. A is right exactly when a branch is not taken, so its accuracy is $1 - 0.70 = 0.30$, or 30 percent, and its CPI is
>
>    $$
>    1 + 0.22 \times 0.70 \times 1 = 1.154 .
>    $$
>
> 2. With accuracy $a$, B's CPI is $1 + 0.22\,(1 - a)$. It is at most 1.154 when $1 - a \le 0.70$, so B needs an accuracy of at least 30 percent, the same as A's.
> 3. With $a = 0.92$, B's CPI is
>
>    $$
>    1 + 0.22 \times 0.08 = 1.0176 .
>    $$
>
> 4. The clocks are equal, so the speedup is the ratio of the CPIs:
>
>    $$
>    \frac{1.154}{1.0176} = 1.134 ,
>    $$
>
>    and B is about 13.4 percent faster. B gains because a correct taken prediction costs it nothing: the target comes from the BTB in cycle 1.

The trap in part (a) is to answer 70 percent. That is the taken fraction, which equals A's misprediction rate; A's accuracy is the remaining 30 percent.

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [CPI with a two-bit predictor and a BTB](arkitek:exercise/haz14-x-cpi-btb) asks for the CPI of a nested loop.
> - [Predictors that learn](arkitek:lesson/haz14-predict) is a short lesson on the predictors and the BTB, with exercises.

## Practice {#practice}

**Problem 1: two taken branches with a BTB.** [Problem 1 of memory and branch delays](/memory-and-branch-delays#practice) runs an `add`, then `j L1`, then at L1 a taken `beq x5, x0, L2`, and at L2 `or x6, x7, x8`, with the instructions that follow each branch in memory fetched behind it and discarded. There the `or` writes in cycle 10 with branches decided in ID and in cycle 12 with branches decided in EX. In which cycle does it write if a BTB predicts both branches correctly?

> [!SOLUTION] Show solution
>
> 1. Without branches, four instructions fetched in cycles 1 to 4 write in cycles 5 to 8, so the `or` would write in cycle 8.
> 2. With correct BTB predictions, the target of each branch is fetched in the cycle right after it, so the `or` is fetched in cycle 4 and writes in cycle 8.
> 3. The penalties add: 2 cycles lost with ID decisions, 4 with EX decisions, and none with the BTB. The second branch's target is not free just because the branch itself was fetched early; it is known only when that branch is decoded or predicted.

Working backwards from a measured cycle count to the fraction of branches taken is [Problem 2 of memory and branch delays](/memory-and-branch-delays#practice).

**Problem 2: recovering a loop from two accuracies.** A loop contains a forward branch and a backward branch that closes it. Each time the loop is entered it runs $n$ passes, and the forward branch is taken in $k$ of them. For one entry, "always not taken" is right on 40 percent of the branch executions and BTFN on 85 percent. Find $n$ and $k$.

> [!SOLUTION] Show solution
>
> 1. Both branches run on every pass, which gives $2n$ executions. The backward branch is not taken only on the last pass.
> 2. Always not taken is right on the $n - k$ not-taken forward executions and on the 1 not-taken backward one:
>
>    $$
>    \frac{n - k + 1}{2n} = 0.40 .
>    $$
>
> 3. BTFN is right on the same $n - k$ forward executions and on the $n - 1$ taken backward ones:
>
>    $$
>    \frac{2n - k - 1}{2n} = 0.85 .
>    $$
>
> 4. Subtracting the first equation from the second gives $(n - 2)/(2n) = 0.45$, so $n - 2 = 0.9n$ and $n = 20$.
> 5. Then $(21 - k)/40 = 0.40$, so $21 - k = 16$ and $k = 5$. Check: always not taken is right on 16 of 40 and BTFN on 34 of 40. Forgetting the backward branch's one not-taken pass leads to equations with no solution.

**Problem 3: a BTB trace.** The RISC-V code below adds the non-negative words of a list and counts the negative ones; the first column is the address in hex.

```asm
3A00  loop: lw   t1, 0(s6)
3A04        addi s6, s6, 4
3A08        addi s5, s5, -1
3A0C        bltz t1, neg
3A10        add  s8, s8, t1
3A14  test: bgtz s5, loop
3A18        li   a7, 10
3A1C        ecall
3A20  neg:  addi s9, s9, 1
3A24        j    test
```

The BTB uses the four-state machine. Initially it holds two entries: 3A0C in state SNT with target 3A20, and 3A14 in state LT with target 3A00. Register s5 holds 3, and the words read are 5, −2 and 7. A branch that is not in the buffer gets a new entry in state LNT when it is decoded, and its state is then updated with the outcome. For each branch execution, give the address fetched in the cycle after the branch, whether the prediction is right, and the new state. Then count the penalty cycles with the BTB and with plain predict-not-taken, both with branches decided in ID.

> [!SOLUTION] Show solution
>
> 1. Run the program first. Pass 1 reads 5, pass 2 reads −2 (so it takes the detour through `neg` and `j test`), and pass 3 reads 7. After the three passes s5 is 0, and `bgtz` falls through. That gives seven branch executions.
> 2. Trace them through the buffer:
>
>    | # | Branch | State | Fetched next | Outcome | Result | New state |
>    |:--|:--|:--|:--|:--|:--|:--|
>    | 1 | 3A0C | SNT | 3A10 | N | right | SNT |
>    | 2 | 3A14 | LT | 3A00 | T | right | ST |
>    | 3 | 3A0C | SNT | 3A10 | T | miss | LNT |
>    | 4 | 3A24 | none | 3A28 | T | miss | ST |
>    | 5 | 3A14 | ST | 3A00 | T | right | ST |
>    | 6 | 3A0C | LNT | 3A10 | N | right | SNT |
>    | 7 | 3A14 | ST | 3A00 | N | miss | LT |
>
> 3. Row 4 is the unconditional `j test`. It is not in the buffer the first time it is fetched, so 3A28 is fetched behind it and discarded; the jump costs a cycle like any taken branch. Its new entry goes from LNT to ST on the taken outcome.
> 4. There are 3 misses, so the BTB loses 3 cycles. On a miss, the right instruction is fetched in the cycle after ID.
> 5. Predict-not-taken loses a cycle on every taken branch. Rows 2, 3, 4 and 5 are taken, so it loses 4 cycles.
> 6. A branch missing from the buffer causes no stall: fetch simply continues at PC + 4, which is right if the branch is not taken.

**Problem 4: one sequence, two machines.** Starting in state 00, trace the outcomes T, N, T, T, N, T, N, T, T, N through the four-state machine and through the 2-bit saturating counter. How many predictions does each get right, and what is the final state?

> [!SOLUTION] Show solution
>
> 1. Number the states 00 (SNT), 01 (LNT), 10 (LT) and 11 (ST); a state of 10 or 11 predicts taken.
> 2. Four-state machine: the states before each outcome are 00, 01, 00, 01, 11, 10, 11, 10, 11, 11. The right predictions are outcomes 2, 6, 8 and 9, so 4 of 10 are right. The jump from 01 to 11 on outcome 4 does the work: from then on the machine never leaves the taken half, because a single N in 11 only reaches 10.
> 3. Counter: the states before each outcome are 00, 01, 00, 01, 10, 01, 10, 01, 10, 11. Only outcomes 2 and 9 are predicted right, so 2 of 10 are right. From outcome 4 on, the counter swings between 01 and 10, exactly as on the alternating branch.
> 4. Both end in state 10 after the last N.

## Where these predictors stop working {#limits}

Every predictor in this chapter looks at one branch at a time. A branch whose outcome depends on another branch, such as a second test of a condition that is itself unpredictable, or on a pattern longer than the counter can remember, defeats them, and so does a branch on random data. The chapter on [pipeline performance](/pipeline-performance#real-core) measures what such branches cost on a real core, where a data-dependent branch on random values runs far slower than the same branch on sorted values. Processors that issue several instructions per cycle and execute past unresolved branches depend on prediction even more; [superscalar operation](/superscalar-operation#speculation) takes up speculation and what it takes to undo a wrong guess.

## Sources {#sources}

- The four-state machine (fig. 6.12b), the 1-bit machine, the branch target buffer and its typical size follow V. C. Hamacher, Z. G. Vranesic, S. G. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th ed., McGraw-Hill, 2012, section 6.6.
- The branch-prediction buffer, the $n$-bit counter, profile-based prediction and the SPEC89 measurements of a 4096-entry 2-bit table are from J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, Appendix C.
- The guidance on backward and forward branches is from The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA, section on conditional branches.
- `__builtin_expect` and profile feedback are documented in the GCC manual, "Other Built-in Functions" and "Optimize Options".
