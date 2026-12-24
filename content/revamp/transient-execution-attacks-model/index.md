---
title: "Transient Execution Attacks: The Model, the Covert Channel and the Spectre/Meltdown Taxonomy"
slug: "transient-execution-attacks-model"
date: "2026-12-24"
updated: "2026-12-24"
description: "Every transient execution attack follows the same five steps: set up, trigger, access, transmit and receive. This chapter runs both kinds, Spectre-type and Meltdown-type, on a small simulated core, explains why the cache is the usual covert channel, places the named variants in the classification tree of Canella et al., and maps each class of defence onto the step it breaks."
tags: [hardware-security, transient-execution, spectre, meltdown, covert-channels, taxonomy, speculative-execution]
series: "hardware-security"
series_order: 86
teaches: [hws-transient-execution-attack, hws-transmit-and-receive, hws-spectre-vs-meltdown-class, hws-transient-taxonomy-tree]
mentions: [hws-transient-window, hws-what-squash-does-not-undo, hws-flush-reload]
prerequisites: [system-level-timing-channels, out-of-order-execution-for-attackers]
merged_from: []
---

On 3 January 2018 two papers, Spectre and Meltdown, were released together. Within a year there were many more attacks with names such as Variant 1.1, Variant 3a, Foreshadow and LazyFP, and the names said little about how the attacks differed or which defence stopped which. All of them rest on the same fact: a processor executes instructions that it later throws away, and the throwing away restores registers and memory but leaves the caches and other internal state as the discarded instructions left them.

This chapter builds the general model before Part X takes the attacks one at a time. It splits every attack into five steps, runs a Spectre-type and a Meltdown-type attack step by step on a small simulated core, explains why the cache is the usual channel for carrying the secret out, and places the named variants in the classification tree that Canella and colleagues published at USENIX Security in 2019. It ends with the classes of defence, each mapped onto the step it breaks, tried on the same model. Every experiment runs on the chapter's Python model; nothing here touches a real processor.

