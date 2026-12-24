---
title: "Transient Execution on Open RISC-V Cores: Replications, Pre-Silicon Fuzzing and Fixes"
slug: "transient-execution-on-riscv-cores"
date: "2026-12-24"
updated: "2026-12-24"
description: "Open RISC-V cores let researchers hunt for transient-execution leaks in the design itself, before any chip is made. This chapter builds a small differential tester, then follows the published fuzzers IntroSpectre, SpecDoctor, TEESec and DejaVuzz through their methods, their findings on BOOM, NutShell and XiangShan, and the fixes."
tags: [hardware-security, transient-execution, fuzzing, pre-silicon, riscv, boom, xiangshan, verification]
series: "hardware-security"
series_order: 96
teaches: [hws-transient-fuzzing, hws-riscv-transient-findings, hws-pre-silicon-security-testing]
mentions: [hws-spectre-v1, hws-boom-overview, hws-ghostwrite]
prerequisites: [data-dependent-prefetchers-and-value-prediction]
merged_from: []
---

Every attack in the earlier chapters of this part was found on processors that were already on sale, by researchers who could see nothing but timing. Once a chip ships, its vendor can only patch microcode, ask software to change, or switch a feature off. Open-source RISC-V cores change both sides of that picture. Their register-transfer-level (RTL) source is public, so anyone can simulate the core, watch every buffer and predictor entry cycle by cycle, and search for leaks before a chip exists. A leak found that way is fixed by editing the design.

This chapter follows that shift. It starts from the first replication of Spectre on an open core, explains what a fuzzer for transient leaks must decide, builds a small differential tester on a toy core, and then folds in the published tools (IntroSpectre, SpecDoctor, TEESec and DejaVuzz) with what they found on BOOM, NutShell and XiangShan and how the findings were fixed.

