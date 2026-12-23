---
title: "Spectre v1 (Bounds Check Bypass): Mechanism, Gadgets and Why Software Must Change"
slug: "spectre-bounds-check-bypass"
date: "2026-12-23"
updated: "2026-12-23"
description: "A correct bounds check can still leak a secret when the branch predictor guesses past it. This chapter builds the Spectre v1 gadget, runs it step by step on a simulated speculative core, folds in Spectre 1.1 and the replication on the BOOM RISC-V core, and explains why the fix has to come from software."
tags: [hardware-security, spectre, transient-execution, branch-prediction, cache-side-channels, riscv, boom]
series: "hardware-security"
series_order: 87
teaches: [hws-spectre-v1, hws-spectre-gadget-pattern, hws-predictor-mistraining-concept, hws-spectre-v1-1]
mentions: [hws-pht-indexing-and-aliasing, hws-transient-execution-attack]
prerequisites: [transient-execution-attacks-model]
merged_from: []
---

A bounds check is the most ordinary line of defensive code there is: before reading `array1[x]`, make sure `x` is smaller than the array's length. In 2018 Kocher and colleagues showed that this check, written correctly and compiled correctly, does not stop a processor from reading out of bounds for a few hundred cycles, and that what the processor reads in those cycles can be recovered from the cache. They published the work as "Spectre Attacks: Exploiting Speculative Execution" at the IEEE Symposium on Security and Privacy in 2019. The first variant in that paper, the bounds check bypass, is the subject of this chapter.

The previous chapter set up the general model: a [transient execution attack](/transient-execution-attacks-model) runs instructions that are later squashed, lets them touch a secret, and carries the secret out through microarchitectural state that the squash does not restore. Here that model becomes one concrete piece of code, run cycle by cycle on a small simulated core, and then on the RTL of an open-source out-of-order RISC-V core through a published replication that ran it in FPGA-accelerated simulation.

**Prerequisites:** [the five-step model of transient execution attacks](/transient-execution-attacks-model), [how branch predictors are indexed and trained](/branch-predictors-for-attackers), and [Flush+Reload](/flush-reload), which is the receiver used throughout.

## The bounds-check gadget {#gadget}

The victim below has a small public array `array1` of 16 bytes and a large array `array2` that it reads at a position chosen by a byte of `array1`. The function is correct C: it reads `array1[x]` only when `x` is in bounds and returns -1 otherwise.

```c title="victim.c"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

unsigned array1_size = 16;
uint8_t array1[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
uint8_t array2[256 * 256];
uint8_t y;

int victim(size_t x) {
    if (x < array1_size) {          /* the bounds check */
        uint8_t v = array1[x];      /* access: x chooses the byte */
        y = array2[v * 256];        /* transmit: v chooses the line */
        return v;
    }
    return -1;                      /* rejected */
}

int main(void) {
    size_t tries[] = {3, 15, 16, 100};
    for (int i = 0; i < 4; i++) {
        int v = victim(tries[i]);
        if (v < 0) printf("victim(%zu): rejected\n", tries[i]);
        else printf("victim(%zu): touched array2 slot %d\n", tries[i], v);
    }
    return 0;
}
```

```text output-of="victim.c"
victim(3): touched array2 slot 4
victim(15): touched array2 slot 16
victim(16): rejected
victim(100): rejected
```

Architecturally there is nothing wrong. The two in-bounds calls read a byte of `array1` and touch the matching slot of `array2`, and the two out-of-bounds calls are refused. The attack lives entirely in what the processor does before it knows the answer to `x < array1_size`.

The function contains three operations that together form the **Spectre v1 gadget**:

1. **The check.** A conditional branch on a value the attacker influences, here `x < array1_size`. If the bound has to come from memory, the branch cannot resolve until that load finishes.
2. **The access.** A load whose address the attacker controls, `array1[x]`. With an out-of-bounds `x` it reads whatever byte lies at `array1 + x`.
3. **The transmit.** A second load whose address depends on the byte just read, `array2[v * 256]`. It brings one cache line into the cache, and which line it is encodes `v`.

Take friendly addresses, the ones the simulated core later in this chapter uses. `array1` starts at address 1000 and `array1_size` lives at 2000. Elsewhere in the victim's memory, at address 1100, sits a secret string. The attacker wants its first byte, so it calls the victim with

$$
x = 1100 - 1000 = 100.
$$

The check refuses 100, but if the processor runs the body anyway, the access load reads address 1100, the secret byte $k$. The secret is the text "Ossifrage", so $k$ is the code of the letter O, 79. The transmit load then touches the slot that starts $79 \times 256 = 20224$ bytes into `array2`. With `array2` at address 8192 that is address 28416, and one cache line there becomes cached.

