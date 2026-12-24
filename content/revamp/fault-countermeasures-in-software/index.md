---
title: "Fault Countermeasures in Software: Redundant Checks, Hardened Booleans, Flow Counters and Infection"
slug: "fault-countermeasures-in-software"
date: "2026-12-24"
updated: "2026-12-24"
description: "One skipped instruction can turn a refused PIN into a granted one. This chapter hardens code against such faults with idempotent instruction duplication, hardened booleans, step counters and infective computation, and measures each defence with exhaustive fault campaigns on a toy machine."
tags: [hardware-security, fault-injection, countermeasures, instruction-skip, instruction-duplication, hardened-booleans, control-flow-integrity, infective-computation]
series: "hardware-security"
series_order: 136
teaches: [hws-instruction-duplication, hws-hardened-booleans, hws-control-flow-counters, hws-infective-countermeasures]
mentions: [hws-hardened-boot-code, hws-encrypted-code-cfi, hws-instruction-skip-model, hws-multiple-faults, hws-temporal-redundancy, hws-dfa-principle, hws-campaign-design]
prerequisites: [fault-countermeasures-in-hardware]
merged_from: []
---

The [previous chapter](/fault-countermeasures-in-hardware) put fault detection into the circuit: lockstep cores, repeated execution, parity and sensors. Those defences have to be designed into the chip. Many deployed microcontrollers have none of them, and a team that must protect a PIN check or a boot decision on such a chip can change only its code. Software countermeasures add redundancy to the program itself, so that a fault either has no effect, is detected before it does harm, or produces an output that is useless to the attacker.

The difficulty is that the countermeasure is made of instructions, and a fault that can attack the program can attack the countermeasure too. Each section below therefore states the fault model a countermeasure assumes and measures it with an exhaustive campaign, against that model and against a slightly stronger one. The running example is a PIN check on a toy machine written in Python, hardened in four ways that are standard in smart cards and boot code: duplicated instructions, hardened booleans, step counters and infective computation.

