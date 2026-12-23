---
title: "Control-Flow Integrity: CFGs, Forward and Backward Edges, Precision and Shadow Stacks"
slug: "control-flow-integrity-principles"
date: "2026-12-23"
updated: "2026-12-23"
description: "Control-flow integrity fixes in advance which jumps a program may make and checks every indirect jump at run time. This chapter builds the control-flow graph of a small program, compares coarse, type-based and fine policies, works through label-based CFI and shadow stacks, follows CFI state through traps, and explains how CFI is evaluated and where it stops."
tags: [hardware-security, control-flow-integrity, cfi, shadow-stack, code-reuse, risc-v, landing-pads, memory-safety]
series: "Hardware Security"
series_order: 61
teaches: [hws-cfg-and-cfi, hws-forward-backward-edges, hws-cfi-precision, hws-shadow-stack-concept, hws-label-based-cfi, hws-cfi-and-traps]
mentions: [hws-rop-jop-concept, function-pointer-syntax]
prerequisites: [data-oriented-attacks-and-information-leaks]
merged_from: []
---

The last few chapters showed two ways in which a memory bug becomes an attack. In a [code-reuse attack](/code-reuse-attacks-and-their-defences) the attacker overwrites a return address or a function pointer, and the program jumps into code it already contains, in an order its author never wrote. In a [data-oriented attack](/data-oriented-attacks-and-information-leaks) the attacker changes only data, and the program keeps to its intended paths. Control-flow integrity (CFI) is the defence aimed at the first kind. Before the program runs, it fixes the set of jumps the program may make; while the program runs, it checks that every jump taken is in that set.

This chapter develops CFI on a small C program, from its control-flow graph to label checks and shadow stacks, follows the CFI state through traps, and ends with how CFI is evaluated and what it cannot stop. The hardware mechanisms on RISC-V, x86 and Arm have chapters of their own.

**Prerequisites:** [code-reuse attacks](/code-reuse-attacks-and-their-defences) for gadgets, ROP and JOP; [function pointers](/function-pointers-are-easy) for the C syntax; [RISC-V jumps and the calling convention](/riscv-branches-jumps-and-calling-convention) for `jal`, `jalr` and `ra`.

## Which transfers an attacker can redirect {#transfers}

A **control transfer** is any instruction that sets the program counter to something other than the next instruction. Whether an attacker can redirect one depends on where its target comes from.

A **direct** transfer carries its target inside the instruction. On RISC-V the conditional branches such as `beq` and the jump `jal` encode an offset from their own address, so the target is fixed when the program is linked. Code pages are not writable, so a memory bug cannot change the offset, and these transfers need no run-time check against an attacker who can only write memory.

An **indirect** transfer takes its target from a register, and that register was usually loaded from memory. On RISC-V the indirect jump is `jalr`, which jumps to the value in register `rs1` plus a small immediate; `c.jr` and `c.jalr` are its compressed forms. The base instruction set has no separate call or return instruction. The calling convention gives `jalr` its meaning through the registers it names:

| `jalr` form | Meaning | Edge |
|---|---|---|
| `rd` is `ra`, `rs1` holds a function pointer | indirect call | forward |
| `rd` is `x0`, `rs1` holds a code pointer | indirect jump (a switch table, a tail call) | forward |
| `rd` is `x0`, `rs1` is `ra` | return | backward |

Calls and jumps are **forward edges**. A return, which goes back to the instruction after the call that entered the current function, is a **backward edge**. They need different defences: the legitimate targets of a forward edge can be worked out from the code before the program runs, but the legitimate target of a return depends on which caller entered the function this time, which only the running program knows.

Every code-reuse attack needs at least one indirect transfer whose target the attacker controls. Return-oriented programming corrupts return addresses on the stack; jump-oriented and call-oriented programming corrupt the code pointers that indirect jumps and calls load. CFI therefore checks the indirect transfers and leaves the direct ones alone.

<Quiz id="q1" />

## The control-flow graph of a toy program {#cfg}

The policy that CFI enforces comes from the program's **control-flow graph** (CFG). Its nodes are basic blocks, runs of instructions that are entered only at the top and left only at the bottom, and its edges are the transfers the program intends to make. Only the edges that leave indirect transfers need checking, so for CFI it is enough to draw the graph at the level of functions and call sites.

Here is the program used throughout the chapter. Four small functions do the work, a dispatcher `run` calls through two function pointers, and `main` drives them.