![Memory of the victim drawn as three regions. Left: array1, 16 bytes at addresses 1000 to 1015, and the bound array1_size at address 2000. Middle: the secret string Ossifrage starting at address 1100, 100 bytes past the start of array1. Right: array2 drawn as 256 slots of 256 bytes, with slot 79 highlighted. Arrows: the check compares x = 100 with 16; the access reads address 1000 + 100 = 1100 and gets 79, the letter O; the transmit reads slot 79 of array2 at 8192 + 79 × 256 = 28416, which brings that line into the cache.](figures/gadget.svg)

*Figure 1. The three operations of the gadget on the chapter's addresses. The attacker picks x so that the access lands on the secret; the secret picks the slot.*

**Why a stride of 256.** `array2` has 256 slots, one for each possible byte value, so it holds $256 \times 256 = 65536$ bytes, 64 KiB. A cache line is 64 bytes, so any stride of at least 64 puts every value in its own line. Larger strides keep a hardware prefetcher, which fetches lines next to the ones a program touches, from warming the neighbouring slots and blurring the signal. Kocher et al. use 256 in the paper's text, 512 in their C demonstration and 4096 in their JavaScript version.

**The threat model.** The attacker can make the victim run the gadget with an `x` of its choosing: through a system call into the kernel, a call into a library, or, in the browser case, by writing the gadget itself in JavaScript that the browser compiles. It can measure how long its own memory accesses take. It cannot read the secret directly, because the secret lies in another protection domain or outside the memory its language lets it address. The victim's code is assumed correct; the bug is in the gap between what the architecture promises and what the microarchitecture does on the way.

> [!DEFINITION] Spectre v1 (bounds check bypass)
> An attack in which the branch predictor is led to predict that a bounds check passes for an out-of-bounds index, so that the processor transiently runs the guarded code: an access load reads a secret at an attacker-chosen offset, and a dependent load encodes the secret in the cache before the branch resolves and the work is squashed. It is variant 1 of Kocher et al., catalogued as CVE-2017-5753, and called Spectre-PHT in the taxonomy of Canella et al., after the pattern history table the predictor keeps.

One more detail matters when the index is a `size_t`. The comparison is unsigned, so a "negative" `x` such as $2^{64} - 100$ is huge and fails the check architecturally. The address computation `array1 + x` wraps modulo $2^{64}$, though, so during speculation that same `x` reaches address 900, below the array. A transient access can reach any address in the victim's address space, in either direction.

<Quiz id="q1" />

## Mistraining the branch predictor {#mistraining}

The check only fails to protect if the processor guesses "in bounds" for the malicious call. It guesses with a [branch predictor](/branch-predictors-for-attackers): a table of small saturating counters, selected by bits of the branch's address and often by recent branch history. In this chapter a 2-bit counter is enough. Values 0 and 1 predict "out of bounds" and values 2 and 3 predict "in bounds"; each outcome moves the counter one step toward itself, and it stops at 0 and 3.

**Mistraining** means feeding a predictor a chosen series of inputs so that its state predicts the wrong outcome for a later input that the attacker also chooses. The predictor has no notion of who caused its history. Calls with valid `x` are exactly the history that teaches it "this check passes".

Follow the counter of the bounds-check branch, starting at 1:

- Five calls with in-bounds `x` move it $1 \to 2 \to 3 \to 3 \to 3 \to 3$. It saturates after two calls; the extra calls make the training robust to other code disturbing the counter.
- The malicious call arrives with the counter at 3, so the predictor says "in bounds" and the processor runs the body. When the branch resolves out of bounds, the counter drops to 2.
- A second malicious call in a row would still be predicted "in bounds" (2), and the counter would drop to 1. A third would be predicted "out of bounds".

So a 2-bit counter tolerates two surprises in a row, and an attacker who keeps a few valid calls between malicious ones keeps the counter at the top. Kocher et al.'s demonstration code does exactly this: in each try it makes 30 calls, and every sixth call is the malicious one, so each try has 5 attack calls and 25 training calls. It even computes `x` with bit operations instead of an `if`, so that the attacker's own branches do not disturb the predictor.

![A state diagram of a 2-bit saturating counter with states 0, 1, 2 and 3. States 0 and 1 are shaded as predict out of bounds, states 2 and 3 as predict in bounds. Green arrows move one state right for an in-bounds outcome, red arrows one state left for an out-of-bounds outcome, and the counter stays put at 3 and 0. Below, one attack round as a row of boxes, each showing a call and the counter after it: start 1, five training calls T giving 2, 3, 3, 3, 3, then the attack call A, seen at 3 and therefore predicted in bounds, after which the counter is 2.](figures/counter.svg)

*Figure 2. Training a 2-bit counter. Five valid calls leave it saturated at 3; one malicious call is mispredicted and costs a single step.*

