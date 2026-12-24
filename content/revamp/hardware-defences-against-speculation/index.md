---
title: "Hardware Defences Against Speculative Leaks: InvisiSpec, STT, NDA, CleanupSpec and Hardware-Software Contracts"
slug: "hardware-defences-against-speculation"
date: "2026-12-24"
updated: "2026-12-24"
description: "Processors can make speculation safe for all code by hiding, delaying or undoing what speculative loads do. This chapter runs each class on a simulated core, folds in InvisiSpec, STT, NDA and CleanupSpec with their published costs and weaknesses, and explains the hardware-software contracts that say what each design actually promises."
tags: [hardware-security, transient-execution, spectre, invisispec, speculative-taint-tracking, nda, cleanupspec, speculation-contracts]
series: "hardware-security"
series_order: 97
teaches: [hws-invisible-speculation, hws-speculative-taint-tracking, hws-undo-based-defences, hws-speculation-contracts]
mentions: [hws-dift-taint-propagation, hws-transient-execution-attack]
prerequisites: [transient-execution-on-riscv-cores]
merged_from: []
---

The earlier chapters of this part met each transient execution attack with its own fix in software, such as a fence after a bounds check or a mask on an index. Each fix covers one pattern of code, and someone has to find every place where it occurs. Between 2018 and 2019 a group of architecture papers asked whether the processor itself could make speculation safe for all code, without being told where the gadgets are. This chapter teaches the four best-known answers, InvisiSpec, STT, NDA and CleanupSpec, and the framework of hardware-software contracts that later made them comparable.

All four start from the model of a [transient execution attack](/transient-execution-attacks-model). An **access instruction** on a path that will be squashed reads a secret, and a **transmit instruction** whose use of some shared resource depends on the secret carries it out before the squash. In the [Spectre v1 gadget](/spectre-bounds-check-bypass) the access is the load of `array1[x]` and the transmit is the load of `array2[v * 256]`, which leaves one cache line behind. A hardware defence breaks the chain between the two.