```c title="toy.c"
#include <stdio.h>

typedef int (*binop)(int, int);
typedef void (*sink)(int);

static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int max(int a, int b) { return a > b ? a : b; }
static void show(int x) { printf("%d\n", x); }

static void run(binop op, sink out, int a, int b)
{
    out(op(a, b));                  /* call sites C1 (op) and C2 (out) */
}

int main(void)
{
    binop table[2] = { add, sub };
    binop pick = max;
    for (int i = 0; i < 2; i++)
        run(table[i], show, 7, 5);
    show(pick(7, 5));               /* call site C3 (pick) */
    return 0;
}
```

It prints 12, 2 and 7 on three lines: the sum and the difference of 7 and 5, then the larger of the two. The program has three indirect call sites. C1 is `op(a, b)` in `run`, through a pointer of type `int (*)(int, int)`; C2 is `out(...)` in `run`, through a pointer of type `void (*)(int)`; C3 is `pick(7, 5)` in `main`, through another `int (*)(int, int)`. The calls to `run`, the direct call to `show` in `main` and the call to `printf` are direct.

A function is **address-taken** when the program uses its address as a value instead of only calling it. Here `add` and `sub` are stored in `table`, `max` is stored in `pick`, and `show` is passed to `run` as an argument, so four functions are address-taken. Nothing takes the address of `run` or `main`. Following each value through the program gives the targets each site can really reach. `table` holds `add` and `sub` and the loop passes both to `run`, so C1 can reach `add` and `sub`. C2 can reach only `show`, and C3 only `max`.