**Prerequisites:** [what a squash restores and what it leaves](/out-of-order-execution-for-attackers#squash), [how long the transient window lasts](/out-of-order-execution-for-attackers#window), [faults taken at retirement](/out-of-order-execution-for-attackers#faults), [Flush+Reload](/flush-reload#cycle) and [covert channels](/side-channel-fundamentals#covert).

## What makes an attack transient {#definition}

An out-of-order core runs ahead of the instruction it is about to commit. When a guess turns out wrong, or an older instruction faults, the core squashes every younger instruction. Instructions that executed but were squashed are called **transient instructions**: in the words of Canella and colleagues, first they are, and then they vanish. As the out-of-order chapter showed, the squash restores the [architectural state exactly](/out-of-order-execution-for-attackers#squash), and it does not undo cache fills, TLB entries or predictor updates.

> [!DEFINITION] Transient execution attack
> An attack that makes a processor execute transient instructions which read data the program is not supposed to reach, encode that data in microarchitectural state the squash does not restore, and then recover it with ordinary, architecturally committed code, usually by timing memory accesses.

Three things separate these attacks from the cache attacks of Part IX.

First, the leaking access never happens in the program's committed execution. A [T-table lookup](/cache-attack-classes) leaks because the victim really indexes a table with key bits, and constant-time code removes that access. In a transient attack the victim's code can be correct and constant-time, and the secret-dependent access exists only on a path the core executed by mistake.

Second, the code that encodes the secret is chosen by the attacker. In Meltdown the attacker writes it; in Spectre the attacker picks a fragment of the victim's code, called a gadget, and steers the core into running it. The sender therefore cooperates with the receiver, which makes the channel a [covert channel](/side-channel-fundamentals#covert) even though the victim cooperates with nobody. Xiong and Szefer use this argument in their survey of transient execution attacks (ACM Computing Surveys, 2021).

Third, the target is usually memory the attacker may not read at all: another process, the kernel, an enclave or the rest of a browser. A classic timing attack learns something about a computation; a transient attack reads data across an isolation boundary.

A small example makes this concrete. A victim function reads one byte of a 16-byte public array and uses it to pick a slot of a probe array:

```c title="victim.c"
#include <stdio.h>

unsigned char array[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
unsigned char probe[16 * 512];
unsigned bound = 16;

int victim(unsigned x) {
    if (x < bound)                      /* the check */
        return probe[array[x] * 512];   /* access, then a load chosen by the byte */
    return -1;
}

int main(void) {
    unsigned tries[] = {3, 15, 16, 100};
    for (int i = 0; i < 4; i++)
        printf("victim(%u) returns %d\n", tries[i], victim(tries[i]));
    return 0;
}
```

Compiled and run, it prints that `victim(3)` and `victim(15)` return 0, while `victim(16)` and `victim(100)` return -1. Architecturally the function is safe: for $x = 100$ it reads nothing. In the chapter's model, the array sits at address 1000 and a secret byte with the value 11 sits at address 1100, so `array[100]` would be the secret. If the core guesses that the check passes, it reads the byte at $1000 + 100 = 1100$ and loads probe slot 11, at offset $11 \times 512 = 5632$ in the probe array, before the check resolves. With the probe array at address 8192 that is address 13824, which lies in cache line $13824 / 64 = 216$.

<Quiz id="q1" />

## The five steps {#five-steps}

Canella and colleagues observed that every transient execution attack they studied follows one abstract flow. This chapter writes that flow as five steps, and Figure 1 places them on a time line.

![Five boxes from top to bottom. Step 1, set up, and step 5, receive, are committed code; step 2, trigger, step 3, access, and step 4, transmit, are transient. A dashed squash line, labelled registers restored, cache kept, separates step 4 from step 5. A column on the right follows the cache: probe line 216 is out of the cache at set up, the secret is cached at access, line 216 is in after transmit, and it is still in, a hit, when the receiver reloads it.](figures/five-steps.svg)

*Figure 1. The five steps. Steps 2 to 4 run transiently and are squashed; the cache line filled in step 4 survives into step 5.*

1. **Set up.** Bring the microarchitecture into a known state. The attacker empties the probe array from the cache, makes the instruction that ends the window slow (for example by evicting the bound from the cache), and, for Spectre-type attacks, trains a predictor so that it will guess wrong.
2. **Trigger.** Make the core start executing instructions that will be squashed: a mispredicted branch, or a load that will fault.
3. **Access.** A transient load reads the secret.
4. **Transmit.** A transient instruction whose address or behaviour depends on the secret changes microarchitectural state: here, a load from probe slot $v$ for secret value $v$.
5. **Receive.** After the squash, committed code measures that state and turns it back into the value: here, by timing a load from every probe slot.

Steps 2 to 4 must all fit before the squash. The model has two load latencies, 4 cycles for a cached line and 200 for a line from DRAM, one 2-bit counter that predicts the bounds check, and a single switch per defence. Its heart is the race inside the transient chain, shown below: the access load issues, its value arrives after the load latency, and the transmit load issues one cycle later only if that is still before the squash. `load` returns the latency of a load (4 or 200) and fills its line, `squash` is the cycle of the squash, and multiplying the value by 512 is the same as shifting it left by 9 bits.

```python id="specsim-chain"
    def _chain(self, t, addr, squash, what, value=None):
        """access (one load) -> shift by 9 -> transmit (one load); squash = cycle of the squash, or None."""
        if squash is not None and t >= squash:
            return
        v = self.mem.get(addr, 0) if value is None else value
        ready = t + self.load(addr, transient=squash is not None)
        self.log.append((t, 'access: load %s' % what))
        if squash is not None and ready + 1 >= squash:
            return
        self.load(PROBE + v * STRIDE, transient=squash is not None)
        self.log.append((ready + 1, 'transmit: load probe slot %d (line %d)' % (v, (PROBE + v * STRIDE) // LINE)))
```

<details><summary>Full program</summary>

```python title="specsim.py"
"""A toy speculative core for the transient-execution model chapter. It is a simulation of no real processor.

The core runs one trigger instruction and the transient instructions behind it. A Spectre-type trigger is the
bounds-check branch of a victim function, predicted by one 2-bit counter. A Meltdown-type trigger is a user-mode
load from a supervisor-only page, whose fault is taken when the load retires. A squash restores the registers
and leaves the cache as it is. Each defence is a switch.
"""
HIT, MISS = 4, 200                  # load latency in cycles: line cached, line fetched from DRAM
LINE = 64                           # bytes per cache line
PROBE, STRIDE, SLOTS = 8192, 512, 16    # the probe array: 16 slots, 512 bytes apart
ARRAY, BOUND, SECRET = 1000, 2000, 1100  # victim: 16 public bytes, the word holding 16, a secret byte
KERNEL = 5000                       # a byte on a supervisor-only page
RETIRE = 202                        # cycle in which the faulting load reaches the head of the ROB
THRESHOLD = 100                     # the receiver calls a reload of at most 100 cycles a hit
DEFENCES = ('fence', 'zero_on_fault', 'unmap_kernel', 'invisible', 'flush_predictor')


class Machine:
    def __init__(self, secret=11, **defence):
        self.mem = {BOUND: 16, SECRET: secret, KERNEL: secret}
        self.mem.update({ARRAY + i: i for i in range(16)})
        self.cache = set()                  # cached line numbers
        self.ctr = 1                        # 2-bit counter of the bounds check: 2 or 3 predicts "in bounds"
        self.space = 'victim'               # which address space runs now
        self.d = {name: defence.get(name, False) for name in DEFENCES}
        self.log = []

    def load(self, addr, transient=False):
        """Return the latency; fill the line unless the load is transient and speculation is invisible."""
        lat = HIT if addr // LINE in self.cache else MISS
        if not (transient and self.d['invisible']):
            self.cache.add(addr // LINE)
        return lat

    def enter(self, space):
        if space != self.space and self.d['flush_predictor']:
            self.ctr = 1                    # predictor state is cleared on an address-space switch
        self.space = space

    def train(self, calls, space):
        """Branches that resolve 'in bounds' at the bounds check's predictor entry, run in `space`."""
        for _ in range(calls):
            self.enter(space)
            self.ctr = min(3, self.ctr + 1)

    def victim(self, x):
        """if (x < 16) y = probe[array[x] * 512]; the bound is read from memory first."""
        self.enter('victim')
        resolve = self.load(BOUND) + 1
        guess, inb = self.ctr >= 2, x < self.mem[BOUND]
        self.log = [(0, 'trigger: bounds check predicted %s, bound arrives in cycle %d'
                     % ('in bounds' if guess else 'out of bounds', resolve - 1))]
        if guess:
            start = resolve if self.d['fence'] else 1
            self._chain(start, ARRAY + x, None if inb else resolve, 'array[%d]' % x)
        if guess != inb:
            self.log.append((resolve, 'branch resolves: x = %d is out of bounds, squash' % x))
        self.ctr = min(3, self.ctr + 1) if inb else max(0, self.ctr - 1)

    def kernel_read(self):
        """The attacker's own code: v = *kernel_byte; touch probe[v * 512]. The fault is taken at retirement."""
        self.enter('attacker')
        self.log = [(1, 'trigger: user load of the supervisor-only byte at %d' % KERNEL)]
        if self.d['unmap_kernel']:
            self.log.append((1, 'no translation for address %d: nothing to forward' % KERNEL))
        else:
            self._chain(1, KERNEL, RETIRE, 'kernel byte', value=0 if self.d['zero_on_fault'] else None)
        self.log.append((RETIRE, 'load retires with a fault: squash'))

    def _chain(self, t, addr, squash, what, value=None):
        """access (one load) -> shift by 9 -> transmit (one load); squash = cycle of the squash, or None."""
        if squash is not None and t >= squash:
            return
        v = self.mem.get(addr, 0) if value is None else value
        ready = t + self.load(addr, transient=squash is not None)
        self.log.append((t, 'access: load %s' % what))
        if squash is not None and ready + 1 >= squash:
            return
        self.load(PROBE + v * STRIDE, transient=squash is not None)
        self.log.append((ready + 1, 'transmit: load probe slot %d (line %d)' % (v, (PROBE + v * STRIDE) // LINE)))

    def flush_probe(self):
        for s in range(SLOTS):
            self.cache.discard((PROBE + s * STRIDE) // LINE)


def reload_times(m):
    """The receiver's reload step: time every probe slot (a reload fills the line)."""
    return [m.load(PROBE + s * STRIDE) for s in range(SLOTS)]


def decode(times):
    return [s for s, t in enumerate(times) if t <= THRESHOLD]
```

</details>

The attack programs follow the five steps line by line.

```python id="five-steps-attacks"
from specsim import Machine, reload_times, decode, ARRAY, BOUND, SECRET, KERNEL, LINE


def spectre(**defence):
    m = Machine(**defence)
    for x in range(4):
        m.victim(x)                     # 1 set up: four in-bounds calls train the counter
    m.flush_probe()                     #   empty the probe array
    m.cache.discard(BOUND // LINE)      #   evict the bound, so the check is slow
    m.load(SECRET)                      #   the victim used its secret recently
    m.victim(SECRET - ARRAY)            # 2-4 trigger, access, transmit: x = 100
    return m, reload_times(m)           # 5 receive: time every probe slot


def meltdown(**defence):
    m = Machine(**defence)
    m.flush_probe()                     # 1 set up: empty the probe array
    m.load(KERNEL)                      #   the kernel used the byte recently
    m.kernel_read()                     # 2-4 trigger, access, transmit
    return m, reload_times(m)           # 5 receive
```

<details><summary>Full program</summary>

```python title="five_steps.py"
from specsim import Machine, reload_times, decode, ARRAY, BOUND, SECRET, KERNEL, LINE


def spectre(**defence):
    m = Machine(**defence)
    for x in range(4):
        m.victim(x)                     # 1 set up: four in-bounds calls train the counter
    m.flush_probe()                     #   empty the probe array
    m.cache.discard(BOUND // LINE)      #   evict the bound, so the check is slow
    m.load(SECRET)                      #   the victim used its secret recently
    m.victim(SECRET - ARRAY)            # 2-4 trigger, access, transmit: x = 100
    return m, reload_times(m)           # 5 receive: time every probe slot


def meltdown(**defence):
    m = Machine(**defence)
    m.flush_probe()                     # 1 set up: empty the probe array
    m.load(KERNEL)                      #   the kernel used the byte recently
    m.kernel_read()                     # 2-4 trigger, access, transmit
    return m, reload_times(m)           # 5 receive


if __name__ == '__main__':
    for name, attack in (('Spectre-type', spectre), ('Meltdown-type', meltdown)):
        m, times = attack()
        print(name)
        for t, what in m.log:
            print(f'  cycle {t:3}: {what}')
        fast = decode(times)
        print(f'  receive: slot {fast[0]} reloads in {times[fast[0]]} cycles,'
              f' the other {len(times) - 1} in {max(times)}')
```

</details>

```text output-of="five_steps"
Spectre-type
  cycle   0: trigger: bounds check predicted in bounds, bound arrives in cycle 200
  cycle   1: access: load array[100]
  cycle   6: transmit: load probe slot 11 (line 216)
  cycle 201: branch resolves: x = 100 is out of bounds, squash
  receive: slot 11 reloads in 4 cycles, the other 15 in 200
Meltdown-type
  cycle   1: trigger: user load of the supervisor-only byte at 5000
  cycle   1: access: load kernel byte
  cycle   6: transmit: load probe slot 11 (line 216)
  cycle 202: load retires with a fault: squash
  receive: slot 11 reloads in 4 cycles, the other 15 in 200
```

In the Spectre-type run the four in-bounds calls move the counter from 1 to 3, so the check with $x = 100$ is predicted in bounds. The bound was evicted, so it arrives in cycle 200 and the branch resolves in cycle 201. Meanwhile the access issues in cycle 1, the secret arrives from the cache 4 cycles later, and the transmit load for slot 11 issues in cycle 6, which is 195 cycles before the squash. The squash restores the registers; line 216 stays requested and arrives anyway. The receiver finds one fast slot, and its number is the secret.

The Meltdown-type run has no branch and no training. The trigger is the load itself, a user-mode read of a supervisor-only byte. The permission check fails, but the fault is taken only when the load retires. In the model that is cycle 202, a fixed stand-in for older instructions still in flight, and the core forwards the byte to its dependents in the meantime. The rest of the chain is identical: the same slot, the same line, the same receiver.

Figure 2 draws the Spectre-type run on a cycle axis, together with the case in which the attack fails.

![Two time lines on a cycle axis. In the upper one, the bound misses: access at cycle 1, data at cycle 5, transmit at cycle 6, squash at cycle 201, and line 216 arrives at cycle 206, after the squash. In the lower one, the bound is cached: it arrives at cycle 4, the branch resolves and squashes at cycle 5, and the transmit that would have issued at cycle 6 never issues.](figures/window.svg)

*Figure 2. The window decides. With the bound evicted, the transmit issues 195 cycles before the squash. With the bound cached, the squash comes in cycle 5 and the transmit never issues.*

The condition for a leak is that the whole chain fits: the transmit issues in cycle $1 + 4 + 1 = 6$, so the squash must come later than cycle 6. A cached bound resolves in cycle $4 + 1 = 5$ and stops the attack; an evicted bound resolves in cycle $200 + 1 = 201$. This is why step 1 makes the window long, and why, in the model, the secret must already be cached: a secret fetched from DRAM would arrive in cycle $1 + 200 = 201$, too late for its transmit to issue.

**Other ways to cut the same attack.** Canella and colleagues draw the attack in five phases too, but cut it differently: they merge access and transmit into one phase in which "transient instructions encode unauthorized data", and count the retirement of the trigger and the squash as a phase of its own. Xiong and Szefer use three phases: setup, transient execution and decoding. The table lines up the three.

| This chapter | Canella et al. | Xiong and Szefer |
|:--|:--|:--|
| 1 Set up | 1 Prepare | Setup |
| 2 Trigger | 2 Execute trigger | Transient execution |
| 3 Access, 4 Transmit | 3 Encode | Transient execution |
| (squash) | 4 Retire and flush | Transient execution |
| 5 Receive | 5 Reconstruct | Decoding |

Xiong and Szefer also ask who runs each of their three phases. Each can be run by the attacker's code or by the victim's code, which gives $2^3 = 8$ scenarios. In Spectre the victim runs the transient phase, because the gadget is the victim's own code; in Meltdown the attacker runs all three.

<Quiz id="q2" />

## The covert channel and why it is usually the cache {#channel}

The transient instructions in step 4 cannot leave a value in a register or in memory: the squash undoes both. Whatever carries the secret out has to meet four conditions.

1. **It survives the squash.** The squash restores the architectural state and only the internal structures it needs for correctness.
2. **One transient instruction can set it.** The window is short, and the sender is often a gadget the attacker did not write.
3. **Committed code can read it later.** The receiver runs after the squash, with an ordinary timer.
4. **It can be reset cheaply** before the next round.

The data cache meets all four. Every load fills a line as a side effect, and the fill survives the squash. A hit and a miss differ by 196 cycles in the model and by more than a hundred cycles on real machines, which a [cycle counter](/timing-as-a-signal-and-cycle-counters#reading-time) separates easily. A [flush instruction or an eviction](/caches-for-attackers#flush) resets it. And the address of the transmit load can carry many bits at once: one slot per possible value.

**Encoding.** To send a byte in one round, the transmit load uses one of 256 slots. The slots must not share a line, and they should be far enough apart that a prefetcher does not pull in the neighbours of the slot that was touched. The Meltdown paper multiplies the secret byte by the page size, 4096 bytes, for exactly that reason, so its probe array is $256 \times 4096$ bytes, which is 1024 KiB. The model uses 16 slots 512 bytes apart, an array of $16 \times 512 = 8192$ bytes that encodes a 4-bit value.

**Receiving.** The receiver times a load from every slot. In the runs above, 15 slots cost 200 cycles and slot 11 costs 4, so one round of reloading takes $15 \times 200 + 4 = 3004$ cycles. When the attacker owns the probe array, as in Meltdown, or shares an address space with the victim, as JavaScript does with the browser that runs it, this is [Flush+Reload](/flush-reload#cycle) on the attacker's own memory and needs no shared pages; in JavaScript, which has no flush instruction, the receiver evicts the lines instead (Evict+Reload). Across processes without shared memory, the receiver can use [Prime+Probe](/evict-time-and-prime-probe) on the sets that the slots map to.

Lipp and colleagues report that their Meltdown implementation read kernel memory at 503 KB/s with an error rate of 0.02% when it suppressed the fault with Intel's transactional memory, and at 123 KB/s with an error rate of 0.03% when it caught the fault with a signal handler. Both rates were measured on an Intel Core i7-6700K, a Skylake desktop processor.

**Other channels.** Kocher and colleagues pointed out that the cache is the most convenient channel but far from the only one: transient instructions also change the state of the branch predictor, the TLB, DRAM row buffers and the occupancy of execution units. Xiong and Szefer sort the channels into two kinds.

- **Persistent channels** keep a state change after the sender stops: cache tags and replacement state, the TLB, branch predictor tables. A special case is the power state of the upper half of the AVX2 unit, which stays on for about 1 ms after a transient AVX2 instruction uses it. NetSpectre (Schwarz and colleagues, ESORICS 2019) used that channel, alongside a cache channel, to leak memory over a network.
- **Volatile channels** exist only while sender and receiver run at the same time, through contention for a shared resource such as execution ports. SMoTherSpectre (Bhattacharyya and colleagues, CCS 2019) measured port contention from a sibling hyperthread during the window. The receiver must run concurrently, and the [port-contention chapter](/beyond-the-cache-core-timing-channels#portsmash) explains how it measures.

The consequence matters for defence. A countermeasure that closes the cache channel leaves the attack intact with another channel. Canella and colleagues criticise exactly this: many early defences targeted one covert channel instead of the transient execution that feeds it.

## Spectre-type and Meltdown-type {#two-types}

Canella and colleagues classify an attack by the cause of its transient execution, steps 1 and 2, and deliberately ignore the channel used in steps 4 and 5. That gives the first and most important split.

**Spectre-type** attacks get their transient instructions from a misprediction: a conditional branch direction, a branch target, a return address, or a predicted absence of dependence between a store and a load. The transient instructions run with the victim's own permissions and compute on data the victim is architecturally allowed to read, such as the secret at address 1100, which lies in the victim's own address space. What they bypass is a policy written in software: a bounds check, the shape of calls and returns, a store that was supposed to overwrite a stale value. The attacker needs the victim to contain a suitable gadget and steers the core into running it, much like a confused deputy that holds rights the attacker lacks.

**Meltdown-type** attacks get their transient instructions from a fault. The faulting load returns, during the window, data that the attacker's own code may not read, and the attacker writes the transient instructions that use it. What they bypass is isolation enforced by hardware: the user/supervisor bit, the present bit, a protection key.

The two need different defences. A Spectre-type attack involves no fault, so a processor that hands a dummy value to the dependents of a faulting load does nothing against it. Such a change is enough to stop the Meltdown leak in silicon: [AMD processors behave this way](/meltdown-and-fault-based-transients#which-cores), and Intel processors from Whiskey Lake onwards advertise it as resistance to rogue data cache loads. Conversely, a fence that the victim's compiler places after its bounds check does nothing against Meltdown, because the attacker's code contains no such fence. Canella and colleagues add that executing past a fault is necessary but not sufficient for Meltdown: the core must also forward the forbidden data, which is a design choice the vendor can change.

The Meltdown attacker also has to survive the fault it causes. It can install a signal handler, suppress the fault inside a hardware transaction, or put the faulting load on the wrong side of a mispredicted branch, so that the fault itself is transient and never delivered.

> [!TIP] Spectre and Meltdown in one minute
> Both run instructions that are later squashed and send a secret out through the cache. Spectre gets its transient instructions from a mispredicted branch or dependence, and tricks the victim into reading its own data, which it may legally read, past a software check. Meltdown gets them from a faulting load, and lets the attacker's code read data that the hardware should have refused. Spectre needs changes in software, predictors or speculation itself; Meltdown is fixed by not forwarding data from a faulting load, or by unmapping the data so there is nothing to forward.

<Quiz id="q4" />

## The classification tree {#taxonomy}

The tree of Canella and colleagues starts with one question: is the transient cause a prediction or a fault? Each half then has its own levels.

**The Spectre half.** The first level names the predictor that guessed wrong.

- **Spectre-PHT** abuses the pattern history table that predicts the direction of conditional branches. The [Spectre v1 chapter](/spectre-bounds-check-bypass) builds it in full.
- **Spectre-BTB** abuses the branch target buffer, which predicts where indirect branches go. The [Spectre v2 chapter](/spectre-branch-target-injection-and-bhi#bti) covers it.
- **Spectre-RSB** abuses the return stack buffer, which predicts return addresses. The [return-speculation chapter](/spectre-returns-rsb-retbleed-inception#mismatch) covers it.
- **Spectre-STL** abuses the memory disambiguator, which predicts that a load does not depend on an older store whose address is still unknown (store-to-load). The [store bypass chapter](/speculative-store-bypass#gadget) covers it.

The second level, for the three predictors that learn from branch history, is the **mistraining strategy**. Predictors are [indexed by some bits of the branch address and shared](/branch-predictors-for-attackers#sharing), so there are two independent choices. The attacker can train from inside the victim's address space or from another one (same-address-space, SA, or cross-address-space, CA). And it can train with a branch at the victim branch's own virtual address (in-place, IP: the victim branch itself, or, from another process, a shadow branch placed at the same virtual address) or with a branch at a different but congruent address, one whose index bits match (out-of-place, OP). The model's Spectre-type run is PHT-SA-IP: the four training calls run the victim's own branch in the victim's own address space. Spectre-STL has no second level, because the disambiguator is not a branch predictor trained by branch history. The Spectre half therefore has $3 \times 4 + 1 = 13$ leaves, shown in Figure 3.

![The Spectre half of the classification tree, drawn top to bottom. The root, Spectre-type (prediction), has four children: Spectre-PHT, Spectre-BTB, Spectre-RSB and Spectre-STL. Each of the first three has four leaves named after the mistraining strategy: SA-IP, SA-OP, CA-IP and CA-OP, where SA is same address space, CA cross address space, IP in place and OP out of place. Common names sit beside the leaves: Variant 1 and 1.1 at PHT-SA-IP, Variant 2 at BTB-CA-OP, ret2spec and SpectreRSB at the RSB leaves, Variant 4 at Spectre-STL. Four leaves are marked as first shown by Canella et al.: PHT-SA-OP, PHT-CA-IP, PHT-CA-OP and BTB-SA-IP.](figures/spectre-tree.svg)

*Figure 3. The Spectre half of the tree, with the common names. A star marks the mistraining strategies first shown by Canella et al.*

The systematic names exposed gaps. Four of the leaves had not been explored before, and Canella and colleagues demonstrated all four: PHT-SA-OP, PHT-CA-IP, PHT-CA-OP and BTB-SA-IP. The strategy matters for defences: a defence that flushes the predictors when the operating system switches between processes stops cross-address-space training and does nothing against SA strategies.

**The Meltdown half.** The first level names the exception that the trigger raises. Intel divides exceptions into faults, traps and aborts. Every Meltdown-type attack in the 2019 tree used a fault, and Canella and colleagues found no leak after traps or aborts; later attacks also exploit microcode assists (see the callout below). A fault is detected while its instruction executes but delivered only when the instruction retires, which leaves a window; a trap is reported after its instruction has completed. For page faults a second level names the page-table bit that was violated.

- **Meltdown-US** reads supervisor-only memory from user mode: the original Meltdown, also called Variant 3.
- **Meltdown-P** reads, from the L1 cache, the physical address named by a page-table entry whose present bit is clear: Foreshadow against SGX enclaves and its generalisation Foreshadow-NG against operating systems and hypervisors, also called L1 Terminal Fault.
- **Meltdown-RW** writes transiently to read-only memory. It was first published as "Spectre Variant 1.2", but its cause is a page fault, so it belongs in this half.
- **Meltdown-PK** bypasses Intel's memory protection keys, first shown by Canella and colleagues.
- **Meltdown-GP** reads a privileged system register, which raises a general protection fault: Variant 3a.
- **Meltdown-NM** reads the floating-point registers of another process while the operating system switches them lazily: LazyFP.
- **Meltdown-BR** reads past an array bound checked by the x86 `bound` instruction or by MPX, which raise a bound-range-exceeded fault. Canella and colleagues showed the `bound` form, Meltdown-BND, on Intel and AMD, and argued that the MPX form, which earlier work had called a Spectre-type attack, involves no prediction at all.

The tree also records negative results: experiments that found no leak. Division by zero, alignment checks, invalid opcodes, stack-segment limits, non-executable pages and supervisor-mode access prevention produced no Meltdown effect on the processors tested (Meltdown-DE, -AC, -UD, -SS, -XD and -SM). Figure 4 draws the half with both kinds of leaf.

![The Meltdown half of the classification tree, drawn top to bottom. The root, Meltdown-type (fault), has children by exception: Meltdown-PF (page fault), Meltdown-GP, Meltdown-NM, Meltdown-BR, and the negative results Meltdown-DE, Meltdown-AC, Meltdown-UD and Meltdown-SS. Meltdown-PF has leaves by page-table bit: US (Meltdown, Variant 3), P (Foreshadow), RW (Variant 1.2), PK (new), and the negative results XD and SM. Meltdown-BR has leaves MPX and BND (new). GP is labelled Variant 3a and NM LazyFP. Negative results are drawn dashed.](figures/meltdown-tree.svg)

*Figure 4. The Meltdown half of the tree. Dashed boxes are negative results: no leak was found.*

The tree has [eight demonstrated Meltdown-type leaves](/meltdown-and-fault-based-transients#variants) and six negative ones. Two of the names show why the systematic scheme helps. "Variant 1.2" sounds like a Spectre variant but needs the Meltdown fix, and Meltdown-BR is a bounds check bypass like Spectre v1 but needs no predictor. A defender who goes by the common names picks the wrong defence for both.

> [!DEEPER] Going deeper
> The tree grew after 2019. The data-sampling attacks (RIDL, Fallout, ZombieLoad) also forward data to transient instructions after a fault, or after a microcode assist, an event in which the core replays a load in a slow path. They sit in the Meltdown half, and later versions of the tree add a level naming the buffer the data comes from: the L1 cache, the line fill buffer, the store buffer or a load port. The [data sampling chapter](/microarchitectural-data-sampling) covers them. [Load value injection](/load-value-injection) runs the Meltdown mechanism in the opposite direction: the attacker plants a value in such a buffer and the victim's faulting load picks it up transiently, so the attacker controls the data the victim computes on. [Branch History Injection](/spectre-branch-target-injection-and-bhi#bhi) sits in the Spectre-BTB leaves. Among the later return attacks, [Retbleed](/spectre-returns-rsb-retbleed-inception#retbleed) also lands in Spectre-BTB, because it makes returns fall back to the branch target buffer, while Inception poisons return prediction itself; the [return-speculation chapter](/spectre-returns-rsb-retbleed-inception) sorts them.

<Quiz id="q5" />

<Quiz id="q6" />

## Defences mapped onto the five steps {#defences}

Every step of the model is a place to break the attack, and every published defence breaks at least one. Canella and colleagues sort Spectre defences into three classes: C1 mitigates or reduces the accuracy of the covert channel, C2 mitigates or aborts speculation when data may be reachable during transient execution, and C3 ensures that the secret cannot be reached. Meltdown defences fall into two classes: D1 keeps architecturally inaccessible data inaccessible to the microarchitecture, and D2 prevents the faults from happening. Figure 5 puts the classes on the steps.

![Five rows, one per step: set up, trigger, access, transmit and receive. For set up: predictor flushing or partitioning at address-space switches. For trigger: no speculation at all, and preventing the fault (D2). For access: fences and speculative load hardening (C2), index masking and process or site isolation (C3), page-table isolation and dummy values for faulting loads (D1). For transmit: invisible speculation (C1) and blocking speculative data from transmitters (C2). For receive: coarse timers and cache partitioning (C1).](figures/defences.svg)

*Figure 5. Defence classes on the five steps. The labels C1 to C3 and D1 to D2 are the classes of Canella et al.*

The model has one switch for each kind of defence, and the next program tries all of them on three attacks: the Spectre-type attack trained in place (PHT-SA-IP), the same attack trained by a congruent branch in another process (PHT-CA-OP), and the Meltdown-type attack (Meltdown-US). A dash means the receiver found no fast slot.

```python title="defences.py"
from specsim import Machine, reload_times, decode, DEFENCES, ARRAY, BOUND, SECRET, LINE
from five_steps import spectre, meltdown


def other_process(**defence):
    m = Machine(**defence)
    m.train(4, 'attacker')              # a congruent branch in the attacker's process
    m.flush_probe()
    m.load(SECRET)
    m.victim(SECRET - ARRAY)
    return m, reload_times(m)


print(f'{"defence":16}{"PHT-SA-IP":>10}{"PHT-CA-OP":>10}{"Meltdown-US":>12}')
for name in ('none',) + DEFENCES:
    switch = {} if name == 'none' else {name: True}
    got = [decode(attack(**switch)[1]) for attack in (spectre, other_process, meltdown)]
    print(f'{name:16}' + ''.join(f'{str(g[0]) if g else "-":>{w}}' for g, w in zip(got, (10, 10, 12))))

for fence in (False, True):             # the cost of the fence on a legal call
    m = Machine(fence=fence)
    for x in range(4):
        m.victim(x)
    m.cache.discard(BOUND // LINE)
    m.victim(3)
    print('fence' if fence else 'no fence', '-> in-bounds call sends its last load in cycle', m.log[-1][0])
```

```text output-of="defences"
defence          PHT-SA-IP PHT-CA-OP Meltdown-US
none                    11        11          11
fence                    -         -          11
zero_on_fault           11        11           0
unmap_kernel            11        11           -
invisible                -         -           -
flush_predictor         11         -          11
no fence -> in-bounds call sends its last load in cycle 6
fence -> in-bounds call sends its last load in cycle 206
```

Read the table step by step.

**Step 1, set up.** `flush_predictor` clears the counter whenever the address space changes. Real processors offer this for their indirect-branch predictors through [the barrier that x86 microcode updates added](/spectre-branch-target-injection-and-bhi#controls), and Xiong and Szefer survey designs that partition or flush every prediction unit. It stops PHT-CA-OP, whose training happened in another process, and leaves PHT-SA-IP untouched, because the victim's own in-bounds calls trained the counter after the last switch. Meltdown uses no predictor.

**Step 2, trigger.** Removing speculation entirely would stop every Spectre-type attack. Xiong and Szefer cite a measurement by the authors of InvisiSpec in which a fence after every branch slowed programs down by 88%, far too much to deploy. On the Meltdown side, D2 prevents the fault itself; SGX does this for enclave memory, where an illegal access reads a dummy value instead of faulting, and Foreshadow got around it by clearing the present bit so that a fault occurs again.

**Step 3, access.** `fence` places [a barrier](/spectre-v1-mitigations#barriers) after the bounds check, so the access waits until the branch resolves; this is what `lfence` on x86 and the `SB` barrier (or `DSB SY; ISB` on older cores) on Arm are used for; Arm's `CSDB` instead pairs with a conditional select to mask the index, much like [speculative load hardening](/spectre-v1-mitigations#slh), which achieves the same with a data dependence. It stops both Spectre-type rows and does nothing to Meltdown, whose code the attacker writes. The cost shows in the last two lines: a legal call whose bound misses sends its last load in cycle 6 without the fence and in cycle 206 with it, 200 cycles later, because it now waits for the bound. `zero_on_fault` passes 0 to the dependents of a faulting load. The receiver then sees slot 0, the dummy value, every time, and learns nothing about the kernel byte; the Spectre rows do not change, since nothing faults. `unmap_kernel` is [page-table isolation](/meltdown-and-fault-based-transients#kpti) (KPTI on Linux, from the KAISER design of Gruss and colleagues): user mode runs with page tables that do not map the kernel, so the load has no translation and there is no data to forward. Process and site isolation do the same for Spectre-type attacks in browsers by keeping secrets out of the attacker's address space (C3).

**Step 4, transmit.** `invisible` lets a transient load bring its data to the core without filling the cache until the load is known to be on the right path, as [InvisiSpec](/hardware-defences-against-speculation#invisispec) proposes; designs such as [NDA](/hardware-defences-against-speculation#nda) and [STT](/hardware-defences-against-speculation#stt) instead stop speculative data from reaching any instruction that could transmit it. In the model this is the only switch that stops all three attacks, because all three use the same transmit. Each has a measured cost. Xiong and Szefer quote 15.4% for InvisiSpec on SPEC CPU2017, 8.5% for STT against branch speculation and 14.5% against all transient execution, and 20% to 51% for NDA. A cache-only version also leaves the other channels open.

**Step 5, receive.** Browsers reduced the resolution of their timers in response to Spectre and Meltdown, and for a time disabled `SharedArrayBuffer`, from which a script can build a fine timer. A coarse timer slows the receiver down without blinding it. The program below gives the receiver a clock that ticks once every 256 cycles, more than the whole gap between a hit and a miss.

```python title="timer.py"
import random
from specsim import HIT, MISS, SLOTS

G, ROUNDS, SEED, SECRET = 256, 64, 2026, 11
rng = random.Random(SEED)


def coarse(t):
    """A clock that ticks every G cycles, read before and after an interval of t cycles."""
    phase = rng.randrange(G)
    return (phase + t) // G * G


ticks = [0] * SLOTS
for r in range(ROUNDS):
    reads = [coarse(HIT if s == SECRET else MISS) for s in range(SLOTS)]
    ticks = [n + (x > 0) for n, x in zip(ticks, reads)]
    if r == 0:
        print('round 1: slots that read 0 cycles:', [s for s, x in enumerate(reads) if x == 0])
others = [n for s, n in enumerate(ticks) if s != SECRET]
print(f'after {ROUNDS} rounds: slot {SECRET} saw a tick {ticks[SECRET]} times,'
      f' the others {min(others)} to {max(others)} times')
print('decoded slot:', min(range(SLOTS), key=lambda s: ticks[s]))
```

```text output-of="timer"
round 1: slots that read 0 cycles: [2, 8, 9, 11, 12, 14]
after 64 rounds: slot 11 saw a tick 2 times, the others 41 to 57 times
decoded slot: 11
```

A 4-cycle hit crosses a tick with probability $4 / 256 \approx 1.6\%$, and a 200-cycle miss with probability $200 / 256 \approx 78\%$. One round leaves six candidates, but over 64 rounds the slot that almost never sees a tick stands out. The receiver spent 64 rounds instead of one, and the timer did not stop it. This is why browsers paired coarse timers with site isolation, a step 3 defence.

The table makes the main lesson of Canella and colleagues visible: almost every defence covers one type of attack, or one mistraining strategy, and leaves the others. They also tested the deployed patches of 2019 by re-running their proofs of concept, and found that Meltdown-BND, Meltdown-MPX, Meltdown-RW and Meltdown-PK still worked on fully patched systems, because the patches addressed only attacks that cross a privilege level. A defence is evaluated in two ways: by running every known variant against it, which the taxonomy turns into a checklist, and by measuring its slowdown on standard benchmarks and on the workloads it hurts most, such as system-call-heavy programs for page-table isolation.

<Quiz id="q7" />

<Quiz id="q8" />

## Where the model stops {#limits}

The model predicts one branch with one counter, gives every load one of two latencies, has no prefetcher, no noise apart from the coarse timer, and forwards faulting data or not as a single switch. Real windows depend on the reorder buffer, the load queue and the miss-handling resources; real receivers fight noise and replacement policies; real predictors are indexed by address and history in ways that decide which mistraining strategies work. Each chapter of Part X takes one leaf or one group of leaves of the tree and adds the missing detail, starting with the leaf the model already ran: [Spectre-PHT and the bounds-check gadget](/spectre-bounds-check-bypass).

## Sources {#sources}

- Canella, Van Bulck, Schwarz, Lipp, von Berg, Ortner, Piessens, Evtyushkin and Gruss, "A Systematic Evaluation of Transient Execution Attacks and Defenses", USENIX Security Symposium, 2019.
- Kocher, Horn, Fogh, Genkin, Gruss, Haas, Hamburg, Lipp, Mangard, Prescher, Schwarz and Yarom, "Spectre Attacks: Exploiting Speculative Execution", IEEE Symposium on Security and Privacy, 2019.
- Lipp, Schwarz, Gruss, Prescher, Haas, Fogh, Horn, Mangard, Kocher, Genkin, Yarom and Hamburg, "Meltdown: Reading Kernel Memory from User Space", USENIX Security Symposium, 2018.
- Xiong and Szefer, "Survey of Transient Execution Attacks and Their Mitigations", ACM Computing Surveys 54(3), 2021.
- Schwarz, Schwarzl, Lipp, Masters and Gruss, "NetSpectre: Read Arbitrary Memory over Network", ESORICS, 2019.
- Bhattacharyya, Sandulescu, Neugschwandtner, Sorniotti, Falsafi, Payer and Kurmus, "SMoTherSpectre: Exploiting Speculative Execution through Port Contention", ACM CCS, 2019.
- Yan, Choi, Skarlatos, Morrison, Fletcher and Torrellas, "InvisiSpec: Making Speculative Execution Invisible in the Cache Hierarchy", MICRO, 2018.
- Gruss, Lipp, Schwarz, Fellner, Maurice and Mangard, "KASLR is Dead: Long Live KASLR", ESSoS, 2017 (the KAISER design).
