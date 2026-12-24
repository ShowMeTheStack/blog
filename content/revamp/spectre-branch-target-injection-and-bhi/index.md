---
title: "Spectre v2 and Branch History Injection: Poisoned Indirect Predictors and Their Mitigations"
slug: "spectre-branch-target-injection-and-bhi"
date: "2026-12-24"
updated: "2026-12-24"
description: "Spectre v2 trains the indirect branch predictor so that another program's indirect call speculatively runs code the attacker picked. This chapter works the attack through on a simulated core, then explains retpolines, IBRS, STIBP and IBPB, how Branch History Injection got past enhanced IBRS, and what each fix costs."
tags: [hardware-security, spectre, transient-execution, branch-target-injection, retpoline, ibrs, ibpb, branch-history-injection]
series: "hardware-security"
series_order: 89
teaches: [hws-spectre-v2, hws-retpoline, hws-ibrs-stibp-ibpb, hws-branch-history-injection]
mentions: [hws-btb-indexing-and-tags, hws-indirect-predictor-and-bhb]
prerequisites: [spectre-v1-mitigations, branch-predictors-for-attackers]
merged_from: []
---

[Spectre v1](/spectre-bounds-check-bypass) needs a bounds check in the victim, and the attacker can only make the processor run the code that follows it. Spectre v2, also called **branch target injection**, removes that limit. The attacker trains the predictor that guesses where an indirect branch goes, so that the victim's own indirect call speculatively jumps to a short piece of code the attacker chose, anywhere in the victim's executable memory. The predictor is shared by everything that runs on the core, so the training can happen in another process, in a virtual machine, or in user code before a system call.

This chapter runs the attack on a small simulated core, then takes the defences in the order they appeared: the retpoline, a compiler construction that hides indirect branches from the predictor; the hardware controls IBRS, STIBP and IBPB; and the fixes for Branch History Injection, the 2022 attack that found the newer hardware isolation incomplete. It ends with barriers that do not clear everything.