Two refinements matter for real predictors. First, training does not have to go through the victim's own branch. Because predictor tables are indexed by a few address bits and a history hash, a branch in the attacker's code at an address that maps to the same entry can train it; [the predictor chapter](/branch-predictors-for-attackers) shows how entries alias. Kocher et al. found that the predictor for indirect branches matches only low address bits, so an attacker never needs to run code at the victim's address; Spectre v2 is built on this out-of-place training. Second, a bounds check can be mispredicted even when no attacker trains that branch directly. The exit test of a loop that runs many iterations is usually predicted "continue" on the iteration where the loop ends, so the first out-of-range index of such a loop is often run transiently. Short loops can be predicted exactly by history-based predictors, but an attacker can steer that history through earlier calls.

> [!DEEPER] Going deeper
> Kiriansky and Waldspurger named two kinds of value that only a wrong or impossible path uses. A *halo* is a position past an array's active entries but inside its allocated capacity, which a loop reads transiently on the iterations it should not have run. A *ghost* is a stale, uninitialised value, such as a pointer left on the stack by an earlier call, that a correct run never uses but an impossible path dereferences. They also point out that two branches testing the same condition can disagree during speculation, so a compiler that removes the second check as redundant may remove the only check that a speculative path would have met. All three make it hard to decide by reading code which bounds checks need protection.

<Quiz id="q2" />

## One attack round on a simulated core {#simulated}

Real processors do not show their internal state, so this chapter uses a small model of a speculative core, written in Python. Its assumptions in one sentence: one bounds-check branch predicted by 2-bit counters; a load takes 4 cycles if its line is cached and 200 cycles if not; a load fills its line the moment it issues and nothing is evicted except by an explicit flush; the predicted path issues one instruction per cycle until the branch resolves one cycle after the bound arrives; a squash discards registers and keeps the cache. The heart of the model is the victim:

```python id="specsim-victim"
    def victim(self, x):
        """if (x < array1_size) y = array2[array1[x] * 256]; returns the cycle the call ends"""
        lat = self.cache.load(SIZE_ADDR)                 # the bound: slow if flushed
        resolve = lat + 1                                # compare and branch one cycle after it arrives
        guess, inb = self.bp.predict(BRANCH_PC), x < self.mem[SIZE_ADDR]
        self.log = [(0, 'predict %s; bound takes %d cycles' % ('in bounds' if guess else 'out', lat))]
        end = resolve
        if guess or inb:
            t = (1 if guess and not self.fence else resolve) + self.pad
            limit = resolve if not inb else None         # wrong-path work must issue before the squash
            if limit is None or t < limit:
                a = (ARRAY1 + x) % MEM_BYTES             # address arithmetic wraps, as with size_t
                k, t2 = self.mem[a], t + self.cache.load(a) + 1
                self.log.append((t, 'load array1[%d] issued' % x))
                if limit is None or t2 < limit:
                    end = max(end, t2 + self.cache.load(ARRAY2 + k * STRIDE))
                    self.log.append((t2, 'load array2[%d * 256] issued' % k))
        if guess != inb:
            self.log.append((resolve, 'branch resolves: x out of bounds, squash'))
        self.bp.update(BRANCH_PC, inb)
        return end
```

Read it in three steps. `t` is the cycle at which the access load issues: cycle 1 when the predictor guesses "in bounds", or `resolve` when the core must wait for the branch. Two switches, both used later, change it: `fence` makes the core wait for the branch, and `pad` places independent one-cycle instructions in front of the access load. `t2` is the cycle at which the transmit load issues, one cycle after the access load's byte arrives. The line that sets `limit` is the whole vulnerability in miniature. When the guess is wrong, any load that issues before cycle `resolve` still runs and still fills its line; only the register results are thrown away. The full model, with the cache, the predictor and the receiver, is about 120 lines.

<details><summary>Full program</summary>