**Prerequisites:** [the Spectre v1 gadget and the simulated core](/spectre-bounds-check-bypass#simulated), [how a fence stops it and what that costs](/spectre-v1-mitigations#barriers), and [how taint propagates in dynamic information flow tracking](/dynamic-information-flow-tracking#propagation).

## Three ways to break the chain {#classes}

Every defence needs a rule for when a load stops being dangerous. A load is **safe** once the processor knows that the events it is worried about can no longer squash it, and the moment a load becomes safe is called its **visibility point**. Two threat models fix that moment differently. In the **Spectre model** a load is unsafe while any older branch is unresolved, because a mispredicted branch is the only source of wrong paths it considers. In the **Futuristic model** a load is unsafe while any older instruction can still squash it for any reason: an exception, a load that turns out to alias an older store, a memory-ordering violation or an interrupt. Under the Futuristic model a load becomes safe only at the head of the reorder buffer, or when nothing older can squash it any more.

With that rule, the designs fall into three classes.

1. **Hide.** Unsafe loads run and their data is used at once, but their effect on shared state, such as which lines are cached, is kept out of sight until the load is safe. If the load is squashed, the effect is thrown away. InvisiSpec is the main example.
2. **Delay.** Unsafe loads run, but the instructions that would carry their result into a channel are held back until the load is safe. STT delays the transmit instruction; NDA delays the moment the loaded value is passed to any dependent instruction. A fence is the bluntest member of the class: it delays the unsafe load itself.
3. **Undo.** Everything runs and changes the cache as usual, and when a squash comes, the changes the squashed loads made are rolled back. CleanupSpec is the main example.

![Three lanes over the same attack call of the Spectre v1 gadget, cycle 1 to cycle 201, with the squash at cycle 201 drawn as a dashed line. Hide: the access load at cycle 1 and the transmit load at cycle 6 put their lines into a speculative buffer, and the buffer is emptied at the squash, so the cache never changes. Delay: the access load runs at cycle 1, but the transmit load waits for the visibility point at cycle 201 and is squashed before it issues. Undo: both loads fill the cache, and at the squash a cleanup removes the line of slot 79 before the next instruction runs.](figures/classes.svg)

*Figure 1. One attack call under the three classes. Hide keeps the line out of the cache, delay never sends the transmit load, and undo removes the line it added.*

The classes also differ in coverage. Hide and undo protect only the state they hide or roll back, which in the published designs is the data cache hierarchy (InvisiSpec also hides changes to the data TLB; CleanupSpec leaves the TLB to other mechanisms); a leak through [contention for an execution port](/smt-and-shared-microarchitectural-state#port-leak) is outside their reach. Delay protects every channel at once, because the transmit instruction never runs with the secret.

<Quiz id="q1" />

## The simulated core with defences {#model}

This chapter extends the small Python model of a speculative core from the [Spectre v1 chapter](/spectre-bounds-check-bypass#simulated). It keeps that model's assumptions (one bounds-check branch predicted by 2-bit counters, a load that takes 4 cycles if its line is cached and 200 if not, a branch that resolves one cycle after the bound arrives, and a squash that restores the registers) and adds a switch with seven settings: `none`, `fence`, `invisible`, `stt`, `nda`, `undo` and `undo-ct`. Two new assumptions come with the switch: making a hidden load visible costs one more request to the cache but no extra cycles, and an undo spends 20 cycles removing each line.

A second form of the victim, used for the contracts later, reads `v = array1[x]` before the bounds check. The tail of the victim shows where the delay rules act:

```python id="specsim-victim"
        a = (ARRAY1 + x) % MEM_BYTES                     # address arithmetic wraps, as with size_t
        k, ready = self.mem[a], t_a + self.load(a, spec_a)
        if not (guess or inb):
            return max(resolve, ready)
        t_t = max(start, ready + 1)                      # compute v * 256 one cycle after v arrives
        if d == 'fence' or (d == 'stt' and spec_a):
            t_t = max(t_t, resolve)                      # the transmit waits until the branch resolves
        if d == 'nda' and spec_a:
            t_t = max(ready, resolve) + 1                # v itself is passed on only after the branch resolves
        if wrong and t_t >= resolve:
            return self.squash(resolve)
        end = t_t + self.load(ARRAY2 + k * STRIDE, t_t < resolve)
        if wrong:
            return self.squash(resolve)
        self.expose()
        return max(resolve, end)
```

`resolve` is the cycle at which the bounds check resolves, `guess` is the predicted outcome and `inb` the real one (true when x is in bounds), `wrong` means the branch was predicted in bounds for an out-of-bounds x, `start` is the first cycle of the predicted path (1 when the branch is predicted in bounds), `k` is the byte the access load reads, and `d` is the defence setting. `t_a`, `ready` and `t_t` are the cycles at which the access load issues, its byte arrives and the transmit load issues. `spec_a` says whether the access load issued while the branch was unresolved, which is when its result is unsafe in the Spectre model. Under `stt` only the transmit waits; under `nda` the byte is not even handed to the multiplication until the branch resolves. Hiding and undoing happen inside the core's `load` and `squash` methods:

```python id="specsim-load"
    def load(self, addr, spec):
        """One load; spec means it issued while the branch was unresolved. Returns its latency."""
        self.requests += 1
        lat = HIT if self.cache.cached(addr) else MISS
        if spec and self.defence == 'invisible':
            self.buffered.append(addr)         # speculative buffer: the cache does not change
        else:
            if spec and not self.cache.cached(addr):
                self.installed.append(addr)    # remembered so that an undo can remove it
            self.cache.load(addr)
        return lat

    def squash(self, resolve):
        """Wrong path: buffered lines are dropped; undo removes installed lines and stalls."""
        if self.defence.startswith('undo'):
            for a in self.installed:
                self.cache.flush(a)
            n = MAX_CLEAN if self.defence == 'undo-ct' else len(self.installed)
            return resolve + CLEAN * n
        return resolve
```

On the correct path, `expose` copies each buffered line into the cache and counts one more request. `undo-ct` always stalls as if both loads had installed a line, for a reason shown later.

<details><summary>Full program</summary>

```python id="specsim-full"
"""A toy speculative core with switchable hardware defences. It is a simulation and models no real processor.

One conditional branch (the bounds check) guards two dependent loads. The core predicts the branch with 2-bit
counters, runs the predicted path while the bound is still being loaded, and squashes the wrong-path work when the
branch resolves. A squash restores the registers; what happens to the cache depends on the defence:
none, fence (no load under the branch issues before it resolves), invisible (speculative loads fill a buffer,
not the cache), stt (a load whose address is tainted waits), nda (a speculative load's value is not passed on),
undo (squashed fills are removed, a stall per removed line) and undo-ct (the same with a constant stall).
"""
import random

HIT, MISS = 4, 200          # load latency in cycles: line cached, line fetched from DRAM
LINE = 64                   # bytes per cache line
STRIDE = 256                # bytes between the probe slots of array2
ARRAY1, SECRET, SIZE_ADDR, ARRAY2 = 1000, 1100, 2000, 8192
MEM_BYTES = ARRAY2 + 256 * STRIDE
BRANCH_PC = 0x40            # address of the bounds-check branch; it picks the predictor counter
THRESHOLD = 100             # the receiver calls a reload of at most 100 cycles a hit
CLEAN = 20                  # cycles to remove one speculatively installed line
MAX_CLEAN = 2               # the most lines one call can install speculatively (two loads)
DEFENCES = ('none', 'fence', 'invisible', 'stt', 'nda', 'undo', 'undo-ct')


class Cache:
    """The set of cached line numbers. A load fills its line; nothing is evicted except by flush."""
    def __init__(self):
        self.lines = set()

    def cached(self, addr):
        return addr // LINE in self.lines

    def load(self, addr):
        lat = HIT if self.cached(addr) else MISS
        self.lines.add(addr // LINE)
        return lat

    def flush(self, addr):
        self.lines.discard(addr // LINE)


class Predictor:
    """2-bit saturating counters indexed by branch-address bits; a counter of 2 or 3 predicts 'in bounds'."""
    def __init__(self, entries=16, start=1):
        self.ctr = [start] * entries

    def slot(self, pc):
        return (pc >> 2) % len(self.ctr)

    def predict(self, pc):
        return self.ctr[self.slot(pc)] >= 2

    def update(self, pc, inb):
        i = self.slot(pc)
        self.ctr[i] = min(3, self.ctr[i] + 1) if inb else max(0, self.ctr[i] - 1)


class Core:
    def __init__(self, secret=b'Ossifrage', defence='none'):
        assert defence in DEFENCES
        self.mem = bytearray(MEM_BYTES)
        self.mem[ARRAY1:ARRAY1 + 16] = bytes(range(1, 17))
        self.mem[SECRET:SECRET + len(secret)] = secret
        self.mem[SIZE_ADDR] = 16
        self.cache, self.bp, self.defence = Cache(), Predictor(), defence
        self.requests = 0                      # requests sent to the cache hierarchy, exposures included
        self.buffered, self.installed = [], []

    def load(self, addr, spec):
        """One load; spec means it issued while the branch was unresolved. Returns its latency."""
        self.requests += 1
        lat = HIT if self.cache.cached(addr) else MISS
        if spec and self.defence == 'invisible':
            self.buffered.append(addr)         # speculative buffer: the cache does not change
        else:
            if spec and not self.cache.cached(addr):
                self.installed.append(addr)    # remembered so that an undo can remove it
            self.cache.load(addr)
        return lat

    def squash(self, resolve):
        """Wrong path: buffered lines are dropped; undo removes installed lines and stalls."""
        if self.defence.startswith('undo'):
            for a in self.installed:
                self.cache.flush(a)
            n = MAX_CLEAN if self.defence == 'undo-ct' else len(self.installed)
            return resolve + CLEAN * n
        return resolve

    def expose(self):
        """Correct path under invisible: each buffered load is made visible (one more request)."""
        for a in self.buffered:
            self.requests += 1
            self.cache.load(a)

    def victim(self, x, early=False):
        """P1: if (x < size) y = array2[array1[x] * 256].  P2 (early): v = array1[x]; if (x < size) y = array2[v * 256]."""
        d, self.buffered, self.installed = self.defence, [], []
        resolve = self.load(SIZE_ADDR, False) + 1        # the branch resolves a cycle after the bound arrives
        guess, inb = self.bp.predict(BRANCH_PC), x < self.mem[SIZE_ADDR]
        self.bp.update(BRANCH_PC, inb)
        start, wrong = (1 if guess else resolve), guess and not inb
        if early:
            t_a = 1                                      # P2: the access is older than the branch
        elif guess or inb:
            t_a = max(start, resolve) if d == 'fence' else start
        else:
            return resolve                               # predicted and really out of bounds: nothing runs
        spec_a = t_a < resolve and not early
        if wrong and t_a >= resolve:
            return self.squash(resolve)
        a = (ARRAY1 + x) % MEM_BYTES                     # address arithmetic wraps, as with size_t
        k, ready = self.mem[a], t_a + self.load(a, spec_a)
        if not (guess or inb):
            return max(resolve, ready)
        t_t = max(start, ready + 1)                      # compute v * 256 one cycle after v arrives
        if d == 'fence' or (d == 'stt' and spec_a):
            t_t = max(t_t, resolve)                      # the transmit waits until the branch resolves
        if d == 'nda' and spec_a:
            t_t = max(ready, resolve) + 1                # v itself is passed on only after the branch resolves
        if wrong and t_t >= resolve:
            return self.squash(resolve)
        end = t_t + self.load(ARRAY2 + k * STRIDE, t_t < resolve)
        if wrong:
            return self.squash(resolve)
        self.expose()
        return max(resolve, end)


def flush_array2(cache):
    for s in range(256):
        cache.flush(ARRAY2 + s * STRIDE)


def probe(cache, rng=None, sd=0.0):
    """The reload step of Flush+Reload: time every slot of array2 in a mixed order; return the fast ones."""
    fast = []
    for i in range(256):
        s = (i * 167 + 13) & 255                         # an odd multiplier visits every slot once
        t = cache.load(ARRAY2 + s * STRIDE) + (rng.gauss(0, sd) if rng else 0.0)
        if t <= THRESHOLD:
            fast.append(s)
    return sorted(fast)


def read_byte(core, x, rounds=10, train=5, rng=None, sd=0.0):
    """Train, flush, attack once, probe; repeat. Returns (best slot, its score, runner-up score)."""
    score = [0] * 256
    for r in range(rounds):
        for j in range(train):
            core.cache.flush(SIZE_ADDR)
            core.victim((r + j) % 16)                    # in-bounds calls train the predictor
        flush_array2(core.cache)
        core.cache.flush(SIZE_ADDR)
        core.victim(x)
        for s in probe(core.cache, rng, sd):
            score[s] += 1
    order = sorted(range(256), key=lambda s: (-score[s], s))
    return order[0], score[order[0]], score[order[1]]


def clear(best, runner_up):
    """Kocher et al.'s rule for a clear result: the best score is at least twice the runner-up plus 5."""
    return best >= 2 * runner_up + 5


def make_rng(seed):
    return random.Random(seed)
```

</details>

## Hiding speculative loads: InvisiSpec {#invisispec}

In 2018 Yan, Choi, Skarlatos, Morrison, Fletcher and Torrellas proposed InvisiSpec at the IEEE/ACM International Symposium on Microarchitecture (MICRO). Its goal is to make speculation invisible in the data cache hierarchy of a multiprocessor.

**Threat model.** The attacker can run code before and during the victim's execution, train predictors, and watch the cache hierarchy from the same thread (as JavaScript in a browser), the other thread of an [SMT core](/smt-and-shared-microarchitectural-state#map), or another core. The protected state is everything about the data caches an attacker could measure: which lines live in which sets, the replacement information, the [coherence state](/a-primer-on-cache-coherence-protocols#mesi) of each line, and the data TLB.

**Mechanism.** A load that is unsafe under the chosen threat model is an **unsafe speculative load** (USL). A USL fetches its line with a special request that changes nothing on the way: no line is filled, no replacement bits move, no coherence state changes. The line goes into a **speculative buffer** with one entry per load-queue entry, and the data is passed to dependent instructions at once, so the program runs at full speed. When the USL reaches its visibility point, the hardware makes it visible by loading the line again, this time normally. If the USL is squashed first, its buffer entry is simply dropped.

The second load comes in two flavours because of memory consistency. While a USL is invisible, its core holds no coherent copy of the line, so it may miss an invalidation from another core that writes the line. Under a strict consistency model such as x86's TSO, that write could mean the load returned a value it was not allowed to see. Such a load needs a **validation**: the line is read again and the bytes the load used are compared with the current ones, and a mismatch squashes the load and everything after it. A validation must finish before the load retires. A USL that could not have violated the consistency model needs only an **exposure**, which installs the line and lets the load retire at once. A second per-core buffer beside the last-level cache keeps a copy of each line a USL brought from main memory, so most validations and exposures do not go to DRAM again.

In the model, an in-bounds call with the bound missed issues both of its loads while the branch is unresolved. Both are buffered, used at once, and exposed when the branch resolves, so the call still ends at cycle 201 but sends 5 requests to the cache instead of 3. In the attack call both lines stay in the buffer until the squash drops them, and the receiver finds nothing.

**Cost.** The authors simulated the SPEC CPU2006 programs under TSO. Placing a fence after every branch (the Spectre model) slowed execution by 88% relative to an unprotected processor, and InvisiSpec by 7.6%. Placing a fence before every load (the Futuristic model) cost 246%, and InvisiSpec 18.2%. InvisiSpec's two loads per USL raise the traffic between caches by 35% in the Spectre model and 59% in the Futuristic model. The two buffers come to about 0.017 mm² each per core at 16 nm.

![A horizontal bar chart titled slowdown over an unprotected core on SPEC CPU2006 under TSO, from the InvisiSpec paper. Spectre model: a fence after every branch, 88 percent; InvisiSpec, 7.6 percent. Futuristic model: a fence before every load, 246 percent; InvisiSpec, 18.2 percent.](figures/overheads.svg)

*Figure 2. Published slowdowns of fences and of InvisiSpec on the same simulated machine (Yan et al., corrected version).*

These are the corrected numbers. In 2019 the authors reported a simulator bug that had passed a USL's data to dependent instructions only at the visibility point; fixing it lowered the SPEC overheads from 22% to 7.6% (Spectre) and from 80% to 18.2% (Futuristic). Papers written in between compared themselves with the old figures.

**Limits.** In 2021 Behnia and colleagues showed at ASPLOS that invisible speculation does not hide everything. A squashed instruction cannot leave a line in the cache, but it can compete with older, correct instructions for [miss-handling registers](/memory-pipeline-for-attackers#fill-buffers) or execution units and so change when those older loads complete. If two older loads then fill the cache in a different order, the change is permanent and secret-dependent, although every speculative load stayed invisible. They called these **speculative interference attacks**. The InvisiSpec paper had already noted that contention on such resources could slow other instructions.

<Quiz id="q2" />

## Delaying the transmitter: speculative taint tracking {#stt}

In 2019 Yu, Yan, Khyzha, Morrison, Torrellas and Fletcher presented Speculative Taint Tracking (STT) at MICRO. Its starting observation is that most speculative instructions are harmless even when they handle a secret: the access load leaks only the address the attacker chose, and an addition uses the adder the same way whatever the value. STT therefore lets speculative loads run and forward their results, and stops only the instructions through which a forwarded secret could reach a channel.

**Taint rules.** STT marks data the way [dynamic information flow tracking](/dynamic-information-flow-tracking#propagation) does, with two rules applied to the instructions in the reorder buffer.

1. The output of an access instruction (in practice, a load) is tainted if and only if the access is unsafe.
2. The output of any other instruction is tainted if and only if at least one of its inputs is tainted.

Memory needs no tags, because a loaded value is tainted exactly when the load that read it is unsafe.

**Explicit channels.** A **transmitter** is an instruction whose resource use depends on an operand: a load or store (the address selects a cache line), or an instruction whose latency depends on its data. STT delays a transmitter until its operands are untainted. In the gadget, the load of `array2[v * 256]` waits, while the access load and the multiplication run.

**Implicit channels.** A secret can also leak through which instructions run, and a branch with a tainted condition can reveal it in two ways. A **prediction-based** channel arises when a tainted outcome trains a predictor, so STT updates predictors only with untainted data. A **resolution-based** channel arises when resolving the branch causes a secret-dependent squash and refetch, so a mispredicted branch with a tainted condition is not allowed to squash until the condition becomes untainted. The paper treats hardware optimisations as hidden branches too. [Store-to-load forwarding](/memory-pipeline-for-attackers#forwarding) is a hidden test of whether a load's address matches an older store's, and STT removes the leak by always accessing the cache, whether or not it forwards.

**Untainting in one cycle.** When a load becomes safe, every value computed from it should become untainted, and walking those chains backwards is slow. STT's key hardware idea is that instructions become safe in program order, so a value is untainted as soon as the youngest load it depends on is safe. That load is the value's **youngest root of taint** (YRoT). The rename stage computes it: for each source operand, take the producing instruction's position in the reorder buffer if it is a load, or that instruction's own YRoT if it is not, and keep the youngest. When the visibility point moves, its position is broadcast like a result tag, and a transmitter may issue once its YRoT is older than the visibility point. The next listing follows a reorder buffer of eight instructions as its two branches resolve.

```text output-of="stt_taint"
0  B1  bne  a0, a1, L1   YRoT -
1  M1  ld   t0, 0(a2)    YRoT -
2  A1  addi t1, t0, 8    YRoT 1
3  B2  bltu a3, a4, L2   YRoT -
4  M2  lbu  t2, 0(t1)    YRoT 1
5  A2  slli t3, t2, 8    YRoT 4
6  M3  lbu  t4, 0(t3)    YRoT 4
7  A3  addi t5, a2, 1    YRoT -
oldest unresolved branch at 0: tainted M1 A1 M2 A2 M3; loads that may issue: M1
oldest unresolved branch at 3: tainted M2 A2 M3; loads that may issue: M1 M2
no unresolved branch: tainted none; loads that may issue: M1 M2 M3
```

<details><summary>Full program</summary>

```python title="stt_taint.py"
# Speculative taint tracking on a small reorder buffer (Spectre model: a load is unsafe while an
# older branch is unresolved). Each entry: name, instruction, kind, source registers, destination.
ROB = [('B1', 'bne  a0, a1, L1', 'br', ['a0', 'a1'], None),
       ('M1', 'ld   t0, 0(a2)', 'ld', ['a2'], 't0'),
       ('A1', 'addi t1, t0, 8', 'alu', ['t0'], 't1'),
       ('B2', 'bltu a3, a4, L2', 'br', ['a3', 'a4'], None),
       ('M2', 'lbu  t2, 0(t1)', 'ld', ['t1'], 't2'),
       ('A2', 'slli t3, t2, 8', 'alu', ['t2'], 't3'),
       ('M3', 'lbu  t4, 0(t3)', 'ld', ['t3'], 't4'),
       ('A3', 'addi t5, a2, 1', 'alu', ['a2'], 't5')]

root, yrot = {}, []                          # rename: youngest root of taint of each register
for i, (name, text, kind, srcs, dst) in enumerate(ROB):
    y = max((root[r] for r in srcs if r in root), default=None)
    yrot.append(y)
    if dst:
        root[dst] = i if kind == 'ld' else y    # a load is the root of its own result
    print(f'{i}  {name}  {text:17} YRoT {"-" if y is None else y}')

for vp in (0, 3, len(ROB)):                  # vp: ROB index of the oldest unresolved branch
    taint = [n for i, (n, _, k, _, _) in enumerate(ROB)
             if (k == 'ld' and i > vp) or (k != 'br' and yrot[i] is not None and yrot[i] >= vp)]
    go = [n for i, (n, _, k, _, _) in enumerate(ROB) if k == 'ld' and (yrot[i] is None or yrot[i] < vp)]
    where = f'oldest unresolved branch at {vp}' if vp < len(ROB) else 'no unresolved branch'
    print(f'{where}: tainted {" ".join(taint) or "none"}; loads that may issue: {" ".join(go)}')
```

</details>

M1 issues at once although it is unsafe, because its address comes from retired state; only its result is tainted. M2's address has YRoT 1, so M2 waits until the visibility point passes position 1, which happens when B1 resolves. M3 depends on M1 through a chain, but its YRoT is 4, the position of M2, and the hardware checks only that.

![A table of a reorder buffer with eight entries, positions 0 to 7: B1, M1, A1, B2, M2, A2, M3, A3, each with its RISC-V instruction. While B1 is unresolved the rows of M1, A1, M2, A2 and M3 are shaded as tainted. The YRoT column gives 1 for A1 and M2, whose youngest root of taint is M1, and 4 for A2 and M3, whose root is M2. The last column says when each load issues: M1 at once, M2 when B1 resolves, M3 when B2 resolves](figures/stt-rob.svg)

*Figure 3. Taint and youngest roots of taint in the example reorder buffer. A transmitter issues once its root is older than the visibility point.*

**Scope and proof.** STT protects data that a doomed access instruction reads. A secret that the program loaded correctly, before any misprediction, is a value of retired state, and STT does nothing to stop a transient instruction from transmitting it. The authors proved that STT satisfies a form of non-interference: the values written by access instructions that will be squashed do not influence anything visible in the execution, including its timing and the state of every predictor and cache. In the summary they published in IEEE Micro in 2020, STT slows SPEC CPU2006 by 8.5% in the Spectre model and 14.5% in the Futuristic model.

<Quiz id="q3" />

## Delaying at the source: NDA {#nda}

Also at MICRO in 2019, Weisse, Neal, Loughlin, Wenisch and Kasikci proposed NDA, short for non-speculative data access. They sort attacks by how the wrong path arises. In a **control-steering** attack such as Spectre, the attacker steers the victim's own code down a mispredicted path. In a **chosen-code** attack such as [Meltdown](/meltdown-and-fault-based-transients) or the [data-sampling attacks](/microarchitectural-data-sampling), the attacker runs its own instructions and relies on a fault or assist that is handled late.

NDA lets every instruction execute speculatively but does not broadcast an unsafe instruction's result to its dependents until the instruction becomes safe. Its policies differ in what they count as unsafe.

- **Permissive propagation**: loads after an unresolved branch or an unresolved store address. It protects secrets in memory against control-steering attacks.
- **Strict propagation**: every instruction after an unresolved branch, which also protects secrets already sitting in registers.
- **Bypass restriction**: a load that bypasses an older store with an unknown address, which stops [speculative store bypass](/speculative-store-bypass).
- **Load restriction**: every load, until it retires. This stops chosen-code attacks, including data-sampling attacks published after the paper was submitted.
- **Full protection**: strict propagation with bypass restriction and load restriction.

On SPEC CPU2017 in the gem5 simulator the authors measured 10.7% for permissive propagation, 36.1% for strict propagation, 100% for load restriction and 125% for full protection, and they summarise the policies as recovering 68% to 96% of the performance gap between an in-order core and an unprotected out-of-order core. The cheap policy blocks control-steering attacks over every channel, including port contention and the branch target buffer. On the same simulator setup they measured InvisiSpec at 7.6% (Spectre model) and 32.7% (Futuristic model), protecting only the data cache.

STT lets a tainted value flow through non-transmitters and holds back only the transmitter; NDA hands the value to no instruction at all. In the model only the multiplication sits between the two loads, so the difference is one cycle.

<Quiz id="q4" />

## Running every defence on the model {#results}

The next program runs the noisy Flush+Reload attack of the [Spectre v1 chapter](/spectre-bounds-check-bypass#receiver) (10 rounds per byte, Gaussian timing noise with a standard deviation of 40 cycles) against each setting, then times one in-bounds call with the bound cached and with the bound missed and counts the requests it sends to the cache.

```python title="defences.py"
from specsim import Core, DEFENCES, read_byte, clear, make_rng, ARRAY1, SECRET, SIZE_ADDR

def call(defence, bound_cached):            # one in-bounds call after training: (cycles, requests)
    core = Core(defence=defence)
    for _ in range(2):
        core.victim(3)
    core.cache.flush(SIZE_ADDR)
    if bound_cached:
        core.cache.load(SIZE_ADDR)
    before = core.requests
    return core.victim(3), core.requests - before

SEED, SD = 2026, 40.0                       # timing noise: Gaussian, 40 cycles standard deviation
print(f'seed {SEED}, noise sd {SD:.0f} cycles, 10 rounds per byte')
print('defence    recovered  cycles (cached, missed)  requests')
for d in DEFENCES:
    core, rng, out = Core(defence=d), make_rng(SEED), ''
    for i in range(9):
        s, best, second = read_byte(core, SECRET - ARRAY1 + i, rng=rng, sd=SD)
        out += chr(s) if clear(best, second) else '?'
    (c1, r1), (c2, r2) = call(d, True), call(d, False)
    print(f'{d:10} {out:10} {c1:6} {c2:4} {r1:13} {r2:2}')
```

```text output-of="defences"
seed 2026, noise sd 40 cycles, 10 rounds per byte
defence    recovered  cycles (cached, missed)  requests
none       Ossifrage      10  201             3  3
fence      ?????????      14  210             3  3
invisible  ?????????      10  201             4  5
stt        ?????????      10  205             3  3
nda        ?????????      10  206             3  3
undo       ?????????      10  201             3  3
undo-ct    ?????????      10  201             3  3
```

Every defence stops the attack, so what matters is the cost on correct work. With the bound cached, the branch resolves at cycle $4 + 1 = 5$, before the transmit load is ready at cycle 6, so STT and NDA have nothing to wait for and cost nothing, while the fence still delays the access load and costs 4 cycles. With the bound missed, the branch resolves at cycle 201. The fence starts both loads after it and ends at 210. STT issues the transmit at 201 and ends at $201 + 4 = 205$; NDA hands the byte on at 201, computes the address at 202 and ends at 206. Hiding and undoing cost no cycles on correct work: InvisiSpec pays in extra requests (4 and 5 instead of 3), and an undo pays only on a squash.

<Quiz id="q5" />

## Undoing speculative changes: CleanupSpec {#cleanupspec}

In 2019 Saileshwar and Qureshi presented CleanupSpec at MICRO. They call InvisiSpec a **redo** design, since every correct USL is loaded twice and correct loads are the large majority. CleanupSpec is an **undo** design: speculative loads change the cache as usual, and only a squash makes the hardware remove what the squashed loads changed, so the cost falls on the rarer wrong-path loads.

A fill disturbs more than one line, and CleanupSpec handles each disturbance separately.

1. **Installed lines are removed.** Each load records, in its miss-status entry and load-queue entry, which cache levels it filled. On a squash those lines are invalidated at exactly those levels.
2. **L1 evictions are restored.** The address of the line a speculative fill evicted from L1 is recorded too, and the line is fetched back on a squash.
3. **L1 uses random replacement**, so a hit by a speculative load leaves no replacement state to undo.
4. **L2 uses a randomised mapping** of addresses to sets, as in the [randomised caches](/defending-caches#randomised) chapter, so an L2 eviction caused by a speculative fill reveals nothing about its address and need not be restored.
5. **Coherence downgrades wait.** A speculative load that would turn another core's Modified or Exclusive copy into a Shared copy is delayed until it is on the correct path, because that change cannot be taken back. The authors found such loads to be under 3% of loads.
6. **Hits from others during the window look like misses.** If another thread hits a line that a speculative load installed and that may still be removed, the hit is served with miss latency.

When a misprediction is detected, the core lets the correct in-flight loads finish, performs the cleanup, and fetches nothing until it is done. Over 19 SPEC CPU2006 workloads the authors report an average slowdown of 5.1%, with under 1 KB of extra storage per core.

**Limits.** The cleanup takes time, and the time depends on how many lines it removes. The authors noted this and suggested that a constant-time cleanup could make it impossible to exploit. In 2022 Li, Miao, Yang and Bu showed at HPCA, with an attack they called unXpec, that this rollback time is a usable timing channel against the open-source CleanupSpec implementation. The model reproduces the idea. The attacker caches some slots of `array2`, lets the victim make one mispredicted call with $x = 100$, and times the call: if the secret's slot was already cached, the transmit load installs nothing and the call ends at cycle 201; if not, the undo removes one line and the call ends at $201 + 20 = 221$. A binary search over the 256 slots needs $\log_2 256 = 8$ such calls.

```text output-of="undo_timing"
undo   : no-cleanup time 201, 8 calls took [201, 221] cycles, recovered 79 ('O')
undo-ct: no-cleanup time 241, 8 calls took [241] cycles, recovered 0 ('\x00')
```

<details><summary>Full program</summary>

```python title="undo_timing.py"
from specsim import Core, flush_array2, ARRAY1, ARRAY2, SECRET, SIZE_ADDR, STRIDE

def call_time(core, warm):                  # one mispredicted call; returns the cycle it ends
    for x in range(5):
        core.victim(x)                      # train the branch "in bounds"
    flush_array2(core.cache)
    for s in warm:
        core.cache.load(ARRAY2 + s * STRIDE)    # the attacker caches these slots of array2
    core.cache.load(SECRET)                 # the victim used its secret recently
    core.cache.flush(SIZE_ADDR)
    return core.victim(SECRET - ARRAY1)     # x = 100: transient access and transmit, then squash

for d in ('undo', 'undo-ct'):
    core, lo, hi, seen = Core(defence=d), 0, 256, []
    fast = call_time(core, range(256))      # every slot cached: nothing to clean up
    while hi - lo > 1:                      # binary search: is the secret slot among lo..mid-1?
        mid = (lo + hi) // 2
        t = call_time(core, range(lo, mid))
        seen.append(t)
        lo, hi = (lo, mid) if t == fast else (mid, hi)
    print(f'{d:7}: no-cleanup time {fast}, {len(seen)} calls took {sorted(set(seen))} cycles,',
          f'recovered {lo} ({chr(lo)!r})')
```

</details>

The plain undo hands over the letter O, 79, although the cache after every call is exactly as it was before. With a constant cleanup every squash stalls for the worst case of $2 \times 20 = 40$ cycles, every call ends at 241, and the search, which always sees the fast answer, ends at 0. The channel is closed, and every misprediction now pays the worst-case cleanup.

![Three timelines of one mispredicted call that end at the squash at cycle 201. Top, the secret's slot was already cached: no line was installed, nothing is cleaned and the next instruction runs at cycle 201. Middle, the slot was not cached: the transmit load installed one line, the cleanup removes it in 20 cycles and the next instruction runs at cycle 221. Bottom, constant-time cleanup: every squash stalls 40 cycles, and the next instruction runs at cycle 241 in both cases.](figures/undo-timing.svg)

*Figure 4. The cleanup leaves the cache unchanged but its duration depends on the secret, unless it is made constant.*

<Quiz id="q6" />

## Hardware-software contracts {#contracts}

The four designs protect different things against different threat models, which leaves a programmer asking which programs are safe without fences on a given defence. In 2021 Guarnieri, Köpf, Reineke and Vila answered it at the IEEE Symposium on Security and Privacy with **hardware-software contracts**. Their example is the pair of programs this chapter's model runs:

$$
\begin{aligned}
P_1:&\ \texttt{if (x < size)}\\
&\ \quad\texttt{y = B[A[x] * 256];}\\
P_2:&\ \texttt{v = A[x];}\\
&\ \texttt{if (x < size)}\\
&\ \quad\texttt{y = B[v * 256];}
\end{aligned}
$$

In $P_1$ the secret is read only on the wrong path. In $P_2$ it is read before the check, on the correct path, as constant-time code holds a key in a register, and only the transmit is transient.

A **contract** describes, at the level of the instruction set, what a processor is allowed to leak. It has two parts. The **observer mode** says what each instruction exposes: `ct` exposes the program counter and the address of every load and store, and `arch` also exposes every loaded value. The **execution mode** says which paths are explored: `seq` only the architectural path, and `spec` also each mispredicted branch for a bounded number of instructions. A processor **satisfies** a contract if, whenever two runs of a program produce the same contract trace, an attacker who watches the caches, the predictors and the reorder buffer sees the same thing in both runs. Contracts form a lattice: one that exposes less is stronger, and hardware that satisfies a strong contract satisfies every weaker one.

![A lattice of five contracts, strongest at the top. CT-SEQ, which exposes the program counter and memory addresses on the architectural path, is at the top. Below it, side by side, are CT-SEQ plus the speculative program counter, and ARCH-SEQ, which also exposes loaded values on the architectural path. Below the first sits CT-SPEC, which exposes addresses on mispredicted paths too. ARCH-SPEC is at the bottom. Each box also names the mechanisms proved to satisfy it: disabled speculation at CT-SEQ, delaying all speculative loads at both contracts of the middle row, STT and NDA at ARCH-SEQ, and an unprotected out-of-order core at CT-SPEC.](figures/contracts.svg)

*Figure 5. The contracts of Guarnieri et al. and the strongest contracts they proved for each mechanism.*

The authors formalised a small speculative out-of-order processor and proved which contracts each mechanism satisfies. A processor with speculation disabled, which executes one instruction at a time, satisfies CT-SEQ, the contract that [constant-time programming](/constant-time-programming#rules) assumes. An unprotected out-of-order core satisfies CT-SPEC but neither CT-SEQ nor ARCH-SEQ: every address a mispredicted path touches may leak. Delaying every speculative load satisfies ARCH-SEQ, and also CT-SEQ extended with the program counter on speculative paths, but surprisingly not CT-SEQ itself, because a nested branch on the wrong path still changes the instruction cache and the predictor. STT and NDA satisfy ARCH-SEQ.

For software, ARCH-SEQ means two things. **Sandboxing** works with bounds checks alone: $P_1$ never leaks the out-of-bounds byte, because the contract trace never contains it. **Constant-time code** gets no help: in $P_2$ the contract already exposes `v`, so the hardware may transmit it, and the program still needs a fence or a speculation-aware compiler pass. The defining test can be run on the model. For every setting, the next program runs $P_1$ and $P_2$ with all 256 values of the secret byte from one starting cache, in which slots 0 to 127 of `array2` are cached, and looks for two runs with the same contract trace but a different cache or end time.

```python title="contracts.py"
from specsim import Core, DEFENCES, flush_array2, ARRAY1, ARRAY2, SECRET, SIZE_ADDR, STRIDE

def run(defence, early, s):                           # P1 or P2 with x = 100 and secret byte s
    core = Core(defence=defence)
    for x in range(5):
        core.victim(x, early)
    flush_array2(core.cache)
    for slot in range(128):
        core.cache.load(ARRAY2 + slot * STRIDE)      # the same starting state for every input
    core.cache.load(SECRET)
    core.cache.flush(SIZE_ADDR)
    core.mem[SECRET] = s
    end = core.victim(SECRET - ARRAY1, early)
    hw = (end, frozenset(n for n in range(256) if core.cache.cached(ARRAY2 + n * STRIDE)))
    ct = (('load', SECRET),) * early + (('load', SIZE_ADDR), ('branch', 'not taken'))
    return {'CT-SEQ': ct, 'ARCH-SEQ': ct + ((s,) if early else ())}, hw   # ARCH-SEQ adds loaded values

def verdict(defence, contract):
    for early, name in ((False, 'P1'), (True, 'P2')):
        seen = {}
        for s in range(256):
            traces, hw = run(defence, early, s)
            if seen.setdefault(traces[contract], hw) != hw:
                return 'violated by ' + name
    return 'satisfied'

for d in DEFENCES:
    print(f'{d:10} CT-SEQ {verdict(d, "CT-SEQ"):15} ARCH-SEQ {verdict(d, "ARCH-SEQ")}')
```

```text output-of="contracts"
none       CT-SEQ violated by P1  ARCH-SEQ violated by P1
fence      CT-SEQ satisfied       ARCH-SEQ satisfied
invisible  CT-SEQ satisfied       ARCH-SEQ satisfied
stt        CT-SEQ violated by P2  ARCH-SEQ satisfied
nda        CT-SEQ violated by P2  ARCH-SEQ satisfied
undo       CT-SEQ violated by P1  ARCH-SEQ violated by P1
undo-ct    CT-SEQ satisfied       ARCH-SEQ satisfied
```

STT and NDA land exactly where the proofs put them. The plain undo fails both contracts through its end time, and the constant-time undo passes. The fence and the invisible setting pass CT-SEQ here only because this model has no instruction cache, no predictor state an attacker reads, and no contention between loads; on a richer machine the nested-branch leak and speculative interference would show up as violations.

> [!DEEPER] Going deeper
> Several designs fill the gaps this chapter's four leave. SafeSpec (Khasawneh et al., DAC 2019) hides speculative fills in shadow structures for caches and TLBs, but without the coherence and consistency handling that InvisiSpec adds for multithreaded programs. Sakalis et al. (ISCA 2019) delay only speculative loads that miss in L1 and predict the values of the delayed ones, a cheaper member of the delay class; the contracts paper formalises the simplest member of their family, which delays every speculative load. Speculative Privacy Tracking (Choudhary, Yu, Fletcher and Morrison, MICRO 2021) extends STT to protect secrets that a program loaded non-speculatively, so that constant-time code like $P_2$ is covered as well. The [BOOM speculation buffer](/spectre-bounds-check-bypass#boom) is a small hiding design built and synthesised in RTL.

<Quiz id="q7" />

## How the defences are checked {#verification}

A hardware defence is checked in three ways, and each catches problems the others miss.

**Proofs on a model.** STT comes with a non-interference proof, and the contracts paper proves its theorems for every possible cache, predictor and scheduler in its model. The model is deliberately small: a three-stage pipeline, one thread, and conditional branches as the only source of speculation. Store-to-load forwarding, aliasing prediction and leaks from internal buffers are outside it, so the theorems need not carry over to them.

**Relational testing against a contract.** The contract definition is a test recipe: generate a program and pairs of inputs with the same contract trace, run both, and compare what an attacker would see. Revizor (Oleksenko, Fetzer, Köpf and Silberstein, ASPLOS 2022) does this on commercial processors, which are black boxes. AMuLeT (Fu, Tenenbaum and colleagues, ASPLOS 2025) does it on the gem5 models of proposed defences, testing InvisiSpec and CleanupSpec against CT-SEQ and STT against ARCH-SEQ. In three hours of testing on four defences it found 3 unknown implementation bugs and 3 unknown design vulnerabilities and confirmed 3 known ones. They include a single-threaded form of speculative interference in InvisiSpec, cleanup errors and the unXpec timing in CleanupSpec, and a leak in STT through the TLB accesses of tainted stores, first reported by DOLMA (Loughlin et al., USENIX Security 2021).

**Performance evaluation.** Overheads come from cycle-level simulators such as gem5 running SPEC CPU2006, SPEC CPU2017 or PARSEC against a baseline the authors configure. The suite, the consistency model, the baseline core and the simulator version all move the result, so a figure is meaningful only with its source and suite named; [measuring performance overhead](/measuring-performance-overhead) covers the method.

## Why hardware instead of fences {#why-hardware}

This is a classic interview question. A fence after a branch [holds back every later instruction](/spectre-v1-mitigations#cost), including independent work, until the branch resolves, and software must find every gadget in every binary to place the fences. A hardware defence acts on all code, old binaries included, and restricts only what can leak: the transmit that depends on an unsafe load (STT), the propagation of unsafe values (NDA), or the visibility of unsafe fills (InvisiSpec, CleanupSpec). In the InvisiSpec paper's SPEC simulations that is the difference between 88% and 7.6% in the Spectre model.

An interviewer will expect two limits as well. Every design protects only its threat model: the cache-based designs leave other channels open, and the cheaper STT and NDA policies leave correctly loaded secrets to software. And these are research designs evaluated in simulators, while the processors in use keep their behaviour, so the [software mitigations](/spectre-v1-mitigations) of the earlier chapters remain necessary.

<Quiz id="q8" />

**A last exercise.** A colleague proposes making STT cheaper: an access load that hits in the L1 cache returns in a few cycles, so its result could be treated as untainted. Is the change safe?

> [!SOLUTION] Show solution
>
> 1. Taint marks values that a doomed access may have read. Whether a value is secret depends on the address the load read, and the latency of the load does not change that.
> 2. In the gadget, the out-of-bounds access load reads the secret byte. If the secret's line is cached, the load hits, and under the proposal its result is untainted.
> 3. The transmit load `array2[v * 256]` would then see untainted operands and issue during the window, installing the line of slot $v$, which is exactly the Spectre v1 leak.
> 4. The attacker can even arrange the hit, since the [Spectre v1 chapter](/spectre-bounds-check-bypass#window) showed that a first attempt brings an uncached secret into the cache. The change is unsafe. Only the visibility point decides when a value may be untainted, and a fast load reaches it no sooner than a slow one.

The [next chapter](/transient-execution-interview-questions) collects interview questions on the whole of this part, from the transient execution model to the defences of this chapter.

## Sources {#sources}

- M. Yan, J. Choi, D. Skarlatos, A. Morrison, C. W. Fletcher and J. Torrellas, "InvisiSpec: Making Speculative Execution Invisible in the Cache Hierarchy", MICRO 2018; corrigendum at MICRO 2019 and the corrected version of the paper.
- J. Yu, M. Yan, A. Khyzha, A. Morrison, J. Torrellas and C. W. Fletcher, "Speculative Taint Tracking (STT): A Comprehensive Protection for Speculatively Accessed Data", MICRO 2019; summary in IEEE Micro, 2020.
- O. Weisse, I. Neal, K. Loughlin, T. F. Wenisch and B. Kasikci, "NDA: Preventing Speculative Execution Attacks at Their Source", MICRO 2019.
- G. Saileshwar and M. K. Qureshi, "CleanupSpec: An 'Undo' Approach to Safe Speculation", MICRO 2019.
- M. Guarnieri, B. Köpf, J. Reineke and P. Vila, "Hardware-Software Contracts for Secure Speculation", IEEE Symposium on Security and Privacy 2021.
- M. Behnia et al., "Speculative Interference Attacks: Breaking Invisible Speculation Schemes", ASPLOS 2021.
- M. Li, C. Miao, Y. Yang and K. Bu, "unXpec: Breaking Undo-based Safe Speculation", HPCA 2022.
- O. Oleksenko, C. Fetzer, B. Köpf and M. Silberstein, "Revizor: Testing Black-Box CPUs against Speculation Contracts", ASPLOS 2022.
- B. Fu, L. Tenenbaum et al., "AMuLeT: Automated Design-Time Testing of Secure Speculation Countermeasures", ASPLOS 2025.