**Prerequisites:** [the BTB's index bits and partial tags](/branch-predictors-for-attackers#btb), [the branch history buffer](/branch-predictors-for-attackers#indirect), and [Spectre v1 with its software defences](/spectre-v1-mitigations).

## Branch target injection in four steps {#bti}

Indirect branches are everywhere in compiled code: calls through function pointers, virtual method calls, `switch` statements compiled to jump tables, and a kernel's system-call dispatch, which picks a handler from a table indexed by the call number. The target of such a branch is a value in a register or in memory. When it is slow to arrive, the core asks the [branch target buffer](/branch-predictors-for-attackers#btb) (BTB) and the history-based indirect predictor where this branch went before and starts fetching there.

Kocher and colleagues described the attack as variant 2 of their [Spectre paper](/spectre-bounds-check-bypass), released in January 2018; the [classification tree](/transient-execution-attacks-model#taxonomy) calls it Spectre-BTB. The **threat model**: the attacker can run code on the same physical core as the victim, as another process, as a guest of the same hypervisor, or as a user program calling the kernel. It knows the victim's code layout, cannot write the victim's memory, and wants to read it. The victim has three properties the attacker needs:

- an indirect branch whose target is loaded from memory, so that the attacker can make the load slow by evicting it from the cache;
- registers that still hold values the attacker supplied when the branch executes, which is common because callers pass arguments in registers that the callee ignores or saves;
- a **gadget** somewhere in its executable memory. Kocher et al. used a two-instruction pattern: add the memory at the address in register $r_1$ to register $r_2$, then load from the address in $r_2$. With $r_1$ the attacker chooses what to read, and with $r_2$ where in a probe array the value lands.

The attack has four steps.

1. **Train.** In its own process the attacker executes an indirect jump at an address that agrees with the victim's branch on every bit the predictor uses, with the gadget's address as its target. Nothing needs to be mapped at that target in the attacker's process: the paper observed that predictors also learn from jumps to illegal destinations, and a signal handler catches the fault.
2. **Slow the real target.** The attacker evicts the line that holds the victim's function pointer.
3. **Let the victim run: [trigger, access, transmit](/transient-execution-attacks-model#five-steps).** The victim reaches its indirect call. The predictor returns the gadget's address, and the core speculatively executes the gadget with the attacker's register values, which reads the secret and caches one line of the probe array.
4. **Receive.** The pointer arrives, the core squashes the wrong path and continues at the real target. The cached line stays, and the attacker finds it with [Flush+Reload](/flush-reload#cycle).

![Top left, the attacker's process with an indirect jump at 0x1C0345C whose target is 0x4C0100; top right, the victim's process with call *fp at 0x40345C, where fp holds 0x401000 but is slow to load. Both point into one BTB entry in the middle, set 0xD17 with tag 0x00 and target 0x4C0100: arrow 1 from the attacker writes it, arrow 2 from the victim's lookup reads it. Below, arrow 3 leads to the gadget at 0x4C0100 in the victim's memory, which reads the byte at r1 and loads r2 plus the byte times 256, leaving one probe line cached.](figures/btb-poison.svg)

*Figure 1. Branch target injection in the toy model. The BTB ignores address bits 22 and up, so the attacker's jump and the victim's call share an entry.*

Two differences from Spectre v1 matter. The victim needs no bounds check, only an indirect branch and some attacker-controlled registers. And the attacker picks the transiently executed code from all of the victim's executable memory, including shared libraries, much as [return-oriented programming](/code-reuse-attacks-and-their-defences) chooses gadgets, except that the gadget only has to leave a cache footprint before the squash.

Kocher et al. measured how well the training works. A test victim repeated a fixed pattern of 32 indirect jumps, and an attacker process on the same core ran 31 jumps to the same destinations followed by a jump to the victim's gadget address. On a Haswell i7-4650U the final jump was poisoned 99.7% of the time, with the victim running 2.7 million iterations per second; on a Kaby Lake i7-7660U, 98.6% at 3.1 million. The attacker imitated the victim's recent branches because Haswell's indirect predictor uses the low 20 bits of about the last 29 branch destinations, while an AMD Ryzen used the low 12 bits of about the last 9. As a proof of concept on Windows, they attacked a program that computed SHA-1 hashes: its call to `Sleep(0)` ran with two registers holding data from the attacker's input file, and a misaligned byte sequence inside the system library `ntdll.dll` served as the gadget.

Independently, Jann Horn of Google Project Zero turned variant 2 against a hypervisor. Code running as root inside a KVM guest read host kernel memory at about 1500 bytes per second on a Haswell Xeon E5-1650 v3, after a setup phase of 10 to 30 minutes on a host with 64 GiB of memory.

<Quiz id="q1" />

## The attack on a simulated core {#simulated}

The model is a toy core with one BTB shared by every program on it. A cache hit costs 4 cycles and a miss 200. The BTB has 4096 entries of one target each, indexed by PC bits 13 to 2 and tagged by bits 21 to 14, like the toy BTB of [the predictor chapter](/branch-predictors-for-attackers#btb). The prediction is made at cycle 0, and the first instruction at the predicted target issues at cycle 3: one cycle for the call itself and two to redirect fetch. A squash restores registers but keeps the cache. Here is the victim's indirect call:

```python id="specsim-call"
    def call(self, pc, real, gadget_at, r1, r2, mode=USER, thread=0, retpoline=False, history=False):
        """call *fp at pc: predict, run the guess until fp arrives, squash, retire; returns the guess"""
        lat = self.cache.load(FP_ADDR)                   # fp arrives at cycle lat
        resolve = lat + 1
        if retpoline:
            guess = CAPTURE                              # the ret is predicted by the call the thunk itself made
        elif history:
            guess = self.hist.predict(pc, mode)
        else:
            guess = self.btb.predict(pc, mode, thread)
        self.log = [(0, 'predict %s; fp takes %d cycles' % (guess, lat))]
        if guess == gadget_at:
            self.gadget(r1, r2, 1 + REDIRECT, resolve)
        if guess != real:
            self.log.append((resolve, 'fp arrives: squash'))
        if not retpoline:                                # the retired call trains its own entry
            if history:
                self.hist.update(pc, real, mode)
            else:
                self.btb.update(pc, real, mode, thread)
        return guess
```

The victim's call sits at 0x40345C and its function pointer holds 0x401000, a harmless function. The gadget is at 0x4C0100 in the victim's memory. The attacker's jump at 0x1C0345C differs from the victim's call only in bits 22 and up, which the BTB ignores, so both select the entry in set 0xD17 with tag 0x00, the one drawn in Figure 1.

**One round, cycle by cycle.** With the pointer evicted, it arrives at cycle 200 and the call resolves at cycle 201. The prediction says 0x4C0100, so the gadget starts at cycle 3 and reads the secret byte, which is cached and arrives at cycle 7. The second load issues at cycle 8 and caches one probe slot, long before the squash at cycle 201. If the pointer is cached instead, the call resolves at cycle 5: the gadget's first load still issues, but the second would issue at cycle 8, after the squash, and nothing reaches the probe array. The attack needs the slow target load just as [Spectre v1 needs a slow bound](/spectre-bounds-check-bypass#window).

![A time axis from cycle 0 to cycle 201. Top row, fp evicted: the prediction at cycle 0, the gadget's first load at cycle 3, the secret byte back at cycle 7, the probe load at cycle 8, then a long wait until fp arrives at cycle 200 and the squash at cycle 201. Bottom row, fp cached: the call resolves and squashes at cycle 5, after the first load at cycle 3 and before the probe load would issue at cycle 8, which is crossed out.](figures/window.svg)

*Figure 2. The transient window in the model. The gadget needs 8 cycles to issue its probe load, so it leaks only when the pointer misses.*

The program reads the 9-byte secret "Squeamish" one byte per round. Each round the attacker trains, flushes the probe array and the pointer, lets the victim call, and probes. It then replays the attack under each defence.

```python title="inject.py"
from specsim import Core, flush_probe, probe, FP_ADDR, SECRET, PROBE, USER, KERNEL

VICTIM_PC, SAFE_FN, GADGET = 0x40345C, 0x401000, 0x4C0100     # victim's call *fp, its target, a gadget
ATTACKER_PC = 0x1C0345C                                      # attacker's jump: same bits 21..2 as VICTIM_PC

def attack(label, ibpb=False, mode=USER, thread=0, cached=False, retpoline=False, **hw):
    core, text = Core(**hw), ''
    for i in range(9):
        core.btb.update(ATTACKER_PC, GADGET, USER, thread)    # attacker jumps to the gadget's address
        if ibpb: core.btb.clear()                             # the OS switches to the victim
        flush_probe(core.cache)
        core.cache.load(FP_ADDR) if cached else core.cache.flush(FP_ADDR)   # attacker makes fp slow
        guess = core.call(VICTIM_PC, SAFE_FN, GADGET, SECRET + i, PROBE, mode, 0, retpoline)
        fast = probe(core.cache)
        text += chr(fast[0]) if len(fast) == 1 else '.'
    print(f'{label:24} {guess if guess is None or isinstance(guess, str) else hex(guess)!s:13} {text}')

attack('no defence')
attack('fp cached', cached=True)
attack('IBPB at the switch', ibpb=True)
attack('kernel victim', mode=KERNEL)
attack('kernel victim, eIBRS', mode=KERNEL, eibrs=True)
attack('sibling thread', thread=1)
attack('sibling thread, STIBP', thread=1, stibp=True)
attack('retpoline in the victim', retpoline=True)
```

```text output-of="inject"
no defence               0x4c0100      Squeamish
fp cached                0x4c0100      .........
IBPB at the switch       None          .........
kernel victim            0x4c0100      Squeamish
kernel victim, eIBRS     None          .........
sibling thread           0x4c0100      Squeamish
sibling thread, STIBP    None          .........
retpoline in the victim  capture loop  .........
```

The middle column is the victim's prediction in the last round, and the right column is the text the receiver read, a dot marking a round with no clear signal. Without a defence all nine bytes arrive. The victim's retired call writes its real target back into the entry every round, so the attacker trains again before each call. The later rows are the defences of the next three sections; each removes either the prediction or the window.

<details><summary>Full program</summary>

```python id="specsim-full"
"""A toy core for the Spectre v2 chapter: indirect-branch predictors that every program on the core shares. It is a
simulation and models no real processor.

The victim executes one indirect call, call *fp, while two registers, r1 and r2, still hold values its caller
passed in. The pointer fp lives in memory. When its line is not cached the call waits MISS cycles for the real
target, and the core runs the predicted target in the meantime. A squash restores the registers and keeps the cache.
The gadget is Kocher et al.'s two-instruction pattern: read the byte at r1, then load from r2 + byte * STRIDE.
"""
import random

HIT, MISS = 4, 200          # load latency in cycles: line cached, line fetched from DRAM
LINE = 64                   # bytes per cache line
STRIDE = 256                # bytes between the probe slots
REDIRECT = 2                # cycles to redirect fetch to a predicted target; the first instruction there issues at cycle 1 + REDIRECT
THRESHOLD = 100             # the receiver calls a reload of at most 100 cycles a hit
USER, KERNEL = 0, 1         # privilege modes
FP_ADDR, SECRET, ZERO_PAGE, PROBE = 0x2000, 0x3000, 0x4000, 0x10000
MEM_BYTES = PROBE + 256 * STRIDE
CAPTURE = 'capture loop'    # where a retpoline sends speculation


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


class BTB:
    """One target per entry. Index = PC bits 13..2, tag = PC bits 21..14; higher bits are ignored. With eibrs the
    privilege mode is part of the tag, with stibp the hardware thread is. clear() is what IBPB does here."""
    def __init__(self, eibrs=False, stibp=False):
        self.eibrs, self.stibp, self.entries = eibrs, stibp, {}

    def key(self, pc, mode, thread):
        return ((pc >> 2) & 0xFFF, (pc >> 14) & 0xFF,
                mode if self.eibrs else None, thread if self.stibp else None)

    def update(self, pc, target, mode=USER, thread=0):
        k = self.key(pc, mode, thread)
        self.entries[k[0]] = (k, target)

    def predict(self, pc, mode=USER, thread=0):
        k = self.key(pc, mode, thread)
        e = self.entries.get(k[0])
        return e[1] if e and e[0] == k else None

    def clear(self):
        self.entries = {}


class HistoryPredictor:
    """16 entries selected by the branch address and an 8-bit branch history (BHB), tagged by the privilege mode as
    enhanced IBRS does. Every taken branch shifts the BHB left by 2 and XORs in bits 3..2 of its address, so the
    last 4 taken branches decide it. The BHB itself is one register for all modes."""
    def __init__(self):
        self.entries, self.bhb = {}, 0

    def taken(self, src):
        self.bhb = ((self.bhb << 2) ^ ((src >> 2) & 3)) & 0xFF

    def slot(self, pc, bhb=None):
        h = self.bhb if bhb is None else bhb
        return ((pc >> 2) ^ h) & 0xF, ((pc >> 6) ^ (h >> 4)) & 0xF

    def update(self, pc, target, mode):
        i, t = self.slot(pc)
        self.entries[i] = (t, mode, target)

    def predict(self, pc, mode):
        i, t = self.slot(pc)
        e = self.entries.get(i)
        return e[2] if e and e[0] == t and e[1] == mode else None


class Core:
    def __init__(self, secret=b'Squeamish', eibrs=False, stibp=False):
        self.mem = bytearray(MEM_BYTES)
        self.mem[SECRET:SECRET + len(secret)] = secret
        self.cache, self.btb, self.hist = Cache(), BTB(eibrs, stibp), HistoryPredictor()
        self.cache.load(SECRET)                          # the victim uses its secret, so the line is cached
        self.cache.load(ZERO_PAGE)
        self.log = []

    def gadget(self, r1, r2, start, resolve):
        """read the byte at r1, then load from r2 + byte * STRIDE, both only if they issue before the squash"""
        if start < resolve:
            v, t2 = self.mem[r1], start + self.cache.load(r1) + 1
            self.log.append((start, 'gadget reads byte at r1'))
            if t2 < resolve:
                self.cache.load(r2 + v * STRIDE)
                self.log.append((t2, 'gadget loads slot %d' % v))

    def call(self, pc, real, gadget_at, r1, r2, mode=USER, thread=0, retpoline=False, history=False):
        """call *fp at pc: predict, run the guess until fp arrives, squash, retire; returns the guess"""
        lat = self.cache.load(FP_ADDR)                   # fp arrives at cycle lat
        resolve = lat + 1
        if retpoline:
            guess = CAPTURE                              # the ret is predicted by the call the thunk itself made
        elif history:
            guess = self.hist.predict(pc, mode)
        else:
            guess = self.btb.predict(pc, mode, thread)
        self.log = [(0, 'predict %s; fp takes %d cycles' % (guess, lat))]
        if guess == gadget_at:
            self.gadget(r1, r2, 1 + REDIRECT, resolve)
        if guess != real:
            self.log.append((resolve, 'fp arrives: squash'))
        if not retpoline:                                # the retired call trains its own entry
            if history:
                self.hist.update(pc, real, mode)
            else:
                self.btb.update(pc, real, mode, thread)
        return guess


def flush_probe(cache):
    for s in range(256):
        cache.flush(PROBE + s * STRIDE)


def probe(cache):
    """The reload step of Flush+Reload: time every slot in a mixed order; return the fast ones."""
    fast = []
    for i in range(256):
        s = (i * 167 + 13) & 255                         # an odd multiplier visits every slot once
        if cache.load(PROBE + s * STRIDE) <= THRESHOLD:
            fast.append(s)
    return sorted(fast)


def make_rng(seed):
    return random.Random(seed)
```

</details>

## Retpoline: send speculation into a loop {#retpoline}

In January 2018 the processors in use had no control that stopped indirect branch poisoning, and microcode updates could add controls only at a high cost. Paul Turner of Google published a software answer, the **retpoline** ("return trampoline"). The idea is to take every indirect branch away from the indirect predictor and hand it to the [return stack buffer](/branch-predictors-for-attackers#rsb) (RSB), and to fill the RSB entry with a harmless address in the program's own code before the return executes.

An indirect jump `jmp *%r11` becomes this sequence:

1. `call set_up_target` pushes the address of the next instruction, the label `capture_spec`, onto the stack and onto the RSB, and jumps to `set_up_target`.
2. `set_up_target: mov %r11, (%rsp)` overwrites the return address on the stack with the real target. The RSB still holds `capture_spec`.
3. `ret` is predicted from the RSB, so the core speculatively continues at `capture_spec`, which is `pause; jmp capture_spec`, an endless loop that does nothing.
4. When the `ret` reads its real return address from the stack, the prediction turns out wrong, the loop is squashed, and execution continues at the target in `%r11`.

![The retpoline as two columns. Left, the instructions in order: call set_up_target; capture_spec: pause, lfence, jmp capture_spec; set_up_target: mov %r11, (%rsp); ret. Right, the stack and the RSB after the call: both hold the address of capture_spec. After the mov, the stack slot holds the real target and the RSB still holds capture_spec. A dashed arrow from ret back to capture_spec is labelled speculative, predicted by the RSB; a solid arrow from ret to the real target is labelled architectural, read from the stack.](figures/retpoline.svg)

*Figure 3. A retpoline. The return is predicted from an RSB entry the sequence wrote itself, so speculation spins in the capture loop until the real target is known.*

The indirect predictor never supplies a target, and the RSB entry that does was written by the sequence's own `call`, so no attacker can steer the speculation. The `pause` is not needed for correctness; it keeps the loop from wasting execution resources. Compilers add an `lfence` to the loop so that nothing in it runs ahead. An indirect call is converted with one more level: an outer `call` pushes the return address the callee will use, and the inner part is the jump sequence above. GCC emits retpolines with `-mindirect-branch=thunk` and Clang with `-mretpoline`, and Linux uses them on processors that need them. In the model's last row the call is predicted to the capture loop and nothing leaks.

**What it costs.** A retpoline is a branch that is never predicted: every indirect call pays a full misprediction. Turner measured the sequences to be within a few cycles of a native indirect branch with prediction disabled, and suggested comparing the target against its most likely value first on hot paths, so that a direct branch is taken in the common case.

**Problem.** A program runs on a 3 GHz core and executes 20 million indirect branches per second. Without retpolines the predictor gets 95% of them right, and a misprediction costs 20 cycles. With retpolines every indirect branch costs one misprediction. What fraction of the core's cycles do the retpolines add?

> [!SOLUTION] Show solution
>
> 1. Misprediction cycles per second without retpolines, with 5% of the branches mispredicted:
>
>    $$
>    20 \times 10^{6} \times 0.05 \times 20 = 2 \times 10^{7}.
>    $$
>
> 2. With retpolines every branch pays the penalty:
>
>    $$
>    20 \times 10^{6} \times 20 = 4 \times 10^{8}.
>    $$
>
> 3. The difference as a fraction of $3 \times 10^{9}$ cycles per second:
>
>    $$
>    \frac{4 \times 10^{8} - 2 \times 10^{7}}{3 \times 10^{9}} \approx 12.7\%.
>    $$
>
> Programs dominated by virtual calls or interpreter dispatch pay this kind of price; a kernel that executes few indirect branches per system call pays much less.

**Where it stops working.** The construction assumes that a `ret` is always predicted from the RSB. When the RSB is empty, after deep call chains or a context switch, some processors [fall back to predicting returns from the BTB](/spectre-returns-rsb-retbleed-inception#underflow), which the attacker can train. The Linux documentation says that on Intel Skylake-era systems retpolines cover most, but not all, cases; refilling the RSB on context switches closes part of the gap, and [the next chapter](/spectre-returns-rsb-retbleed-inception#retbleed) shows what returns predicted from the BTB made possible. Retpolines do not help on Arm. AMD first recommended a cheaper variant, an `lfence` before the indirect jump so that the target load completes first; in 2022 it found that sequence racy from the Zen microarchitecture onward, and switched to the generic retpoline.

> [!REALRUN] On a real machine
> GCC 15 compiles one dispatch function for x86-64 at `-O2`, without and with `-mindirect-branch=thunk`:
>
> ```c title="dispatch.c"
> typedef int (*handler_t)(int);
> extern handler_t table[4];
>
> int dispatch(int nr, int arg) {
>     return table[nr & 3](arg);
> }
> ```
>
> ```text output-of="retpoline"
> dispatch, plain:
>     andl    $3, %edi
>     leaq    table(%rip), %rax
>     movq    (%rax,%rdi,8), %rax
>     movl    %esi, %edi
>     jmp     *%rax
> dispatch, -mindirect-branch=thunk:
>     andl    $3, %edi
>     leaq    table(%rip), %rax
>     movq    (%rax,%rdi,8), %rax
>     movl    %esi, %edi
>     jmp     __x86_indirect_thunk_rax
> __x86_indirect_thunk_rax:
>     call    .LIND1
> .LIND0:
>     pause
>     lfence
>     jmp     .LIND0
> .LIND1:
>     mov     %rax, (%rsp)
>     ret
> ```
>
> The indirect jump becomes a direct jump to a thunk, one per register, which is the retpoline of Figure 3 with `lfence` in the loop.

<Quiz id="q2" />

## Hardware controls: IBRS, STIBP and IBPB {#controls}

Intel and AMD added three controls by microcode update in 2018, listed in [the predictor chapter](/branch-predictors-for-attackers#sharing). On x86 they are bits of two model-specific registers: IBRS is bit 0 and STIBP bit 1 of `IA32_SPEC_CTRL` (register 0x48), and writing bit 0 of `IA32_PRED_CMD` (register 0x49) issues an IBPB. Each closes one path by which predictions cross between domains.

**IBPB, the indirect branch prediction barrier**, is a command. After it, indirect branches executed before the barrier cannot influence the predictions of those executed after it. An operating system issues it when it switches between processes or virtual machines that must not influence each other, which is the model's third row: the training is gone and the call waits unpredicted for the pointer. The cost is the flush itself and the relearning afterwards. Li, Yavarzadeh and Tullsen measured what IBPB clears (USENIX Security 2024): on Intel's Skylake it flushes the whole BTB and the indirect predictor, on the newer Raptor Cove the BTB entries of indirect branches and the indirect predictor. They cite overheads of up to 50% when it is used often. Linux therefore issues IBPB by default only when it switches between address spaces and the task being switched to or from has asked for protection through `prctl`. A boot option extends this to every seccomp task.

**IBRS, indirect branch restricted speculation**, keeps software in a less privileged predictor mode from controlling the indirect predictions of a more privileged one. x86-64 has four predictor modes: user and supervisor, each for host and guest. The original IBRS had to be written on every entry to the kernel, because the write itself told the processor that the mode had changed; on Skylake, Li et al. found, setting it simply turns indirect prediction off. That made system calls expensive. **Enhanced IBRS** (eIBRS) is set once at boot, and the hardware keeps the modes apart from then on; Li et al. found Raptor Cove's predictor entries tagged with the privilege level and the hardware thread. AMD's equivalents are "always-on" IBRS and, on newer cores, Automatic IBRS. Arm's version is FEAT_CSV2 (optional from Armv8.0, mandatory from Armv8.5), which promises that branch targets trained in one hardware context cannot steer another. A context here is the exception level, the security state and the address-space and virtual-machine identifiers, so CSV2 also separates processes. Older Arm cores invalidate the predictor at context switches and on guest exit, through an instruction or a firmware call. The model's eIBRS puts the privilege mode into the BTB tag: the user's entry no longer matches the kernel's lookup, and the call goes unpredicted.

**STIBP, single thread indirect branch predictors**, stops one hardware thread of an SMT core from steering the indirect predictions of its sibling. In the model it adds the thread number to the tag. Linux documents that Intel's eIBRS enables STIBP as well, while AMD's Automatic IBRS and legacy IBRS do not protect user programs from each other, so STIBP has to be set separately there; by default Linux sets it only for tasks that asked for it.

| Control | Stops training from | Applied | Cost |
|---|---|---|---|
| IBPB | earlier code, any mode | as a command at chosen switches | high: predictors relearn |
| IBRS (legacy) | less privileged modes | written on every kernel entry | high: often no indirect prediction |
| eIBRS | less privileged modes (and, on Intel, the sibling thread) | set once | low |
| CSV2 (Arm) | other privilege levels, processes and VMs | built into the core | low |
| STIBP | the sibling hardware thread | set per task or always | moderate with SMT |
| retpoline | everyone | compiled into the code | every indirect branch mispredicts |

On x86, none of these controls separates code that runs in the same mode. Two processes of the same user on one core are separated only by IBPB at the switch, and two parts of the kernel by nothing at all; Arm's CSV2 separates processes by their address-space identifier but not two parts of the kernel. The RISC-V instruction set defines no such controls, so a RISC-V core that predicts indirect targets has to provide its own separation, by tagging or flushing, and document it; [a later chapter](/transient-execution-on-riscv-cores#findings) looks at open RISC-V cores.

<Quiz id="q3" />

<Quiz id="q4" />

## Branch History Injection {#bhi}

Once eIBRS and CSV2 were available, operating systems on new Intel and Arm processors dropped retpolines and regained fast indirect prediction. In 2022, Barberis, Frigo, Muench, Bos and Giuffrida of Vrije Universiteit Amsterdam showed that this was not enough (USENIX Security). Their attack, **Branch History Injection** (BHI, also called Spectre-BHB), leaked kernel memory to an unprivileged user on Linux with eIBRS enabled.

The threat model is an unprivileged local user who wants kernel memory. The observation: eIBRS isolates the *targets*, since an entry written in user mode is never used in kernel mode, but the [branch history buffer](/branch-predictors-for-attackers#indirect) that selects which entry a kernel indirect branch reads is one register for all modes. User code fills it with its last taken branches just before a system call. The user cannot plant a target in the kernel, but it can choose which of the kernel's own entries the next kernel indirect branch uses. If one of those entries points at code that leaks, the kernel speculatively runs it.

The paper builds the attack from four parts.

1. **A gadget the kernel trains itself.** Linux let unprivileged users load eBPF programs, small restricted programs that the kernel compiles to machine code and runs, for example on every packet written to a socket. The kernel calls them through an indirect branch, so running the attacker's program leaves a kernel-mode entry whose target is that program, selected by the history at that branch.
2. **A colliding history.** Before each `getpid` system call, user code runs a chain of taken jumps chosen at random, until the kernel's system-call dispatch jump is predicted to the eBPF program; a one-bit [Evict+Reload](/flush-reload-variants#evict-reload) gadget inside the program reports a hit. Because the BTB tag is short, a few thousand trials suffice, 13 seconds on average.
3. **A longer window.** The attacker evicts the line of the system-call table entry the dispatch jump loads, after building an [eviction set](/eviction-sets-and-llc-attacks#eviction-set), which took 22 seconds on average.
4. **Transient type confusion.** The eBPF program, harmless when it runs normally, reads its arguments from where the kernel has saved the user's registers, so under misprediction it loads a kernel address the user chose and touches a probe line that depends on the byte.

On a Core i7-10700K with eIBRS on, the exploit leaked kernel memory at 160 bytes per second with an error rate of 1%. The paper found that the last 29 taken branches decide the BHB on that processor and the last 66 on 11th-generation cores, and that controlling only the oldest 9 of 29, or 8 of 66, was enough to collide, so the kernel's own branches after the system call do not wash the user's history out.

![Left, user code runs four taken jumps; their bits 3 to 2 shift into an 8-bit BHB, which reads 01111100 at the system call. Middle, the kernel's dispatch jump at 0x3000 combines its address with the BHB, by XOR, into index 12 and tag 7 of a 16-entry table whose entries carry tag, mode and target; an arrow leads from the index to that row. Entry 12 holds tag 7, mode K and target 0x9000, written earlier by the kernel's own call into the attacker's eBPF program at 0x3C40 with kernel history 01101100. Bottom left, the dispatch jump is predicted to 0x9000, and the text notes that the mode check passes because the kernel wrote the entry; the user chose only the history.](figures/bhi.svg)

*Figure 4. Branch History Injection in the toy model. Every entry the kernel uses is a kernel entry, but the user's history decides which one the dispatch jump reads.*

The model uses the 8-bit BHB of [the predictor chapter](/branch-predictors-for-attackers#indirect) and 16 entries, each tagged with its privilege mode as eIBRS does. The kernel's dispatch jump sits at 0x3000 and its call into the attacker's eBPF program at 0x3C40; in this model the index is bits 5 to 2 of the branch address XOR the low four bits of the history, and the tag is bits 9 to 6 XOR the high four bits. For the call at 0x3C40 those address bits are 0000 and 0001, so the kernel history 01101100 gives index $0000 \oplus 1100 = 12$ and tag $0001 \oplus 0110 = 7$. For the dispatch jump at 0x3000 both are 0000, so a user history reaches the same entry only if its low half is 1100 and its high half is 0111, which is 01111100. It differs from the kernel history because the two branches sit at different addresses. Each try first lets the kernel run the attacker's eBPF program, which plants that entry, and then makes a system call with one of the 256 user histories, taken in random order:

```python id="bhi-key"
def syscall(core, user_h, r1, clear=False, retpoline=False):
    for src in chain(user_h):                # user code: four taken jumps, then the system call
        core.hist.taken(src)
    if clear:
        core.hist.bhb = 0                    # BHB cleared on kernel entry (software loop or BHI_DIS_S)
    flush_probe(core.cache)
    core.cache.flush(FP_ADDR)                # the handler pointer is slow to load
    core.call(DISPATCH, HANDLER, JIT, r1, PROBE, KERNEL, retpoline=retpoline, history=True)
    return probe(core.cache)

def search(core, rng, shaped=False, **kw):   # try all 256 histories in random order; slot 0 fast = hit
    for tries, h in enumerate(rng.sample(range(256), 256), 1):
        run_bpf(core, h if shaped else None)
        if syscall(core, 0 if shaped else h, ZERO_PAGE, **kw) == [0]:
            return h, tries
    return None, 256
```

```text output-of="bhi"
enhanced IBRS only            history 01111100 after 129 tries Squeamish
BHB cleared on entry          no history of 256 collides      .........
cleared, eBPF shapes history  history 00010000 after  77 tries Squeamish
retpoline at the dispatch     no history of 256 collides      .........
kernel history at BPF_RUN 01101100; colliding user histories, solved directly: 01111100
```

With eIBRS alone the search finds 01111100 after 129 tries, and the leak reads the whole secret through the kernel's own entry. The last line solves the two equations directly and finds no other history. A real attacker can do the same once the hash functions are known: Li et al. reverse-engineered the indirect predictor of recent Intel cores, which is indexed by a path history of the last 194 taken branches (388 bits), and showed that a colliding branch can then be built without a search.

**Same-mode attacks.** Barberis et al. also asked what happens if the history is isolated by mode too. The attacker's eBPF program can run conditional branches chosen by a value the attacker passes in and end with an indirect branch of its own, so it shapes the *kernel's* history before planting its entry. They built this kernel-to-kernel variant and measured the same leak rate and setup time. The model's third row does the same: with the history cleared on entry, the attacker searches over its program's branch shapes and finds 00010000 after 77 tries.

Unprivileged eBPF was the convenient way in. In 2024, Wiebing, de Faveri Tron, Bos and Giuffrida showed with their gadget scanner InSpectre Gadget that ordinary kernel code is enough (USENIX Security): their "native BHI" exploit, without eBPF, leaked kernel memory at 3.5 kB per second on recent Intel processors.

<details><summary>Full program</summary>

```python id="bhi-full"
from specsim import Core, flush_probe, probe, make_rng, FP_ADDR, SECRET, ZERO_PAGE, PROBE, KERNEL

DISPATCH, HANDLER = 0x3000, 0x5000           # the kernel's system-call dispatch jump and the real handler
BPF_RUN, JIT = 0x3C40, 0x9000                # the kernel's indirect call into JIT code; the attacker's program
KPATH = [0x3804, 0x3818, 0x382C, 0x3830]     # kernel branches taken before BPF_RUN

def chain(h):                                # four jumps whose bits 3..2 spell h, oldest first
    return [0x100 + 16 * j + 4 * ((h >> (6 - 2 * j)) & 3) for j in range(4)]

def run_bpf(core, shape=None):               # the kernel runs the attacker's program from BPF_RUN
    for src in (KPATH if shape is None else chain(shape)):
        core.hist.taken(src)
    core.hist.update(BPF_RUN, JIT, KERNEL)   # a kernel-mode entry, so enhanced IBRS allows it

def syscall(core, user_h, r1, clear=False, retpoline=False):
    for src in chain(user_h):                # user code: four taken jumps, then the system call
        core.hist.taken(src)
    if clear:
        core.hist.bhb = 0                    # BHB cleared on kernel entry (software loop or BHI_DIS_S)
    flush_probe(core.cache)
    core.cache.flush(FP_ADDR)                # the handler pointer is slow to load
    core.call(DISPATCH, HANDLER, JIT, r1, PROBE, KERNEL, retpoline=retpoline, history=True)
    return probe(core.cache)

def search(core, rng, shaped=False, **kw):   # try all 256 histories in random order; slot 0 fast = hit
    for tries, h in enumerate(rng.sample(range(256), 256), 1):
        run_bpf(core, h if shaped else None)
        if syscall(core, 0 if shaped else h, ZERO_PAGE, **kw) == [0]:
            return h, tries
    return None, 256

def leak(core, h, shaped=False, **kw):
    text = ''
    for i in range(9):
        run_bpf(core, h if shaped else None)
        fast = syscall(core, 0 if shaped else h, SECRET + i, **kw)
        text += chr(fast[0]) if len(fast) == 1 else '.'
    return text

rng = make_rng(2026)
for label, shaped, kw in (('enhanced IBRS only', False, {}),
                          ('BHB cleared on entry', False, {'clear': True}),
                          ('cleared, eBPF shapes history', True, {'clear': True}),
                          ('retpoline at the dispatch', False, {'retpoline': True})):
    core = Core()
    h, tries = search(core, rng, shaped, **kw)
    found = f'history {h:08b} after {tries:3} tries' if h is not None else 'no history of 256 collides'
    print(f'{label:29} {found:31} {leak(core, h or 0, shaped, **kw)}')
core = Core()
run_bpf(core)
hk = core.hist.bhb
direct = [h for h in range(256) if core.hist.slot(DISPATCH, h) == core.hist.slot(BPF_RUN, hk)]
print(f'kernel history at BPF_RUN {hk:08b}; colliding user histories, solved directly:',
      ' '.join(f'{h:08b}' for h in direct))
```

</details>

<Quiz id="q5" />

## Stopping BHI {#bhi-fixes}

The fixes follow from the attack's parts. Barberis et al. recommended going back to retpolines for kernel indirect branches, which the model's last row confirms: a branch that is never predicted cannot be predicted to the gadget. The vendors added three more layers.

- **Close the easy gadget source.** Intel advised turning off unprivileged eBPF by default, and Linux did.
- **Keep user history out of kernel predictions.** On processors before Alder Lake, Linux runs a short clearing sequence on every system-call entry and VM exit: nested calls and returns around a loop of jumps, five rounds of five, so that enough taken branches pass through the BHB to push out every user branch, followed by an `lfence`. The calls and returns keep the processor's loop stream detector from taking over the loop and halting history recording. Alder Lake and newer processors have a control bit instead, **BHI_DIS_S**, bit 10 of `IA32_SPEC_CTRL`: when it is set, kernel indirect branches are not predicted from history written in user mode. Linux uses the bit when the processor has it and retpolines do not already cover the kernel, and the loop otherwise. The model's second row shows either: with the history cleared on entry, no user history out of 256 collides.
- **Disable prediction for same-mode attacks.** History clearing does nothing against the kernel-to-kernel variant, the model's third row. Intel added further controls that turn off indirect prediction in supervisor or user mode where software asks for it, and recommends retpolines where they are fully effective.

Arm listed five options, depending on the core: a clearing loop of $k$ taken branches on every exception entry, with $k$ = 8 for the Cortex-A57 and A72, 24 for the Cortex-A76, A77 and Neoverse N1, and 32 for the Cortex-A78, X1, A710, X2, Neoverse N2 and V1; a new ClearBHB instruction; a firmware call; hardware in which taking an exception clears the history; and a CSV2.3 field that reports a core as unaffected. AMD reported that its processors were not affected by BHI, which matched the paper's measurements.

**What it costs.** The clearing loop runs on every system call, so its cost scales with the system-call rate, while BHI_DIS_S costs nothing per call but may reduce prediction accuracy inside the kernel. Neither helps a workload already paying for retpolines.

<Quiz id="q6" />

## After the barrier: incomplete flushes {#post-barrier}

Kernels and hypervisors rely on IBPB, the strongest control, to mean that no prediction trained before it survives. In 2025, Wikner and Razavi of ETH Zurich tested that claim predictor by predictor (IEEE Symposium on Security and Privacy). A branch can be predicted by more than one structure: indirect branches by a history-based table and, when that has nothing, by a prediction based on the instruction address alone; returns by the RSB and, when it is empty, by [an alternate predictor](/spectre-returns-rsb-retbleed-inception#underflow) that Intel calls restricted RSB alternate (RRSBA). A barrier is complete only if it clears every one of them.

They found two failures.

- **PB-RRSBA, an implementation flaw.** On Intel's Golden Cove and Raptor Cove cores (12th to 14th generation), IBPB flushed the history-based and address-based indirect predictions but kept the address-based alternate predictions for returns. An unprivileged process trained a return in a set-user-ID helper of polkit, the system's authorisation service, and read the root password hash through it despite IBPB on the switch. With noise from the sibling hardware thread to lengthen the window, recovering the hash took 22, 116 and 180 minutes in the fastest, median and slowest of 20 runs, with 1 to 3 wrong bytes. Intel had found the flaw internally and fixed it in microcode; the authors also showed that the RRSBA_DIS_U control bit, which disables those alternate predictions in user mode, stops the attack at an overhead of 0.4% on SPECrate2017.
- **PB-[Inception](/spectre-returns-rsb-retbleed-inception#inception), an application flaw.** On AMD Zen 1, Zen 1+ and Zen 2, IBPB does not clear return predictions. Linux's [strongest mitigation on those cores](/spectre-returns-rsb-retbleed-inception#stuffing) issues an IBPB on every kernel entry, but the instructions that run before the barrier, including a return, can be hijacked, and the poisoned RSB entries survive it. The exploit leaked the root password hash from kernel memory at 236 to 299 bytes per second. The fix refills the whole RSB after the barrier. On a microbenchmark of `getpid` system calls, the patched kernel managed 59.8 million calls in 60 seconds against 66.3 million before, an overhead of

$$
\frac{66.3 - 59.8}{66.3} \approx 9.8\%.
$$

The lesson carries to every control in this chapter. A defence is a promise about specific predictor structures, implemented in microcode and applied by software at specific points, and each of those can be incomplete. Evaluating one means training every structure that can supply a target, issuing the barrier or switching the mode, and checking that no trained prediction is used afterwards.

<Quiz id="q7" />

## A last exercise: choosing the defences {#choosing}

For each system, name the Spectre v2 defences you would expect an up-to-date Linux kernel to use, and say what still needs attention.

1. A server on a Skylake-era Intel processor, which has IBRS only in its original form.
2. A desktop on an Alder Lake processor with eIBRS and BHI_DIS_S.
3. A browser that runs pages from different sites in separate processes of the same user, on an x86 SMT core.

> [!SOLUTION] Show solution
>
> 1. Retpolines in the kernel, because legacy IBRS would have to be written on every kernel entry, plus RSB refilling on context switches, since returns may fall back to the BTB on this generation. IBPB at switches to tasks that ask for it. The returns themselves remain the weak point, which is the subject of the next chapter.
> 2. eIBRS set at boot for cross-privilege protection, which on Intel also gives STIBP, and BHI_DIS_S against history injection; unprivileged eBPF off. Same-mode attacks inside the kernel remain, and the microcode must include the fix for post-barrier return predictions.
> 3. On x86, neither eIBRS nor BHI_DIS_S separates two processes of the same user. The browser must ask for IBPB on switches between its site processes and for STIBP against the sibling thread, which Linux grants per task through `prctl`, and pay for both.

Returns were left aside throughout this chapter: the retpoline relies on the RSB, and both post-barrier attacks went through return predictions. [The next chapter](/spectre-returns-rsb-retbleed-inception) takes up the return stack buffer as an attack surface.

## Sources {#sources}

- Kocher, Horn, Fogh, Genkin, Gruss, Haas, Hamburg, Lipp, Mangard, Prescher, Schwarz and Yarom, "Spectre Attacks: Exploiting Speculative Execution", IEEE Symposium on Security and Privacy, 2019.
- Horn, "Reading privileged memory with a side-channel", Google Project Zero, 2018.
- Turner, "Retpoline: a software construct for preventing branch-target-injection", Google, 2018.
- Barberis, Frigo, Muench, Bos and Giuffrida, "Branch History Injection: On the Effectiveness of Hardware Mitigations Against Cross-Privilege Spectre-v2 Attacks", USENIX Security Symposium, 2022.
- Li, Yavarzadeh and Tullsen, "Indirector: High-Precision Branch Target Injection Attacks Exploiting the Indirect Branch Predictor", USENIX Security Symposium, 2024.
- Wiebing, de Faveri Tron, Bos and Giuffrida, "InSpectre Gadget: Inspecting the Residual Attack Surface of Cross-privilege Spectre v2", USENIX Security Symposium, 2024.
- Wikner and Razavi, "Breaking the Barrier: Post-Barrier Spectre Attacks", IEEE Symposium on Security and Privacy, 2025.
- The Linux kernel documentation on Spectre side channels, and the x86 and arm64 speculation code of the Linux kernel.