```python id="specsim-full"
"""A toy speculative core for the Spectre v1 chapter. It is a simulation and models no real processor.

One conditional branch (the bounds check) guards two dependent loads. The core predicts the branch with 2-bit
counters, runs the predicted path while the bound is still being loaded, and squashes the wrong-path work when the
branch resolves. A squash restores the registers and leaves the cache as it is.
"""
import random

HIT, MISS = 4, 200          # load latency in cycles: line cached, line fetched from DRAM
LINE = 64                   # bytes per cache line
STRIDE = 256                # bytes between the probe slots of array2
ARRAY1, SECRET, SIZE_ADDR, ARRAY2 = 1000, 1100, 2000, 8192
MEM_BYTES = ARRAY2 + 256 * STRIDE
BRANCH_PC = 0x40            # address of the bounds-check branch; it picks the predictor counter
THRESHOLD = 100             # the receiver calls a reload of at most 100 cycles a hit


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
    def __init__(self, secret=b'Ossifrage', fence=False, pad=0):
        self.mem = bytearray(MEM_BYTES)
        self.mem[ARRAY1:ARRAY1 + 16] = bytes(range(1, 17))
        self.mem[SECRET:SECRET + len(secret)] = secret
        self.mem[SIZE_ADDR] = 16
        self.cache, self.bp = Cache(), Predictor()
        self.fence, self.pad = fence, pad      # pad: independent one-cycle instructions before the access load
        self.log = []

    def victim(self, x):
        """if (x < array1_size) y = array2[array1[x] * 256]; returns the cycle the call ends"""
        lat = self.cache.load(SIZE_ADDR)                 # the bound: slow if flushed
        resolve = lat + 1                                # compare and branch one cycle after it arrives
        guess, inb = self.bp.predict(BRANCH_PC), x < self.mem[SIZE_ADDR]
        self.log = [(0, 'predict %s; bound takes %d cycles' % ('in bounds' if guess else 'out', lat))]
        end = resolve
        if guess or inb:
            t = (1 if guess and not self.fence else resolve) + self.pad
            limit = resolve if not inb else None         # wrong-path work must issue before the squash
            if limit is None or t < limit:
                a = (ARRAY1 + x) % MEM_BYTES             # address arithmetic wraps, as with size_t
                k, t2 = self.mem[a], t + self.cache.load(a) + 1
                self.log.append((t, 'load array1[%d] issued' % x))
                if limit is None or t2 < limit:
                    end = max(end, t2 + self.cache.load(ARRAY2 + k * STRIDE))
                    self.log.append((t2, 'load array2[%d * 256] issued' % k))
        if guess != inb:
            self.log.append((resolve, 'branch resolves: x out of bounds, squash'))
        self.bp.update(BRANCH_PC, inb)
        return end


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

The next program plays the attacker for one round. It trains the branch with five valid calls, flushes `array2` and the bound, makes sure the secret's line is cached (the victim used its secret recently), and calls the victim with $x = 100$. Then it tries the other three combinations of a cached or uncached bound and secret, and finally pads the transient path with independent one-cycle instructions to find how much work fits in the window.

```python title="one_round.py"
from specsim import Core, flush_array2, probe, ARRAY1, SECRET, SIZE_ADDR, BRANCH_PC

def attack(bound_cached=False, secret_cached=True, pad=0):
    core = Core(pad=pad)
    for x in range(5):                          # five in-bounds calls train the branch
        core.victim(x)
    flush_array2(core.cache)                    # the receiver's flush step
    core.cache.flush(SIZE_ADDR)
    if bound_cached:
        core.cache.load(SIZE_ADDR)
    if secret_cached:
        core.cache.load(SECRET)                 # the victim used its secret recently
    core.victim(SECRET - ARRAY1)                # x = 100 reaches the secret
    return core, probe(core.cache)

core, fast = attack()
for t, what in core.log:
    print(f'cycle {t:3}: {what}')
print('fast slots of array2:', fast, '| counter now', core.bp.ctr[core.bp.slot(BRANCH_PC)])
for b in (False, True):
    for s in (True, False):
        print(f'bound cached {b!s:5}  secret cached {s!s:5}  ->', attack(b, s)[1] or 'no leak')