**Prerequisites:** [fault models](/fault-models) for the instruction-skip model and for [single and multiple faults](/fault-models#multiplicity), and [fault campaign statistics](/fault-campaign-statistics) for how the outcomes of a campaign are counted.

## A check that one skip defeats {#one-skip}

The **instruction-skip** model from the [fault models chapter](/fault-models#instruction-skip) says that one executed instruction has no effect and execution continues with the next one. A glitch that corrupts the fetch of an instruction often has this effect. An exhaustive skip campaign removes each step of the fault-free run in turn, runs the program again and classifies the outcome.

The chapter's toy machine runs a small subset of RISC-V assembly: `li`, `mv`, `addi`, `lw`, `sw`, `beq`, `bne` and `j`, with RISC-V register names and a few named memory words. Two more instructions end a run: `halt` ends it normally, and `trap` ends it with an alarm, as a RISC-V `unimp` would when the trap handler treats it as an attack. The `run` function takes a set of step numbers to skip, where step 0 is the first instruction executed. Every result in this chapter is simulated on this machine, which assumes that a skipped instruction changes nothing at all, the idealised version of what a glitch does on a real core.

The program below is a PIN check written the way a compiler might translate `auth = false;` followed by `if (guess == pin) auth = true;`. Register `a0` holds the guess, `a1` the stored PIN and `a2` the result `auth`, which the caller treats as true when it is not zero. The guess is wrong, and `a2` still holds a leftover value, 7, from code that ran earlier.

```python title="pin_naive.py"
from toyisa import run

CHECK = """
    li   a2, 0              # auth = false
    bne  a0, a1, done       # wrong PIN: keep auth false
    li   a2, 1              # auth = true
done:
    halt
"""

def verdict(r):
    if r.status == 'trap':
        return 'detected'
    return 'BYPASS' if r.regs['a2'] != 0 else 'denied'   # the caller tests auth != 0

start = {'a0': 1111, 'a1': 4321, 'a2': 7}   # wrong guess; a2 holds a leftover 7
golden = run(CHECK, start)
print(f"no fault: {len(golden.trace)} steps, {verdict(golden)}")
for i, text in enumerate(golden.trace):
    print(f"skip step {i} ({text}): {verdict(run(CHECK, start, skip={i}))}")
```

```text output-of="pin_naive"
no fault: 3 steps, denied
skip step 0 (li a2, 0): BYPASS
skip step 1 (bne a0, a1, done): BYPASS
skip step 2 (halt): denied
```

Two of the three single skips grant access with a wrong PIN (Figure 1). Skipping the branch lets execution fall through into the instruction that sets `auth` to 1. Skipping the first `li` leaves the leftover 7 in `a2`, which the caller's test reads as true. Skipping `halt` changes nothing, because the program ends there anyway. The two failures have different causes: the first is a control-flow fault, and the second comes from the way the boolean is encoded, where every value except 0 means true.

![Four instruction boxes in a column with the step number of each on the left. Step 0 is li a2, 0; skipping it leaves the leftover 7 in a2 and access is granted. Step 1 is bne a0, a1, done; an arrow shows it jumping to halt when the PIN is wrong, and skipping it falls into li a2, 1, which is drawn dashed because the fault-free run never reaches it, so access is granted. Step 2 is halt; skipping it still denies access. The two granted outcomes are marked in red and the denied one in green.](figures/naive-check.svg)

*Figure 1. The naive PIN check with a wrong guess. Two of its three steps let a single skip grant access.*

An attacker sweeps the glitch timing over thousands of attempts, so a check that fails at two of its three positions is found quickly. The countermeasures below aim for a stronger property: no single skip, at any position, changes the decision.

<details><summary>Full program</summary>

```python title="toyisa.py"
"""A toy RISC-V-like machine with an instruction-skip fault model.

A program is assembly text. run() executes it on a register file and a small memory. Every executed
instruction takes one step; a step listed in `skip` has no effect, and the program counter moves on.
"""
from collections import namedtuple

Result = namedtuple('Result', 'status regs mem trace')


def parse(src):
    prog, labels = [], {}
    for line in src.replace(';', '\n').splitlines():
        line = line.split('#')[0].strip()
        if ':' in line:                              # a label, maybe followed by an instruction
            label, line = line.split(':')
            labels[label.strip()] = len(prog)
            line = line.strip()
        if line:
            op, *args = line.replace(',', ' ').split()
            prog.append((op, args, ' '.join(line.split())))
    return prog, labels


def run(src, regs, mem=None, skip=(), max_steps=100):
    prog, labels = parse(src)
    regs, mem, trace = dict(regs), dict(mem or {}), []
    get = lambda x: regs.get(x, 0) if x[0].isalpha() else int(x, 0)
    pc, status = 0, 'halt'
    while pc < len(prog):
        if len(trace) == max_steps:
            status = 'hang'
            break
        op, a, text = prog[pc]
        pc += 1
        trace.append(text)
        if len(trace) - 1 in skip:               # the fault: this step does nothing
            continue
        if op in ('li', 'mv'):
            regs[a[0]] = get(a[1])
        elif op in ('add', 'addi'):
            regs[a[0]] = get(a[1]) + get(a[2])
        elif op == 'lw':
            regs[a[0]] = mem[a[1]]
        elif op == 'sw':
            mem[a[1]] = get(a[0])
        elif op in ('beq', 'bne'):
            if (get(a[0]) == get(a[1])) == (op == 'beq'):
                pc = labels[a[2]]
        elif op == 'j':
            pc = labels[a[0]]
        elif op == 'trap':
            status = 'trap'
            break
        elif op == 'halt':
            break
    return Result(status, regs, mem, trace)


def campaign(src, regs, mem, verdict, width=1):
    """Skip `width` consecutive steps at every position of the fault-free run; return the verdicts."""
    n = len(run(src, regs, mem).trace)
    return [verdict(run(src, regs, mem, skip=set(range(i, i + width))))
            for i in range(n - width + 1)]
```

</details>

<Quiz id="q1" />

## Duplicating instructions {#duplication}

Software **temporal redundancy**, the software form of the [hardware scheme](/fault-countermeasures-in-hardware#temporal) of the previous chapter, runs a whole computation twice and compares the results, which at least doubles the time and leaves the comparison as one skippable instruction. **Instruction duplication** works at the finest grain: every instruction runs twice in a row, so that if one copy is skipped, the other does the work and the fault is masked.

Duplication is correct only for instructions that give the same result when executed once or twice. Moro, Heydemann, Encrenaz and Robisson made this precise in 2014 (Journal of Cryptographic Engineering) for Thumb-2, the instruction set of Arm Cortex-M cores. They call an instruction **idempotent** when its destination differs from all of its sources and the value it writes does not depend on where it sits in the code. `mv a2, a1`, `add a3, a1, a2`, and a load or a store at a fixed address are idempotent. So is a branch: the second copy of a taken branch is never reached, and the second copy of an untaken branch is untaken too. Their scheme sorts instructions into three classes.

- **Idempotent** instructions are duplicated as they are.
- **Separable** instructions read and write the same register, such as `addi a3, a3, -1`, or update a base register as a side effect, as a push does. They are rewritten into idempotent instructions using a free register, and the rewrite is duplicated. Moro et al.'s replacement for `add r1, r1, r3` copies `r1` into a spare register twice and then adds from the spare twice, 4 instructions instead of 1.
- **Specific** instructions need their own sequence. A call cannot be duplicated, because the second copy would call the function again; the replacement writes the return address with duplicated idempotent instructions and then duplicates a plain jump. An add-with-carry, which reads and writes the flags, can be protected only when its flags are not used afterwards, and coprocessor accesses have no fault-tolerant replacement at all. RISC-V has no flags, but a call such as `jal ra, f` needs the same care.

The program below protects a PIN try counter, which a card decrements before it checks a guess; an attacker who stops the decrement can try every PIN. It runs three versions of the update with 3 tries left: the plain code, the plain code with every instruction copied, and the idempotent rewrite, where `addi` writes to a fresh register `t0`. Each version gets every single skip and every pair of adjacent skips. The result `ok` leaves 2 tries, `ATTACK` leaves 3 or more, and `wrong` leaves any other value.

```python title="duplication.py"
from toyisa import run, campaign

PLAIN = """
    lw   a3, tries
    addi a3, a3, -1         # one try is used up
    sw   a3, tries
"""
COPIED = """
    lw   a3, tries;      lw   a3, tries
    addi a3, a3, -1;     addi a3, a3, -1
    sw   a3, tries;      sw   a3, tries
"""
IDEMPOTENT = """
    lw   a3, tries;      lw   a3, tries
    addi t0, a3, -1;     addi t0, a3, -1     # destination differs from source
    sw   t0, tries;      sw   t0, tries
"""

def verdict(r):
    left = r.mem['tries']
    return 'ok' if left == 2 else 'ATTACK' if left >= 3 else 'wrong'

for name, src in [('plain', PLAIN), ('copied', COPIED), ('idempotent', IDEMPOTENT)]:
    mem = {'tries': 3}
    print(f"{name:11} fault-free: {verdict(run(src, {}, mem)):6}",
          "single:", *campaign(src, {}, mem, verdict))
    print(f"{'':30}", "pairs: ", *campaign(src, {}, mem, verdict, width=2))
```

```text output-of="duplication"
plain       fault-free: ok     single: wrong ATTACK ATTACK
                               pairs:  wrong ATTACK
copied      fault-free: wrong  single: wrong wrong ok ok wrong wrong
                               pairs:  wrong ok ATTACK ok ATTACK
idempotent  fault-free: ok     single: ok ok ok ok ok ok
                               pairs:  wrong ok wrong ok ATTACK
```

The plain update fails under every single skip: two leave the counter at 3, and a skipped load decrements a leftover 0 and stores -1. Copying every instruction as it is breaks the program before any fault: the decrement runs twice and leaves 1 try. The idempotent rewrite masks all 6 single skips. Figure 2 shows why: each value is written by two identical instructions that read registers nothing changes in between, so either copy alone leaves the same state.

![The six instructions of the idempotent rewrite in a column, numbered 0 to 5: lw a3, tries twice, addi t0, a3, -1 twice and sw t0, tries twice, grouped in three pairs. Every single skip is marked ok. On the right, brackets show the five adjacent pairs. The three brackets that cover both copies of one instruction are labelled wrong, wrong and ATTACK, and the two brackets that straddle the boundary between groups are labelled ok.](figures/duplication.svg)

*Figure 2. The idempotent rewrite of the try-counter update. Single skips are masked; adjacent pairs that remove both copies of one instruction are not.*

Duplication was not designed for adjacent pairs. Of the 5 adjacent pairs in the rewrite, the 2 that straddle a boundary between groups are masked and the 3 that remove both copies of one instruction are not. The pair that removes both stores leaves the counter at 3, a clean attack. One fault can skip several consecutive instructions: Rivière and colleagues reported in 2015 (HOST) that an electromagnetic pulse on a Cortex-M4 microcontroller could stop its instruction buffer from being refilled, so that the four 32-bit instructions already in the buffer ran a second time in place of the next four, which were skipped. Once the pulse was tuned this exact fault occurred in up to 96% of the cases, and the authors pointed out that Moro et al.'s countermeasure does not hold against it.

Applied to the PIN check, the same rule duplicates both `li` instructions and the branch. The [evaluation section](#evaluation) runs that "doubled" check: no single skip grants access, but 2 of its 3 adjacent pairs do.

**How it was verified and what it costs.** Moro et al. checked each replacement sequence with the VIS model checker: the original instruction and its replacement are two state machines, a skip is a transition from any state to the following one, and the proof shows that both reach the same registers and flags. Registers of 4 bits were enough, because every proof gave the same result with wider ones. On whole programs the cost is high. For their AES-128 code they reported 9595 clock cycles and 490 bytes without the countermeasure and 20503 cycles and 1480 bytes with it, increases of 113.7% and 202%. For the MiBench AES and SHA-0 codes the cycle counts rose by 186.4% and 122.8%. Protecting only the last two AES rounds, where faults are most useful to a cryptanalyst, cut the cycle increase to 18.6%. Tested with electromagnetic pulses (HOST 2014), the scheme protected an isolated call very well, but its results on larger code were "very mixed", which the authors attributed to the skip model being too simple.

**The compiler removes duplicates.** An optimising compiler proves that a second `if (guess != pin)` inside `if (guess == pin)` can never be true and deletes it, as the box below shows. Duplication therefore has to be applied where the compiler cannot undo it: in assembly, in a compiler pass after optimisation, or behind a barrier that makes the compiler forget what it knows about a value, which OpenTitan's source calls "laundering" the value.

> [!REALRUN] On a real machine
> The script below compiles two versions of a doubled PIN test with GCC for 32-bit RISC-V at `-O2` and prints the assembly without directives. In the second version an empty `asm` statement before the first test gives the compiler copies of `guess` and `pin` that it knows nothing about.
>
> ```sh id="cc-twice"
> cat > check.c <<'EOF'
> void grant(void);
> __attribute__((noreturn)) void halt(void);   /* stops the card; never returns */
>
> void check_twice(unsigned guess, unsigned pin) {
>     if (guess == pin) {
>         if (guess != pin)              /* second test, against a skipped branch */
>             halt();
>         grant();
>     }
> }
>
> void check_laundered(unsigned guess, unsigned pin) {
>     unsigned g = guess, p = pin;
>     __asm__ volatile("" : "+r"(g), "+r"(p));   /* copies the compiler knows nothing about */
>     if (guess == pin) {
>         if (g != p)
>             halt();
>         grant();
>     }
> }
> EOF
> riscv64-unknown-elf-gcc -march=rv32i -mabi=ilp32 -O2 -Wall -Wextra -S -o - check.c |
>     grep -vE '^[[:space:]]+\.|^\.[a-z]|^$'
> ```
>
> ```text output-of="cc_twice"
> check_twice:
> 	beq	a0,a1,.L4
> 	ret
> .L4:
> 	tail	grant
> check_laundered:
> 	mv	a4,a0
> 	mv	a5,a1
> 	beq	a0,a1,.L11
> 	ret
> .L11:
> 	bne	a4,a5,.L12
> 	tail	grant
> .L12:
> 	addi	sp,sp,-16
> 	sw	ra,12(sp)
> 	call	halt
> ```
>
> In `check_twice` the second test and the call to `halt` are gone: one `beq` decides, and a skip of it denies access only because the code after it happens to return. In `check_laundered` the copies sit in `a4` and `a5`, and the compiler keeps the second comparison, `bne a4,a5`, so a fault that makes the first branch jump with a wrong PIN still meets a second test, which calls `halt`. `halt` is declared `noreturn`; without that, the compiler would follow the call with `tail grant`. The copies have to be made before the first test: after it, the compiler knows that `pin` equals `guess` and may hand the barrier a copy of `guess` in place of `pin`, so that the second test compares `guess` with itself.

<Quiz id="q2" />

## Hardened booleans {#hardened-booleans}

The first bypass of the naive check came from the encoding: a skipped `li` left a leftover value, and the caller read every value except 0 as true. With true as 1 and false as 0, one bit flip turns false into true, and under the C test `if (auth)` any of the 32 single-bit flips of 0 does.

A **hardened boolean** encodes true and false as two words that differ in many bits, and the program accepts only those two values; anything else is treated as an attack. The number of bit positions in which two words differ is their Hamming distance, the Hamming weight of their exclusive or:

$$
\mathrm{HD}(a, b) = \mathrm{HW}(a \oplus b).
$$

If the two encodings are at distance $d$, a fault must flip exactly the right $d$ bits to turn one valid value into the other. Flipping fewer bits, or different ones, gives an invalid value that the exact test catches.

[OpenTitan](/case-study-opentitan), the open-source silicon root of trust, defines its `hardened_bool_t` with the values 0x739 for true and 0x1d4 for false, and its source explains the choice: the values were picked at random with a Hamming distance of 8, they fit in 11 bits so that one `li` (with its 12-bit signed immediate) loads either, and they are deliberately not each other's complement. OpenTitan's hardware [multi-bit booleans](/case-study-opentitan#countermeasure-names) apply the same idea to enable and request signals between blocks. A byte-sized variant uses 0xa5 for true and 0x4b for false. The program below compares these encodings with the plain 0/1 boolean under two fault models: each single bit flip of a stored false, and the whole word cleared to zeros or set to ones, as a reset or a stuck bus can do.

```python title="hardbool.py"
# What single bit flips and whole-word faults do to a stored FALSE, for five boolean encodings.
ONES = 0xFFFFFFFF                                    # a 32-bit word with every bit set
ENCODINGS = [("0/1, test x != 0", 0, 1, False),      # (name, FALSE, TRUE, exact test?)
             ("0/1, test x == 1", 0, 1, True),
             ("0/0xa5a5", 0, 0xA5A5, True),
             ("0x4b/0xa5", 0x4B, 0xA5, True),
             ("0x1d4/0x739", 0x1D4, 0x739, True)]

def read(x, false, true, exact):
    if not exact:
        return 'TRUE' if x != 0 else 'FALSE'
    return 'TRUE' if x == true else 'FALSE' if x == false else 'trap'

print(f"{'encoding':17} {'HD':>2}  {'flips read as TRUE':>18}  {'all 0':>5}  {'all 1':>5}")
for name, f, t, exact in ENCODINGS:
    hd = bin(f ^ t).count('1')
    hit = sum(read(f ^ (1 << b), f, t, exact) == 'TRUE' for b in range(32))
    print(f"{name:17} {hd:2}  {hit:>15}/32  {read(0, f, t, exact):>5}  {read(ONES, f, t, exact):>5}")
```

Its output, as a table:

| False/true | HD | Flips read as true | All zeros | All ones |
|---|---|---|---|---|
| 0/1, test `x != 0` | 1 | 32 of 32 | false | true |
| 0/1, test `x == 1` | 1 | 1 of 32 | false | trap |
| 0/0xa5a5 | 8 | 0 of 32 | false | trap |
| 0x4b/0xa5 | 6 | 0 of 32 | trap | trap |
| 0x1d4/0x739 | 8 | 0 of 32 | trap | trap |

![Two pairs of 11-bit patterns drawn as rows of cells. Top: false = 0 and true = 1, which differ only in the last bit, so the Hamming distance is 1. Bottom: false = 0x1d4, bits 001 1101 0100, and true = 0x739, bits 111 0011 1001; the eight positions where they differ are shaded, so the Hamming distance is 8. A note says that any change of fewer than 8 bits of either value gives a word that is neither, which the exact test turns into a trap.](figures/hardened-booleans.svg)

*Figure 3. Plain and hardened boolean encodings. The shaded cells are the bits a fault must flip to turn false into true.*

Three rules follow, and the table shows each of them.

1. **Test both values exactly.** The C test `x != 0` accepts all 32 single flips and the word of all ones. An exact test of the same 0/1 encoding accepts only the one flip that makes 1, and turns the word of all ones into a trap.
2. **Make the distance large.** At distance 8, no change of fewer than 8 bits reaches true. Among the $\binom{32}{8} = 10518300$ ways to flip 8 bits of a 32-bit word, exactly 1 turns false into true: the one that flips the 8 differing positions.
3. **Keep the extreme words invalid.** The 0/0xa5a5 encoding has distance 8, but a word cleared to zero reads as a valid false. That is harmless for `auth`, where false is the safe answer, and dangerous for a flag such as `signature_bad`, where false lets the boot continue. OpenTitan's values make both extreme words invalid.

The encoding protects the stored value only; the comparison that reads it is still a branch. OpenTitan checks hardened values with an inline-assembly macro that emits a test and its inverse around an `unimp`. For equality it emits a `beq` that jumps over the `unimp` when the values are equal, and after it a `bne` that jumps back to it when they differ. Skipping the `beq` runs into the `unimp` and traps. With unequal values, a single fault reaches the `bne` either by making the `beq` jump or by skipping the `unimp`, and the `bne` then jumps back to the `unimp` and traps, so wrong values need two faults to pass. A separate trap macro emits three `unimp` instructions in a row, so that skipping one still reaches another.

<Quiz id="q3" />

## Step counters for control flow {#flow-counters}

A skip is a small change to the control flow. Other faults change it more: a corrupted program counter or branch target sends execution to another place in the same function, skipping a block of statements or repeating it. Lalande, Heydemann and Berthomé modelled such faults at the level of C source in 2014 (ESORICS) as **jump attacks**: once during a run, control jumps from one statement of a function to another statement of the same function. In their simulations of AES, SHA and Blowfish code, many jumps gave a wrong result without any error; for SHA, 32818 jumps over two or more statements were harmful.

Their countermeasure is a **step counter**. Each function, and each block of straight-line code, gets its own counter. After every original statement, the protected code checks that the counter holds the value it should hold at that point and then increments it; if the check fails, it calls `killcard()`, the smart-card name for stopping the program and disabling the card. The check is one macro, `CHECK_INCR(cnt, x)`, which sets `cnt` to `cnt + 1` when `cnt == x` and calls `killcard()` otherwise. The caller of a function declares the function's counter with a different initial value for each function, passes a pointer to it, and checks after the call that it reached its final value. If statements are numbered from 1 and the counter starts at $c_0$, the check after statement $s$ expects $c_0 + s - 1$, and after a function of $N$ statements the caller expects

$$
c_0 + N.
$$

If-then-else and loops get extra counters that record which branch ran and how many iterations, with similar checks where the paths join.

The program below enumerates every jump in a function of 4 statements, without protection and with a counter that starts at 10. A jump leaves from the point before any line and lands before any other line or at the end. The output counts the jumps by how many original statements they jump over (forward) or repeat (backward); BAD means the run finished with a wrong sequence of statements and no alarm.

```python id="counters-core"
N, START = 4, 10                     # statements; the counter's initial value

def lines(protected):
    out = []
    for s in range(1, N + 1):
        out.append(('stmt', s))
        if protected:
            out.append(('check', START + s - 1))     # CHECK_INCR(cnt, START + s - 1)
    return out

def execute(code, src, dst):
    log, cnt, pc, jumped = [], START, 0, False
    while pc < len(code):
        if pc == src and not jumped:             # the fault: one jump from src to dst
            pc, jumped = dst, True
            continue
        kind, v = code[pc]
        if kind == 'stmt':
            log.append(v)
        elif cnt != v:
            return 'detected'                    # killcard()
        else:
            cnt += 1
        pc += 1
    if code[-1][0] == 'check' and cnt != START + N:
        return 'detected'                        # the caller's final check
    return 'ok' if log == list(range(1, N + 1)) else 'BAD'
```

```text output-of="counters"
statements jumped over or repeated:   0   1   2   3   4
plain     BAD                           0   7   5   3   1
protected BAD                           0   8   0   0   0
protected detected                      7  18  18  10   3
```

<details><summary>Full program</summary>

```python title="counters.py"
# Every one-time jump inside a 4-statement function, with and without a step counter.
from collections import Counter

N, START = 4, 10                     # statements; the counter's initial value

def lines(protected):
    out = []
    for s in range(1, N + 1):
        out.append(('stmt', s))
        if protected:
            out.append(('check', START + s - 1))     # CHECK_INCR(cnt, START + s - 1)
    return out

def execute(code, src, dst):
    log, cnt, pc, jumped = [], START, 0, False
    while pc < len(code):
        if pc == src and not jumped:             # the fault: one jump from src to dst
            pc, jumped = dst, True
            continue
        kind, v = code[pc]
        if kind == 'stmt':
            log.append(v)
        elif cnt != v:
            return 'detected'                    # killcard()
        else:
            cnt += 1
        pc += 1
    if code[-1][0] == 'check' and cnt != START + N:
        return 'detected'                        # the caller's final check
    return 'ok' if log == list(range(1, N + 1)) else 'BAD'

print("statements jumped over or repeated:", *(f"{d:3}" for d in range(N + 1)))
for protected in (False, True):
    code, tally = lines(protected), Counter()
    for src in range(len(code)):
        for dst in range(len(code) + 1):
            if dst != src:
                span = code[min(src, dst):max(src, dst)]
                tally[sum(k == 'stmt' for k, v in span), execute(code, src, dst)] += 1
    for result in ('BAD', 'detected')[:1 + protected]:
        name = ('protected ' if protected else 'plain     ') + result
        print(f"{name:37}", *(f"{tally[d, result]:3}" for d in range(N + 1)))
```

</details>

Without the counter all 16 jumps are harmful, since each one leaves out or repeats at least one statement. With the counter, every jump that skips or repeats two or more statements is detected, and so is every jump that skips only checks. The 8 jumps that escape skip exactly one statement and land on the check that follows it, or jump back from a check to repeat the statement just before it (Figure 4). That check sees the value it expects, because nothing incremented the counter in between. This matches the guarantee Lalande et al. proved with the VIS model checker for straight-line code, branches and loops: the countermeasure detects every jump of two statements or more. A jump of one statement is a single skip at source level, and duplication is the defence for it.

![A column of eight lines of protected code: statement 1, check expects 10, statement 2, check expects 11, statement 3, check expects 12, statement 4, check expects 13, followed by the caller's check that expects 14. The counter value before each check is written beside it. Two jump arrows are drawn on the left. A short arrow skips statement 2 alone and lands on the check that expects 11; the counter still holds 11, so the jump is not detected. A longer arrow skips statement 2 and its check and lands on statement 3; the next check expects 12 but finds 11 and calls killcard.](figures/step-counter.svg)

*Figure 4. A step counter in a function of 4 statements. A jump over one statement escapes; a jump over a statement and its check is caught at the next check.*

Their measurements show the same pattern. After protection, none of the 32818 harmful SHA jumps remained. Simulated jumps at assembly level in the AES encryption function on a Cortex-M3 left only 40% of the harmful attacks of the unprotected code, because the added checks also catch jumps that land between them, and every call of an unexpected function was caught thanks to the different initial values. The price on the Cortex-M3 was code size up by 143% to 272% and execution time up by 109% to 400.5%, with AES the most expensive in both.

OpenTitan uses the same idea in its boot code, and its source credits Lalande et al.'s paper. Its counters start at different 11-bit values and grow by 0x5a per step instead of 1, so that a single flipped bit in a counter, or a stale count from another function, does not look like a valid count. The counters are compared with the hardened check of the previous section.

<Quiz id="q4" />

## Infective computation {#infection}

For a cryptographic computation the danger is the output: one faulty ciphertext or signature can leak the key, as in the [Bellcore attack](/fault-attacks-on-rsa-and-ecc) on RSA with the Chinese remainder theorem or in [differential fault analysis](/differential-fault-analysis-on-aes) of AES. The usual defence computes twice and releases the result only if both copies agree, but that check before output is one more decision a second fault can skip. Doubling it does not settle the matter: Gierlichs et al. recall work by van Woudenberg, Witteman and Menarini (FDTC 2011) showing that three faults defeat two checks.

**Infective computation** removes the decision. Yen and Joye argued in 2000 (IEEE Transactions on Computers) that checking before output may not be enough, and Yen, Kim, Lim and Moon (ICISC 2001) proposed RSA computations in which a fault spreads into the result so that it reveals nothing about the key. The result is released without a check, faulty or not.

Gierlichs, Schmidt and Tunstall applied the idea to block ciphers in 2012 (LATINCRYPT). Their redundant algorithm keeps three states: the cipher state, a redundant state, and a dummy state that starts at a secret value $\beta$ chosen so that a dummy round with a secret key $k_0$ maps $\beta$ back to $\beta$. At each step a random bit chooses between a dummy round and the next real round, and each real round is computed on both the cipher and the redundant state. After the second computation, the difference of the two states passes through a nonlinear function SNLF with $\mathrm{SNLF}(0) = 0$ and is XORed into the cipher state and the dummy state. Without a fault nothing changes; a fault in a real round makes the difference nonzero, and the infection spreads through every later round. A fault in a dummy round moves the dummy state away from $\beta$, which corrupts the cipher state through a final dummy round, so faulting a dummy round does not reveal which rounds were dummies (Figure 5). Beyond the dummy rounds and the second state, the scheme costs four more states and, per round, one evaluation of the nonlinear function, six XORs and four logic operations.

![Two panels. Top, check before output: two copies of the cipher compute C and C prime, a compare box releases C only if they are equal, and a lightning mark on the compare box shows that a second fault which skips the compare releases the faulty C prime. Bottom, infective computation: a cipher round and a redundant round feed a difference box, the difference passes through SNLF, and the result is XORed into the cipher state and into a dummy state that should stay at beta. The output leaves without any check; with a fault it is a value unrelated to the key.](figures/infection.svg)

*Figure 5. Check before output against infective computation. Infection removes the decision a second fault could skip.*

The toy program below shows why the infection has to be random. A device computes a 4-bit last round, $c = S(x) \oplus K$ with the S-box of the PRESENT cipher, twice, and a fault flips bit 2 of $x$ in one copy. The attacker knows the correct output of each run and keeps every key guess $k$ that explains what the device releases, the test at the heart of differential fault analysis. Five policies are compared over 6 faulted runs: no check, a check that withholds the output, that check skipped by a second fault, a fixed infection (the faulty value XORed with a public nonlinear function of the difference), and a random infection that replaces a faulty result with a fresh random value.

```python id="infection-core"
S = [0xC, 0x5, 0x6, 0xB, 0x9, 0x0, 0xA, 0xD, 0x3, 0xE, 0xF, 0x8, 0x4, 0x7, 0x1, 0x2]   # PRESENT S-box
SINV = [S.index(v) for v in range(16)]
K, E = 0x9, 0x4                                # the secret key nibble; the fault flips bit 2
g = lambda d: S[d] ^ S[0]                      # a fixed nonlinear map with g(0) = 0

def release(x, policy, rng):
    good, bad = S[x] ^ K, S[x ^ E] ^ K         # fault-free copy and faulted copy
    if policy == 'detect':
        return None                            # the copies always differ here: no output
    if policy == 'fixed infection':
        return bad ^ g(bad ^ good)
    if policy == 'random infection':
        return rng.randrange(16)               # the faulty result is replaced by a fresh random value
    return bad                                 # 'no check', or 'check skipped'

def explains(k, c, out, policy):
    bad = S[SINV[c ^ k] ^ E] ^ k               # the faulty value this guess predicts
    return out == (bad ^ g(bad ^ c) if policy == 'fixed infection' else bad)
```

The number of key guesses left after each of the 6 runs:

| Policy | Guesses left after runs 1 to 6 | Key found? |
|---|---|---|
| no check | 2, 1, 1, 1, 1, 1 | yes |
| detect | 16, 16, 16, 16, 16, 16 | no |
| check skipped | 2, 1, 1, 1, 1, 1 | yes |
| fixed infection | 2, 1, 1, 1, 1, 1 | yes |
| random infection | 2, 0, 0, 0, 0, 0 | no |

<details><summary>Full program</summary>

```python title="infection.py"
# A toy last round c = S[x] ^ K on 4-bit values. A fault flips bit 2 of x in one of the two copies the
# device computes; the attacker sees what the device releases and keeps the key guesses that explain it.
import random

S = [0xC, 0x5, 0x6, 0xB, 0x9, 0x0, 0xA, 0xD, 0x3, 0xE, 0xF, 0x8, 0x4, 0x7, 0x1, 0x2]   # PRESENT S-box
SINV = [S.index(v) for v in range(16)]
K, E = 0x9, 0x4                                # the secret key nibble; the fault flips bit 2
g = lambda d: S[d] ^ S[0]                      # a fixed nonlinear map with g(0) = 0

def release(x, policy, rng):
    good, bad = S[x] ^ K, S[x ^ E] ^ K         # fault-free copy and faulted copy
    if policy == 'detect':
        return None                            # the copies always differ here: no output
    if policy == 'fixed infection':
        return bad ^ g(bad ^ good)
    if policy == 'random infection':
        return rng.randrange(16)               # the faulty result is replaced by a fresh random value
    return bad                                 # 'no check', or 'check skipped'

def explains(k, c, out, policy):
    bad = S[SINV[c ^ k] ^ E] ^ k               # the faulty value this guess predicts
    return out == (bad ^ g(bad ^ c) if policy == 'fixed infection' else bad)

rng = random.Random(2026)
xs = [rng.randrange(16) for _ in range(6)]     # 6 runs with unknown intermediate values
for policy in ['no check', 'detect', 'check skipped', 'fixed infection', 'random infection']:
    guesses, left = set(range(16)), []
    for x in xs:
        out = release(x, policy, rng)
        if out is not None:
            guesses = {k for k in guesses if explains(k, S[x] ^ K, out, policy)}
        left.append(len(guesses))
    print(f"{policy:17}", *left, "key found" if guesses == {K} else "")
```

```text output-of="infection"
no check          2 1 1 1 1 1 key found
detect            16 16 16 16 16 16 
check skipped     2 1 1 1 1 1 key found
fixed infection   2 1 1 1 1 1 key found
random infection  2 0 0 0 0 0 
```

</details>

Without a check, 2 guesses survive the first faulty output and only the key survives the second. The check withholds everything until a second fault skips it. The fixed infection does not help at all: it scrambles the output deterministically, so the attacker scrambles each guess's prediction the same way and the test works as before. Lomné, Roche and Thillard (FDTC 2012) made this point for AES: infective countermeasures that use deterministic diffusion are not secure. Under random infection the released value is uniformly distributed whatever the key is, so it says nothing about the key. The attacker's test then rejects every guess by the second run, the correct one included, and any other test does no better than chance.

Getting the details right has proved hard. Battistello and Giraud (FDTC 2013) broke both the Lomné et al. scheme and the Gierlichs et al. scheme, and later work broke an improved version too, each time by faulting something the infection did not cover, such as one output byte or the number of rounds executed. An infection has to cover every byte, every round, the round counter and its own comparisons.

> [!DEEPER] Going deeper
> In the Gierlichs et al. scheme, Battistello and Giraud showed that a fault in one byte of the last three rows of the input to AES round 10 left the faulty output byte unmasked; with a constant-byte fault model they recovered 12 key bytes with 36 faults on average and the remaining 4 by brute force. Tupsamudre, Bisht and Mukhopadhyay (CHES 2014) found that the infection masked the faulty byte and the correct bytes with the same unknown value, which an attacker reads off the XOR of a correct and a faulty output, and broke the scheme with Piret and Quisquater's attack using 8 pairs of correct and faulty ciphertexts. Their improved version replaces the cipher state with the random dummy state whenever a comparison fails. Battistello and Giraud then attacked that version too (an IACR ePrint report in 2015, published at COSADE 2016), because the number of executed rounds was not protected, and concluded that every infective countermeasure known at the time was broken.

<Quiz id="q5" />

## Evaluating software countermeasures {#evaluation}

A countermeasure is evaluated against its design fault model and then against the models just beyond it. The program at the end of this section runs the PIN check in three versions with the wrong PIN: the naive check, the doubled check from the duplication section, and a hardened check that combines duplicated `li` and `bne` instructions, OpenTitan's boolean encodings, an opposite test (`beq`) whose failure runs into a `trap`, and an exact test in the caller. Each version gets every single skip, every adjacent pair, and every pair of any two steps.

| Version | Steps | Single skips | Adjacent pairs | Any two steps |
|---|---|---|---|---|
| naive | 3 | 2 of 3 bypass | 1 of 2 bypass | 2 of 3 bypass |
| doubled | 4 | 0 of 4 bypass | 2 of 3 bypass | 2 of 6 bypass |
| hardened | 4 | 0 of 4 bypass | 0 of 3 bypass, 2 detected | 0 of 6 bypass, 2 detected |

The doubled check fixes single skips but leaves two bypasses under pairs: skipping both writes of false keeps the leftover 7, and skipping both branches falls into the write of true. The hardened check turns both into detections, because 7 is not a valid encoding and two skipped branches run into the opposite test, which traps. The model treats the caller's test as fault-free, although in a real binary it is code too. [Hardened boot code](/faults-against-secure-boot) applies these patterns, with random delays and flow counters, to the decisions of a boot loader.

**How to evaluate.** The table comes from the cheapest method, exhaustive simulation at instruction level. Four practices make such results trustworthy.

- Simulate the binary that ships. Source-level simulation is fast, but a compiler can remove or reorder a countermeasure.
- Go beyond the design model. A scheme proven against single skips is also tested with pairs, longer skips and corrupted registers, since real glitches produce [multiple faults](/fault-models#multiplicity).
- Prove what can be proven. Model checking each replacement sequence, as Moro et al. did, or each control-flow construct, as Lalande et al. did, covers every input within the model, which no sampled campaign does.
- Confirm on hardware. Physical campaigns find effects the model leaves out, and their rates are estimates that need [confidence intervals](/fault-campaign-statistics#wilson).

**What software cannot see.** A software countermeasure observes only architectural state. A fault that corrupts both copies of a computation in the same way, a [common-mode fault](/fault-countermeasures-in-hardware#spatial), passes duplication unnoticed: a wrong value that both copies load from the same memory word, or a fault in the decoder or the forwarding logic that changes every instance of an instruction. The countermeasure costs code and time, and its own instructions can be skipped. Hardware detection from the [previous chapter](/fault-countermeasures-in-hardware) and [encrypted code](/hardware-cfi-monitors#encrypted-code), which turns a jump to the wrong function into garbage that fails to decode, complement it. Random delays, loops of random length before sensitive code, detect nothing; they make a precisely timed fault harder to place, and an attacker who can trigger on a later event, such as a power signature, gets around them.

| Countermeasure | Stops | Does not stop | Reported cost |
|---|---|---|---|
| Idempotent duplication | single skips | multi-instruction skips; the same wrong data in both copies | 113.7% to 186.4% more cycles on whole programs (Moro et al.) |
| Hardened booleans with exact tests | flips of fewer than HD bits; leftover and extreme values | a skipped test that has no inverse | one more compare and branch per test |
| Step counters | jumps over or back across two or more statements; calls of the wrong function | jumps of one statement | 109% to 400.5% more time on a Cortex-M3 (Lalande et al.) |
| Random infection | use of a faulty output | faults on parts it does not cover, such as the round count | four states, and per round one nonlinear function, six XORs and four logic operations (Gierlichs et al.) |

<details><summary>Full program</summary>

```python title="pin_hardened.py"
# The PIN check in three versions under single skips, adjacent pairs and any two skips.
from itertools import combinations
from toyisa import run

NAIVE = "li a2, 0; bne a0, a1, done; li a2, 1; done: halt"
DOUBLED = """li a2, 0; li a2, 0; bne a0, a1, done; bne a0, a1, done
             li a2, 1; li a2, 1; done: halt"""
HARDENED = """
    li   a2, 0x1d4;  li a2, 0x1d4           # auth = FALSE, twice
    bne  a0, a1, done;  bne a0, a1, done    # wrong PIN: leave, twice
    beq  a0, a1, ok                         # the opposite test must agree
    trap
ok: li   a2, 0x739;  li a2, 0x739           # auth = TRUE, twice
done:
    halt
"""

def plain_test(r):                          # the caller tests auth != 0
    return 'detected' if r.status == 'trap' else 'granted' if r.regs['a2'] != 0 else 'denied'

def exact_test(r):                          # the caller accepts only the two encodings
    a2 = r.regs['a2']
    if r.status == 'trap' or a2 not in (0x739, 0x1d4):
        return 'detected'
    return 'granted' if a2 == 0x739 else 'denied'

start = {'a0': 1111, 'a1': 4321, 'a2': 7}   # wrong guess; a2 holds a leftover 7
right = dict(start, a1=1111)
for name, src, test in [('naive', NAIVE, plain_test), ('doubled', DOUBLED, plain_test),
                        ('hardened', HARDENED, exact_test)]:
    n = len(run(src, start).trace)
    single = [{i} for i in range(n)]
    adjacent = [{i, i + 1} for i in range(n - 1)]
    anytwo = [set(p) for p in combinations(range(n), 2)]
    print(f"{name}: {n} steps, right PIN {test(run(src, right))}, wrong PIN {test(run(src, start))}")
    for label, sites in [('single', single), ('adjacent', adjacent), ('any two', anytwo)]:
        v = [test(run(src, start, skip=s)) for s in sites]
        print(f"  {label:9} {len(v):3} faults: {v.count('granted'):2} bypass, {v.count('detected'):2} detected")
```

```text output-of="pin_hardened"
naive: 3 steps, right PIN granted, wrong PIN denied
  single      3 faults:  2 bypass,  0 detected
  adjacent    2 faults:  1 bypass,  0 detected
  any two     3 faults:  2 bypass,  0 detected
doubled: 4 steps, right PIN granted, wrong PIN denied
  single      4 faults:  0 bypass,  0 detected
  adjacent    3 faults:  2 bypass,  0 detected
  any two     6 faults:  2 bypass,  0 detected
hardened: 4 steps, right PIN granted, wrong PIN denied
  single      4 faults:  0 bypass,  0 detected
  adjacent    3 faults:  0 bypass,  2 detected
  any two     6 faults:  0 bypass,  2 detected
```

</details>

<Quiz id="q6" />

<Quiz id="q7" />

## A last exercise {#exercise}

**Problem.** The idempotent try-counter update has 6 steps and always runs all of them. Under the model "any two steps are skipped, adjacent or not", how many of the possible pairs leave the counter at 3 or more, and how many leave a wrong value?

> [!SOLUTION] Show solution
>
> 1. Six steps give
>
>    $$
>    \binom{6}{2} = 15
>    $$
>
>    pairs.
>
> 2. A pair that skips one copy of two different instructions is masked, because each instruction still runs once. That leaves the pairs that remove both copies of one instruction, which are the 3 adjacent pairs inside the groups.
>
> 3. Both loads skipped: `a3` keeps its leftover 0, `t0` becomes -1 and the store writes -1, a wrong value. Both `addi` skipped: `t0` keeps its leftover 0 and the store writes 0, also wrong. Both stores skipped: the counter stays at 3.
>
> 4. So 1 of the 15 pairs is an attack, 2 give a wrong value and the other 12 are masked. Only the adjacent pairs matter here, which is why multi-instruction skips are the model to test duplication against.

The [next chapter](/fault-attacks-interview-questions) collects interview questions on the whole fault-injection part, including the countermeasures of this one.

## Sources {#sources}

- Moro, Heydemann, Encrenaz and Robisson, "Formal verification of a software countermeasure against instruction skip attacks", Journal of Cryptographic Engineering, 2014; and Moro et al., "Experimental evaluation of two software countermeasures against fault attacks", HOST 2014.
- Rivière et al., "High precision fault injections on the instruction cache of ARMv7-M architectures", HOST 2015.
- Lalande, Heydemann and Berthomé, "Software countermeasures for control flow integrity of smart card C codes", ESORICS 2014.
- Yen and Joye, "Checking before output may not be enough against fault-based cryptanalysis", IEEE Transactions on Computers, 2000; Yen, Kim, Lim and Moon, ICISC 2001.
- Gierlichs, Schmidt and Tunstall, "Infective computation and dummy rounds", LATINCRYPT 2012.
- Lomné, Roche and Thillard, FDTC 2012; Battistello and Giraud, FDTC 2013 and COSADE 2016; Tupsamudre, Bisht and Mukhopadhyay, CHES 2014.
- The OpenTitan source code (lowRISC): hardened booleans, hardened checks and control-flow counters.