![The toy program's call graph. main calls run directly and calls show directly. Inside run, call site C1 has dashed indirect edges to add and sub, and call site C2 has a dashed indirect edge to show. In main, call site C3 has a dashed indirect edge to max. show calls printf directly.](figures/toy-cfg.svg)

*Figure 1. The toy's control-flow graph at the level of functions. Solid arrows are direct calls; dashed arrows leave the three indirect call sites and go to the functions that can really flow there.*

Building this graph for a real program is the hard part of CFI. The compiler must find every value each function pointer can hold, a **points-to analysis**. It is exact for the toy, where every pointer gets its value in one visible place. In a large program, with pointers stored in structures, passed through libraries and cast between types, the analysis must over-approximate: when it cannot decide, it keeps the edge, because a missing edge would make CFI stop a correct program. Every extra edge is a target an attacker may use.

## Coarse, type-based and fine policies {#policies}

A CFI **policy** says, for each indirect transfer, which targets are allowed. Most real schemes use one of three policies for forward edges, and they differ in how much of the CFG they use.

- **Coarse: any address-taken function.** An indirect call may go to the start of any function whose address the program takes. The run-time check only has to know whether an address is a valid function entry.
- **Type-based: an address-taken function of the right type.** The call may go to an address-taken function whose type matches the type of the pointer at the call site. Clang's `-fsanitize=cfi-icall` enforces this policy for C programs.
- **Fine: the points-to set.** The call may go only to the functions that the analysis found can flow to that site.

The model below writes the toy's functions and call sites as data and computes all three:

```python id="cfg-data"
FUNCS = {
    'main': ('int(void)', False),
    'run':  ('void(binop,sink,int,int)', False),
    'add':  ('int(int,int)', True),
    'sub':  ('int(int,int)', True),
    'max':  ('int(int,int)', True),
    'show': ('void(int)', True),
}

# Indirect call sites: name -> (static type of the pointer, functions that can flow there)
SITES = {
    'C1': ('int(int,int)', {'add', 'sub'}),
    'C2': ('void(int)', {'show'}),
    'C3': ('int(int,int)', {'max'}),
}

def allowed(site, policy, sites=SITES):
    typ, flows = sites[site]
    taken = {f for f, (t, a) in FUNCS.items() if a}
    if policy == 'coarse':          # any address-taken function
        return taken
    if policy == 'type':            # address-taken and of the same type
        return {f for f in taken if FUNCS[f][0] == typ}
    return flows                    # 'fine': exactly what can flow there
```

Each entry of `FUNCS` gives a function's type and whether its address is taken. For each call site and each policy the program prints how many targets are allowed:

```text id="out-precision"
site  coarse  type  fine   (S = 256 possible targets)
C1         4     3     2   fine: add sub
C2         4     1     1   fine: show
C3         4     3     1   fine: max
mean    4.00  2.33  1.33
AIR %  98.44  99.09  99.48
```

<details><summary>Full program</summary>

```python id="cfimodel-full"
"""A model of control-flow integrity on the chapter's toy program.

It holds the toy's functions and indirect call sites, computes the targets that each
CFI policy allows, the labels of label-based CFI, the AIR metric, the static return
sets, and a run of the toy's calls and returns against a shadow stack.
"""

# The toy program's functions: name -> (type, address taken?)
FUNCS = {
    'main': ('int(void)', False),
    'run':  ('void(binop,sink,int,int)', False),
    'add':  ('int(int,int)', True),
    'sub':  ('int(int,int)', True),
    'max':  ('int(int,int)', True),
    'show': ('void(int)', True),
}
# Indirect call sites: name -> (static type of the pointer, functions that can flow there)
SITES = {
    'C1': ('int(int,int)', {'add', 'sub'}),
    'C2': ('void(int)', {'show'}),
    'C3': ('int(int,int)', {'max'}),
}


def allowed(site, policy, sites=SITES):
    typ, flows = sites[site]
    taken = {f for f, (t, a) in FUNCS.items() if a}
    if policy == 'coarse':          # any address-taken function
        return taken
    if policy == 'type':            # address-taken and of the same type
        return {f for f in taken if FUNCS[f][0] == typ}
    return flows                    # 'fine': exactly what can flow there


def precision_table(code_bytes):
    S = code_bytes // 2             # an instruction may start at every 2-byte boundary
    print(f"site  coarse  type  fine   (S = {S} possible targets)")
    for s in SITES:
        n = [len(allowed(s, p)) for p in ('coarse', 'type', 'fine')]
        print(f"{s:4}  {n[0]:6}  {n[1]:4}  {n[2]:4}   fine: {' '.join(sorted(allowed(s, 'fine')))}")
    mean, air = [], []
    for p in ('coarse', 'type', 'fine'):
        sizes = [len(allowed(s, p)) for s in SITES]
        mean.append(sum(sizes) / len(sizes))
        air.append(100 * sum(1 - n / S for n in sizes) / len(sizes))
    print(f"mean  {mean[0]:6.2f}  {mean[1]:4.2f}  {mean[2]:4.2f}")
    print(f"AIR % {air[0]:6.2f}  {air[1]:4.2f}  {air[2]:4.2f}")


def label_classes(target_sets):
    """Abadi et al.: destinations reachable from one site get one label,
    so overlapping target sets merge into one class."""
    classes = []
    for s in map(set, target_sets):
        hits = [i for i, c in enumerate(classes) if c & s]
        if not hits:
            classes.append(s)
            continue
        for i in hits:
            s |= classes[i]
        classes[hits[0]] = s
        classes = [c for i, c in enumerate(classes) if i not in hits[1:]]
    return classes


def show_labels(title, sites):
    classes = label_classes(flows for _, flows in sites.values())
    print(f"{title}: {len(classes)} labels")
    for site, (_, flows) in sites.items():
        k = next(i for i, c in enumerate(classes) if flows <= c)
        print(f"  {site} checks L{k + 1}, may reach {' '.join(sorted(classes[k]))}")


# Every call instruction: (caller, return site, functions it may call)
CALLS = [
    ('main', 'R1', {'run'}),
    ('main', 'R2', SITES['C3'][1]),
    ('main', 'R3', {'show'}),
    ('run', 'R4', SITES['C1'][1]),
    ('run', 'R5', SITES['C2'][1]),
    ('show', 'R6', {'printf'}),
]
RETURN_SITES = {r for _, r, _ in CALLS}


def return_set(f):
    """Static CFG: f may return to the return site of every call that may reach f."""
    return {r for _, r, callees in CALLS if f in callees}


def toy_trace():
    """The toy's calls (return site, callee) and returns (function name), in order."""
    for op in ('add', 'sub'):
        yield from [('R1', 'run'), ('R4', op), op, ('R5', 'show'), ('R6', 'printf'),
                    'printf', 'show', 'run']
    yield from [('R2', 'max'), 'max', ('R3', 'show'), ('R6', 'printf'), 'printf', 'show']


def execute(attack=None):
    stack, shadow, depth, checked = [], [], 0, 0
    for ev in toy_trace():
        if isinstance(ev, tuple):               # a call pushes on both stacks
            stack.append(ev[0])
            shadow.append(ev[0])
            depth = max(depth, len(shadow))
            continue
        if attack and ev == attack[0]:          # the bug overwrites the saved return
            stack[-1], attack = attack[1], None
        got, want = stack.pop(), shadow.pop()
        checked += 1
        if got != want:
            ok = {True: 'accepts', False: 'rejects'}
            print(f"{ev} returns to {got}: any-return-site {ok[got in RETURN_SITES]}, "
                  f"static CFG {ok[got in return_set(ev)]}, shadow stack expects {want}: fault")
            return
    print(f"{checked} returns checked, shadow stack at most {depth} deep, 0 mismatches")


if __name__ == '__main__':
    precision_table(code_bytes=512)
    print()
    show_labels('labels as written', SITES)
    show_labels('labels if pick may also hold sub',
                dict(SITES, C3=('int(int,int)', {'max', 'sub'})))
    print()
    for f in ('add', 'sub', 'max', 'show', 'run'):
        print(f"{f} may return to {' '.join(sorted(return_set(f)))}")
    execute()
    execute(attack=('show', 'R3'))
```

</details>

The last line is a metric that the section on [evaluation](#evaluation) explains. The coarse policy lets every site reach all four address-taken functions, so C1 and C3 may call `show`, which takes one argument instead of two. The type-based policy removes `show` from C1 and C3 and leaves C2 with exactly `show`. It cannot tell `max` apart from `add` and `sub`, because all three have type `int (int, int)`; C1 may still reach `max`, and C3 may still reach `add` and `sub`. The fine policy allows exactly the dashed edges of Figure 1. Averaged over the three sites, the number of allowed targets falls from 4 to 2.33 to 1.33.

![Three panels, one per call site. In each panel three nested rounded boxes show the target sets: the outer box is the coarse set, the middle box the type-based set and the inner box the fine set. C1: coarse holds add, sub, max and show; type-based holds add, sub and max; fine holds add and sub. C2: coarse holds all four; type-based and fine hold only show. C3: coarse holds all four; type-based holds add, sub and max; fine holds only max.](figures/target-sets.svg)

*Figure 2. The target sets of each call site under the three policies, nested from coarse (outer) to fine (inner).*

A policy is more **precise** when its sets are smaller. The most precise policy that never stops a correct run allows, at each site, exactly the targets that some correct run uses; Carlini and colleagues call this *fully-precise static CFI*. Precision has a price. The coarse policy needs no analysis at all and works on binaries without their source code, on libraries compiled separately and on code loaded at run time. The type-based policy needs the type of every function and every call site of the whole program, which is why Clang's checks require link-time optimisation (`-flto`). The fine policy needs a points-to analysis of the whole program, and it is only as good as that analysis.

Type-based CFI has two weak spots. Many functions share common types such as `void (void *)`, and all of them land in one large set. And a correct program that calls a function through a pointer of a different but compatible type, a habit of older C code, is stopped as an attack, so such calls must be fixed or the rule relaxed (Clang can treat all pointer arguments as one type). By default Clang aborts the program when a check fails.

Hardware now provides the coarse policy directly. Intel's indirect branch tracking requires every indirect call or jump to land on an `ENDBR` instruction, so all targets form a single set, and Arm's BTI is similar. RISC-V's landing pads add a label that can carry a hash of the function's type, a type-based policy in hardware ([RISC-V landing pads](/riscv-zicfilp-landing-pads#labels), [CET, BTI and pointer authentication](/cet-bti-and-pointer-authentication#cet-ibt)).

<Quiz id="q2" />

## Label-based CFI {#labels}

CFI was introduced in 2005 by Abadi, Budiu, Erlingsson and Ligatti (ACM CCS), who enforced it on x86 by rewriting compiled binaries. Their mechanism, labels and checks, is still the clearest way to see how a policy becomes code.

1. **Group the destinations.** Two destinations are equivalent when the CFG has edges to each of them from the same set of sources. The paper simplifies this rule: if one source can reach both destinations, the two get the same class.
2. **Write a label at each destination.** Each class gets an ID of 32 bits, which the rewriter places at the start of every destination in the class. The ID is encoded inside an instruction that has no effect, an x86 prefetch whose operand holds the ID, so the program runs through it unchanged.
3. **Check before each indirect transfer.** Before every indirect call or jump, the rewriter inserts an ID-check: it reads the bytes at the target address where the label should be, compares them with the ID the CFG expects for this site, and jumps to an error handler if they differ.

Returns are handled the same way. Every return site gets the label of its class, and every return instruction is rewritten as a pop of the return address, a check of the label at that address and an indirect jump.

The checks do not trust data memory, so they hold even against an attacker who can write anywhere in it. They rely on three assumptions instead. **Unique IDs (UNQ):** the bit pattern of an ID appears nowhere else in the code, so no other location can pass a check. **Non-writable code (NWC):** the attacker cannot overwrite labels or checks. **Non-executable data (NXD):** the attacker cannot run bytes written into data memory, which might contain a valid label. NWC and NXD are what W^X provides, so CFI builds on the classic mitigations instead of replacing them.

For the toy under the fine policy, the label classes come from merging target sets that share a function:

```python id="labels"
def label_classes(target_sets):
    """Abadi et al.: destinations reachable from one site get one label,
    so overlapping target sets merge into one class."""
    classes = []
    for s in map(set, target_sets):
        hits = [i for i, c in enumerate(classes) if c & s]
        if not hits:
            classes.append(s)
            continue
        for i in hits:
            s |= classes[i]
        classes[hits[0]] = s
        classes = [c for i, c in enumerate(classes) if i not in hits[1:]]
    return classes
```

The model prints the labels of the toy as written, and again for a variant in which `pick` may hold `sub` as well as `max` (for example `pick = flag ? max : sub`):

```text id="out-labels"
labels as written: 3 labels
  C1 checks L1, may reach add sub
  C2 checks L2, may reach show
  C3 checks L3, may reach max
labels if pick may also hold sub: 2 labels
  C1 checks L1, may reach add max sub
  C2 checks L2, may reach show
  C3 checks L1, may reach add max sub
```

As written, the three target sets do not overlap, so each site gets its own label and the labels enforce the fine policy exactly. In the variant, `sub` is a target of both C1 and C3. It can carry only one label, so `add`, `sub` and `max` must all carry it, and both sites then accept all three. One shared target made C1 able to reach `max` and C3 able to reach `add`, edges that are in neither site's points-to set.

![Top, the toy as written: C1 points to label L1 on add and sub, C3 to label L3 on max, C2 to label L2 on show. Bottom, the variant where pick may also hold sub: C1 and C3 both point to one label L1 on add, sub and max, and C2 still points to L2 on show. A red note names the new edges, C1 to max and C3 to add.](figures/label-merge.svg)

*Figure 3. Labels with one ID per destination. A function shared by two target sets forces both sets into one class and adds edges that neither site needs.*

The cure is more labels per function: a compiler can give `sub` two entry points, each with its own label. RISC-V landing pads support this with labels that the caller states in a register, and [the Zicfilp chapter](/riscv-zicfilp-landing-pads#labels) works through the same fix with a second entry point.

On SPEC CPU2000 benchmarks, Abadi and colleagues measured the rewritten programs running 16 percent longer on average, with overheads from 0 to 45 percent, and binaries 8 percent larger. Hardware landing pads remove most of this cost: the processor remembers that an indirect transfer has just happened and faults unless the next instruction is a landing pad, so no software check runs before each call ([the expected-landing-pad state](/riscv-zicfilp-landing-pads#elp)).

<Quiz id="q3" />

## Shadow stacks for the backward edges {#shadow-stacks}

A static CFG treats returns like any other indirect transfer: a function may return to the instruction after every call that may reach it. The toy has six calls (three in `main`, two in `run` and one in `show`), so it has six **return sites**, R1 to R6. R1 follows the call to `run`, R2 the call through `pick` and R3 the direct call to `show`, all in `main`. R4 and R5 follow C1 and C2 in `run`, and R6 follows the call to `printf` in `show`. The model computes each function's static return set from the list of calls (`return_set` in the full program) and replays the toy's calls and returns:

```python id="shadow"
def execute(attack=None):
    stack, shadow, depth, checked = [], [], 0, 0
    for ev in toy_trace():
        if isinstance(ev, tuple):               # a call pushes on both stacks
            stack.append(ev[0])
            shadow.append(ev[0])
            depth = max(depth, len(shadow))
            continue
        if attack and ev == attack[0]:          # the bug overwrites the saved return
            stack[-1], attack = attack[1], None
        got, want = stack.pop(), shadow.pop()
        checked += 1
        if got != want:
            ok = {True: 'accepts', False: 'rejects'}
            print(f"{ev} returns to {got}: any-return-site {ok[got in RETURN_SITES]}, "
                  f"static CFG {ok[got in return_set(ev)]}, shadow stack expects {want}: fault")
            return
    print(f"{checked} returns checked, shadow stack at most {depth} deep, 0 mismatches")
```

`execute` keeps two stacks. The first stands for the return addresses saved in the stack frames. The second is a **shadow stack**: a separate copy of each return address, pushed at the call and compared at the return. The output lists the static return sets, then runs the toy without a bug and with a bug that overwrites the return address saved by `show`:

```text id="out-returns"
add may return to R4
sub may return to R4
max may return to R2
show may return to R3 R5
run may return to R1
11 returns checked, shadow stack at most 3 deep, 0 mismatches
show returns to R3: any-return-site accepts, static CFG accepts, shadow stack expects R5: fault
```

`show` has two return sites, because `run` calls it through C2 and `main` calls it directly. In the first loop iteration `show` was called from C2 and must return to R5, but the bug writes R3 into its saved return address. R3 follows a call, so a coarse policy accepts it, and it is in `show`'s static return set, so the static CFG accepts it too. The shadow stack holds R5 and catches the mismatch. It allows exactly one target per return, which is more precise than any analysis done before the program runs; Burow and colleagues' 2017 survey recommends shadow stacks for backward edges for this reason.

![Two stacks side by side, growing downward. The call stack holds frames for main, run and show. run's frame saves the return address R1. show's frame saved R5, but a red arrow marks an overflow of the buffer below it that rewrote the slot to R3. The shadow stack beside it holds only return addresses: R1 for run and R5 for show. At show's return the two are compared, R3 against R5, and the mismatch raises a fault.](figures/shadow-stack.svg)

*Figure 4. A shadow stack beside the call stack. The overflow rewrites the saved return address in the frame, and the comparison at the return catches it.*

Shadow stacks come in two layouts. A **compact** shadow stack has its own pointer and holds only return addresses, one entry per active call; on a 64-bit machine each entry is 8 bytes, so the three active calls in the toy use 24 bytes. A **parallel** shadow stack mirrors the regular stack at a fixed distance, so it needs no second pointer, but it is as large as the stack itself. If each of the three frames above is 32 bytes, the parallel layout reserves 96 bytes to hold the same three addresses.

Most designs compare and fault, as the model does; a few simply return to the shadow copy, which keeps a buggy program running but hides the attack.

The shadow stack is only as strong as its protection. In ordinary memory, the bug that overwrites the stack can often overwrite the shadow stack too. Software schemes hide it at a random address, which an [information leak](/data-oriented-attacks-and-information-leaks) can reveal, or change page permissions around every update, which is slow. Hardware schemes put it on pages that only dedicated shadow-stack instructions can write, with its pointer in a register that normal code cannot set. Intel CET and the RISC-V Zicfiss extension work this way ([RISC-V shadow-stack pages](/riscv-zicfiss-shadow-stacks#ss-pages), [the CET shadow stack](/cet-bti-and-pointer-authentication#cet-shadow-stack)). Burow and colleagues cite overheads of 3 to 14 percent for software shadow stacks, measured by Dang, Maniatis and Wagner in 2015, and an average of about 2 percent for hardware-assisted designs that protect both edges; Abadi's labels combined with a protected shadow stack cost 21 percent on average.

Some correct programs break the rule that every return goes to its caller. `longjmp` and C++ exceptions unwind several frames at once, so the shadow stack must be unwound with them, and threads and coroutines each need their own shadow stack, switched together with the regular stack ([switching shadow stacks on RISC-V](/riscv-zicfiss-shadow-stacks#switching)).

<Quiz id="q4" />

## CFI state across traps and context switches {#traps}

An interrupt can arrive between an indirect jump and the first instruction of its target, and trap handlers and schedulers switch stacks. Wherever CFI state is lost or parked in memory that a bug can write, the protection has a hole. Three pieces of state need care.

**A pending forward-edge check.** With hardware landing pads, an indirect call or jump sets a one-bit state, the *expected landing pad* (ELP), and the next instruction must be a landing pad, which clears it. On RISC-V, when a trap is taken into mode x (M or S), the hart copies ELP into a bit called [xPELP](/riscv-zicfilp-landing-pads#traps) (MPELP or SPELP in the status register) and clears ELP, so the handler can run without landing pads. The return instruction `mret` or `sret` sets ELP back from xPELP, if landing pads are enabled in the mode it returns to, and clears xPELP, so the interrupted check still happens.

Figure 5 follows one interrupt. A user program's indirect call sets ELP to 1, and a timer interrupt arrives before the target's first instruction runs. The trap to S-mode stores the target address in `sepc`, copies 1 into SPELP and clears ELP; at `sret`, ELP becomes 1 again and the target must start with a landing pad. Now suppose the handler re-enables interrupts before saving SPELP, and a second interrupt arrives. That trap copies the handler's own ELP, 0, into SPELP over the 1. When both handlers return, ELP is 0 and a corrupted call target goes through unchecked. The RISC-V specification therefore tells handlers to save xPELP, and the register `x7` that carries the landing-pad label, before making their own indirect calls and before enabling interrupts, and to restore both before returning.

![Five steps. Step 1: in U-mode an indirect call sets ELP to 1. Step 2: an interrupt traps to S-mode; sepc gets the target address, SPELP becomes 1 and ELP becomes 0. Left branch, the correct path: Step 3, the handler saves SPELP before enabling interrupts, and at sret ELP is 1 again, so the target must be a landing pad. Right branch, in red: Step 4, a nested trap before the save copies ELP, which is 0, into SPELP; at sret ELP is 0 and the target runs unchecked.](figures/trap-elp.svg)

*Figure 5. A pending landing-pad check across a trap. The handler must save SPELP before a nested trap can overwrite it.*

**The interrupted program counter.** A trap stores the interrupted address in a CSR (`mepc` or `sepc`), out of reach of memory bugs. A handler that allows nested interrupts must spill it to memory, and then a bug that overwrites the spilled copy redirects the trap return like any return address. Roascio, Maunero and Costa (Computers & Security, 2026) treat the interrupt return as an edge of its own for this reason; their hardware monitor records the interrupted context when a handler starts and checks it before the handler returns.

**The shadow-stack pointer.** Each thread has its own shadow stack, so a context switch saves and loads the shadow-stack pointer just as it does the stack pointer, and a trap into the kernel saves the user's pointer with the user context. If the saved pointer sits in an ordinary kernel structure, a memory bug there can aim a thread at a forged shadow stack. RISC-V's shadow-stack extension avoids this by storing the old pointer as a *checkpoint* on top of the old shadow stack itself, with a store that only shadow-stack instructions can make; the switch back accepts the checkpoint only if it holds its own address. The [Zicfiss chapter](/riscv-zicfiss-shadow-stacks#switching) shows the instruction sequence.

<Quiz id="q5" />

## How CFI is evaluated {#evaluation}

A CFI scheme must make attacks harder, run fast enough and leave correct programs working. The first is the hardest to measure, and the most popular metric measures it badly.

Zhang and Sekar (USENIX Security 2013) defined the **average indirect-target reduction**:

$$
\mathrm{AIR} = \frac{1}{n}\sum_{j=1}^{n}\left(1 - \frac{|T_j|}{S}\right)
$$

Here $n$ is the number of indirect transfers, $T_j$ is the set of targets the policy allows for transfer $j$, and $S$ is the number of targets possible without CFI. On x86 every byte can start an instruction, so $S$ is the size of the code in bytes. On RISC-V with compressed instructions every 2-byte boundary can, so for a toy with 512 bytes of code $S = 512 / 2 = 256$. The last line of the model's output gave the AIR of the three policies: 98.44, 99.09 and 99.48 percent. By AIR, the fine policy is about 1 percentage point better than the coarse one, while the average number of allowed targets fell from 4 to 1.33, a factor of 3.

AIR overstates security in three ways.

- **It is relative to the code size.** Carlini and colleagues give the example of a program with 10 MB of code and an AIR of 99 percent: 1 percent of 10 MB is still 100,000 possible targets, far more than an attack needs. Burow and colleagues make the same point with the C library: in 1.8 MB of code, an AIR of 99.9 percent still leaves 1,841 targets.
- **It is an average.** One call site with a huge target set barely moves the mean when thousands of other sites have small sets, and the attacker needs only that one site.
- **It weighs every target equally.** A single allowed target that is useful to the attacker, a function that runs a command or a `printf` with an attacker-chosen format, matters more than thousands of useless ones.

The *gadget reduction* metric, the fraction of gadgets that are no longer valid targets, shares the last two problems. Better evaluations report the number of label classes and the size of the largest one; the early attacks on coarse CFI broke schemes with only 1 to 3 classes. The most convincing evaluations attack the scheme. Carlini and colleagues propose a basic exploitation test: write a minimal vulnerable program, protect it with the scheme, and check whether an attacker's goal is still reachable. A scheme that fails on a minimal program will fail on large ones, which offer more targets.

Performance is measured as run-time overhead on a standard benchmark suite, usually SPEC CPU. Burow and colleagues compiled and ran several compiler-based schemes on the same machine with SPEC CPU2006 and collected the overheads other authors reported. A few of their geometric means:

| Scheme | How it works | Overhead |
|---|---|---|
| CFGuard (Microsoft) | compiler, coarse forward edges | 2.3 % (measured) |
| LLVM-CFI (Clang) | compiler, type-based forward edges | 4.4 % (measured) |
| πCFI | compiler, edges enabled at run time as they are first needed | 4.0 % (measured) |
| bin-CFI | static rewriting of binaries | 8.5 % (reported) |
| Lockdown | dynamic binary translation, with a shadow stack | 20.0 % (reported) |

The pattern is that forward-edge checks inserted by a compiler cost a few percent, schemes that work on binaries without source cost more, and Lockdown, the only one of them with a shadow stack, costs the most. Means hide outliers: programs with many indirect calls, such as interpreters and C++ programs with virtual calls, pay several times the mean.

Compatibility decides whether a scheme is used at all: shared libraries, code generated at run time, casts between function types and unwinding must all work without a false alarm.

<Quiz id="q6" />

## What CFI cannot stop {#limits}

CFI checks that each transfer follows an edge of the CFG. Attacks that stay on the CFG's edges pass every check.

**A legal target chosen by the attacker.** Brohet and Regazzoni's 2024 survey of memory-corruption defences on RISC-V gives the example of a function pointer `panel` that points to `admin_panel` after a correct password and to `user_panel` otherwise. A name buffer next to it has no length check, so an overflow can set `panel` to `admin_panel`. That edge is in the CFG, because a correct run takes it, so static CFI of any precision accepts it. Among the designs in their survey, only those that track tainted data catch it: the overwritten pointer carries the taint of the input, and so does the program counter when the call uses it. The toy has the same weakness: a bug that writes `add` over `table[1]` makes `run` print 12 twice, and every check under all three policies passes.

**Control-flow bending.** Carlini, Barresi, Payer, Wagner and Gross (USENIX Security 2015) studied fully-precise static CFI, the best any static policy can do. On six real programs, powerful attacks were still possible in five of the six. Adding a shadow stack removed the attacker's ability to run arbitrary code in three of the six. Their strongest tool was *printf-oriented programming*: a single call to `printf` with an attacker-controlled format string and arguments can perform any computation on memory, even under a shadow stack, because every call and return in it is legitimate.

**Data-only attacks.** CFI does not look at data. The [data-oriented attacks](/data-oriented-attacks-and-information-leaks) of the previous chapter change flags, lengths and decisions while every transfer stays legal; they need [data-flow integrity](/data-flow-integrity), [information-flow tracking](/dynamic-information-flow-tracking) or memory safety such as [CHERI capabilities](/cheri-capabilities).

**Physical attackers.** Software CFI assumes that direct transfers cannot change. A fault injected with a voltage glitch or a laser can flip a conditional branch or skip an instruction, which no software CFI check sees. [Hardware CFI monitors](/hardware-cfi-monitors) check the executed path from outside the pipeline for this reason.

**The trusted parts.** Every scheme trusts its CFG and labels, the code performing the checks, the shadow-stack memory and the state saved across traps; an evaluation should say whether an attacker can reach them.

<Quiz id="q7" />

## Reading a CFI paper: a checklist {#checklist}

Headline numbers of CFI papers are rarely comparable. These questions place a scheme on the map of this chapter.

1. **Attacker.** Memory writes through a software bug, or physical faults that can also change direct branches?
2. **Edges.** Forward edges, backward edges, interrupt returns, conditional branches?
3. **Precision.** Coarse, type-based or points-to sets for forward edges; labels or a shadow stack for returns? How many classes, and how large is the largest?
4. **Where the check runs.** Instructions inserted by a compiler or a binary rewriter, the pipeline itself (landing pads, shadow-stack instructions), or a monitor beside the core?
5. **What is trusted.** The CFG, the labels, the shadow-stack memory, the state saved on traps?
6. **Reaction.** An exception, an abort, a halt, an alert?
7. **Cost.** Recompilation or none; time, code size and, for hardware, area; the worst case as well as the mean.
8. **Security evidence.** Attacks tried against the scheme, or only AIR?

**Problem.** Apply questions 1, 2, 3 and 5 to the label-based scheme of Abadi and colleagues, as described in this chapter.

> [!SOLUTION] Show solution
>
> 1. Attacker (question 1): a software attacker who can write anywhere in data memory, at any time. The checks never trust data memory.
> 2. Edges (question 2): indirect calls and jumps (forward) and returns (backward). Direct transfers and conditional branches are not checked, because code is not writable.
> 3. Precision (question 3): one label per class of destinations, with classes merged whenever two sites share a target. Returns get labels like any other destination, so a function called from several places may return to any of them; the paper adds a protected shadow stack to fix this.
> 4. Trusted parts (question 5): the CFG computed before the rewrite, the rewriter and the three assumptions, unique IDs, non-writable code and non-executable data. If code becomes writable or data executable, the checks can be removed or bypassed.

The next chapter, [RISC-V landing pads](/riscv-zicfilp-landing-pads), moves the forward-edge check of this chapter into the instruction set: the label becomes an instruction, the ID-check becomes a bit of hardware state, and the trap rules of Figure 5 become part of the specification.

## Sources {#sources}

- M. Abadi, M. Budiu, Ú. Erlingsson and J. Ligatti, "Control-Flow Integrity", ACM CCS 2005.
- N. Burow, S. A. Carr, J. Nash, P. Larsen, M. Franz, S. Brunthaler and M. Payer, "Control-Flow Integrity: Precision, Security, and Performance", ACM Computing Surveys, 2017.
- N. Carlini, A. Barresi, M. Payer, D. Wagner and T. R. Gross, "Control-Flow Bending: On the Effectiveness of Control-Flow Integrity", USENIX Security 2015.
- M. Zhang and R. Sekar, "Control Flow Integrity for COTS Binaries", USENIX Security 2013.
- M. Brohet and F. Regazzoni, "A Survey on Thwarting Memory Corruption in RISC-V", ACM Computing Surveys, 2024.
- G. Roascio, N. Maunero and G. Costa, "Control-Flow Integrity for Resource-Constrained Devices", Computers & Security, 2026.
- The RISC-V Instruction Set Manual, Volumes I and II, the chapters on control-flow integrity.
- The Clang documentation, "Control Flow Integrity".