pads = [p for p in range(400) if attack(pad=p)[1]]
print('longest padding that still leaks:', max(pads), 'instructions')
```

```text output-of="one_round"
cycle   0: predict in bounds; bound takes 200 cycles
cycle   1: load array1[100] issued
cycle   6: load array2[79 * 256] issued
cycle 201: branch resolves: x out of bounds, squash
fast slots of array2: [79] | counter now 2
bound cached False  secret cached True   -> [79]
bound cached False  secret cached False  -> no leak
bound cached True   secret cached True   -> no leak
bound cached True   secret cached False  -> no leak
longest padding that still leaks: 194 instructions
```

Read the first four lines as a timeline. At cycle 0 the predictor says "in bounds" and the load of `array1_size` misses, so the branch cannot resolve before cycle $200 + 1 = 201$. At cycle 1 the access load issues for address 1100; the line is cached, so the secret byte 79 arrives at cycle $1 + 4 = 5$. One cycle later, at cycle 6, the transmit load issues for slot 79 and its line starts filling. At cycle 201 the bound arrives, the branch resolves out of bounds, and the core squashes everything after the branch: the register that held 79 is gone, and `y` was never written. The fifth line shows what survived. Slot 79 of `array2` is cached, and the predictor counter has dropped from 3 to 2, still predicting "in bounds" for the next call.

![A timeline of one attack call after five training calls, with the axis broken between cycle 6 and cycle 200. The bound lane shows the load of array1_size missing for 200 cycles; the branch resolves at cycle 201. The transient lane shows the access load from cycle 1 returning 79 at cycle 5 and the transmit load to slot 79 at cycle 6, inside a shaded transient window from cycle 1 to cycle 201. The cache lane shows slot 79 cold until cycle 6 and cached afterwards; a dashed squash line at cycle 201 crosses all lanes, and slot 79 stays cached after it.](figures/timeline.svg)

*Figure 3. The simulated attack round. The transmit load issues at cycle 6, long before the branch resolves at cycle 201, and its cache line outlives the squash.*

## What makes the window long enough {#window}

The **transient window** is the time between the prediction and the branch's resolution. The four combinations in the output show that the gadget's three loads need opposite things.

- **The bound must be slow.** With `array1_size` cached, the branch resolves at cycle $4 + 1 = 5$, while the transmit load would issue at cycle 6. The squash wins by one cycle and nothing leaks. With the bound flushed, the window is 201 cycles and the transmit load issues with 195 cycles to spare.
- **The secret must be fast.** With the secret's line uncached, the access load takes 200 cycles, the byte arrives at cycle 201, and the transmit load would issue at cycle 202, after the squash. That attempt leaks nothing. The access load did issue, however, and it filled the secret's line, so the next attempt finds the secret cached and succeeds. Kocher et al. rely on the same effect: they repeat the attack so that the first attempt brings an uncached secret into the cache.
- **The probe slots must start cold.** The flush of `array2` before the attack call guarantees that a cached slot afterwards was put there by the transmit load.

The last line measures the window in instructions. With $p$ padding instructions before the access load, the transmit load issues at cycle $1 + p + 4 + 1$, and it must issue before cycle 201:

$$
\begin{aligned}
p + 6 &< 201,\\
p &\le 194.
\end{aligned}
$$

The program finds the same 194 by trying every padding up to 400. The window is roughly the latency of the slow load, counted in cycles and multiplied by how many instructions the core can issue per cycle. On a real processor two limits apply: how long the branch takes to resolve, and how many instructions fit in the [reorder buffer](/out-of-order-execution-for-attackers) while it waits. Kocher et al. report that on the Haswell laptop processor used for most of their tests (an i7-4650U), their demonstration still worked with up to 188 simple instructions inserted between the `if` and the array accesses. Kiriansky and Waldspurger put the second limit in numbers for Intel's Skylake: its reorder buffer holds 224 micro-operations, about 200 instructions of typical code, and a thread sharing the core with another gets half of that.

**Making the bound slow.** On x86 the attacker can evict `array1_size` with the `clflush` instruction if it can address the bound's line, as in the paper's demonstration code. Otherwise it evicts the line by reading other addresses that map to the same cache set, the eviction sets of [Prime+Probe](/evict-time-and-prime-probe). The base RISC-V instruction set has no instruction that flushes one data cache line. The cache-block management extension Zicbom later added `cbo.flush`, which the operating system may or may not allow user code to execute; the BOOM replication below predates it and uses eviction. The most dangerous checks are those whose bound sits behind a pointer, as in `obj->length`, because a miss on the object costs a full memory access.

<Quiz id="q3" />

## The receiver reads the secret out of the cache {#receiver}

After the squash the secret exists only as a cache state: one slot of `array2` is cached and 255 are not. The receiver turns that into a number with the reload step of [Flush+Reload](/flush-reload). It times a load of every slot. In the model a cached slot costs 4 cycles and an uncached one 200, so any threshold between them separates the two; the model uses 100. The slot that reloads fast is the secret byte.

Two details come from the paper's demonstration code. The slots are timed in a mixed order, slot $(167 i + 13) \bmod 256$ for $i = 0, 1, \dots, 255$, so that a stride prefetcher cannot predict the next slot and warm it early. Because 167 is odd, this visits all 256 slots exactly once. And the attack is repeated, with one point per round for every slot that reloads fast, because real timings are noisy. The paper's code stops when the best slot's score is at least twice the runner-up's plus 5.

The next program adds Gaussian timing noise to the model (standard deviation 40 cycles, so a cached reload occasionally looks slow and an uncached one occasionally looks fast), runs 10 rounds per byte of five training calls and one attack call each, applies the paper's rule, and reads the nine bytes of the secret. It then repeats everything with a fence after the check, which the next section explains, and times a valid call both ways.

```python title="leak.py"
from specsim import Core, read_byte, clear, make_rng, ARRAY1, SECRET, SIZE_ADDR

SEED, SD = 2026, 40.0                       # timing noise: Gaussian, 40 cycles standard deviation
print(f'seed {SEED}, noise sd {SD:.0f} cycles, 10 rounds per byte')
for fence in (False, True):
    core, rng, out = Core(fence=fence), make_rng(SEED), ''
    for i in range(9):
        s, best, second = read_byte(core, SECRET - ARRAY1 + i, rng=rng, sd=SD)
        out += chr(s) if clear(best, second) else '?'
        if i < 2:
            print(f'  x = {SECRET - ARRAY1 + i}: slot {s:3} scored {best}, runner-up {second}')
    print('fence' if fence else 'no fence', '-> recovered:', out)

def call_cycles(fence, bound_cached):       # one in-bounds call after training
    core = Core(fence=fence)
    for _ in range(2):
        core.victim(3)
    core.cache.flush(SIZE_ADDR)
    if bound_cached:
        core.cache.load(SIZE_ADDR)
    return core.victim(3)
for fence in (False, True):
    print('fence   ' if fence else 'no fence', 'in-bounds call:',
          call_cycles(fence, True), 'cycles (bound cached),', call_cycles(fence, False), '(bound missed)')
