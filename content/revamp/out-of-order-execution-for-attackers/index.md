---
title: "Out-of-Order Execution for Attackers: Renaming, the ROB and What a Squash Leaves Behind"
slug: "out-of-order-execution-for-attackers"
date: "2026-12-23"
updated: "2026-12-23"
description: "An out-of-order core executes instructions that the program never commits, and a squash puts back only the architectural state. This chapter follows eight instructions through a small simulated core, shows what recovery restores and what it leaves in caches, TLBs, predictors and freed registers, and works out how long the transient window can last on real cores."
tags: [hardware-security, out-of-order-execution, transient-execution, reorder-buffer, register-renaming, microarchitecture]
series: "hardware-security"
series_order: 10
teaches: [hws-transient-window, hws-architectural-vs-microarchitectural-state, hws-squash-and-recovery, hws-physical-register-file-and-free-list, hws-rob-capacity-numbers, hws-what-squash-does-not-undo]
mentions: [tomasulo-algorithm, register-renaming, reorder-buffer, in-order-commit, speculative-execution, precise-vs-imprecise-exceptions]
prerequisites: [timing-as-a-signal-and-cycle-counters, instruction-level-parallelism, superscalar-operation]
merged_from: []
---

The previous chapter treated time as a signal and assumed that a cycle counter is [read exactly where the program puts the read](/timing-as-a-signal-and-cycle-counters#reading-time). A modern core does not work in that order. It fetches far ahead of the instruction it is finishing, guesses the direction of branches it cannot yet decide, and executes whatever has its operands ready. When a guess is wrong, the core throws the extra work away, and the program's registers and memory look as if the work had never happened.

Inside the machine, though, the work did happen: loads went to the cache, page walks filled the TLB, and predictors learned. This chapter separates the state the architecture promises to restore from the state it does not, follows eight instructions through a small simulated core cycle by cycle, and works out how many instructions a real core can execute on a wrong guess. Every transient-execution attack later in this course rests on these facts.

**Prerequisites:** [Tomasulo's algorithm and the reorder buffer](/instruction-level-parallelism#tomasulo), [renaming and commitment in a superscalar processor](/superscalar-operation#commitment), and [cycle counters and measurement noise](/timing-as-a-signal-and-cycle-counters).

## The out-of-order engine in one page {#engine}

The machinery comes from the computer organization course, where [Tomasulo's algorithm](/instruction-level-parallelism#tomasulo), [register renaming](/instruction-level-parallelism#register-renaming) and the [reorder buffer](/instruction-level-parallelism#reorder-buffer) are built step by step. Here is the short version.

The **front end** fetches instructions along the path the branch predictor guesses and decodes them. **Rename** gives each instruction's destination a fresh physical register, which removes the false (write-after-read and write-after-write) dependences between instructions that merely reuse a register name. The renamed instruction then receives an entry at the tail of the **reorder buffer** (ROB), which keeps all in-flight instructions in program order, and a place in a **reservation station** (also called the scheduler or issue queue) or, for loads and stores, in the **load and store queues**. An instruction **issues** to a functional unit as soon as its operands are ready, in whatever order that happens, and its result goes out on the **result bus** (the common data bus), which writes the physical register and wakes up the instructions waiting for it. Finally, **commit** (Intel and AMD call it retirement) takes finished instructions from the head of the ROB, strictly in program order, and only then does the result count: a register value becomes the architectural value, a store may leave the [store buffer](/memory-pipeline-for-attackers#lsq) for the cache, and an exception is taken.

![A block diagram. Fetch, where the predictor guesses, feeds Rename, which holds the rename table (RAT) and the free list. Rename feeds the reorder buffer, drawn as a row of eight entries with the head, the oldest, on the left and the tail, the newest, on the right. A Commit box to the left of the head is marked "in order". Below, the reservation stations feed the ALUs and the load and store queues feed the load and store unit. The ALUs feed the result bus, which writes the physical register file and wakes dependents; the load and store unit reaches the L1 data cache, the TLB and the fill buffers.](figures/pipeline.svg)

*Figure 1. The out-of-order engine. Rename places each instruction in the reorder buffer and, at the same time, in a reservation station or a load or store queue. Only commit, at the head of the ROB, changes the state that programs can read.*

Three properties of this pipeline matter for everything that follows.

1. Instructions enter the ROB in program order, possibly hundreds of instructions ahead of the oldest unfinished one.
2. They execute as soon as their operands are ready, whether or not an older branch has been decided and whether or not an older load has passed its permission check.
3. They leave the ROB in program order, and the architecture learns about an instruction only at that moment.

An instruction that executes and is later discarded, because it sat behind a mispredicted branch or a faulting instruction, is called a **transient instruction**. The core runs it, and the program never sees it commit.

## Two kinds of state {#state}

Defences start from a precise split between what the processor must undo and what it may leave.

> [!DEFINITION] Architectural and microarchitectural state
> **Architectural state** is the state that the instruction-set specification defines and that instructions can read: the program counter, the integer and floating-point registers, the control and status registers (CSRs), and memory. The specification promises that this state evolves as if the instructions ran one at a time in program order. **Microarchitectural state** is everything else an implementation keeps to run fast: caches, TLBs, predictors, the physical register file, the ROB, the queues and buffers. The specification says nothing about it, and a program can observe it only indirectly, mostly through how long its own instructions take.

A program can read register `a0` by name. It cannot name a cache line or a predictor entry; it can only time a load or a branch and infer the state from the time.

| Structure | Architectural | After a squash | How software sees it |
|:--|:--|:--|:--|
| Registers, pc | yes | restored | instructions |
| Memory | yes | unchanged (squashed stores never left the store queue) | loads |
| CSRs | yes | unchanged (most cores write CSRs only at commit) | CSR reads |
| Rename table, free list | no | restored | not at all |
| Physical register values | no | kept, but unreachable by name | not at all on a correct design |
| Caches | no | kept | load timing |
| TLBs, page-walk caches | no | kept | access timing |
| Branch predictors | no | mostly kept | branch timing |
| Fill buffers, outstanding misses | no | kept until the miss completes | timing; data sampling later |

![Three groups of state, each drawn as a box of labelled tags. Architectural, read by instructions and restored: pc; x1-x31, f0-f31; CSRs; memory. Microarchitectural and restored, put back by the recovery logic: rename table; free list; ROB entries; station and queue entries. Microarchitectural and kept, seen only through time: cache lines; TLB entries; predictor state; freed PRF values; misses in flight; prefetcher state.](figures/state-map.svg)

*Figure 2. A squash restores the green and blue groups. The orange group keeps the imprint of every transient instruction.*

The middle group is restored because the architectural state depends on it: a wrong rename table after a squash would make later instructions read the wrong registers. Nothing forces the core to undo the bottom group, and undoing it would cost time and energy, so mainstream cores leave it.

<Quiz id="q1" />

## Renaming with a physical register file {#renaming}

Recovery depends on how renaming is built. Most current out-of-order cores use explicit renaming with a **physical register file** (PRF), the scheme of the MIPS R10000 described by Yeager in 1996. Four structures work together.

- The **physical register file** holds every value, committed or speculative. It has more entries than the architecture has registers.
- The **register alias table** (RAT, or rename table) maps each architectural register to the physical register that holds its newest value.
- The **free list** holds the physical registers that no one needs.
- Each ROB entry remembers the **old mapping** of its destination, the physical register that held the previous value of the same architectural register.

Rename takes a register from the free list for each destination, records the old mapping in the ROB entry and updates the RAT. Commit frees the old mapping: once the instruction that overwrote it has committed, every reader of the old value is older and has already read it, and every younger reader was renamed to the new register. A register is therefore freed when the next writer of the same architectural register commits, which is usually long after its value was last read.

Take a model core with 16 physical registers, p0 to p15, and eight architectural registers in use, mapped to p0 to p7 (`a0` to p0, `s0` to p1, `s1` to p2, `s2` to p3 and `t0` to `t3` to p4 to p7). The free list holds the other 8, p8 to p15. The eight instructions of the next section have 7 destinations, so rename hands out p8 to p14:

| Instruction | Destination | New register | Old mapping |
|:--|:--|:--|:--|
| I1 `ld t0` | `t0` | p8 | p4 |
| I3 `add t1` | `t1` | p9 | p5 |
| I4 `lbu t2` | `t2` | p10 | p6 |
| I5 `slli t2` | `t2` | p11 | p10 |
| I6 `add t3` | `t3` | p12 | p7 |
| I7 `ld t3` | `t3` | p13 | p12 |
| I8 `addi a0` | `a0` | p14 | p0 |

`t2` and `t3` each have two values in flight at once, which is exactly what renaming allows. The branch I2 writes no register, but at rename it takes a **checkpoint**, a copy of the RAT, so that a misprediction can restore the map in one step. A core that runs out of checkpoints stops renaming branches until one resolves. Exceptions, which are rarer, can instead be undone by walking the squashed ROB entries from the youngest back and writing each old mapping into the RAT.

Recovery after a squash has two jobs. It must restore the RAT, from the checkpoint or by the walk, and it must return every physical register that a squashed instruction took to the free list. It does not need to clear those registers. Their values stay in the register file until the registers are handed out again, and no instruction can reach them, because no architectural register maps to them any more.

The physical registers bound the window as much as the ROB does. Every in-flight instruction that writes a register holds one physical register beyond the ones that hold committed state. With $P$ physical registers, of which $A$ hold architectural values, at most

$$
P - A
$$

register-writing instructions can be in flight. AMD documents this for Zen 4: its integer register file has 224 registers, up to 38 per thread hold architectural or temporary state, and the rest are for renaming, so one thread has $224 - 38 = 186$ registers for in-flight results while its ROB holds 320 operations. A long run of integer instructions that all write registers therefore stops at 186, before the ROB is full. With two threads on the core, $224 - 2 \times 38 = 148$ registers remain for both together.

> [!DEEPER] Going deeper
> A recovery that forgets the free list is a security bug. In 2023 Tavis Ormandy of Google reported Zenbleed (CVE-2023-20593) in AMD's Zen 2 cores. The instruction `vzeroupper` zeroes the upper halves of the vector registers by setting a zero bit in the rename table and releasing the physical registers behind them. When a `vzeroupper` executed on a mispredicted path, the rollback cleared the zero bit again, but the released physical registers could meanwhile have been handed to other instructions. The upper halves of a vector register then showed whatever another program, possibly in another process on the same core, had last written there. The squash restored the map and left it pointing at registers that were no longer reserved. It was a use-after-free in the rename hardware, and it exposed stale data architecturally, with no timing measurement at all. AMD fixed it with a microcode update.

<Quiz id="q2" />

## Eight instructions on a 4-wide core {#trace}

Real processors do not show their internal state, so this chapter uses a small model of an out-of-order core, written in Python. Its assumptions in one sentence: the core renames, issues and commits up to 4 instructions per cycle; it has an 8-entry ROB and 16 physical registers; a load takes 4 cycles if its line is cached and 200 cycles if not; an instruction may issue the cycle after it is renamed, and a dependent may issue in the cycle its producer's result is ready; one branch is predicted by a 2-bit counter; a squash restores the RAT and the free list and touches nothing else.

The program reads a limit, checks an index against it, and on the in-range path reads a byte from table A and uses it to pick a line of table B. Register `s0` holds 2000, the address of the limit (16); `s1` holds 1000, the address of table A, whose 16 bytes sit in a cached line; `s2` holds 8192, the address of table B, which is neither cached nor in the TLB; and the index `a0` is 20.

| # | Instruction | Meaning |
|:--|:--|:--|
| I1 | `ld t0, 0(s0)` | load the limit; its line is not cached |
| I2 | `bgeu a0, t0, done` | if the index is not below the limit, skip I3 to I8 |
| I3 | `add t1, s1, a0` | address of byte `a0` of table A |
| I4 | `lbu t2, 0(t1)` | load that byte |
| I5 | `slli t2, t2, 6` | multiply it by 64, one cache line per value |
| I6 | `add t3, s2, t2` | address in table B |
| I7 | `ld t3, 0(t3)` | load from table B |
| I8 | `addi a0, a0, 1` | count the access |

Earlier runs of this code had small indexes, so the counter of I2 is 0 and predicts "not taken": the core continues with I3. The index 20 is not below 16, so the branch is in fact taken, and I3 to I8 should never run. The heart of the model is the squash, which the core calls when a branch resolves against its prediction:

```python id="specsim-squash"
    def squash_after(self, e, why, inclusive=False):
        """Discard every instruction younger than e (and e itself if inclusive); restore the RAT and free list."""
        k = self.rob.index(e) + (0 if inclusive else 1)
        young, self.rob = self.rob[k:], self.rob[:k]
        for y in reversed(young):                    # youngest first
            if y['dst']:
                self.free.insert(0, y['pd'])         # its physical register is free again
        if 'ckpt' in e:
            self.rat = dict(e['ckpt'])               # the map as it was when the branch was renamed
        else:
            for y in reversed(young):
                if y['dst']:
                    self.rat[y['dst']] = y['old']
        self.squashed += young                       # caches, TLB, predictor and pending fills: untouched
```

The function removes the young entries from the ROB, gives their physical registers back, and restores the RAT from the checkpoint, or by the backward walk after an exception. No line touches the cache, the TLB, the predictor or the misses on their way from memory. The full model is about 170 lines.

<details><summary>Full program</summary>

```python id="specsim-full"
"""A toy out-of-order core for the chapter on out-of-order execution. It is a simulation and models no real processor.

Each cycle the core (1) completes instructions whose results are due, resolving branches, (2) commits up to WIDTH
finished instructions from the head of the reorder buffer, (3) issues up to WIDTH instructions whose operands are
ready, oldest first, and (4) renames up to WIDTH new instructions, giving each destination a fresh physical register
from the free list. A branch is predicted at rename by a 2-bit counter. A misprediction squashes every younger
instruction, restores the rename table from the branch's checkpoint and returns the squashed physical registers to
the free list. A load that misses keeps its line request going after a squash. Nothing else is undone.
"""
LINE, PAGE = 64, 4096


class Core:
    def __init__(self, prog, regs, mem, width=4, rob=8, nphys=16, hit=4, miss=200,
                 cached=(), tlb=(), counter=0, priv_pages=(), forward_on_fault=True):
        self.prog, self.mem, self.width, self.rob_size = prog, dict(mem), width, rob
        self.hit, self.miss, self.priv, self.forward = hit, miss, set(priv_pages), forward_on_fault
        self.rat, self.prf, self.ready = {}, [0] * nphys, [True] * nphys
        for p, (r, v) in enumerate(sorted(regs.items())):
            self.rat[r], self.prf[p] = p, v
        self.free = list(range(len(regs), nphys))
        self.arch = dict(regs)                       # architectural registers, written only at commit
        self.cache, self.tlb, self.fills = set(cached), set(tlb), []
        self.counter = counter                       # 2-bit counter of the one branch; 2 or 3 predicts taken
        self.rob, self.pc, self.cycle, self.log, self.seq = [], 0, 0, [], 0
        self.squashed, self.committed, self.transient, self.leftover = [], [], 0, {}

    def say(self, text):
        self.log.append((self.cycle, text))

    # ------------------------------------------------------------------ rename
    def rename(self):
        names = []
        while len(names) < self.width and self.pc < len(self.prog) and len(self.rob) < self.rob_size:
            op, dst, srcs, imm = self.prog[self.pc]
            if dst and not self.free:
                break                                # no physical register: rename stalls
            e = {'i': self.pc + 1, 'op': op, 'dst': dst, 'srcs': [self.rat[s] for s in srcs],
                 'imm': imm, 'issued': False, 'done': None, 'fault': False}
            if dst:
                e['pd'], e['old'] = self.free.pop(0), self.rat[dst]
                self.rat[dst], self.ready[e['pd']] = e['pd'], False
            if op == 'bgeu':
                e['pred'] = self.counter >= 2
                e['ckpt'] = dict(self.rat)           # checkpoint of the rename table
                self.pc = imm if e['pred'] else self.pc + 1
            else:
                self.pc += 1
            self.rob.append(e)
            names.append('I%d' % e['i'] + (' (predicted %s)' % ('taken' if e.get('pred') else 'not taken')
                                           if op == 'bgeu' else ''))
        if names:
            self.say('rename %s; ROB %d/%d' % (' '.join(names), len(self.rob), self.rob_size))

    # ------------------------------------------------------------------ issue
    def load(self, addr):
        page, line = addr // PAGE, addr // LINE
        note = ''
        if page not in self.tlb:
            self.tlb.add(page)
            note = ', TLB fills page %d' % page
        if line in self.cache:
            return self.hit, 'hit' + note
        self.fills.append((self.cycle + self.miss, line))
        return self.miss, 'miss, line %d requested%s' % (line, note)

    def issue(self):
        out = []
        for e in self.rob:
            if len(out) == self.width:
                break
            if e['issued'] or not all(self.ready[p] for p in e['srcs']):
                continue
            v = [self.prf[p] for p in e['srcs']]
            lat, note = 1, ''
            if e['op'] in ('ld', 'lbu'):
                addr = v[0] + e['imm']
                lat, note = self.load(addr)
                e['val'] = self.mem.get(addr, 0)
                if addr // PAGE in self.priv:
                    e['fault'] = True                # permission check fails; raised at commit
                    e['val'] = e['val'] if self.forward else 0
                    note += ', fails its permission check'
            elif e['op'] == 'add':
                e['val'] = v[0] + v[1]
            elif e['op'] == 'addi':
                e['val'] = v[0] + e['imm'] if v else e['imm']
            elif e['op'] == 'slli':
                e['val'] = v[0] << e['imm']
            elif e['op'] == 'bgeu':
                e['taken'] = v[0] >= v[1]
            e['issued'], e['done'] = True, self.cycle + lat
            out.append('I%d %s%s' % (e['i'], e['op'], ' (%s)' % note if note else ''))
        if out:
            self.say('issue ' + ', '.join(out))

    # ------------------------------------------------------------------ complete and squash
    def complete(self):
        for e in list(self.rob):
            if e['done'] != self.cycle or e not in self.rob:
                continue
            if e['dst']:
                self.prf[e['pd']], self.ready[e['pd']] = e['val'], True
            if e['op'] == 'bgeu':
                self.counter = min(3, self.counter + 1) if e['taken'] else max(0, self.counter - 1)
                if e['taken'] != e['pred']:
                    self.squash_after(e, 'I%d resolves %s' % (e['i'], 'taken' if e['taken'] else 'not taken'))
                    self.pc = e['imm'] if e['taken'] else e['i']

    def squash_after(self, e, why, inclusive=False):
        """Discard every instruction younger than e (and e itself if inclusive); restore the RAT and free list."""
        k = self.rob.index(e) + (0 if inclusive else 1)
        young, self.rob = self.rob[k:], self.rob[:k]
        for y in reversed(young):                    # youngest first
            if y['dst']:
                self.free.insert(0, y['pd'])         # its physical register is free again
        if 'ckpt' in e:
            self.rat = dict(e['ckpt'])               # the map as it was when the branch was renamed
        else:
            for y in reversed(young):
                if y['dst']:
                    self.rat[y['dst']] = y['old']
        self.squashed += young                       # caches, TLB, predictor and pending fills: untouched
        self.transient += sum(y['issued'] for y in young)     # squashed work that had already executed
        for y in young:
            if y['dst'] and self.ready[y['pd']]:
                self.leftover[y['pd']] = self.prf[y['pd']]     # a freed register keeps its value
        names = 'I%d-I%d' % (young[0]['i'], young[-1]['i']) if young else 'nothing'
        freed = sorted(y['pd'] for y in young if y['dst'])
        self.say('%s: squash %s, restore the RAT, free %s' % (why, names, ' '.join('p%d' % p for p in freed)))

    # ------------------------------------------------------------------ commit
    def commit(self):
        names = []
        while self.rob and len(names) < self.width and self.rob[0]['done'] is not None \
                and self.rob[0]['done'] <= self.cycle:
            e = self.rob[0]
            if e['fault']:
                if names:
                    self.say('commit ' + ' '.join(names))
                    names = []
                self.squash_after(e, 'I%d reaches the head with a fault' % e['i'], inclusive=True)
                self.pc = len(self.prog)             # the trap handler would run next
                break
            self.rob.pop(0)
            if e['dst']:
                self.arch[e['dst']] = e['val']
                self.free.append(e['old'])           # the previous mapping can no longer be read
            self.committed.append(e['i'])
            names.append('I%d' % e['i'])
        if names:
            self.say('commit ' + ' '.join(names))

    def step(self):
        self.cycle += 1
        for t, line in [f for f in self.fills if f[0] == self.cycle]:
            self.cache.add(line)
            self.say('line %d arrives and is installed' % line)
        self.complete()
        self.commit()
        self.issue()
        self.rename()

    def run(self, limit=2000):
        while (self.rob or self.pc < len(self.prog) or any(t >= self.cycle for t, _ in self.fills)) \
                and self.cycle < limit:
            self.step()
        return self
```

</details>

The program below sets up the eight instructions and the starting state, runs the model and prints its log:

```python title="trace.py"
from specsim import Core

prog = [('ld',   't0', ['s0'], 0),           # I1  t0 = limit (its line is not cached)
        ('bgeu', None, ['a0', 't0'], 8),     # I2  if a0 >= limit, skip to the end
        ('add',  't1', ['s1', 'a0'], 0),     # I3  t1 = address of byte a0 of table A
        ('lbu',  't2', ['t1'], 0),           # I4  t2 = that byte
        ('slli', 't2', ['t2'], 6),           # I5  t2 = byte * 64
        ('add',  't3', ['s2', 't2'], 0),     # I6  t3 = address in table B
        ('ld',   't3', ['t3'], 0),           # I7  t3 = load from table B
        ('addi', 'a0', ['a0'], 1)]           # I8  a0 = a0 + 1
regs = dict(s0=2000, s1=1000, s2=8192, a0=20, t0=0, t1=0, t2=0, t3=0)
core = Core(prog, regs, mem={2000: 16, 1020: 7}, cached=[1020 // 64], tlb=[0]).run()
for cycle, text in core.log:
    print('cycle %3d: %s' % (cycle, text))
print('committed:', ' '.join('I%d' % i for i in core.committed))
print('registers:', ' '.join('%s=%d' % kv for kv in sorted(core.arch.items())))
print('freed registers still hold:', ' '.join('p%d=%d' % kv for kv in sorted(core.leftover.items())))
print('new cache lines:', sorted(core.cache - {1020 // 64}), ' new TLB pages:', sorted(core.tlb - {0}))
print('counter of I2: 0 ->', core.counter)
```

```text output-of="trace"
cycle   1: rename I1 I2 (predicted not taken) I3 I4; ROB 4/8
cycle   2: issue I1 ld (miss, line 31 requested), I3 add
cycle   2: rename I5 I6 I7 I8; ROB 8/8
cycle   3: issue I4 lbu (hit), I8 addi
cycle   7: issue I5 slli
cycle   8: issue I6 add
cycle   9: issue I7 ld (miss, line 135 requested, TLB fills page 2)
cycle 202: line 31 arrives and is installed
cycle 202: commit I1
cycle 202: issue I2 bgeu
cycle 203: I2 resolves taken: squash I3-I8, restore the RAT, free p9 p10 p11 p12 p13 p14
cycle 203: commit I2
cycle 209: line 135 arrives and is installed
committed: I1 I2
registers: a0=20 s0=2000 s1=1000 s2=8192 t0=16 t1=0 t2=0 t3=0
freed registers still hold: p9=1020 p10=7 p11=448 p12=8640 p14=21
new cache lines: [31, 135]  new TLB pages: [2]
counter of I2: 0 -> 1
```

**Cycles 1 to 9: the wrong path runs.** In two cycles all eight instructions are renamed and the ROB is full. In cycle 2 the limit load I1 misses and will not return for 200 cycles, so the branch I2 cannot be decided. Nothing waits for it. I3 computes $1000 + 20 = 1020$ in cycle 2. I4 reads the byte at address 1020, which lies past the end of the 16-byte table A but in the same cached line (line $1020 / 64 = 15$, rounded down), so it hits and returns 7 at cycle 7. I5 computes $7 \times 64 = 448$, I6 computes $8192 + 448 = 8640$, and in cycle 9 I7 sends a miss for line $8640 / 64 = 135$. The address 8640 is on page $8640 / 4096 = 2$ (rounded down), which is not in the TLB, so the page walk adds it. I8, which depends on nothing in flight, ran back in cycle 3.

**Cycles 10 to 201: the core waits.** The ROB is full, so nothing more can be renamed, and every instruction in it has finished or is waiting for memory. A full ROB behind a cache miss is the ordinary state of a busy processor.

**Cycles 202 to 209: the squash.** The limit arrives in cycle 202 and I1 commits. I2 compares 20 with 16 in cycle 202 and resolves as taken in cycle 203, against the prediction. The core squashes I3 to I8, restores the RAT from I2's checkpoint, returns p9 to p14 to the free list and redirects fetch to `done`. I2 commits. The registers now read exactly as if the program had jumped straight from I2 to `done`: `t0` holds 16, `a0` still holds 20, and `t1` to `t3` hold their old values. Six cycles later, in cycle 209, the miss that I7 sent arrives, and the core installs line 135 in the cache, although I7 no longer exists.

![Rows I1 to I8 against cycles, with the axis broken between cycle 10 and cycle 200. I1 executes from cycle 2 to 202. I2 executes from 202 to 203. The rows of I3 to I8 are shaded as transient: I3 runs from 2 to 3, I4 from 3 to 7, I5 from 7 to 8, I6 from 8 to 9, I8 from 3 to 4, and I7 starts a miss at cycle 9. A dashed red squash line at cycle 203 crosses the shaded rows; the bar of I7 continues as a dashed outline to cycle 209.](figures/trace.svg)

*Figure 3. The trace. Every transient instruction executed long before the branch resolved, and the miss of I7 outlived the squash.*

The line that I7 left is not random. Table B starts at line $8192 / 64 = 128$, so line 135 is line $135 - 128 = 7$ of table B, and 7 is the byte that I4 read past the end of table A. A later program that times a load from each line of table B finds line 7 fast and learns the byte. That is a cache covert channel driven by transient instructions, the subject of the [transient-execution part](/transient-execution-attacks-model) of this course. In this chapter it is enough to see that the squash left the evidence.

**Problem.** Suppose the byte at address 1020 is 12 instead of 7, with everything else unchanged. Which line of the cache does the squashed I7 fill, and which page does the TLB gain?

> [!SOLUTION] Show solution
>
> 1. I5 shifts the byte left by 6 bits, which multiplies it by 64:
>
>    $$
>    12 \times 64 = 768.
>    $$
>
> 2. I6 adds the base of table B, and I7 loads from that address:
>
>    $$
>    8192 + 768 = 8960.
>    $$
>
> 3. The line number is the address divided by the 64-byte line size, rounded down: $8960 / 64 = 140$. That is line $140 - 128 = 12$ of table B, so the line again encodes the byte.
> 4. The page number is the address divided by 4096, rounded down: $8960 / 4096 = 2.1875$, so page 2, the same page as before. Table B spans 4 pages, and the line of any byte from 0 to 63 lies on page 2, so the TLB entry leaks only the top two bits of the byte.

## What a squash restores and what it leaves {#squash}

Figure 4 lines up the state just before the squash and just after it.

![A table with three columns, state, before and after. Rows shaded green are restored: the RAT maps t1, t2, t3 and a0 to p9, p11, p13 and p14 before and to p5, p6, p7 and p0 after; the free list holds p15 and p4 before and p9 to p15 and p4 after. Rows shaded orange are kept: registers p9 to p12 hold 1020, 7, 448 and 8640 before and the same values after; for cache line 135 the miss has been sent before, and the line arrives at cycle 209 after; the TLB holds page 2 before and after; the counter of I2 is 0 before and 1 after.](figures/squash.svg)

*Figure 4. The squash in cycle 203. The green rows are what the architecture needs; the orange rows are what an attacker can measure.*

**Restored.** The rename table is exactly I2's checkpoint: `t0` maps to p8, written by the older, already committed I1, and `t1`, `t2`, `t3` and `a0` map to p5, p6, p7 and p0 again. The free list has p9 to p14 back. The program counter is redirected to `done`. Memory and the CSRs were never changed, because the squashed instructions contained no committed store and no CSR write. The architectural state is exactly the state of a machine that never fetched I3.

**Kept.** Five kinds of trace remain.

- **The cache line of a squashed load.** Line 135 arrives after the squash and stays. A squash does not cancel a miss that has already left for memory, and on most cores it does not remove lines that transient loads brought in.
- **TLB entries.** Page 2 was walked for a squashed load and stays in the TLB, along with any entries the walk left in the page-walk caches.
- **[Predictor state](/branch-predictors-for-attackers#training).** The counter of I2 moved from 0 to 1, because the branch resolved as taken. That update belongs to a committed branch, but it records the direction the program took. Whether wrong-path branches change predictor state depends on the design: global branch history is usually updated speculatively at fetch and repaired after a misprediction, while the counters are usually updated only when a branch resolves.
- **Values in freed physical registers.** p9 to p12 and p14 still hold 1020, 7, 448, 8640 and 21. On a correct design nothing can read them; Zenbleed, in the box above, was a design where something could.
- **Occupied resources.** The transient instructions used issue slots, ports and a miss-handling entry, and [another thread on the same core](/smt-and-shared-microarchitectural-state#ports) can feel that contention.

Line 31 is also new, but it came from I1, which committed.

> [!IMPORTANT] What a squash undoes
> A squash restores the architectural state exactly. It restores microarchitectural state only where the recovery logic needs it for correctness (the rename table, the free list, the queues). Caches, TLBs, predictors, prefetchers and in-flight memory requests keep the imprint of the transient instructions. The statement "speculation is undone" is true only of the architectural state.

> [!WARNING] Common mistakes
> - "A squashed load leaves no trace." Its line stays cached, and if its miss was in flight at the squash, the line still arrives.
> - "The squash flushes the cache." No mainstream core does this; it would turn every misprediction into many cache misses.
> - "Only the wrong path leaves traces." Every executed load leaves a cache footprint. The danger of the wrong path is that it can touch data that the program's checks forbid.

<Quiz id="q3" />

## How long the transient window lasts {#window}

The **transient window** is the time between the moment a doomed instruction can start executing and the squash that discards it. An attack has to fit its work into this window: in the trace, the dependent chain I3, I4, I5, I6, I7 needed until cycle 9 to send the telling miss. Three things limit how much fits.

1. **Time.** If the branch resolves $L$ cycles after it is renamed and the front end delivers $W$ instructions per cycle, at most about $W \times L$ wrong-path instructions can enter the window.
2. **Space.** Every transient instruction needs a ROB entry. With $R$ entries and $n_{\text{old}}$ held by older instructions that cannot commit first, at most $R - n_{\text{old}} - 1$ instructions fit behind the branch. Physical registers, load and store queue entries and scheduler entries are further limits, and whichever runs out first ends the window.
3. **Dependences.** A dependent chain runs one link at a time, however long the window is.

The window is therefore about

$$
\min\left(W \times L,\; R - n_{\text{old}} - 1\right)
$$

instructions, minus whatever dependences waste. The program below measures it on the model: a branch waits $L$ cycles for its operand while independent instructions follow on the wrong path, for ROB sizes of 32, 64 and 128. A second test reproduces a measurement technique described below.

```python title="window.py"
from specsim import Core


def transient(rob, lat, n=300):
    """Wrong-path instructions executed while a mispredicted branch waits lat cycles for its operand."""
    prog = [('ld', 't0', ['s0'], 0), ('bgeu', None, ['a0', 't0'], n + 2)]
    prog += [('addi', 'x%d' % (i % 8), [], 1) for i in range(n)]      # independent work on the wrong path
    regs = dict(s0=2000, a0=20, t0=0, **{'x%d' % i: 0 for i in range(8)})
    core = Core(prog, regs, {2000: 16}, rob=rob, nphys=rob + 16, hit=lat, miss=lat)
    return core.run().transient


def overlap(rob, n):
    """Two independent misses with n fillers between them: the cycle in which the last one commits."""
    prog = [('ld', 'a1', ['s0'], 0)] + [('nop', None, [], 0)] * n + [('ld', 'a2', ['s1'], 0)]
    core = Core(prog, dict(s0=4096, s1=8192, a1=0, a2=0), {}, rob=rob).run()
    return max(t for t, s in core.log if s.startswith('commit'))


lats = list(range(1, 41))
curves = {rob: [transient(rob, lat) for lat in lats] for rob in (32, 64, 128)}
for rob, ys in curves.items():
    print('ROB %3d:' % rob, ' '.join('%d->%d' % (lat, ys[lat - 1]) for lat in (1, 4, 8, 16, 32, 40)))
for rob in (8, 16):
    times = [overlap(rob, n) for n in range(rob + 4)]
    k = next(n for n, t in enumerate(times) if t > 300)
    print('ROB %2d: fillers 0-%d end by cycle %d; %d fillers, cycle %d' % (rob, k - 1, times[k - 1], k, times[k]))
```

```text output-of="window"
ROB  32: 1->5 4->17 8->30 16->30 32->30 40->30
ROB  64: 1->5 4->17 8->33 16->62 32->62 40->62
ROB 128: 1->5 4->17 8->33 16->65 32->126 40->126
ROB  8: fillers 0-6 end by cycle 203; 7 fillers, cycle 403
ROB 16: fillers 0-14 end by cycle 205; 15 fillers, cycle 403
```

Each pair `L->n` gives the number $n$ of transient instructions for a wait of $L$ cycles. The count grows by 4, the width, for every extra cycle of waiting, and then stops at $R - 2$ (30, 62 and 126), because the load and the branch occupy two entries. Figure 5 plots the three curves.

![Transient instructions against the cycles the branch waits for its operand, from 1 to 40 cycles, for ROB sizes 32, 64 and 128 on the 4-wide model. All three lines rise together with slope 4 and then flatten: at 30 for ROB 32, at 62 for ROB 64 and at 126 for ROB 128.](figures/window.svg)

*Figure 5. The transient window on the model core. A short wait limits the window by time; a long wait fills the ROB, and then the ROB size is the limit.*

**Why a slow condition makes a long window.** If the operand of the branch is in the L1 cache, it arrives in a few cycles, and the window holds a few dozen instructions at most. In the trace, a cached limit arrives in cycle 6, the branch resolves in cycle 7, and the squash comes two cycles before I7 would have issued, so table B is never touched. If the operand misses all the way to memory, the branch waits about 200 cycles in the model, and a 4-wide core could deliver 800 instructions in that time, far more than any ROB holds. The window is then as large as the ROB allows. This is why attacks on a bounds check first evict the bound from the cache.

**Real cores.** For a long wait the bound is the ROB, so its size is the number to know.

| Core | ROB entries | Width | Cycles to fill |
|:--|--:|--:|--:|
| Intel Skylake | 224 | 4 | 56 |
| Intel Golden Cove | 512 | 6 | about 85 |
| AMD Zen 4 | 320 | 6 | about 53 |
| BOOM, large configuration | 96 | 3 | 32 |

The last column is $R / W$, the shortest wait that fills an empty ROB. A miss all the way to memory usually lasts longer than that, so a branch that waits for memory has a ROB-sized window. On x86 the ROB counts micro-operations, so 224 entries are fewer than 224 instructions of typical code; Kiriansky and Waldspurger estimate about 200 for Skylake. When two threads share a core, each gets [part of the ROB](/smt-and-shared-microarchitectural-state#three-kinds): AMD documents 160 entries per thread for Zen 4. The published Spectre attacks fit this picture: Kocher and colleagues report that their proof of concept on a Haswell processor, whose ROB holds 192 operations, still worked with 188 simple instructions inserted between the branch and the leaking accesses.

**Measuring the ROB from software.** Henry Wong described in 2013 how to measure the ROB without any vendor document. A program places two independent cache-missing loads $N$ filler instructions apart. While both loads and the fillers fit in the ROB, the two misses overlap and the pair costs about one memory latency. Once $N + 2$ exceeds the ROB size, the second load cannot enter the window until the first commits, and the time doubles. The second test in the program shows the step on the model: with an 8-entry ROB the two misses overlap up to 6 fillers (done by cycle 203) and serialize with 7 (cycle 403); with 16 entries the step moves to 15 fillers. Wong found the step at 168 on Intel's Sandy Bridge and Ivy Bridge, matching the published size. Fillers that write registers instead of no-ops find the physical register limit in the same way; he reported about 131 integer registers available for renaming on the same cores.

> [!DEEPER] Going deeper
> The window is also limited by memory-level parallelism. The misses inside one window overlap with each other, and a core tracks only a fixed number of outstanding misses in its fill buffers or miss-status holding registers. A transient load that finds all of them busy waits, and may not even send its request before the squash. Wong's test uses that overlap as its signal. The chapter on [the memory pipeline](/memory-pipeline-for-attackers#fill-buffers) covers the fill buffers in detail.

<Quiz id="q4" />

<Quiz id="q5" />

## Faults are taken at retirement {#faults}

A branch misprediction is one way to get transient instructions. A fault is the other. A precise exception, as the computer organization course explains for [out-of-order completion](/exceptions-and-long-latency-pipelines#out-of-order-completion), must look as if every older instruction finished and no younger one started. An out-of-order core achieves this by recording the fault in the ROB entry when the instruction executes and taking it only when the instruction reaches the head. Until then, the faulting instruction is just another entry in flight, and younger instructions that depend on it may already have executed with its result.

For most faults this is harmless, because the result of a faulting instruction carries no secret. A load that fails its permission check is the exception. The architecture says only that the load must not complete; it does not say what the dependents see during the cycles before the fault is taken. Two behaviours are possible, and both are found in real cores. The load can pass the data it read to its dependents, which then compute with a value the program was not allowed to read. Or the core can stop the value at the permission check and pass a harmless value such as zero, or not wake the dependents at all.

The model has a switch for this choice. In the program below, a user-mode load I2 reads address 5000 on page 1, a supervisor-only page whose line is cached and holds 9. An older load I1 misses, so I2 cannot reach the head of the ROB for 200 cycles.

```python title="fault.py"
from specsim import Core

prog = [('ld',   'a1', ['s1'], 0),           # I1  an older load that misses
        ('ld',   't0', ['s0'], 0),           # I2  load from a supervisor-only page
        ('slli', 't1', ['t0'], 6),           # I3  t1 = value * 64
        ('add',  't2', ['s2', 't1'], 0),     # I4  t2 = address in table B
        ('ld',   't3', ['t2'], 0)]           # I5  t3 = load from table B
regs = dict(s0=5000, s1=12288, s2=8192, a1=0, t0=0, t1=0, t2=0, t3=0)
for forward in (True, False):
    core = Core(prog, regs, {5000: 9}, cached=[5000 // 64], tlb=[0, 1, 2, 3],
                priv_pages=[1], forward_on_fault=forward).run()
    print('faulting load forwards its data:', 'yes' if forward else 'no')
    for cycle, text in core.log:
        if text.startswith('issue') or 'fault' in text:
            print('  cycle %3d: %s' % (cycle, text))
    print('  t0-t3 after the exception:', [core.arch[r] for r in ('t0', 't1', 't2', 't3')])
    print('  new cache lines:', sorted(core.cache - {5000 // 64}))
```

```text output-of="fault"
faulting load forwards its data: yes
  cycle   2: issue I1 ld (miss, line 192 requested), I2 ld (hit, fails its permission check)
  cycle   6: issue I3 slli
  cycle   7: issue I4 add
  cycle   8: issue I5 ld (miss, line 137 requested)
  cycle 202: I2 reaches the head with a fault: squash I2-I5, restore the RAT, free p9 p10 p11 p12
  t0-t3 after the exception: [0, 0, 0, 0]
  new cache lines: [137, 192]
faulting load forwards its data: no
  cycle   2: issue I1 ld (miss, line 192 requested), I2 ld (hit, fails its permission check)
  cycle   6: issue I3 slli
  cycle   7: issue I4 add
  cycle   8: issue I5 ld (miss, line 128 requested)
  cycle 202: I2 reaches the head with a fault: squash I2-I5, restore the RAT, free p9 p10 p11 p12
  t0-t3 after the exception: [0, 0, 0, 0]
  new cache lines: [128, 192]
```

In both runs the exception is precise: I1 commits, I2 to I5 are squashed, and `t0` to `t3` keep their old values. The dependents ran in both runs too, in cycles 6 to 8, almost 200 cycles before the fault was taken. The difference is the line they left. With forwarding, I5 loaded from $8192 + 9 \times 64 = 8768$, line $8768 / 64 = 137$, which is line $137 - 128 = 9$ of table B and encodes the forbidden value. Without forwarding, I5 loaded from line 128, line 0 of table B, which is the same whatever the protected page holds. Line 192 comes from I1, which committed.

The window here is set by the older instructions: the fault is taken only when everything before I2 has committed, which in the model takes as long as I1's miss. Lipp and colleagues showed in 2018 (USENIX Security) that Intel processors of the time forwarded the data of a load that failed a user/supervisor permission check, the precondition of the Meltdown attack. They could not leak kernel memory in the same way on the AMD and Arm processors they tried, although their simpler test showed that those cores also executed instructions past an illegal access. AMD stated that its cores do not allow speculative references to more privileged data when the access would fault, and among Arm's own designs only the Cortex-A75 was listed as affected by this variant. Forwarding faulting data is an implementation choice, and the chapter on [Meltdown and fault-based transients](/meltdown-and-fault-based-transients) shows how much it cost the processors that made it.

<Quiz id="q6" />

## What every transient-execution attack needs {#needs}

Every transient-execution attack later in the course needs four things, and every defence breaks one of them.

1. **A doomed instruction stream.** Something must make the core execute instructions that will be squashed: a mispredicted branch direction, as in the trace; a mispredicted branch target or return address, the subject of the [next chapter](/branch-predictors-for-attackers); [a load that runs ahead of an older store to the same address](/memory-pipeline-for-attackers#disambiguation); or a fault, as in the last section.
2. **A long enough window.** The condition or the older instruction must be slow, typically a cache miss, and the ROB must hold the work.
3. **A state change the squash keeps.** Usually a cache line, as in both programs; also TLB entries, predictor state, port contention or buffer contents.
4. **A receiver.** A measurement that turns that state into a value, built from the timers of [the previous chapter](/timing-as-a-signal-and-cycle-counters#reading-time).

Fences and [speculative load hardening](/spectre-v1-mitigations) stop transient instructions from using a value until the condition resolves, at the price of lost overlap. Hardware that withholds faulting data, or page-table isolation on cores that forward it, removes the kernel-memory fault case. Research designs such as InvisiSpec keep transient loads out of the cache until they commit; [hardware defences against speculation](/hardware-defences-against-speculation) compares them with designs that undo or partition the shared state. [Coarser timers](/timing-as-a-signal-and-cycle-counters#coarse-timers) weaken the receiver. The later chapters measure what each costs.

<Quiz id="q7" />

**Where the model stops.** The model predicts one branch with one counter, renames and issues without port limits, gives every load the same two latencies and has no store buffer, fill buffers or second thread. Real windows are shaped by all of these. The predictors decide which wrong paths a core takes and who can steer them, and that is where the [next chapter](/branch-predictors-for-attackers) begins.

## Sources {#sources}

- Hennessy and Patterson, *Computer Architecture: A Quantitative Approach*, 6th edition, Morgan Kaufmann, 2017, chapter 3 (dynamic scheduling, register renaming, hardware speculation).
- Shen and Lipasti, *Modern Processor Design: Fundamentals of Superscalar Processors*, McGraw-Hill, 2005, chapter 5.
- Yeager, "The MIPS R10000 Superscalar Microprocessor", *IEEE Micro* 16(2), 1996.
- Kumar, "The New Intel Xeon Scalable Processor (formerly Skylake-SP)", Hot Chips 29, 2017 (Skylake core resources).
- Intel, *Intel 64 and IA-32 Architectures Optimization Reference Manual*, Volume 1, April 2024 (allocation width of Ice Lake and Golden Cove).
- Lam, "Popping the Hood on Golden Cove", Chips and Cheese, 2021.
- AMD, *Software Optimization Guide for the AMD Zen4 Microarchitecture*, publication 57647, revision 1.01, 2023.
- The Berkeley Out-of-Order Machine (BOOM), configuration mixins in the riscv-boom repository.
- Wong, "Measuring Reorder Buffer Capacity", blog.stuffedcow.net, 2013.
- Kocher et al., "Spectre Attacks: Exploiting Speculative Execution", IEEE Symposium on Security and Privacy, 2019.
- Kiriansky and Waldspurger, "Speculative Buffer Overflows: Attacks and Defenses", arXiv:1807.03757, 2018.
- Lipp et al., "Meltdown: Reading Kernel Memory from User Space", USENIX Security Symposium, 2018.
- Lendacky, "x86/cpu, x86/pti: Do not enable PTI on AMD processors", Linux kernel mailing list, December 2017.
- Arm, "Speculative Processor Vulnerability" security bulletin, 2018.
- Ormandy, "Zenbleed", 2023, and AMD security bulletin for CVE-2023-20593.