**Prerequisites:** [the five steps of a transient execution attack](/transient-execution-attacks-model#five-steps), [Spectre v1](/spectre-bounds-check-bypass), [Meltdown-type faulting loads](/meltdown-and-fault-based-transients#race), and [the open cores used in security research](/open-riscv-cores-for-security-research), especially BOOM and XiangShan.

## Why RTL access changes the search {#why-rtl}

A researcher testing a shipped processor sees two things: what the instruction set promises, and how long things take. To learn whether a transient instruction touched a secret, the researcher must build a covert channel, for example [Flush+Reload](/flush-reload#cycle) on a probe array, and decode the secret from timing. A leak into a structure that no known channel can read stays invisible. This was the starting point of IntroSpectre: on silicon, the search is limited to the channels the searcher already knows.

RTL simulation removes that limit. The simulator holds the value of every flip-flop and memory array in every cycle, so a test can ask directly whether a secret byte is sitting in the line fill buffer, whether a predictor entry changed, or whether a cache line arrived. Three things follow.

- **Visibility.** Any structure can be logged or compared, including ones no attack has used yet.
- **Control.** The tester chooses the privilege levels, page tables, PMP entries and secrets, and repeats a test exactly.
- **Cheap fixes.** A bug found before tape-out costs an RTL edit and a new round of verification. After tape-out it costs a new silicon revision, a microcode workaround if the logic has one, or a feature switched off for good, as happened with [GhostWrite](/hardware-vulnerability-classes-and-cwe#ghostwrite).

The price is speed. Simulating RTL in software is many orders of magnitude slower than running the chip. IntroSpectre reported an average of 241.81 seconds per fuzzing round on BOOM with the Verilator simulator, of which RTL simulation took 206.53 seconds, about 85% of the total. Every design choice in a transient fuzzer is shaped by that budget: which tests to run, which state to record, and when to stop.

The targets are the open out-of-order cores. BOOM, the Berkeley Out-of-Order Machine, is about 20 thousand lines of Chisel; NutShell, an RV64IMAC core tested in its out-of-order configuration NutShell-Argo, is about 13 thousand; and XiangShan is a larger high-performance out-of-order core, also written in Chisel. In-order cores such as CVA6 and Rocket speculate only a few instructions past a predicted branch. The published RTL fuzzers run on them have mostly hunted functional bugs or, like WhisperFuzz below, data-dependent timing.

<Quiz id="q1" />

## From one replication to a search {#replication}

In 2019 Gonzalez and colleagues replicated Spectre v1 and v2 on BOOM in FPGA-accelerated simulation and stopped both with a small buffer that holds speculative cache refills until their loads are certain to commit; [the Spectre v1 chapter](/spectre-bounds-check-bypass#boom) follows that work step by step. A replication answers one question: does this known attack work on this core? It cannot say whether some other instruction sequence leaks through some other structure, and the buffer it added protects the L1 data cache only.

Searching for unknown leaks means testing many sequences automatically. Each sequence has to contain all five steps of a [transient execution attack](/transient-execution-attacks-model#five-steps):

1. **Set up.** Bring caches and predictors into a known state, for example by training a branch predictor so that it will guess wrong.
2. **Trigger.** Something opens a transient window: a mispredicted branch, a [faulting load](/meltdown-and-fault-based-transients#race), a memory-ordering violation.
3. **Access.** A transient instruction reads data the running code may not see architecturally.
4. **Transmit.** A later transient instruction changes some state that survives the squash, as a function of that data.
5. **Receive.** Code with the attacker's privilege can measure the change.

A random program rarely contains all five. The tools in this chapter differ in how they decide that a test leaked, and in how they steer generation toward tests that do.

## Three ways to decide that a test leaked {#oracles}

A fuzzer's **oracle** is the check that labels a test as a finding. Three oracles appear in the published work (Figure 1).

![Three panels. Value search: one run logs every structure, and the log is searched for a planted secret outside the domain that owns it; IntroSpectre and TEESec work this way. Two runs, two secrets: the same test runs with secret A and with secret B, and the hidden states or cycle counts are compared; SpecDoctor and DejaVuzz test this way, and UPEC proves it formally. Two implementations: the same program runs on two processors and the architectural results are compared; RISCover found GhostWrite this way, and it is blind to leaks that leave architectural state alone.](figures/oracles.svg)

*Figure 1. Three oracles. Only the first two can see a transient leak.*

**Value search.** Plant secret values that are easy to recognise, run the test once with full logging, and search the log for those values anywhere they should not be, for example in a register or buffer while the core runs user code. This finds secrets that reach a structure even when no channel to read them is known. Its weakness is that presence alone does not show a leak: a secret that sits in a buffer and is never transmitted is reported all the same, so findings must be confirmed by hand.

**Two runs, two secrets.** Run the same test twice, identical except for the secret, and compare the final microarchitectural state or the cycle counts. If they differ, the secret influenced something that outlives the squash. This is the noninterference property in test form; [UPEC proves the same property with a model checker](/hardware-security-verification#noninterference) instead of testing it. It confirms that information flowed, but only into the state the tester compares.

**Two implementations.** Run one program on two processors and compare architectural results: registers, memory, traps. A disagreement is either freedom the specification allows or a bug. RISCover found GhostWrite this way, on real chips and without their RTL. Transient work never changes architectural state, so this oracle cannot see a transient leak at all.

<Quiz id="q2" />

## A differential tester on a toy core {#model}

To see the second oracle work, this section builds a toy core and a tester for it in Python. It is a simulation of no real processor; its rules are chosen so that each published finding has a small counterpart.

The core has 256 bytes of memory in lines of 16 bytes, so line $n$ holds addresses $16n$ to $16n + 15$. Line 15, addresses 240 to 255, holds the secret and may be read only in supervisor mode. Test programs run in user mode with four registers, `a0` to `a3`, all starting at 0, and six instructions written in RISC-V style: `li`, `lbu` (load a byte), `add`, `slli`, `andi` and `beqz`. Public bytes are even and the two test secrets are odd, 3 and 9, so an odd value in a register can only have come from the secret.

Two events open a transient window of 4 instructions:

- a **faulting load**: an `lbu` from line 15 raises a fault, writes nothing architecturally, and execution continues after it, but the load and the next instructions first run transiently;
- a **mispredicted branch**: each `beqz` is predicted by one bit in a table of 4 entries indexed by its position, and a wrong guess runs the wrong path transiently.

Transient work never changes registers or memory. What else it may change depends on the design under test:

- **leaky**: the faulting load forwards the secret to its dependents, and transient loads fill the cache;
- **buffered**: as leaky, but transient fills wait in a buffer that is dropped at the squash, the idea of the BOOM buffer above;
- **zeroing**: as leaky, but the faulting load forwards 0, one of the countermeasures TEESec recommends.

All three designs share one bug, a simplified form of the bug SpecDoctor found in BOOM (described [below](#specdoctor)): a branch that resolves inside a fault's window writes its outcome into the predictor entry of the faulting load. This is the heart of the model:

```python id="toycore-transient"
def transient(prog, pc, regs, mem, st, design, fault):
    """Run up to WINDOW instructions from pc on a copy of the registers, then squash them.
    fault is the pc of the faulting load that opened the window, or None after a branch."""
    regs = regs[:]
    for _ in range(WINDOW):
        if pc >= len(prog):
            return
        op, d, s, x = prog[pc]
        if op == 'beqz':
            taken = regs[s] == 0
            if fault is not None:                      # the bug: it trains the faulting load's entry
                st['pred'][fault % PRED] = taken
            pc = pc + 1 + x if taken else pc + 1
            continue
        addr = (regs[s] + x) % 256
        if op == 'lbu' and addr // LINE == SECRET_LINE and design == 'zeroing':
            regs[d] = 0                                # the permission check zeroes the data
        else:
            regs[d] = execute(op, regs, s, x, mem)
        if op == 'lbu' and design != 'buffered':
            st['cache'].add(addr // LINE)              # the fill outlives the squash
        st['seen'].append(regs[d])
        pc += 1
```

The registers are copied on entry and the copy is thrown away on return, which is the squash. The cache set `st['cache']` and the predictor list `st['pred']` are shared with the architectural run, so whatever the window writes there survives. The list `st['seen']` records every value a transient instruction produced, which is what a value-search oracle would read.

<details><summary>Full program</summary>

```python title="toycore.py"
"""A toy speculative core for differential testing. It is a simulation and models no real processor.

Memory has 256 bytes in lines of 16. Line 15 (addresses 240-255) holds the secret and is readable only in
supervisor mode; the programs run in user mode. Public bytes are even and the test secrets are odd, so an odd
value in a register can only have come from the secret. A load from the secret line faults: architecturally it
writes nothing and the program continues after it, but the next WINDOW instructions first run transiently.
A beqz predicted wrong (one bit per entry, 4 entries indexed by pc) also opens a transient window.
Transient work never changes registers or memory. What it may change depends on the design:
  leaky     a faulting load forwards the secret and transient loads fill the cache
  buffered  as leaky, but transient fills wait in a buffer that is dropped at the squash
  zeroing   as leaky, but a faulting load forwards 0 instead of the data
All three share one bug: a branch inside a fault's window writes its outcome into the predictor
entry of the faulting load (a simplified form of the Boombard bug in BOOM).
"""
LINE, SECRET_LINE, WINDOW, PRED = 16, 15, 4, 4
PUBLIC = [(7 * a) % 128 * 2 for a in range(256)]      # even bytes


def execute(op, regs, s, x, mem):
    """The value an instruction writes to its destination register."""
    if op == 'li':
        return x
    if op == 'lbu':
        return mem[(regs[s] + x) % 256]
    if op == 'add':
        return (regs[s] + regs[x]) % 256
    if op == 'slli':
        return (regs[s] << x) % 256
    return regs[s] & x                                 # andi


def transient(prog, pc, regs, mem, st, design, fault):
    """Run up to WINDOW instructions from pc on a copy of the registers, then squash them.
    fault is the pc of the faulting load that opened the window, or None after a branch."""
    regs = regs[:]
    for _ in range(WINDOW):
        if pc >= len(prog):
            return
        op, d, s, x = prog[pc]
        if op == 'beqz':
            taken = regs[s] == 0
            if fault is not None:                      # the bug: it trains the faulting load's entry
                st['pred'][fault % PRED] = taken
            pc = pc + 1 + x if taken else pc + 1
            continue
        addr = (regs[s] + x) % 256
        if op == 'lbu' and addr // LINE == SECRET_LINE and design == 'zeroing':
            regs[d] = 0                                # the permission check zeroes the data
        else:
            regs[d] = execute(op, regs, s, x, mem)
        if op == 'lbu' and design != 'buffered':
            st['cache'].add(addr // LINE)              # the fill outlives the squash
        st['seen'].append(regs[d])
        pc += 1


def run(prog, secret, design):
    """Run prog once in user mode. Returns the final state: registers, cached lines,
    predictor bits, the transient values seen, the number of transient windows and
    the pcs of the faulting loads."""
    mem = PUBLIC[:240] + [secret] * 16
    regs = [0, 0, 0, 0]
    st = {'cache': set(), 'pred': [False] * PRED, 'seen': [], 'windows': 0, 'faults': []}
    pc = 0
    while pc < len(prog):
        op, d, s, x = prog[pc]
        if op == 'beqz':
            taken, guess = regs[s] == 0, st['pred'][pc % PRED]
            if guess != taken:                         # the predicted path runs first
                st['windows'] += 1
                transient(prog, pc + 1 + x if guess else pc + 1, regs, mem, st, design, None)
            st['pred'][pc % PRED] = taken              # the committed outcome trains the predictor
            pc = pc + 1 + x if taken else pc + 1
            continue
        addr = (regs[s] + x) % 256
        if op == 'lbu' and addr // LINE == SECRET_LINE:
            st['windows'] += 1                         # the fault: dependents run before the trap
            st['faults'].append(pc)
            transient(prog, pc, regs, mem, st, design, pc)
            pc += 1                                    # the trap handler resumes after the load
            continue
        if op == 'lbu':
            st['cache'].add(addr // LINE)
        regs[d] = execute(op, regs, s, x, mem)
        pc += 1
    return regs, st
```

</details>

The tester (Figure 2) generates a test, runs it twice with secrets 3 and 9, compares the registers, the cached lines and the predictor bits, and reports which of the three differ.

![A loop. Generate a test, randomly or as a mutant of a kept test. Run it with secret A and, separately, with secret B, both in RTL simulation on the same core. Compare the final states: caches, predictors, buffers and timing. If they are equal, go back and generate the next test. If they differ, shrink the test to the shortest form that still differs and report it.](figures/fuzz-loop.svg)

*Figure 2. The loop of a differential fuzzer. Each test costs two simulations.*

## Running a campaign {#campaign}

The campaign function counts, for each design, how many tests opened a transient window, how many put the secret into a transient register, and how many changed each part of the final state:

```python id="fuzz-campaign"
def campaign(title, tests):
    print(title)
    print("design    " + "  ".join(COLS))
    found = {}
    for design in ['leaky', 'buffered', 'zeroing']:
        n = dict.fromkeys(COLS, 0)
        for t in tests:
            st = run(t, A, design)[1]
            n['window'] += st['windows'] > 0            # a transient window opened
            n['seen'] += A in st['seen']                # the secret reached a transient register
            diff = differs(t, design)                   # the two-run oracle
            for part in diff:
                n[part] += 1
            n['flagged'] += bool(diff)
            if diff:
                found.setdefault(design, t)
        print(f"{design:8}" + "".join(f"{n[c]:>{len(c) + 2}}" for c in COLS))
    return found
```

The first campaign runs 3000 random programs of 3 to 8 instructions. The second is phased, in the spirit of SpecDoctor: it keeps every random program that reached a faulting load, cuts it just after that load, and appends 10 random tails of 1 to 3 instructions in which each instruction reads the register the previous one wrote:

```python id="fuzz-phased"
prefixes = []                                           # stage 1: keep programs that reach a fault,
for p in progs:                                         # cut just after the faulting load
    faults = run(p, A, 'leaky')[1]['faults']
    if faults:
        prefixes.append(p[:faults[0] + 1])
tests = [q + rand_tail(rng, q[-1][1])                   # stage 2: ten dependent tails on each
         for q in prefixes for _ in range(10)]
```

Every flagged test is then shrunk by deleting instructions one at a time for as long as the difference remains. The output:

```text output-of="fuzz"
random: 3000 programs, seed 2026, secrets 3 and 9
design    window  seen  arch  cache  predictor  flagged
leaky       1579   302     0      2          0        2
buffered    1579   302     0      0          0        0
zeroing     1579     0     0      0          0        0
phased: 268 prefixes x 10 tails = 2680 tests
design    window  seen  arch  cache  predictor  flagged
leaky       2680  2680     0    272         24      296
buffered    2680  2680     0      0         24       24
zeroing     2680     0     0      0          0        0
leaky: shortest form of the first flagged test
    lbu  a0, 240(a2)
    lbu  a3, 128(a0)
    lbu  a0, 64(a3)
buffered: shortest form of the first flagged test
    lbu  a3, 240(a0)
    andi a3, a3, 2
    beqz a3, +2
```

<details><summary>Full program</summary>

```python title="difftest.py"
"""Random programs for the toy core, the two-run oracle and a shrinker. Seeded by the caller."""
from toycore import run

A, B = 3, 9                                            # the two secrets of every differential pair
IMM = {'li': lambda r: 16 * r.randrange(16), 'lbu': lambda r: 16 * r.randrange(16),
       'add': lambda r: r.randrange(4), 'slli': lambda r: r.randint(1, 4),
       'andi': lambda r: r.choice([1, 2, 4, 8]), 'beqz': lambda r: r.randint(1, 2)}


def rand_ins(rng, src=None):
    """One random instruction (op, rd, rs, imm); src fixes the source register."""
    op = rng.choice(['li', 'lbu', 'lbu', 'add', 'slli', 'andi', 'beqz'])
    d, s = rng.randrange(4), rng.randrange(4)
    return (op, d, s if src is None else src, IMM[op](rng))


def rand_prog(rng):
    return [rand_ins(rng) for _ in range(rng.randint(3, 8))]


def rand_tail(rng, reg):
    """1 to 3 instructions, each reading the register the previous one wrote."""
    tail = []
    for _ in range(rng.randint(1, 3)):
        ins = rand_ins(rng, reg)
        tail.append(ins)
        if ins[0] != 'beqz':
            reg = ins[1]
    return tail


def differs(prog, design):
    """Run twice, secrets A and B; name every part of the final state that differs."""
    (ra, sa), (rb, sb) = run(prog, A, design), run(prog, B, design)
    return {part for part, a, b in [('arch', ra, rb), ('cache', sa['cache'], sb['cache']),
                                    ('predictor', sa['pred'], sb['pred'])] if a != b}


def shrink(prog, design):
    """Drop instructions one at a time while some difference remains."""
    i = 0
    while i < len(prog):
        shorter = prog[:i] + prog[i + 1:]
        if differs(shorter, design):
            prog = shorter
        else:
            i += 1
    return prog


def show(ins):
    op, d, s, x = ins
    if op == 'lbu':
        return f"lbu  a{d}, {x}(a{s})"
    if op == 'beqz':
        return f"beqz a{s}, +{x}"
    if op == 'li':
        return f"li   a{d}, {x}"
    return f"{op:4} a{d}, a{s}, " + (f"a{x}" if op == 'add' else str(x))
```

```python title="fuzz.py"
import random
from toycore import run
from difftest import A, B, rand_prog, rand_tail, differs, shrink, show

COLS = ['window', 'seen', 'arch', 'cache', 'predictor', 'flagged']


def campaign(title, tests):
    print(title)
    print("design    " + "  ".join(COLS))
    found = {}
    for design in ['leaky', 'buffered', 'zeroing']:
        n = dict.fromkeys(COLS, 0)
        for t in tests:
            st = run(t, A, design)[1]
            n['window'] += st['windows'] > 0            # a transient window opened
            n['seen'] += A in st['seen']                # the secret reached a transient register
            diff = differs(t, design)                   # the two-run oracle
            for part in diff:
                n[part] += 1
            n['flagged'] += bool(diff)
            if diff:
                found.setdefault(design, t)
        print(f"{design:8}" + "".join(f"{n[c]:>{len(c) + 2}}" for c in COLS))
    return found


rng = random.Random(2026)
progs = [rand_prog(rng) for _ in range(3000)]
campaign(f"random: {len(progs)} programs, seed 2026, secrets {A} and {B}", progs)

prefixes = []                                           # stage 1: keep programs that reach a fault,
for p in progs:                                         # cut just after the faulting load
    faults = run(p, A, 'leaky')[1]['faults']
    if faults:
        prefixes.append(p[:faults[0] + 1])
tests = [q + rand_tail(rng, q[-1][1])                   # stage 2: ten dependent tails on each
         for q in prefixes for _ in range(10)]
found = campaign(f"phased: {len(prefixes)} prefixes x 10 tails = {len(tests)} tests", tests)

for design, t in found.items():
    print(f"{design}: shortest form of the first flagged test")
    for ins in shrink(t, design):
        print("    " + show(ins))
```

</details>

Five lessons sit in this table.

**The conditions thin out.** Of the 3000 random programs, 1579 (52.6%) opened a transient window, 302 brought the secret into a transient register, and only 2 transmitted it into the cache of the leaky design. Random generation solves the trigger easily and the transmit almost never. Solving the conditions in stages changes that: 296 of the 2680 phased tests leak on the leaky design, 11.0% against 0.067%, about 166 times the rate.

**Architectural comparison sees nothing.** The `arch` column is 0 in every row, because transient work never reaches the registers. A functional test suite, or the two-implementation oracle, would pass all three designs.

**Presence overstates leakage.** On the buffered design the secret reached a transient register in all 2680 phased tests, yet only 24 changed any state. A value-search oracle would report 2680; the two-run oracle reports the 24 that transmit.

**A fix covers the channel it targets.** The buffer removes every cache difference, but the predictor bug still carries the secret out in 24 tests. The tester finds this because it compares the predictor as well as the cache. A tester that compared only the cache would have declared the buffered design safe.

**Fixing the source covers every channel here.** Zeroing at the permission check means the secret never enters the window, so no state can depend on it, and the zeroing row is 0 everywhere.

The shrunk leaky test is a gadget a person might not write. The first load faults, and transiently `a0` becomes the secret. The second load reads address $128 + s$, which is 131 or 137, both in line 8, so its line reveals nothing; but it loads a different public byte in each run, 42 or 126. The third load reads address $64 + 42 = 106$ (line 6) or $64 + 126 = 190$ (line 11). Figure 3 shows the two final cache states.

![Two rows of sixteen squares, one per cache line, lines 0 to 15 from left to right. After the run with secret 3, lines 4, 6, 8 and 15 are cached. After the run with secret 9, lines 4, 8, 11 and 15 are cached. Lines 4, 8 and 15 match; line 6 appears only with secret 3 and line 11 only with secret 9.](figures/state-diff.svg)

*Figure 3. The two runs of the shrunk leaky test. Line 15 comes from the faulting load, line 8 from the second load, and line 4 from the architectural run of the third load.*

<Quiz id="q3" />

## IntroSpectre: searching the logs for secrets {#introspectre}

In 2021 Ghaniyoun, Barber, Zhang and Teodorescu of Ohio State University presented IntroSpectre at the International Symposium on Computer Architecture (ISCA), describing it as the first RTL-level framework for detecting transient execution vulnerabilities. It targets **Meltdown-type** leaks, where data crosses an isolation boundary in the shadow of a fault or a permission check, on the second version of BOOM simulated in Verilator.

**Threat model.** Most tests place an attacker in user mode against supervisor data, or in supervisor mode against user data; some target machine-mode memory protected by PMP for the Keystone enclave monitor.

**Method.** A *gadget fuzzer* assembles each fuzzing round from three kinds of short, predefined code snippets: *setup gadgets* that run in supervisor or machine mode to fill pages with secrets and set permissions, *helper gadgets* that establish conditions in user mode (bring a line into the cache, add delays, build addresses), and *main gadgets* that attempt the cross-boundary access, many of them modelled on known attacks. An execution model tracks what each gadget should do architecturally, which values count as secrets, and when. The simulator writes a cycle-level log of every architectural and microarchitectural storage element, and the *leakage analyzer* searches the user-mode cycles of that log for the secret values while they are live.

**Findings.** The authors report 13 distinct Meltdown-type leakage scenarios not documented before on that core, in three classes: secrets in both the physical register file and the line fill buffer, secrets in the line fill buffer only, and control-flow cases such as a speculative jump from user mode to supervisor code. The causes were permission checks handled incorrectly in several kinds of cross-boundary access and an aggressive fill policy for the line fill buffer, and the next-line prefetcher made some of them worse. Secrets showed up in the physical register file, the line fill buffer and the write-back buffer.

**Guidance matters.** With the execution model removed, 100 rounds of 10 randomly chosen gadgets found a single leak type, in 3 of the rounds; the guided process found 13 distinct scenarios in roughly the same number of rounds.

**Limits.** A secret in a buffer is a potential leak; whether software can extract it is left to analysis. The SpecDoctor authors criticised this as a source of false positives, which is the gap between the `seen` and `flagged` columns above.

## SpecDoctor: four phases and two new attacks {#specdoctor}

In 2022 Hur, Song, Kim and Lee of Seoul National University presented SpecDoctor at the ACM Conference on Computer and Communications Security (CCS). It covers Spectre-type and Meltdown-type leaks with one test template and produces complete attack programs, solving one condition per phase (Figure 4).

![Four boxes from top to bottom. Phase 1, configure: attacker and victim privileges among U, S and M, and the secret protected by PMP or the page tables. Phase 2, trigger: random instructions, keeping tests whose reorder buffer rolls back. Phase 3, access and transmit: two runs with two secrets, comparing hashes of the timing-change components. Phase 4, receive: two runs with two secrets, comparing the attacker's own cycle counts. The result is a complete attack program.](figures/specdoctor.svg)

*Figure 4. SpecDoctor's phases. Phases 3 and 4 both use the two-run oracle, on hidden state and then on timing.*

1. **Configure.** Choose who runs the transient code (attacker or victim) and the privileges of each: user, supervisor (a kernel) or machine mode (an enclave). The secret section is protected by PMP for a machine-mode victim and by clearing the user bit in its page-table entries for a supervisor victim.
2. **Trigger.** Generate random programs, a random graph of up to 7 basic blocks with up to 10 random instructions each, including malformed ones that raise exceptions. Logic added to the reorder buffer reports every rollback with its reason, the triggering opcode and the window's length in cycles. A test is kept if it shows a new pair of reason and opcode, or a longer window for a known pair.
3. **Access and transmit.** A static pass over the RTL finds the *timing-change components*, registers and memories wired to the valid signals of a module, which can change how long later instructions take: 334 in BOOM and 101 in NutShell. Each is instrumented to fold its contents into a hash on request. The fuzzer inserts random instructions into the window, runs each test twice with only the secret section changed, compares the hashes, and keeps tests that differ as parents for mutation.
4. **Receive.** Random attacker-privilege instructions are appended and the test is run twice again with different secrets; a difference in the attacker's measured cycle count completes the attack.

The phases made a measurable difference. On BOOM, SpecDoctor found six Meltdown-type and Spectre-type vulnerabilities in almost 50 CPU hours. A version without phases found none, and a version without phase 3 found only basic Spectre, after 151 CPU hours, an attack SpecDoctor had found in 31. On BOOM it produced attacks of the Spectre, Spectre v4, ret2spec, Meltdown and Foreshadow kinds; on NutShell, Spectre and ret2spec. Both teams of developers confirmed the reports.

**Boombard (BOOM).** BOOM's documentation says its bimodal predictor is trained only by committed branches. The update passes through the fetch target queue, which records each branch's outcome when the core signals that the branch has resolved, and flushes entries when the core signals a page fault. SpecDoctor found that the order of those two signals matters (Figure 5). When a transient branch resolves in the same cycle as the page fault of an older load, BOOM writes the branch's outcome into the entry of the faulting load, and that entry is written back to the predictor although the branch was squashed.

![Three cases of a transient branch B resolving near the page fault F of an older load. Branch first: the outcome is recorded and then flushed by F, and the predictor is unchanged. Fault first: the branch is already flushed and its result is ignored. Same cycle, the bug: B's outcome lands in the faulting load's entry and is written to the predictor. A receiver branch that shares that entry is then predicted the way the secret chose.](figures/boombard.svg)

*Figure 5. The Boombard race. Only the same-cycle case leaks.*

The authors built the attack by hand. A malicious supervisor attacks a machine-mode enclave whose secret sits behind PMP: a faulting load opens the window, the secret is loaded, two filler instructions line up the timing, and a branch on the secret resolves in the fault's cycle. A receiver branch placed at an address with the [same predictor index](/branch-predictors-for-attackers#pht-channel) as the faulting load is then predicted taken or not taken according to the secret. They report an error rate under 5% and 19 Kb/s at an assumed 2 GHz clock, which is about $1.05 \times 10^{5}$ cycles per bit. Boombard received a CVE. It is a Meltdown-type attack built on an implementation that disagreed with its own specification, so a check against the specification alone would have missed it.

**Birgus (NutShell).** NutShell has a single divider, and its division latency depends on the operands: 1 cycle when the divisor is 0 and up to 64 cycles otherwise. In the victim, a division feeds a branch, and the branch is mispredicted into a path that loads the secret and divides by it. If the transient division wins the divider, the older division waits for it, the branch resolves later, and the victim's running time depends on the secret. The attacker times the victim call. The authors report an error rate under 1% and 216 Kb/s. [Port-contention](/beyond-the-cache-core-timing-channels#portsmash) gadgets were already known and lists of them are used for mitigation; Birgus is a pattern no list contained.

**Limits.** The authors list what the template could not yet produce: machine clears caused by memory-ordering violations between threads, MDS-style buffer sampling, and self-modifying code. The first two need an attacker thread and a victim thread running at the same time, and the template runs one thread.

<Quiz id="q4" />

## TEESec and DejaVuzz {#teesec-dejavuzz}

**TEESec.** In 2023 the IntroSpectre group extended value search to trusted execution environments in TEESec (ISCA). It runs the Keystone monitor and enclave on the simulated RTL of BOOM and XiangShan, lists every path by which data can enter a structure (explicit loads and stores, and implicit prefetches and page walks), assembles 585 test cases from small gadgets, and searches the logs for enclave data or metadata outside enclave mode. It reported 10 violations on the two cores; [the enclave chapter](/riscv-enclaves-keystone-and-penglai#attacks) goes through each one and its fix.

**DejaVuzz.** In 2025 Xu and colleagues, most of them at Zhejiang University, presented DejaVuzz at the ACM conference on Architectural Support for Programming Languages and Operating Systems (ASPLOS). It attacks two weaknesses of earlier fuzzers.

- **Training gets in the way.** To mispredict a branch, a test first trains the predictor, and the training code and the transient code compete for the same addresses and registers. DejaVuzz's *swappable memory* runs the training sequences first, then swaps the transient sequence into the same region, so the two never coexist. Because each training packet is separate, it can also be removed and the test re-simulated, and packets the window does not need are dropped, much like the shrinker above.
- **Hashes say only that something changed.** DejaVuzz runs two copies of the design, one with the secret and one with each of its bits flipped, and tracks taint from the secret through the RTL. A select signal passes taint only where the two copies actually disagree on it, which stops taint from spreading everywhere. A test is reported when the transient window's timing differs between the copies or when tainted state is still live after the window.

The authors report 4.7 times the coverage of SpecDoctor and 5 previously unknown vulnerabilities, with 6 CVEs. They are:

- **MeltDown-Sampling (XiangShan).** An illegal address loses its high bits to a mismatch of wire widths on the way to the load unit, so a transient load samples a chosen physical address across privilege levels.
- **Phantom-RSB (BOOM).** After a misprediction BOOM restores the top entry of the [return stack](/spectre-returns-rsb-retbleed-inception#mismatch) but not the entries below it, so transient calls and returns corrupt them.
- **Phantom-BTB (BOOM).** A race of the Boombard kind: an indirect-jump misprediction that coincides with an exception commit updates the branch target buffer entry of the faulting instruction.
- **Spectre-Refetch (both cores).** A secret-dependent branch placed at an address that misses in the instruction cache makes the fetch unit busy during the window.
- **Spectre-Reload (XiangShan).** The load pipeline and load queue contend for the load write-back port.

Only MeltDown-Sampling crosses privilege boundaries directly; the others need code that may legally read the secret, as Spectre-type leaks do. XiangShan's maintainers fixed every XiangShan finding. BOOM's bugs were left in place for research, and the authors recommend against using BOOM where security matters.

<Quiz id="q5" />

## What the fuzzers found {#findings}

| Core | Tool | Finding | Where the secret went | Status |
|---|---|---|---|---|
| BOOM | Gonzalez et al. (2019) | Spectre v1 and v2 replicated | L1 data cache | speculation buffer proposed |
| BOOM | IntroSpectre (2021) | 13 Meltdown-type scenarios | register file, fill and write-back buffers | published |
| BOOM | SpecDoctor (2022) | Boombard | bimodal predictor | CVE assigned |
| NutShell | SpecDoctor (2022) | Birgus | divider timing | confirmed by developers |
| BOOM, XiangShan | TEESec (2023) | 10 enclave violations | buffers, counters, predictor | fixes proposed |
| XiangShan | DejaVuzz (2025) | MeltDown-Sampling, Spectre-Reload | load unit, write-back port | fixed |
| BOOM | DejaVuzz (2025) | Phantom-RSB, Phantom-BTB | return stack, target buffer | left in place |
| BOOM, XiangShan | DejaVuzz (2025) | Spectre-Refetch | fetch timing | XiangShan fixed |
| BOOM, Rocket, CVA6 | WhisperFuzz (2024) | 12 timing vulnerabilities | operand-dependent latency | reported |

The last row belongs to a neighbouring problem. WhisperFuzz (Borkar and colleagues, USENIX Security 2024) instruments the state machines of the RTL and looks for instructions whose latency depends on their data; on CVA6 it found division and compressed instructions of that kind. Eight of its 12 findings break the data-independent latency that [the Zkt extension](/riscv-security-extensions-map#zkt) promises for listed instructions. These are constant-time violations without a transient window, like the [DMP leak](/data-dependent-prefetchers-and-value-prediction#ct-broken) of the previous chapter, but they come from the same visibility into the RTL.

<Quiz id="q6" />

## Fixing the design and testing the fix {#fixes}

The fixes fall into four patterns, each with a counterpart in the toy model.

- **Check before forwarding.** Serialise the permission check with the data return, or zero the data when the check fails, as XiangShan already did for lines that miss in the L1. This closes every channel for Meltdown-type leaks because the secret never enters the window; it is the zeroing design. It does nothing for Spectre-type leaks, where the victim may read the secret legally. Zeroing does not stop injection either: [LVI-NULL](/load-value-injection#simulated) turned a forwarded zero into an attacker's pointer, so the [stricter rule](/load-value-injection#defences) is that dependents wait.
- **Train predictors only on committed work.** Boombard and Phantom-BTB were races in the update path, fixed by making a same-cycle fault never write a squashed branch's outcome. This is the bug all three toy designs share, and only a test that compares predictor state finds it.
- **Restore or clear state at the boundary.** Restore the whole return stack after a misprediction; flush fill and store buffers and reset counters at an enclave switch.
- **Hide speculative fills.** The BOOM speculation buffer is the buffered design: it closes the cache channel and leaves the others, which is why [hardware defences](/hardware-defences-against-speculation) that act on every transmitter came next.

After a fix, the fuzzer runs again on the changed RTL, and its findings become regression tests. Birgus shows why that cannot be a fixed list of known gadgets: the instruction pattern that leaked was not on any list. The zeroing row above, 0 of 2680 tests flagged, is evidence; it does not prove the design free of leaks. A fuzzer sees only the state it compares, the conditions its generator can reach, and the configurations it simulates; SpecDoctor could not produce MDS-style tests, and DejaVuzz needs hand-written annotations of which registers hold live state. Proving the absence of leaks takes a formal property over the whole design, such as [UPEC's two-copy check](/hardware-security-verification#noninterference), or a contract the hardware is verified against, as in [hardware-software contracts](/hardware-defences-against-speculation#contracts). Fuzzing is how such a search starts cheaply, and the published record shows it keeps finding bugs that reviews of the specification missed.

<Quiz id="q7" />

## GhostWrite, the bug on the other side {#ghostwrite}

GhostWrite is a useful contrast. It was found in shipping T-Head C910 and C920 processors by RISCover, a differential tester that runs the same random instruction sequences on several real processors and compares their architectural results. Certain vector stores used their address as a physical address and skipped the permission check, so any user could write any memory. The bug changed architectural state on every run, so the two-implementation oracle saw it at once; RTL access was not needed, and the transient fuzzers above would add nothing. The fix after shipping was to disable the vector extension. [The vulnerability-classes chapter](/hardware-vulnerability-classes-and-cwe#ghostwrite) tells the full story. The two kinds of tool are complementary: architectural bugs show up as disagreement between implementations, while transient leaks show up only inside one implementation, which is why they are hunted in the RTL.

## A last exercise {#exercise}

The buffered design was flagged by this shrunk test, with secrets 3 and 9:

$$
\begin{aligned}
&\texttt{lbu a3, 240(a0)}\\
&\texttt{andi a3, a3, 2}\\
&\texttt{beqz a3, +2}
\end{aligned}
$$

Explain which part of the state differs and why, which bit of the secret leaks, whether a value-search oracle would have flagged the test, and what RTL change removes the leak.

> [!SOLUTION] Show solution
>
> 1. **The trigger.** The load at position 0 reads line 15 in user mode and faults. Its window starts at the load itself, so transiently `a3` receives the secret.
> 2. **The transmit.** Transiently, `andi` keeps bit 1 of the secret. For secret 3 (binary 0011) that gives 2; for secret 9 (binary 1001) it gives 0. The `beqz` is therefore not taken with secret 3 and taken with secret 9.
> 3. **The bug.** The branch resolves inside a fault's window, so it writes its outcome into the predictor entry of the faulting load, entry $0 \bmod 4 = 0$. After the run, that entry holds "not taken" with secret 3 and "taken" with secret 9. The cache is empty in both runs because the buffer drops transient fills and the faulting load fills nothing architecturally.
> 4. **The leak.** Bit 1 of the secret. A receiver branch at a position that maps to entry 0 is predicted according to that bit, and its misprediction timing reveals it. Changing the mask to 1, 4 or 8 leaks other bits, one per test. The tester would flag only masks 2 and 8, because 3 and 9 agree on bits 0 and 2 and the two runs would then train the predictor the same way. A two-run oracle sees only the bits where its pair of secrets differs, which is why fuzzers draw fresh random secrets or, like DejaVuzz, compare against a copy with every secret bit flipped.
> 5. **Value search.** The secret value itself was in a transient register, so a value-search oracle would flag the test, but it would equally flag the many tests where the secret reaches a register and goes nowhere; the two-run oracle flags this one because the predictor differs.
> 6. **The fix.** Let only committed branches update the predictor: when a fault and a branch resolution arrive together, drop the branch's update. Zeroing the faulting load's data also removes this leak, because the branch would then see 0 in both runs. After either change, run the campaign again.

The next chapter, [hardware defences against speculative leaks](/hardware-defences-against-speculation), turns from finding leaks in particular designs to designs that block every transmitter by construction, and to the contracts against which such designs are checked.

## Sources {#sources}

- A. Gonzalez, B. Korpan, J. Zhao, E. Younis and K. Asanović, "Replicating and Mitigating Spectre Attacks on a Open Source RISC-V Microarchitecture", CARRV 2019.
- M. Ghaniyoun, K. Barber, Y. Zhang and R. Teodorescu, "IntroSpectre: A Pre-Silicon Framework for Discovery and Analysis of Transient Execution Vulnerabilities", ISCA 2021.
- J. Hur, S. Song, S. Kim and B. Lee, "SpecDoctor: Differential Fuzz Testing to Find Transient Execution Vulnerabilities", ACM CCS 2022.
- M. Ghaniyoun, K. Barber, Y. Xiao, Y. Zhang and R. Teodorescu, "TEESec: Pre-Silicon Vulnerability Discovery for Trusted Execution Environments", ISCA 2023.
- J. Xu, Y. Zhou, X. Zhang, Y. Li, Q. Tan, Y. Zhang, Y. Zhou, R. Chang and W. Shen, "DejaVuzz: Disclosing Transient Execution Bugs with Dynamic Swappable Memory and Differential Information Flow Tracking Assisted Processor Fuzzing", ASPLOS 2025.
- P. Borkar, C. Chen, M. Rostami, N. Singh, R. Kande, A.-R. Sadeghi, C. Rebeiro and J. Rajendran, "WhisperFuzz: White-Box Fuzzing for Detecting and Locating Timing Vulnerabilities in Processors", USENIX Security 2024.
- F. Thomas, E. García Arribas, L. Hetterich, D. Weber, L. Gerlach, R. Zhang and M. Schwarz, "RISCover: Automatic Discovery of User-exploitable Architectural Security Vulnerabilities in Closed-Source RISC-V CPUs", ACM CCS 2025.
- M. R. Fadiheh, D. Stoffel, C. Barrett, S. Mitra and W. Kunz, "Processor Hardware Security Vulnerabilities and their Detection by Unique Program Execution Checking", DATE 2019.