```

```text output-of="leak"
seed 2026, noise sd 40 cycles, 10 rounds per byte
  x = 100: slot  79 scored 8, runner-up 1
  x = 101: slot 115 scored 10, runner-up 1
no fence -> recovered: Ossifrage
  x = 100: slot   1 scored 1, runner-up 1
  x = 101: slot  19 scored 1, runner-up 1
fence -> recovered: ?????????
no fence in-bounds call: 10 cycles (bound cached), 201 (bound missed)
fence    in-bounds call: 14 cycles (bound cached), 210 (bound missed)
```

Without the fence the simulated attacker reads all nine bytes. The first byte scores 8 of 10. At most 9 were possible, because in this program the victim has not touched its secret beforehand: the first round only fetches the secret's line, as in the previous section, and the noise cost one more round. Every other byte finds the line already cached. The runner-up scores of 1 are noise: an uncached slot that happened to reload in under 100 cycles once.

![Slots 76 to 82 of array2, drawn twice. Before the attack call every slot is cold; after the squash slot 79 is cached. Below, a bar for each slot gives its reload time in the noiseless model: 200 cycles for every slot except slot 79, which reloads in 4 cycles. A dashed threshold line at 100 cycles separates them, and only slot 79, the letter O, reloads below it.](figures/cache-state.svg)

*Figure 4. The cache before and after one attack call, and what the receiver measures.*

The receiver does not have to share `array2` with the victim. If it cannot, it uses Prime+Probe on the cache sets that `array2`'s slots map to and watches which set lost a line. Kocher et al. also describe a receiver that times the victim itself: call it again with an in-bounds `x'`, and the call is faster when `array1[x']` equals the leaked byte, because its slot is already cached.

<Quiz id="q4" />

<Quiz id="q5" />

## A fence in the model, and what it costs {#fence}

The second half of the output shows the simplest defence. With `fence=True`, the model lets no load after the check issue until the branch has resolved. The transient window still exists, but nothing that depends on `x` runs inside it, so no slot is ever cached by the attack call. Every byte's best score is noise, the paper's rule rejects all nine, and the attacker recovers nothing.

The price appears in the last two lines. A valid call with a cached bound takes 10 cycles without the fence and 14 with it, because the access load now waits for the branch instead of running beside it. With the bound missed, the unfenced call hides its 9 cycles of work inside the 201-cycle wait and finishes at cycle 201; the fenced call does the wait and then the work, finishing at 210. In this toy the overhead is small because the guarded work is two loads. In a real program a fence holds back every later instruction, including the independent work that speculation would have overlapped with the wait, and a large program contains many bounds checks that might need one.

[The next chapter](/spectre-v1-mitigations) treats the defences properly: the speculation barriers that real ISAs provide (x86 `lfence`, Arm `CSDB`, and the absence of a standard one on RISC-V), index masking that clamps `x` without a branch, speculative load hardening, and their measured costs.

## Spectre 1.1: speculative stores {#spectre-1-1}

Spectre v1 turns a bounds check on a load into a transient out-of-bounds read. In 2018 Kiriansky and Waldspurger showed that a bounds check on a store gives a transient out-of-bounds write. They named it Spectre 1.1, bounds check bypass on stores, catalogued as CVE-2018-3693; it belongs to the same family because the same mispredicted conditional branch opens the window. The vulnerable code is just as ordinary:

$$
\texttt{if (y < lenc) c[y] = z;}
$$

with `y` and `z` from the attacker. A transient store never reaches memory: it waits in the **store buffer** until it retires, and a squash deletes it. While it waits, though, later loads to the same address receive its value through **store-to-load forwarding**, the optimisation that lets a load read a not-yet-written store's data without going to the cache. So for the length of the window, the attacker's `z` is the value of whatever `c[y]` happens to point at.

The proof of concept in the paper points `c[y]` at the function's saved return address on the stack. Step by step:

1. The attacker trains the branch "in bounds" with valid `y` and makes `lenc` slow to load.
2. It calls with a `y` that makes `c + y` the address of the return-address slot, and `z` the address of a gadget it wants to run.
3. The transient store puts `z` in the store buffer for that slot.
4. The function returns. The return instruction loads its target from the stack, receives `z` by forwarding, and the core treats the return stack's prediction as wrong and fetches from `z`.
5. The gadget at `z` runs transiently, for example the access and transmit loads of a Spectre v1 gadget, and leaves a cache footprint.
6. The bound arrives, the branch resolves, and everything is squashed, including the store. The stack in memory never changed; the cache line touched by the gadget remains.

![While the check of if (y < lenc) c[y] = z is unresolved, the store buffer holds z for the return-address slot, and the stack in memory still holds the caller's address. A forwarding arrow goes from the store buffer to the return instruction, which receives z and jumps to the gadget at z, where a secret is read. A note below says that when the branch resolves, the store and the gadget are squashed and the stack never changed, but the probe line the gadget touched stays cached.](figures/spectre11.svg)

*Figure 5. Spectre 1.1 with a return-address target. The speculative store never reaches memory, but forwarding lets the return use it.*

This changes what a defence has to cover. A fence placed between the check and the loads of a v1 gadget does not help, because the attacker sets `z` past the fence and the gadget runs without passing it. The paper also describes a data variant: overwrite, for the length of the window, the base or the length of an array that a later, masked v1 gadget uses, and the masking computes a safe index for the wrong array. A related variant, Spectre 1.2, uses processors that check page write permissions lazily, so a transient store can overwrite read-only data such as function-pointer tables. The authors proposed hardware that limits speculative store-to-load forwarding (they call the designs SLoth) and noted that no compiler analysis at the time found vulnerable stores automatically. The opposite failure, a load that runs ahead of an older store to the same address and reads the stale value, is [speculative store bypass](/speculative-store-bypass), a different attack.

<Quiz id="q6" />

## Replication on an open RISC-V core: BOOM {#boom}

Everything so far ran on a toy model. In 2019 Gonzalez, Korpan, Zhao, Younis and Asanović replicated Spectre v1 and v2 on BOOM, the Berkeley Out-of-Order Machine, an open-source superscalar RISC-V core, and presented the work at the CARRV workshop. To their knowledge it was the first demonstration of Spectre on an open-source RISC-V processor. Because BOOM is RTL, every structure the attack uses can be watched, and a mitigation can be built and measured in area and clock speed as well as performance.

Their bounds check bypass follows the gadget of this chapter, with adjustments for the core:

- **The predictor.** BOOM's backing predictor was a GShare with 4096 counters and 23 bits of global history; the attack trained it with 6 rounds of in-bounds calls.
- **The window.** Their configuration had no slow DRAM behind the L1 cache (memory answered at L2 latency), so a cache miss on the bound would not hold the branch long. They made the branch depend on a chain of floating-point divides instead, a slow computation that serves the same purpose as a slow load.
- **The flush.** BOOM had no instruction like `clflush`, so the attacker evicts a line by reading addresses in the same set. BOOM's L1 has 8 ways and random replacement; the attack reads $4 \times 8 = 32$ conflicting addresses. If each read misses and replaces a way chosen uniformly at random, it evicts the target with probability $1/8$, so the target survives all of them with probability $(7/8)^{32} \approx 0.014$, an eviction rate of about 99%, the figure the authors give.
- **The receiver.** Flush+Reload over the attacker's array with a hit threshold of 50 cycles, repeated 10 times per byte.

The core ran in FireSim, a cycle-accurate simulator that runs the RTL on FPGAs. Leaking one byte took 884,485 cycles, which the authors convert into rates at a 100 MHz and a 3.2 GHz clock:

$$
\begin{aligned}
\frac{100 \times 10^{6}}{884485} &\approx 113 \text{ B/s},\\
\frac{3.2 \times 10^{9}}{884485} &\approx 3618 \text{ B/s}.
\end{aligned}
$$

The 3.2 GHz figure is the authors' projection with the cycle count per byte unchanged; taken at face value it is a few kilobytes per second, the same order as the native demonstration of Kocher et al.

![A simplified BOOM pipeline. Fetch holds the next-line predictor and the GShare backing predictor with 4096 counters, followed by decode and rename, the issue queues, execution with the floating-point divider, and the load-store unit, which reads the 8-way L1 data cache. Between the L1 and the L2 sit 4 miss-status holding registers, each with one line buffer, the L0 speculation buffer. A dashed arrow from the point of no return in the reorder buffer to the MSHRs shows that a refilled line enters the L1 only after its load passes that point.](figures/boom.svg)

*Figure 6. Where the attack and the defence sit in BOOM. The training targets the GShare counters, the window comes from the divider, and the speculation buffer sits in the miss-status holding registers.*

**The mitigation.** The authors treated the cache's tag and data arrays as architectural state: only loads that will commit may change them. They gave each of BOOM's 4 miss-status holding registers (MSHRs, the entries that track outstanding misses) a line buffer, a 4-entry "L0 speculation buffer". A refill goes into the buffer and can be forwarded to the waiting load at once, but enters the L1 only when the load passes a "point of no return" in the reorder buffer, after which it is certain to commit. A squashed load's buffered line is dropped, so the transmit load of a mispredicted path leaves the cache unchanged, and both replicated attacks stopped leaking.

The costs they measured were small but not zero. Dhrystone ran 2% faster (2216 against 2176 Dhrystones per second), which the authors attribute to refill data being forwarded earlier and old lines staying usable until the refill commits. Synthesis in a 45 nm process showed 2.5% more area and a 0.36% lower clock frequency, mostly for the four 512-bit line buffers. Microbenchmarks that kept the MSHRs busy slowed down; in the worst one, a load that had to be reissued after its speculative MSHR entry was evicted took 67 cycles instead of 48. The authors called the design preliminary. It hides the cache footprint of speculative loads and nothing else. The authors place it beside two earlier proposals that also hide speculative fills in buffers, InvisiSpec and SafeSpec; all three are treated together in [the hardware defences chapter](/hardware-defences-against-speculation).

> [!REALRUN] On a real machine
> RISC-V GCC turns the victim function of this chapter into the three parts of the gadget. Compiled at `-O2` for 64-bit RISC-V, it becomes:
>
> ```text output-of="victim_rv"
> victim:
>         lwu     a4,.LANCHOR0
>         lla     a5,.LANCHOR0
>         bleu    a4,a0,.L3
>         add     a5,a5,a0
>         lbu     a0,8(a5)
>         lla     a5,array2
>         slliw   a4,a0,8
>         add     a5,a5,a4
>         lbu     a5,0(a5)
>         sb      a5,.LANCHOR1,a4
>         ret
> .L3:
>         li      a0,-1
>         ret
> ```
>
> The bound is loaded with `lwu` (the compiler placed `array1_size` at the start of a block of data, with `array1` 8 bytes after it), the check is a single `bleu` that jumps away when `array1_size <= x`, the access is the first `lbu`, the multiplication by 256 is `slliw` by 8, and the transmit is the second `lbu`. A core that predicts the `bleu` as not taken runs both loads before the bound arrives.

<Quiz id="q7" />

## Why software must change {#software}

Kocher et al. reproduced the attack on Intel Ivy Bridge, Haswell and Skylake processors, on AMD Ryzen, and on Samsung and Qualcomm processors with Arm cores, and their unoptimised native demonstration read about 10 KB per second on a laptop. Branch prediction across bounds checks is part of every fast processor, so the problem could not be fixed by a microcode update that switched one feature off.

The deeper reason is a broken assumption. Instruction set manuals describe what a program computes, and a bounds check is correct under that description. Spectre v1 shows that the microarchitecture also computes things the program never asked for, on paths the program never takes, and leaves traces of them in shared state. Three consequences follow for software:

- **Every bounds check on an untrusted index is a candidate.** A check matters if it guards a load at an attacker-influenced address followed by a load or branch that depends on the loaded value. Kernels, hypervisors, browsers and interpreters are full of such checks.
- **The compiler cannot decide alone.** It does not know which values are attacker-controlled or secret, and it was built to remove checks it can prove redundant, which is unsafe for speculative paths. Protection must be requested, by annotations, by hardened library helpers, or by a compiler mode that hardens every load at a measured cost.
- **Isolation inside one address space does not hold.** A JavaScript engine that checks every array index can still be made to read memory of its own process transiently. Browsers responded by putting sites in separate processes and by coarsening the timers that scripts use.

Hardware can shrink the problem, as the BOOM buffer shows, but processors already in use keep their behaviour, so the burden fell first on software. The defences, and how much they cost, are [the next chapter](/spectre-v1-mitigations).

**A last exercise.** An interviewer gives you this code and asks whether it is a Spectre v1 gadget, and what you would need to know to be sure.

$$
\texttt{if (i < n) total += table[i];}
$$

> [!SOLUTION] Show solution
>
> 1. Find the check: `i < n` is a conditional branch on an index. If `i` comes from an untrusted caller and `n` may be slow to load, the branch can be mispredicted with a long window.
> 2. Find the access: `table[i]` is a load at an address the caller controls, so transiently it can read any byte reachable from `table`.
> 3. Look for a transmit: the loaded value is only added to `total`. No later load address and no branch depends on it inside the window, so the value never reaches the cache state. This code alone has an access but no transmit.
> 4. What would change the answer: if `total` were later used as an index (for example `out[total & 255]`) or tested by a branch before the check resolves, the pattern would be complete. A value read transiently can also leak through other channels than the cache, such as port contention or a secret-dependent branch, so the safe position for code that handles secrets is to treat any out-of-bounds transient read as a leak risk.

<Quiz id="q8" />

## Sources {#sources}

- Kocher, Horn, Fogh, Genkin, Gruss, Haas, Hamburg, Lipp, Mangard, Prescher, Schwarz and Yarom, "Spectre Attacks: Exploiting Speculative Execution", IEEE Symposium on Security and Privacy, 2019.
- Kiriansky and Waldspurger, "Speculative Buffer Overflows: Attacks and Defenses", arXiv preprint, 2018.
- Gonzalez, Korpan, Zhao, Younis and Asanović, "Replicating and Mitigating Spectre Attacks on a Open Source RISC-V Microarchitecture", Third Workshop on Computer Architecture Research with RISC-V (CARRV), 2019.
- Canella, Van Bulck, Schwarz, Lipp, von Berg, Ortner, Piessens, Evtyushkin and Gruss, "A Systematic Evaluation of Transient Execution Attacks and Defenses", USENIX Security Symposium, 2019.
