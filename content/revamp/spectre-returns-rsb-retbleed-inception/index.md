---
title: "Return Speculation: SpectreRSB, Retbleed, Inception and RSB Stuffing"
slug: "spectre-returns-rsb-retbleed-inception"
date: "2026-12-24"
updated: "2026-12-24"
description: "A return instruction is predicted from a small stack of addresses that software cannot see. This chapter shows how SpectreRSB, ret2spec, Retbleed, Phantom and Inception turn that prediction against the program, runs each mechanism on a simulated front end, and explains RSB stuffing, call depth tracking, return thunks and their costs."
tags: [hardware-security, spectre, transient-execution, return-stack-buffer, retbleed, inception, branch-prediction]
series: "hardware-security"
series_order: 90
teaches: [hws-rsb-speculation, hws-retbleed, hws-phantom-speculation, hws-rsb-stuffing]
mentions: [hws-return-stack-buffer]
prerequisites: [spectre-branch-target-injection-and-bhi]
merged_from: []
---

Almost every function ends with a return, and a return is an indirect jump: it goes to whatever address sits on the stack. Waiting for that address would cost a memory access on every return, so processors guess it from the [return stack buffer](/branch-predictors-for-attackers#rsb) (RSB), a small hardware stack that every call pushes and every return pops. Kocher and colleagues predicted in the first Spectre paper that this guess could be abused, and between 2018 and 2023 five papers showed how.

SpectreRSB and ret2spec made the RSB disagree with the real stack. Retbleed showed that some returns are predicted by the branch target buffer instead, the structure that the [Spectre v2](/spectre-branch-target-injection-and-bhi#controls) defences protected only for indirect jumps. Phantom and Inception showed that the front end predicts branches before decoding them, which lets an attacker fill the RSB from inside the kernel after every entry-time defence has run. The chapter runs each mechanism on a small simulated front end and then takes the defences in turn, with what each stops and what it costs.

**Prerequisites:** [how the RSB is filled and what happens when it overflows](/branch-predictors-for-attackers#rsb), [Spectre v2 and its mitigations](/spectre-branch-target-injection-and-bhi), and the [simulated Spectre v1 round](/spectre-bounds-check-bypass#simulated), whose cache and Flush+Reload receiver this chapter reuses.

## When the return stack and the real stack disagree {#mismatch}

A call writes its return address in two places: the architectural copy goes to the stack on x86, or into the register `ra` on RISC-V, and the predictor's copy goes onto the RSB. The return takes the RSB's top entry as its guess and fetches there at once. The real address arrives later, in a few cycles from the cache or a few hundred from DRAM, and if it differs, the core squashes the wrong path.

That gap is a transient window of the kind the [transient execution model](/transient-execution-attacks-model#five-steps) describes, and opening it needs no mistraining. In 2018 Koruyeh, Khasawneh, Song and Abu-Ghazaleh listed four ways in which the two copies stop agreeing (USENIX Workshop on Offensive Technologies, WOOT):

- **Overfill and underfill.** The RSB is small, typically 16 entries on desktop processors and as few as 4 on low-end ones. A call chain deeper than the RSB overwrites the oldest entries, so the outermost returns, the last to run, find no valid entry, or a stale one on a ring-style RSB.
- **Direct pollution.** Software overwrites or removes a return address on the stack. The RSB still holds the old address, so the next return is predicted to it.
- **Speculative pollution.** A call on a wrong path pushes an entry before the squash, and the entry may survive the squash.
- **Use across contexts.** On a switch to another thread, the kernel or an enclave, the entries left by the previous context are still there.

Canella and colleagues file all attacks of this family under the name Spectre-RSB in their [classification tree](/transient-execution-attacks-model#taxonomy).

![Three columns. Code: main calls speculative, whose next line is main_loop; speculative calls gadget, whose next line is the payload; gadget pops its own frame, flushes the stack slot and returns. Stack: after gadget popped its frame, the top entry is main_loop, the real target, which comes from memory at cycle 201. RSB: the top entry is still payload, the predicted target, used at cycle 0. Blue marks the predicted target and red the real one.](figures/mismatch.svg)

*Figure 1. Direct pollution. The gadget removes its return address from the stack, so the RSB and the stack name different targets, and the core runs the payload until the real address arrives.*

The model in this chapter is a toy front end in Python that describes no real processor. Its assumptions: calls push onto the architectural stack and onto a 16-entry circular RSB; a return is predicted from the RSB, or from a BTB that keeps only the low 12 bits of a branch address; the real return address takes 4 cycles if its stack line is cached and 200 if not, plus one cycle to compare; a [squash](/out-of-order-execution-for-attackers#squash) restores registers and the RSB's pointers but leaves the cache, the RSB's slots and the BTB as they are. The cache and the Flush+Reload receiver are those of the [Spectre v1 model](/spectre-bounds-check-bypass#simulated). The heart of the model chooses a return's prediction:

```python id="specsim-predict"
    def predict(self, pc):
        e = self.btb.lookup(pc)
        if e and self.ibrs and self.mode == 'kernel' and e[2] == 'user':
            e = None
        if self.safe_ret:
            self.rsb.push(TRAP)         # call safe_ret pushes the trap; safe_ret drops it from the stack
            e = None                    # the return thunk's BTB entry was untrained on entry
        if e and self.btb_first and e[0] != 'ret':
            return e[1], 'BTB'
        t = self.rsb.pop()
        if t is None and self.rsb.underflow == 'btb' and e:
            return e[1], 'BTB'
        return t, 'RSB' if t is not None else 'none'
```

Read it from the bottom up. Normally the RSB's top entry is the guess. If the RSB is empty and the core is of the kind that then asks the BTB, the BTB entry at the return's address is the guess. If the core lets a jump-type BTB entry beat the RSB (`btb_first`), the BTB wins even over a full RSB. The upper lines are defences switched on later.

<details><summary>Full program</summary>

```python id="specsim-full"
"""A toy front end for the return-speculation chapter. It is a simulation and models no real processor.

Calls push their return address on the architectural stack and on a 16-entry return stack buffer (RSB). A return
is predicted from the RSB, or from the BTB when the RSB is empty (underflow='btb') or when a BTB entry of a jump
or call type sits at the return's address and the core lets it win (btb_first). The predicted target runs
transiently until the real return address arrives from the stack: 4 cycles if its line is cached, 200 if not,
plus one cycle to compare. A squash restores registers and the RSB pointers and leaves the cache, the RSB slots
and the BTB as they are.
"""
HIT, MISS = 4, 200          # load latency in cycles: line cached, line fetched from DRAM
LINE, STRIDE = 64, 256      # bytes per cache line; bytes between probe slots
SECRET, PROBE = 1100, 8192  # the secret's address; the probe array (256 slots)
MEM_BYTES = PROBE + 256 * STRIDE
THRESHOLD = 100             # the receiver calls a reload of at most 100 cycles a hit
BTB_BITS = 12               # the BTB keeps the low 12 bits of a branch address and no tag
MASK = (1 << 64) - 1        # the call-depth counter is a 64-bit word
DEPTH_INIT = 1 << 63        # call depth 0: only the top bit set
TRAP, PAYLOAD, MAIN, KTEXT = 0x0F00, 0x1100, 0x1200, 0x9000
NAMES = {TRAP: 'trap', PAYLOAD: 'payload', MAIN: 'main'}


class Cache:
    """The set of cached line numbers. A load fills its line; nothing is evicted except by flush."""
    def __init__(self):
        self.lines = set()

    def load(self, addr):
        lat = HIT if addr // LINE in self.lines else MISS
        self.lines.add(addr // LINE)
        return lat

    def flush(self, addr):
        self.lines.discard(addr // LINE)


class RSB:
    """A circular stack of n slots. top counts pushes minus pops; valid counts the entries a pop may use."""
    def __init__(self, n=16, underflow='btb'):
        self.n, self.underflow = n, underflow       # underflow: 'btb' (ask the BTB), 'stop' or 'cyclic'
        self.slot, self.top, self.valid = [None] * n, 0, 0

    def push(self, addr):
        self.slot[self.top % self.n] = addr
        self.top, self.valid = self.top + 1, min(self.n, self.valid + 1)

    def pop(self):
        if self.valid == 0 and self.underflow != 'cyclic':
            return None                             # empty: no prediction from the RSB
        self.top, self.valid = self.top - 1, max(0, self.valid - 1)
        return self.slot[self.top % self.n]


class BTB:
    """Branch target buffer: entry = (kind, target, mode) at the low BTB_BITS bits of the branch address."""
    def __init__(self):
        self.e = {}

    def train(self, pc, kind, target, mode='user'):
        self.e[pc % (1 << BTB_BITS)] = (kind, target, mode)

    def lookup(self, pc):
        return self.e.get(pc % (1 << BTB_BITS))

    def evict(self, pc):
        """Drop the entry at pc, as jmp2ret's untraining sequence does for the return thunk."""
        self.e.pop(pc % (1 << BTB_BITS), None)

    def flush(self, indirect_only=False):
        """IBPB in the model: drop every entry, or only those an indirect branch made."""
        self.e = {i: v for i, v in self.e.items() if indirect_only and not v[0].startswith('i')}


def sar5(x):
    """Arithmetic shift right by 5 of a 64-bit word: the top bit is copied into the vacated bits."""
    return (x >> 5) | (MASK ^ (MASK >> 5)) if x >> 63 else x >> 5


def payload(core, start, limit):
    """The disclosure gadget: y = probe[*p * 256], with p in a register the attacker controls."""
    if start >= limit:
        return
    v, t2 = core.mem[core.arg], start + core.cache.load(core.arg) + 1
    core.log.append((start, 'transient load of the byte at %d' % core.arg))
    if t2 < limit:
        core.cache.load(PROBE + v * STRIDE)
        core.log.append((t2, 'transient load of probe[%d * 256]' % v))


def trap(core, start, limit):
    core.log.append((start, 'speculation spins in the trap until the squash'))


class Core:
    def __init__(self, rsb=16, underflow='btb', btb_first=False, secret=b'Return'):
        self.mem = bytearray(MEM_BYTES)
        self.mem[SECRET:SECRET + len(secret)] = secret
        self.cache, self.rsb, self.btb = Cache(), RSB(rsb, underflow), BTB()
        self.btb_first = btb_first      # a jump or call entry in the BTB beats the RSB (branch type confusion)
        self.ibrs = False               # kernel ignores BTB entries trained in user mode
        self.safe_ret = False           # every return pushes a trap entry first and consumes it
        self.depth = None               # call depth tracking off; DEPTH_INIT turns it on
        self.mode, self.arg = 'user', SECRET
        self.stack, self.code, self.log, self.stuffs = [], {TRAP: trap, PAYLOAD: payload}, [], 0

    def call(self, ret_addr):
        self.stack.append(ret_addr)
        self.rsb.push(ret_addr)
        if self.depth is not None:
            self.depth = sar5(self.depth)

    def stuff(self):
        """RSB stuffing: one call per slot, each to the next instruction, with a trap at its return address."""
        for _ in range(self.rsb.n):
            self.rsb.push(TRAP)
        self.stuffs += 1

    def predict(self, pc):
        e = self.btb.lookup(pc)
        if e and self.ibrs and self.mode == 'kernel' and e[2] == 'user':
            e = None
        if self.safe_ret:
            self.rsb.push(TRAP)         # call safe_ret pushes the trap; safe_ret drops it from the stack
            e = None                    # the return thunk's BTB entry was untrained on entry
        if e and self.btb_first and e[0] != 'ret':
            return e[1], 'BTB'
        t = self.rsb.pop()
        if t is None and self.rsb.underflow == 'btb' and e:
            return e[1], 'BTB'
        return t, 'RSB' if t is not None else 'none'

    def ret(self, pc, slot_cached=False):
        """Return from the function whose ret instruction is at pc. Returns (target guessed, source)."""
        if self.depth is not None:
            self.depth = (self.depth << 5) & MASK
            if self.depth == 0:                 # the RSB may be about to run dry: refill it
                self.stuff()
                self.depth = MASK
        actual = self.stack.pop()
        resolve = (HIT if slot_cached else MISS) + 1
        guess, src = self.predict(pc)
        if guess is not None and guess != actual:
            self.log.append((0, 'ret predicted to %s by the %s; the real target is %s'
                             % (NAMES.get(guess, hex(guess)), src, NAMES.get(actual, hex(actual)))))
            self.code.get(guess, lambda c, s, l: None)(self, 1, resolve)
            self.log.append((resolve, 'real return address arrives: squash'))
        self.btb.train(pc, 'ret', actual, self.mode)
        return guess, src

    def unwind(self):
        """Software drops a return address from the stack without a return (a gadget's pops, longjmp)."""
        self.stack.pop()

    def phantom(self, pj, steps):
        """The front end fetches pj, which is no branch. A BTB entry there sends fetch on; each phantom call
        on the way pushes the address after itself. The decoder resteers after `steps` fetch steps: the RSB
        pointers are restored, the slots written in the meantime are not. Returns the number of pushes."""
        e = self.btb.lookup(pj)
        saved, pushes = (self.rsb.top, self.rsb.valid), 0
        while e and e[0] in ('jmp', 'call') and pushes < steps:
            if e[0] == 'call':
                self.rsb.push(e[1] + 4)
                pushes += 1
            e = self.btb.lookup(e[1])
        self.rsb.top, self.rsb.valid = saved
        return pushes


def flush_probe(cache):
    for s in range(256):
        cache.flush(PROBE + s * STRIDE)


def probe(cache):
    """The reload step of Flush+Reload: time every probe slot; return the fast ones."""
    return [s for s in range(256) if cache.load(PROBE + s * STRIDE) <= THRESHOLD]
```

</details>

## SpectreRSB: one call, one missing return address {#spectrersb}

Koruyeh and colleagues built their attacks on direct pollution. Their attacker either runs code in the victim's own process and wants memory that the process's isolation forbids, shares a core with a victim process, or is a host attacking an SGX enclave.

The basic attack uses three functions. `main` calls `speculative` with a pointer to the secret. `speculative` calls `gadget`, and the line right after that call is the payload, which loads the secret byte and touches a probe line chosen by it. `gadget` pops its own frame, return address included, so the stack's top entry is now the return into `main`; it flushes that stack slot from the cache and returns. The RSB still holds the payload's address, so the core runs the payload while the real address crawls in from DRAM.

The next program replays this on the model, with the secret string "Return" at address 1100. It then repeats the attack with the stack slot left in the cache, and finally plays the cross-context case: an attacker fills the RSB with the payload's address and the victim, which was asleep two calls deep, wakes up and returns.

```python title="spectrersb.py"
from specsim import Core, flush_probe, probe, SECRET, PAYLOAD, MAIN, KTEXT

def same_process(slot_cached=False):
    core = Core()
    core.call(MAIN)                     # main calls speculative(): pushes main's next line
    core.call(PAYLOAD)                  # speculative calls gadget(): pushes the payload line
    core.unwind()                       # gadget pops its own return address off the stack
    flush_probe(core.cache)
    core.cache.load(SECRET)             # the secret was used recently
    core.ret(0x1340, slot_cached)       # gadget's ret; clflush of the stack slot keeps it slow
    return core, probe(core.cache)

def other_context(stuff_on_switch):
    core = Core()
    core.stack = [MAIN, MAIN]           # the victim sleeps two calls deep
    for _ in range(16): core.rsb.push(PAYLOAD)      # the attacker ran last and filled the RSB
    if stuff_on_switch: core.stuff()    # the kernel refills the RSB at the context switch
    flush_probe(core.cache)
    core.cache.load(SECRET)
    core.ret(KTEXT)                     # the victim wakes up and returns
    return probe(core.cache)

core, fast = same_process()
for t, what in core.log:
    print(f'cycle {t:3}: {what}')
print('fast probe slots:', fast, '| stack slot cached:', same_process(True)[1] or 'no leak')
for s in (False, True):
    print('other context, stuffing on switch', s, '->', other_context(s) or 'no leak')
```

```text output-of="spectrersb"
cycle   0: ret predicted to payload by the RSB; the real target is main
cycle   1: transient load of the byte at 1100
cycle   6: transient load of probe[82 * 256]
cycle 201: real return address arrives: squash
fast probe slots: [82] | stack slot cached: no leak
other context, stuffing on switch False -> [82]
other context, stuffing on switch True -> no leak
```

At cycle 0 the return is predicted to the payload. The payload's load of the secret hits the cache and delivers 82, the letter R, at cycle $1 + 4 = 5$, and the probe load for slot 82 issues at cycle 6. The real address arrives at cycle $200 + 1 = 201$ and the core squashes the payload, but slot 82 stays cached, and the [receiver](/flush-reload#cycle) finds it. With the stack slot cached the window closes at cycle $4 + 1 = 5$, one cycle before the probe load would issue, so the flush of the stack slot is what makes the attack work. The last two lines show the cross-context case leaking, and refilling the RSB at the switch stopping it, a defence this chapter returns to [below](#stuffing).

No branch predictor was trained here, which is why the attack slipped past the 2018 defences. [Retpoline](/spectre-branch-target-injection-and-bhi#retpoline) changes indirect jumps, and the microcode controls [IBRS, STIBP and IBPB](/spectre-branch-target-injection-and-bhi#controls) restrict the indirect branch predictor; the authors found that none of them stops every SpectreRSB attack. In their evaluation the same-process attack and the SGX attack passed every defence of the time, RSB refilling included, while the attacks across threads and processes were stopped by refilling alone. At the time, Linux refilled the RSB on context switches only on Skylake-generation Intel cores, which fall back to the BTB on underflow, and on processors without [SMEP](/smepmp-machine-mode-lockdown#smep-smap) or [page-table isolation](/meltdown-and-fault-based-transients#kpti). The authors recommended refilling on every machine, and Linux did so from July 2018.

<Quiz id="q1" />

## ret2spec: overflowing a cyclic RSB {#ret2spec}

In the same year Maisuradze and Rossow studied the RSB from the other end, its overflow (ACM CCS 2018). A return that finds its RSB empty can be handled in three ways: the core can stop predicting, it can ask the BTB, or it can treat the RSB as a ring and keep popping stale slots. They cite measurements showing that most Intel processors use the ring and that AMD processors stop; Intel's own guidance names Skylake-generation cores as the ones that ask other predictors. A ring makes overflow a weapon. If function A calls itself many times and then calls B, and B calls itself 16 times, B's return address fills every slot. When the returns unwind past B, every return into A is predicted to the code after B's recursive call, which the attacker wrote.

They built two attacks on this. In the first, an attacker process fills the RSB with 16 calls whose return addresses point at gadgets in a victim's address space and yields the core; the victim, waiting in the `read` system call as a shell does, returns into the gadgets. This leaked keystrokes on a Haswell machine whose kernel did not stuff the RSB, and the authors note that the RSB refilling on context switches that kernels had [just adopted against Spectre v2](/spectre-branch-target-injection-and-bhi#retpoline) stops it. The second attack needs no switch: WebAssembly in a web page uses the A and B recursion to make the browser's compiled code speculatively read outside its memory bounds. They report the right byte about 80% of the time at about 55 bits per second, with a timer of raised precision. Stuffing on switches cannot reach this attack, and browsers answered same-process attacks of this kind with coarser timers and by putting sites in separate processes.

<Quiz id="q2" />

## Underflow: when a return asks the BTB {#underflow}

Intel calls the fallback behaviour RSB Alternate (RSBA): when the RSB is empty, a return may be predicted by other branch predictors, and Intel's guidance says that some Skylake-generation processors behave this way. On such a core a deep enough call chain turns a return into an indirect jump. That matters because retpoline, the cheapest [Spectre v2](/spectre-branch-target-injection-and-bhi#retpoline) defence of 2018, relied on returns being safe: it replaces each indirect jump with a return whose RSB entry points at a harmless loop, and Intel's own retpoline guidance assumes an RSB of at least 16 entries.

AMD's Zen 1 and Zen 2 cores do something else, which Retbleed uncovered and AMD calls branch type confusion. The BTB entry found at a return's address is used even when the RSB is full, if that entry was made by a jump. The core decides that an instruction is a branch, and of which type, from the BTB before it has decoded the instruction, so an entry planted by a jump makes the return look like a jump.

![Two panels. Top, Intel Skylake generation: the RSB is empty, so the return looks up the BTB at its own address, where a user jump that shares the low address bits planted a jump to payload. Bottom, AMD Zen 1 and Zen 2: the RSB still holds k2, k1 and k0, but the BTB entry at the return's address is of jump type, so it wins, the RSB is ignored and the return is predicted to payload.](figures/btb-return.svg)

*Figure 2. Two ways in which a return is predicted by the BTB: an empty RSB on Skylake-generation Intel cores, and a jump-type BTB entry on AMD Zen 1 and Zen 2.*

## Retbleed: returns behave like indirect jumps {#retbleed}

In 2022 Wikner and Razavi turned these behaviours into an attack on the Linux kernel, Retbleed (USENIX Security 2022; CVE-2022-29900 for AMD and CVE-2022-29901 for Intel). The attacker is an unprivileged process, and the kernel has every mitigation of early 2022, retpoline included, and no software bug. The attack rests on two findings.

The first finding is where returns are predicted like indirect jumps. On Intel Kaby Lake and Coffee Lake, a chain of more than 16 calls makes the following returns mispredict like indirect jumps, and each can be hijacked through the BTB if the attacker also reproduces the last 29 taken branches before the return. On AMD's first Zen cores (Zen 1, Zen 1+ and Zen 2) any return can be hijacked: a jump whose address collides with the return's in the BTB is enough, without underflow or matching history.

The second finding is how user code plants a kernel target. The BTB records a branch's target even when jumping there faults, so a user jump to a kernel address, placed where it collides with the victim return, leaves exactly the entry the attack needs; the page fault it causes can be caught.

To find usable returns the authors traced the kernel while running the system call tests of the Linux Test Project as an unprivileged user, 908 of its 1363 tests. They found 1069 vulnerable returns reached from 96 system calls. At some of them the attacker controls registers; at the return they used after `mmap`, all six system call arguments are still in registers. With a disclosure gadget found in kernel code they leaked kernel memory at 219 bytes per second with 98% accuracy on Coffee Lake, and at 3.9 kB per second with more than 99% accuracy on Zen 2, and located and leaked the root password hash from `/etc/shadow` in 28 minutes and 6 minutes respectively. Cores with [enhanced IBRS](/spectre-branch-target-injection-and-bhi#controls) (Coffee Lake Refresh and Alder Lake) and the Zen 3 core resisted their method.

This is also why [retpoline](/spectre-branch-target-injection-and-bhi#retpoline) failed. Retpoline rewrites only indirect jumps and calls, each into a return, on the assumption that returns are predicted only by the RSB. Retbleed hijacks the kernel's ordinary returns, which retpoline leaves as they are. On Skylake-generation cores those returns are predicted by the BTB once a deep chain empties the RSB, and on Zen 1 and Zen 2 any return can be, the retpoline thunk's own return included.

The next program runs the kernel side on the model: an Intel-like core with BTB fallback and a 20-deep chain, and an AMD-like core that stops on underflow but lets jump-type BTB entries win, with a 3-deep chain. A user jump that aliases the return of the outermost function `f0` has planted the payload's address. Each row prints how many returns the BTB predicted, what the receiver found and how often the RSB was stuffed.

```python title="underflow.py"
from specsim import Core, flush_probe, probe, KTEXT, PAYLOAD, DEPTH_INIT

def syscall(defence=None, depth=20, amd=False):
    core = Core(underflow='stop' if amd else 'btb', btb_first=amd)
    sites = [KTEXT + 0x10 * k for k in range(depth)]      # return address inside f_k
    rets = [KTEXT + 0x400 + 0x40 * k for k in range(depth)]
    if defence == 'untrain':
        rets = [KTEXT + 0x800] * depth                    # every return jumps to one thunk
    core.btb.train(rets[0] + 0x1000, 'ijmp', PAYLOAD)     # a user jump that aliases f0's return
    core.mode, core.ibrs = 'kernel', defence == 'ibrs'    # system call entry
    if defence in ('stuff', 'depth'):
        core.stuff()
    if defence == 'depth':
        core.depth = DEPTH_INIT
    if defence == 'untrain':
        core.btb.evict(rets[0])
    for s in sites:
        core.call(s)                                      # f0 calls f1, f1 calls f2, ...
    flush_probe(core.cache)
    core.cache.load(core.arg)
    srcs = [core.ret(r)[1] for r in reversed(rets)]
    return srcs.count('BTB'), probe(core.cache) or 'no leak', core.stuffs

for d in (None, 'stuff', 'depth', 'ibrs'):
    print(f'intel-like, 20 deep, {d!s:7} -> BTB returns, leak, stuffings:', syscall(d))
for d in (None, 'untrain'):
    print(f'amd-like,    3 deep, {d!s:7} -> BTB returns, leak, stuffings:', syscall(d, 3, True))
```

```text output-of="underflow"
intel-like, 20 deep, None    -> BTB returns, leak, stuffings: (1, [82], 0)
intel-like, 20 deep, stuff   -> BTB returns, leak, stuffings: (1, [82], 1)
intel-like, 20 deep, depth   -> BTB returns, leak, stuffings: (0, 'no leak', 2)
intel-like, 20 deep, ibrs    -> BTB returns, leak, stuffings: (0, 'no leak', 0)
amd-like,    3 deep, None    -> BTB returns, leak, stuffings: (1, [82], 0)
amd-like,    3 deep, untrain -> BTB returns, leak, stuffings: (0, 'no leak', 0)
```

On the Intel-like core the first 16 returns are predicted from the RSB and the last 4 find it empty. Three of them have no BTB entry and get no prediction; the return of `f0` gets the planted entry and leaks slot 82. The second row is the important one: stuffing the RSB at kernel entry does not help, because the kernel's own chain of 20 calls pushes the stuffed entries out again before the returns begin. On the AMD-like core the leak needs no depth at all, since the planted entry beats a full RSB. The remaining rows are the defences of the [last section](#stuffing).

<Quiz id="q3" />

## Phantom speculation: predictions before decode {#phantom}

The AMD result points at a general fact about front ends. To keep fetching at full speed, the branch predictor must choose the next fetch address while the current block of bytes is still being fetched, long before the decoder knows which of those bytes are instructions and which instructions are branches. The BTB therefore predicts three things from the fetch address alone: that a branch is there, its type and its target.

When that prediction is wrong in a way the decoder can see, for example when the BTB claims a jump at an address that holds an `xor`, the decoder notices a few cycles later and resteers the front end. Wikner, Trujillo and Razavi named the speculation in this short gap phantom speculation (IEEE/ACM MICRO 2023). They found that on all recent AMD and Intel processors the phantom target is fetched and decoded, and that on AMD Zen 1 and Zen 2 it also executes for a short window. A phantom jump is a jump predicted at an instruction that is no branch. AMD's name for the whole class is branch type confusion, and a return predicted as a jump is one case of it.

A phantom window is short, far too short to load a secret and transmit it in most cases, because the decoder catches the mistake early. Its danger lies in what the front end does during it: fetch, decode and, on some cores, predictor updates. Since the Retbleed fixes of 2022, Linux sets a Zen 2 configuration bit that it calls the "spectral chicken" and AMD names SuppressBPOnNonBr, which AMD describes as suppressing predictions for non-branch instructions. The Inception authors found that it stops phantom targets from executing but does not stop the BTB lookup.

![A timeline over cycles 0 to 4. Row xor at PJ: fetched at cycle 0, where the BTB predicts a jump to PC, and decoded at cycle 2, after which a red line marks the decoder's resteer. Row phantom at PC: fetched at cycle 1, decoded at cycle 2, and a dashed execute box at cycle 3 that happens only on AMD Zen 1 and Zen 2. Row Spectre: a long bar for a misprediction resolved at execute, later.](figures/phantom.svg)

*Figure 3. A phantom jump. The BTB predicts a branch at an instruction the decoder later finds to be no branch, so the wrong target gets a few cycles in the front end.*

## Inception: training inside the transient window {#inception}

Every defence so far shares one assumption: the attacker plants predictions before entering the kernel, so cleaning or restricting the predictors at entry is enough. RSB stuffing cleans the RSB, the untrained return thunk cleans the one return that matters on AMD (both are explained [below](#stuffing)), and [automatic IBRS](/spectre-branch-target-injection-and-bhi#controls) on Zen 4 stops kernel code from using predictions that user code made. In 2023 Trujillo, Wikner and Razavi broke this assumption with a technique they called training in transient execution (USENIX Security 2023; CVE-2023-20569, which Linux documents as speculative return stack overflow, SRSO).

The idea is that the victim's own wrong-path execution can write the predictor. A call that executes transiently pushes the RSB, and on AMD cores the squash does not fully undo it. The authors explain this with two pointers: the RSB keeps a committed top and a speculative one, and a squash copies the committed pointer back without restoring the slots that speculative pushes wrote. Those slots become the oldest entries of the circular stack, which the core reaches after consuming the entries above. They found no such effect on Intel cores.

Inception needs no transient call in the kernel's code, because phantom speculation supplies one. From user space the attacker trains two BTB entries with direct branches whose addresses collide with kernel addresses: one makes an ordinary kernel instruction at PJ look like a jump to PC, the other makes PC look like a call to PC itself. When the kernel fetches PJ, the front end follows the phantom jump to PC, where the phantom call pushes the address after PC and jumps to PC again, and again. The attacker places a disclosure gadget G right after PC, so each round writes G into another RSB slot, and the resteer restores the pointers but not the slots. The authors found that the push happens as soon as the call is predicted, before anything is decoded or executed. That is why the phantom call works on Zen 3 and Zen 4, where phantom targets do not execute, and on Zen 2 with SuppressBPOnNonBr set, which stops phantom execution but not the BTB lookup.

How many slots must be overwritten depends on the core. On the first Zen cores the RSB has 31 usable entries and recovery mechanisms that ignore corrupted entries until all have been overwritten; with a busy sibling thread each thread gets only 15, few enough for the recursion to cover. On Zen 3 one return could be hijacked after 17 uncorrupted entries had been consumed, and on Zen 4, whose RSB has 32 entries, the next 16 returns after 8 uncorrupted ones. On a Zen 2 server with every mitigation, Inception leaked kernel memory at 126 bytes per second with 89.9% accuracy and found the root password hash in all 10 attempts, in a median of 11 minutes and 38 seconds. On a Zen 4 desktop with automatic IBRS it leaked 39 bytes per second with 93.5% accuracy and found the hash in 6 of 10 attempts, in a median of 40 minutes.

The model has the same two pointers. The next program trains the two entries, enters the kernel with the RSB stuffed, goes 16 calls deep, and fetches PJ with a phantom window of 4 or 16 rounds. It then unwinds and reports the first return predicted to the gadget.

```python title="inception.py"
from specsim import Core, flush_probe, probe, KTEXT, PAYLOAD

PJ, PC = KTEXT + 0x200, PAYLOAD - 4        # a non-branch instruction; the phantom call site

def attack(window, defence=None):
    core = Core(underflow='stop', btb_first=True)
    core.btb.train(PJ + 0x1000, 'jmp', PC)  # T1: a user jump aliasing PJ, aimed at PC
    core.btb.train(PC + 0x1000, 'call', PC) # T2: a user call aliasing PC, aimed at PC itself
    core.mode = 'kernel'                    # system call entry, with the usual sanitising
    core.stuff()
    if defence == 'ibpb': core.btb.flush()
    if defence == 'ibpb-indirect': core.btb.flush(indirect_only=True)
    core.safe_ret = defence == 'safe-ret'
    for k in range(16):
        core.call(KTEXT + 0x10 * k)         # the kernel is 16 calls deep
    pushes = core.phantom(PJ, window)       # fetch reaches PJ; the decoder resteers later
    flush_probe(core.cache)
    core.cache.load(core.arg)
    guesses = [core.ret(KTEXT + 0x400 + 0x40 * k)[0] for k in range(16)]
    first = guesses.index(PAYLOAD) + 1 if PAYLOAD in guesses else None
    return pushes, first, probe(core.cache) or 'no leak'

for w, d in ((4, None), (16, None), (16, 'ibpb'), (16, 'ibpb-indirect'), (16, 'safe-ret')):
    print(f'window {w:2}, {d!s:13} -> phantom pushes, first hijacked return, leak:', attack(w, d))
```

```text output-of="inception"
window  4, None          -> phantom pushes, first hijacked return, leak: (4, 13, [82])
window 16, None          -> phantom pushes, first hijacked return, leak: (16, 1, [82])
window 16, ibpb          -> phantom pushes, first hijacked return, leak: (0, None, 'no leak')
window 16, ibpb-indirect -> phantom pushes, first hijacked return, leak: (16, 1, [82])
window 16, safe-ret      -> phantom pushes, first hijacked return, leak: (16, None, 'no leak')
```

With 4 rounds the phantom calls overwrite the 4 slots above the committed top, the 4 oldest entries of the full stack. The kernel's first $16 - 4 = 12$ returns consume its own entries, and return 13 is the first predicted to G, the model's version of the Zen 3 and Zen 4 observations, where some uncorrupted entries are consumed before the poisoned ones. With 16 rounds every slot holds G and the first return is hijacked. That is the situation the first Zen cores required, because their recovery mechanism ignores corrupted entries until all have been overwritten, a mechanism the model lacks. The stuffing at entry made no difference, because the poison arrived after it.

![Three snapshots of a 16-slot RSB, newest entry at the top. After entry: all slots hold the trap that stuffing wrote. After 16 calls: the slots hold the kernel's return addresses k15 down to k0. After the phantom window: the top 12 slots still hold k15 down to k4 and the 4 oldest hold the gadget G. A bracket says returns 1 to 12 pop k15 to k4, and a red bracket says returns 13 to 16 pop G.](figures/inception.svg)

*Figure 4. Inception in the model. The recursive phantom call writes G into the slots above the committed top; after the resteer they are the oldest entries, which the kernel's later returns reach.*

<Quiz id="q4" />

## RSB stuffing and the other return defences {#stuffing}

**RSB stuffing**, also called RSB filling or refilling, overwrites every RSB entry with the address of a harmless trap. The sequence is a run of calls, each of which jumps over a trap instruction to the next call, so that each return address it pushes points at a trap. Afterwards the stack pointer is moved back to discard the return addresses the calls wrote to memory. A return that later consumes one of these entries speculates into the trap and does nothing until the real address arrives. Intel's retpoline guidance shows the sequence with 16 calls. Linux writes 32 entries, enough for the 32-entry stacks of recent AMD cores, as 16 rounds of a loop with two calls each, and it stuffs on context switches and on every exit from a virtual machine.

![Left, the stuffing loop: a call that jumps over an int3 trap, a second call that jumps over another int3 trap, an add of 16 to the stack pointer, a decrement, a conditional jump back to the start and an lfence; it runs 16 times. Right, the RSB afterwards: every slot holds the address of an int3 trap. Bottom, three later returns, each predicted to a trap, where it spins until its real address arrives.](figures/stuffing.svg)

*Figure 5. RSB stuffing. Each call pushes the address of a trap; after the loop every RSB entry points at one, and the calls' return addresses in memory are discarded.*

Stuffing removes entries left by another context, which stops the cross-context SpectreRSB and cross-process ret2spec attacks, and leaves no empty RSB at the switch. The model runs show what it cannot do: stop software in the same context from desynchronising the stacks, stop a deep chain after the switch from emptying the RSB again (the Intel-like row with stuffing still leaked), or undo entries written transiently after it ran (Inception).

**Call depth tracking** is Linux's answer to the deep-chain problem on Skylake-generation cores: stuff again whenever the RSB is about to run dry. The kernel keeps a 64-bit counter per CPU and changes it on every call and return with shifts. At call depth zero only the top bit is set. A call shifts the counter right by 5 bits arithmetically, which copies the top bit into the vacated bits, and a return shifts it left by 5. After $n$ calls the top $1 + 5n$ bits are set, and $n$ returns shift them back to the single top bit. One more return shifts the counter to zero, and the return thunk stuffs the RSB with 16 entries and sets every bit as a credit. Because the counter has 64 bits, it saturates after
$$
\left\lceil \frac{64 - 1}{5} \right\rceil = 13
$$
calls; the comment in the Linux source states the guarantee as 12 nested calls. From a full counter,
$$
\left\lceil \frac{64}{5} \right\rceil = 13
$$
returns reach zero, so the refill comes at the 13th return after a deep point, while 4 entries of a 16-entry RSB are still left. In the model's 20-deep chain this happens before return 13, and returns 13 to 20 are predicted into traps, which costs 8 harmless mispredictions instead of an underflow. The counter costs a shift on every call and return, and the kernel's own comment admits that the CPU can speculate around it; it is meant to make exploitation extremely difficult.

**Restricting the BTB in the kernel** is the other Intel answer. [IBRS](/spectre-branch-target-injection-and-bhi#controls) stops the kernel from using predictions made in user mode; on Skylake-generation cores it costs a model-specific register write at each entry, and Retbleed measured 20.25% UnixBench overhead for it on Coffee Lake. Newer Intel cores have enhanced IBRS and the [RRSBA_DIS_S control](/spectre-branch-target-injection-and-bhi#post-barrier), which disables the alternate predictors on underflow in supervisor mode.

**The untrained return thunk** (jmp2ret) is AMD's answer to Retbleed. The compiler replaces every `ret` in the kernel with a jump to a single return instruction, so only one BTB entry matters, and an untraining sequence cleans it at every kernel entry. The sequence starts one byte before the thunk's `ret` with the byte 0xf6, so the CPU decodes `test $0xcc, %bl`, in which the `ret`'s byte 0xc3 is an operand. Executing it evicts any BTB prediction attached to the `ret`, whose address is then no instruction boundary; the sequence then jumps to the `ret` and executes it, recording a correct prediction of return type. Cores without [STIBP](/spectre-branch-target-injection-and-bhi#controls) must turn multithreading off, or the sibling thread could plant the entry again. Retbleed measured 13.56% UnixBench overhead on Zen 2, and on Zen 1+ 6.13% with multithreading and 38.69% without. The model's last Retbleed row evicts the entry and leaks nothing.

**Against Inception**, cleaning at entry is not enough, because the poison is written after entry. A full predictor flush (IBPB) on every entry works on the first Zen cores, at a UnixBench overhead between 93.1% and 239.2%. Later [post-barrier work](/spectre-branch-target-injection-and-bhi#post-barrier) found that IBPB on these cores does not clear return predictions, and the fix refills the whole RSB after the barrier. On Zen 3 and Zen 4 IBPB no longer flushes predictions made by direct branches, so phantom entries trained with direct branches survive it, as the model's row with an indirect-only flush shows. AMD's fix combines a microcode update that extends IBPB with a software sequence, Safe RET, which Linux enables by default. Every return goes through a thunk that calls a tiny function `safe_ret`, which drops its own return address from the stack and returns. That return is predicted from the entry the thunk pushed a moment earlier, which points at a trap, so every kernel return speculates harmlessly and poisoned entries further down are never consumed. The thunk's BTB entry is cleaned at entry as with jmp2ret, on Zen 3 and Zen 4 by running code at an address that collides with it. The model's Safe RET row leaks nothing. Linux documents the cost only as workload-dependent; the price is a mispredicted return on every return.

| Defence | Stops | Does not stop | Cost (as reported) |
|---|---|---|---|
| RSB stuffing on switches | cross-context and cross-process RSB attacks | same-context pollution, deep chains after the switch, Inception | 32 calls per switch in Linux |
| Call depth tracking | underflow in deep kernel chains on Skylake-generation cores | speculation around the counter | a shift per call and return, refills |
| IBRS at kernel entry | Retbleed on Intel cores without enhanced IBRS | training inside the kernel, such as BHI | 20.25% UnixBench on Coffee Lake |
| Untrained return thunk | Retbleed on AMD Zen 1 to Zen 2 | Inception | 6.13% to 38.69% UnixBench |
| IBPB on kernel entry | Inception on Zen 1 to Zen 2 | Inception on Zen 3 and Zen 4 | 93.1% to 239.2% UnixBench |
| Safe RET | Inception, user to kernel and guest to host | user to user (needs the extended IBPB) | a misprediction on every return |

RISC-V cores face the same questions. RISC-V has no call and return instructions; its specification marks a `jal` or `jalr` that writes `ra` (`x1`) or `x5` as a push and a `jalr` through one of them as a pop, which [a core's return-address stack](/transient-execution-on-riscv-cores#findings) follows. Such a stack can be desynchronised in the same four ways, and no instruction clears it, so a RISC-V kernel would stuff it with calls. Because `jal` writes the return address into a register, the loop must save `ra` first and needs no stack adjustment afterwards.

> [!REALRUN] On a real machine
> The routine below fills a return-address stack with 16 trap entries, assembled for 64-bit RISC-V Linux and run under QEMU's user-mode emulator, which has no predictor, so only the architectural behaviour shows: the program returns to its caller as if nothing happened.
>
> ```asm title="stuff.S"
>         .data
> msg:    .ascii "return stack filled with 16 trap entries\n"
>         .set len, . - msg
>         .text
>         .globl _start
> _start: jal     ra, stuff_ras       # a call: pushes the address after it
>         li      a0, 1               # write(1, msg, len)
>         la      a1, msg
>         li      a2, len
>         li      a7, 64
>         ecall
>         li      a0, 0               # exit(0)
>         li      a7, 93
>         ecall
>
> stuff_ras:
>         mv      t1, ra              # jal overwrites ra: keep the real return address
>         li      t0, 16
> 1:      jal     ra, 2f              # push the address of the trap below
> 3:      j       3b                  # trap: a return predicted here spins harmlessly
> 2:      addi    t0, t0, -1
>         bnez    t0, 1b
>         mv      ra, t1
>         ret                         # pops a trap entry: mispredicted, harmless
> ```
>
> ```text output-of="stuff"
> return stack filled with 16 trap entries
> ```
>
> On a core with a return-address stack, the final `ret` itself is predicted to the last trap and mispredicts once, which is the same price Safe RET pays on every return.

<Quiz id="q5" />

<Quiz id="q6" />

## Why returns are attack surface {#interview}

An interviewer who has heard you explain Spectre v2 may ask: retpoline turns indirect jumps into returns, so why are returns themselves attack surface, and what would you deploy on a kernel today?

> [!SOLUTION] Show solution
>
> 1. A return is an indirect jump whose target lives in memory, so the core must predict it. The RSB predicts it from earlier calls, and the RSB is a separate structure that software cannot see or check.
> 2. The RSB and the real stack disagree whenever software unwinds without returning, a chain overflows the RSB, a squashed call leaves an entry, or another context left entries behind. Each gives a transient window at an address someone else chose (SpectreRSB, ret2spec).
> 3. On some cores the return is predicted by the BTB instead: Skylake-generation Intel cores when the RSB is empty, AMD Zen 1 and Zen 2 whenever a jump-type entry sits at the return's address. Then a return is as exposed as an indirect jump, and retpoline, which depends on returns being safe, leaves every return exposed (Retbleed).
> 4. Predictions are made before decode, so even a non-branch instruction can be predicted as a jump or a call, and a phantom call can fill the RSB from inside the kernel after every entry-time cleaning (Phantom, Inception).
> 5. The deployment follows the core: RSB stuffing on context switches and VM exits everywhere; on Intel parts with enhanced IBRS, eIBRS with its underflow control; on Skylake-generation parts, IBRS or call depth tracking; on AMD Zen 1 and Zen 2, the untrained return thunk with STIBP or multithreading off; on Zen 1 to Zen 4, Safe RET with the microcode update against Inception. Each is measured with the published leak tests and with benchmark overheads such as UnixBench.

In return speculation the core runs ahead of one slow load, the load of the return address. The [next chapter](/speculative-store-bypass) takes the case where a load runs ahead of an older store whose address is not yet known.

<Quiz id="q7" />
