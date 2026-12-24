---
title: "Speculative Store Bypass (Spectre v4) and Predictive Store Forwarding"
slug: "speculative-store-bypass"
date: "2026-12-24"
updated: "2026-12-24"
description: "A load that runs ahead of an older store whose address is not yet known reads the value the store was about to overwrite. This chapter builds speculative store bypass on a simulated core, explains why sandboxes care, and works through the defence SSBD, its cost, and the related risk of AMD's predictive store forwarding."
tags: [hardware-security, spectre, spectre-v4, transient-execution, memory-disambiguation, ssbd, predictive-store-forwarding]
series: "hardware-security"
series_order: 91
teaches: [hws-speculative-store-bypass, hws-ssbd, hws-predictive-store-forwarding-risk]
mentions: [hws-memory-disambiguation-prediction, hws-store-to-load-forwarding]
prerequisites: [spectre-returns-rsb-retbleed-inception, memory-pipeline-for-attackers]
merged_from: []
---

A program writes a new value into a memory cell and reads the cell back a few instructions later. The instruction set promises that the load returns the new value, and architecturally it always does. Inside an out-of-order core, though, the load may execute before the store has worked out its own address, and in that moment it reads the old contents of the cell. If the program overwrote a pointer to a secret precisely so that later code could not follow it, the core follows it anyway for a few hundred cycles, and the cache keeps a record of where it went.

This is **speculative store bypass**, variant 4 of Spectre, found independently by Jann Horn of Google Project Zero and Ken Johnson of the Microsoft Security Response Center and disclosed in May 2018 as CVE-2018-3639. The previous chapters needed a mispredicted branch or a poisoned branch target. Variant 4 needs neither: the prediction that goes wrong is a guess about memory addresses. This chapter builds the attack on a small simulated core, shows why language sandboxes are its main target, and then treats the defence, Speculative Store Bypass Disable (SSBD), with its cost. The last part covers predictive store forwarding, a later optimisation on AMD cores that creates a closely related risk.

**Prerequisites:** [memory disambiguation](/memory-pipeline-for-attackers#disambiguation) and [store-to-load forwarding](/memory-pipeline-for-attackers#forwarding), which this chapter uses without re-deriving, the [simulated Spectre core](/spectre-bounds-check-bypass#simulated) and its [Flush+Reload receiver](/spectre-bounds-check-bypass#receiver), and the earlier chapters of this part up to [return speculation](/spectre-returns-rsb-retbleed-inception).

## A store, a load and a stale pointer {#gadget}

Picture a routine that has just finished working with a secret key through a pointer kept in a memory cell, the *slot*. Before it lets less trusted code continue, it overwrites the slot with a pointer to harmless public data, so that whatever reads the slot afterwards reaches only the public bytes. Then the slot is read back and the pointer is followed. In C-like notation, with `i` an offset the attacker may choose within the public buffer:

$$
\begin{aligned}
&\texttt{*q = public;}\\
&\texttt{p = slot;}\\
&\texttt{v = p[i];}\\
&\texttt{y = probe[v * 256];}
\end{aligned}
$$

The first line is the store, where `q` holds the slot's address; the second loads the slot back, the third follows the pointer, and the fourth touches one line of a probe array. The store reaches the slot through `q`, a pointer the routine keeps in memory, while the load names the slot directly, for example as a fixed offset from the stack pointer. The two instructions use different routes to the same cell, which is common in compiled code: one side goes through a pointer and the other through a frame offset or a global address.

Give the cells friendly addresses, the ones the simulated core below uses. The slot is at address 3000 and holds 1100, the address of the secret string "Squeamish". The pointer `q` is at address 2000 and holds 3000. The public buffer starts at 1200 and holds the byte 42, the character `*`, in every position. The probe array starts at 8192 and has 256 slots of 256 bytes, one per byte value.

Architecturally the routine is correct. The store puts 1200 into the slot, the load reads 1200, `p[0]` is 42, and the probe touches slot 42. The secret is never read.

Now suppose `q` is not in the cache, so its value, and with it the store's address, arrives about 200 cycles later. The load of the slot has an address the core knows at once. The core cannot tell yet whether the two instructions touch the same bytes, and its memory dependence predictor guesses that they do not. The load reads the slot from the cache and gets the old pointer 1100. The next load follows it and reads the first byte of the secret, the letter S, which is 83. The probe load then touches slot 83, which lies at $8192 + 83 \times 256 = 29440$. When the store's address finally arrives it matches the slot, the core squashes the load and everything after it, and the instructions run again with 1200. Registers are repaired; probe slot 83 stays cached.

![Memory cells drawn as boxes. q at 2000 holds 3000, the slot's address, and a dashed arrow says the store goes via q. The slot at 3000 shows 1100 and an arrow to 1200, the value the store writes. The public buffer at 1200 holds asterisks, value 42. The secret at 1100 is Squeamish, whose first byte S is 83. At the right, the probe array at 8192 has 256 slots of 256 bytes. A green arrow follows 1200 to the public buffer and continues, labelled architectural, to probe slot 42; a red arrow leaves the old value 1100, reaches the secret and continues, labelled transient, to probe slot 83 at address 29440.](figures/gadget.svg)

*Figure 1. The gadget on the chapter's addresses. The architectural path follows the new pointer; the transient path follows the value the store was about to overwrite.*

> [!DEFINITION] Speculative store bypass (Spectre v4)
> A transient execution attack in which a load executes before an older store whose address is still unknown, because the processor predicts that the two do not overlap. When they do overlap, the load transiently returns the value the store overwrites, and instructions that depend on it can encode that stale value in the cache before the processor detects the conflict and squashes them. Canella and colleagues call it Spectre-STL, after the store-to-load forwarding logic whose prediction it exploits; it is the one Spectre leaf of their [classification tree](/transient-execution-attacks-model#taxonomy) whose predictor is not trained by branch history.

The threat model follows the other Spectre variants. The attacker can make the victim run code that contains such a store and load, can arrange for the store's address to be slow, and can time its own memory accesses. It cannot read the secret directly. The victim's code is correct; the stale value exists only inside the microarchitecture.

<Quiz id="q1" />

## What the bypassing load reads {#stale}

To reason about which code is exposed, one has to know exactly which value a bypassing load returns. A load that executes early searches the store buffer as usual, but it skips every older store whose address is not known yet. It therefore returns what it would have returned if those stores did not exist:

1. If an older store whose address is known covers the load's bytes, the load receives the data of the youngest such store by forwarding.
2. Otherwise it reads the cache, or memory if the line is not cached.

In the gadget there is only one older store, and its address is unknown, so the load reads the cache. The slot there still holds 1100, written by the victim's own earlier use of the secret and long since drained. The general rule is that a bypassing load sees the most recent value of its bytes *before* the stores it skipped. That may be data written by the program a moment ago or data left in the cell by an earlier phase of the program, such as a pointer the program has since sanitised, an index before it was clamped, or a key before it was zeroed.

Only an unknown *address* opens the bypass. If the store's address is known and only its data is late, the address check finds the overlap immediately, and the load waits for the data and then takes it by forwarding, as the [forwarding rules](/memory-pipeline-for-attackers#forwarding) require. The attacker must therefore make the address slow. Two ways are common in the published descriptions. The store's address can depend on a load that misses the cache, as with `q` above, which the attacker can arrange by evicting or flushing the line that holds it. Or the address can come at the end of a long chain of dependent arithmetic, such as several multiplications or a division, that the core cannot shorten.

Whether the load runs early is decided by the [memory dependence predictor](/memory-pipeline-for-attackers#disambiguation). The memory pipeline chapter's model, a one-bit wait table indexed by the load's address in the program, is enough here. A load whose bit is clear runs ahead; a load that caused a memory-ordering violation sets its bit and waits from then on; and the whole table is cleared periodically so that loads whose behaviour has changed can run ahead again. The Alpha 21264 cleared its table every 16384 cycles. Intel and AMD do not document their predictors, but every design has to let a load speculate again at some point, or a single conflict would slow that load forever. The attacker needs only that the predictor says "independent" for the load in the gadget at the moment the attack runs.

![Two panels. Top, load runs ahead (predicted independent): the store buffer holds data 1200 with its address unknown, so the load's dashed arrow skips it and a red arrow goes on to the L1 cache, where slot 3000 still holds the old 1100; the load gets 1100. Bottom, load waits (SSBD, or wait bit set): the store buffer entry now has address 3000, known at cycle 201, and a green arrow brings its 1200 to the load; the L1 copy holding 1100 is unused.](figures/stale.svg)

*Figure 2. Where the bypassing load's value comes from. Skipping the store whose address is unknown leaves the cache's old contents as the answer.*

<Quiz id="q2" />

## The attack on the simulated core {#simulated}

The model is a small Python core in the style of the [Spectre v1 model](/spectre-bounds-check-bypass#simulated), with the memory side of [the memory pipeline chapter's model](/memory-pipeline-for-attackers#disambiguation). Its assumptions in one sentence: a load takes 4 cycles if its line is cached and 200 if not, a forwarded value takes 4 cycles, a dependent instruction issues one cycle after its input arrives, the store's address is known when `q` arrives, a squash happens at that moment and the instructions are fetched again 10 cycles later, instructions of the squashed path that have not issued by then never issue, the squash leaves the cache as it is, and the wait table is cleared whenever the clock passes a multiple of 16384 cycles. The heart of the model is the gadget:

```python id="specsim-gadget"
    def gadget(self, i):
        """slot = &secret (used, drained); *q = &public (q slow); p = slot; v = p[i]; probe[v * 256]."""
        self.put(SLOT, SECRET)                           # the victim's own earlier use of its secret
        self.cache.load(SLOT)
        self.cache.load(SECRET + i)
        self.cache.load(PUBLIC + i)                      # the public data is in use too
        known = 1 + self.cache.load(Q_ADDR)              # the store's address: q arrives
        log = []
        if self.ssbd or LOAD_PC in self.table:
            log.append(f'load slot waits until {known} -> {PUBLIC} at {known + FWD}')
            end = self.chain(known + FWD, PUBLIC, i, log)
        else:
            stale = self.get(SLOT)
            log.append(f'load slot at 1 -> {stale} at {1 + self.cache.load(SLOT)}')
            self.chain(1 + HIT, stale, i, log, stop=known)
            log.append(f'store address known at {known}: it is the slot, squash')
            self.table.add(LOAD_PC)
            t = known + RESTART
            log.append(f'load slot again at {t} -> {PUBLIC} at {t + FWD}')
            end = self.chain(t + FWD, PUBLIC, i, log)
        self.put(SLOT, PUBLIC)                           # the store retires and drains
        self.tick(end)
        return log, end
```

The victim's own earlier use of the secret leaves the slot, the secret's line and the public line in the cache; only `q` is flushed, by the attacker. The method `chain` issues `v = p[i]` one cycle after `p` arrives and the probe load one cycle after `v` arrives, and it refuses to issue anything at or after the squash cycle `stop`. The first program calls the gadget twice in a row and then once more with SSBD turned on.

```python title="ssb.py"
from specsim import Core, flush_probe, probe, Q_ADDR

def call(core, name):
    core.cache.flush(Q_ADDR)                     # make the store's address slow
    log, end = core.gadget(0)
    print(f'{name}: ends at cycle {end}\n  ' + '\n  '.join(log))

core = Core()                                    # no defence; the wait table starts empty
flush_probe(core.cache)
call(core, 'call 1, wait bit clear')
call(core, 'call 2, wait bit set')
print('probe slots cached:', probe(core))
print(f'clock {core.clock}, wait table {sorted(core.table) or "cleared"}')

core = Core(ssbd=True)                           # SSBD: every load waits for older store addresses
flush_probe(core.cache)
call(core, 'SSBD on')
print('probe slots cached:', probe(core))
```

```text output-of="ssb"
call 1, wait bit clear: ends at cycle 421
  load slot at 1 -> 1100 at 5
  load p[0] at 6 -> 83 at 10
  probe slot 83 at 11
  store address known at 201: it is the slot, squash
  load slot again at 211 -> 1200 at 215
  load p[0] at 216 -> 42 at 220
  probe slot 42 at 221
call 2, wait bit set: ends at cycle 215
  load slot waits until 201 -> 1200 at 205
  load p[0] at 206 -> 42 at 210
  probe slot 42 at 211
probe slots cached: [42, 83]
clock 51444, wait table cleared
SSBD on: ends at cycle 411
  load slot waits until 201 -> 1200 at 205
  load p[0] at 206 -> 42 at 210
  probe slot 42 at 211
probe slots cached: [42]
```

Read call 1 line by line.

1. The load of the slot issues at cycle 1, while `q` is still on its way from memory, and receives the stale pointer 1100 from the cache at cycle 5.
2. The dependent load `p[0]` issues at cycle 6 and reads 83, the letter S, from the secret's cached line at cycle 10.
3. The probe load issues at cycle 11 and brings slot 83 into the cache.
4. At cycle 201 the store's address arrives. It is the slot, which a younger load has already read, so the core squashes. The load's wait bit is set.
5. Fetched again at cycle $201 + 10 = 211$, the load receives 1200 by forwarding at cycle 215, and the architectural path touches probe slot 42.

The transient window runs from cycle 1 to cycle 201, which is 200 cycles, the miss latency of `q`. The stale path needed only 10 of them to reach the probe. That is also why the secret's line had to be cached: from memory, `p[0]` would have arrived at $6 + 200 = 206$, after the squash, and the probe load would never have issued. On real processors the attacker likewise needs the secret in a nearby cache level, which the victim's own recent use provides.

Call 2 shows the predictor at work. The wait bit is now set, so the load waits until cycle 201, receives 1200 at 205, and nothing transient happens. After both calls the cached probe slots are 42 and 83: 42 is the value the program really used, and 83 is the secret.

The cycle after "ends at" is when the probe load's line arrives. In call 1 probe slot 42 was not cached, so the run ends at $221 + 200 = 421$. Call 2 finds slot 42 already cached by call 1 and ends at $211 + 4 = 215$. The SSBD run uses a fresh core with a flushed probe array, so its probe misses again and it ends at $211 + 200 = 411$.

![A timeline from cycle 0 to 230 with the axis broken between cycle 15 and cycle 195. Lane q: the load of q misses from cycle 1 and the store's address is known at cycle 201. Lane slot: the load receives the stale 1100 at cycle 5, and after the squash 1200 at 215. Lane p[0]: reads 83 from cycle 6 to 10, and 42 from 216 to 220. Lane probe: slot 83 is filled at cycle 11 and slot 42 at cycle 221. A shaded transient window of 200 cycles runs from cycle 1 to cycle 201, where a dashed line marks the squash. Lane cache: probe slot 83 is cached from cycle 11 and stays cached after the squash.](figures/timeline.svg)

*Figure 3. Call 1 on the simulated core. The squash at cycle 201 repairs the registers but leaves probe slot 83 cached.*

**Repeating the attack.** One leaked byte per wait-table clearing would be slow if the attacker had to wait for it, but the receiver's own work takes care of it. Probing all 256 slots costs about 200 cycles per cold slot, so after the probe the model's clock stands at 51444 cycles, past three multiples of 16384, and the wait table has been cleared. The next call runs ahead again. The second program reads nine bytes this way, ten rounds per byte, with Gaussian noise of standard deviation 40 cycles on every reload and a seeded generator. Each round flushes the probe array and `q`, calls the gadget once with offset `i`, and probes. The receiver ignores slot 42, which the architectural path touches in every round and which the attacker could read legitimately anyway, and it accepts a byte only when the best slot's score is at least twice the runner-up's plus 5, the rule from Kocher and colleagues' demonstration code.

```python title="leak.py"
from specsim import Core, read_byte, clear, make_rng

print('9 bytes, 10 rounds each; probe noise sd 40 cycles, seed 2026')
for ssbd in (False, True):
    core, rng = Core(ssbd=ssbd), make_rng(2026)
    out = []
    for i in range(9):
        best, score, runner_up = read_byte(core, i, rng=rng, sd=40.0)
        out.append(chr(best) if clear(score, runner_up) else '-')
    print(f'SSBD {"on " if ssbd else "off"}: {"".join(out)}')
```

```text output-of="leak"
9 bytes, 10 rounds each; probe noise sd 40 cycles, seed 2026
SSBD off: Squeamish
SSBD on : ---------
```

Without the defence the simulated attacker reads the whole secret. With SSBD every round caches only slot 42, which the receiver ignores, so no byte passes the rule and each position prints a dash.

<details><summary>Full program</summary>

```python id="specsim-full" title="specsim.py"
"""A toy speculative core for the speculative store bypass chapter. It is a simulation and models no real processor.

The victim first uses a pointer to its secret through a slot, then overwrites the slot with a pointer to public
data. The overwriting store reaches the slot through an address it must load first, and that load misses. The
victim then loads the slot back through an address it knows at once, follows the pointer and uses the byte it finds
as an index into a probe array. A memory dependence predictor decides whether the load may run before the store's
address is known: a one-bit wait table indexed by the load's PC, cleared every CLEAR cycles (as on the Alpha 21264).
If the load ran ahead and the store's address matches, the core squashes the load and everything after it and
fetches them again RESTART cycles later; the squash restores registers and leaves the cache as it is. Instructions
of the squashed path that have not issued by then never issue. SSBD makes every load wait for older store
addresses. With PSF on, a load that a pair predictor links to an older store takes that store's data at once.
psf_call models only the pair counter; it leaves out the wait table.
"""
import random

HIT, MISS, FWD = 4, 200, 4      # cycles: load hits the cache, load misses, value forwarded from the store buffer
RESTART = 10                    # cycles from a squash to the load being fetched again
CLEAR = 16384                   # the wait table is cleared whenever the clock passes a multiple of this
LINE, STRIDE = 64, 256          # cache line; bytes between probe slots
THRESHOLD = 100                 # the receiver calls a reload of at most 100 cycles a hit
ARRAY1, SECRET, PUBLIC = 1000, 1100, 1200
Q_ADDR, SLOT, A = 2000, 3000, 3200   # q holds the slot's address; a[] is the PSF example's array
PROBE = 8192
LOAD_PC = 0x80                  # the load's address: it picks the wait bit and the PSF counter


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


class Core:
    def __init__(self, secret=b'Squeamish', ssbd=False, psf=False, psfd=False):
        self.mem = bytearray(PROBE + 256 * STRIDE)
        self.mem[ARRAY1:ARRAY1 + 16] = bytes(range(1, 17))
        self.mem[SECRET:SECRET + len(secret)] = secret
        self.mem[PUBLIC:PUBLIC + 16] = b'*' * 16
        self.put(Q_ADDR, SLOT)
        self.cache, self.table, self.clock = Cache(), set(), 0
        self.ssbd, self.psf = ssbd, psf and not psfd and not ssbd   # SSBD also turns PSF off
        self.pair = 0                                                # PSF confidence counter, 0..3

    def put(self, addr, value):
        self.mem[addr:addr + 8] = value.to_bytes(8, 'little')

    def get(self, addr):
        return int.from_bytes(self.mem[addr:addr + 8], 'little')

    def tick(self, dt):
        if (self.clock + dt) // CLEAR != self.clock // CLEAR:
            self.table.clear()
        self.clock += dt

    def chain(self, t, p, i, log, stop=None, name='p'):
        """v = p[i] issued one cycle after p arrives at t, then probe[v * 256]; nothing issues at or after stop."""
        if stop is not None and t + 1 >= stop:
            return t
        v, t1 = self.mem[p + i], t + 1
        t2 = t1 + self.cache.load(p + i)
        log.append(f'load {name}[{i}] at {t1} -> {v} at {t2}')
        if stop is not None and t2 + 1 >= stop:
            return t2
        log.append(f'probe slot {v} at {t2 + 1}')
        return t2 + 1 + self.cache.load(PROBE + v * STRIDE)

    def gadget(self, i):
        """slot = &secret (used, drained); *q = &public (q slow); p = slot; v = p[i]; probe[v * 256]."""
        self.put(SLOT, SECRET)                           # the victim's own earlier use of its secret
        self.cache.load(SLOT)
        self.cache.load(SECRET + i)
        self.cache.load(PUBLIC + i)                      # the public data is in use too
        known = 1 + self.cache.load(Q_ADDR)              # the store's address: q arrives
        log = []
        if self.ssbd or LOAD_PC in self.table:
            log.append(f'load slot waits until {known} -> {PUBLIC} at {known + FWD}')
            end = self.chain(known + FWD, PUBLIC, i, log)
        else:
            stale = self.get(SLOT)
            log.append(f'load slot at 1 -> {stale} at {1 + self.cache.load(SLOT)}')
            self.chain(1 + HIT, stale, i, log, stop=known)
            log.append(f'store address known at {known}: it is the slot, squash')
            self.table.add(LOAD_PC)
            t = known + RESTART
            log.append(f'load slot again at {t} -> {PUBLIC} at {t + FWD}')
            end = self.chain(t + FWD, PUBLIC, i, log)
        self.put(SLOT, PUBLIC)                           # the store retires and drains
        self.tick(end)
        return log, end

    def psf_call(self, j, x):
        """a[j] = x (address slow); i = a[0]; v = array1[i]; probe[v * 256]. a[0] holds the checked index 3."""
        self.put(A, 3)
        self.cache.load(A)
        self.cache.load(SECRET)
        st = A + 8 * j
        known = 1 + self.cache.load(Q_ADDR)
        log, alias = [], st == A
        if self.psf and self.pair >= 2:                  # predicted: the load takes this store's data
            log.append(f'load a[0] at 1 -> {x} forwarded at {1 + FWD}')
            self.chain(1 + FWD, ARRAY1, x, log, stop=known, name='array1')
            if not alias:
                log.append(f'store address known at {known}: a[{j}], not a[0], squash')
                self.pair, t = 0, known + RESTART
                log.append(f'load a[0] again at {t} -> 3 at {t + HIT}')
                self.chain(t + HIT, ARRAY1, 3, log, name='array1')
        elif self.ssbd:
            log.append(f'load a[0] waits until {known} -> {x if alias else 3} at {known + FWD}')
            self.chain(known + FWD, ARRAY1, x if alias else 3, log, name='array1')
        else:
            log.append(f'load a[0] at 1 -> 3 at {1 + HIT}' + ('' if alias else ' (independent, correct)'))
            self.chain(1 + HIT, ARRAY1, 3, log, stop=known if alias else None, name='array1')
            if alias:
                log.append(f'store address known at {known}: a[0], squash; load again gets {x}')
                self.chain(known + RESTART + FWD, ARRAY1, x, log, name='array1')
        if alias and self.psf:
            self.pair = min(3, self.pair + 1)
        self.put(st, x)
        return log


def flush_probe(cache):
    for s in range(256):
        cache.flush(PROBE + s * STRIDE)


def probe(core, rng=None, sd=0.0):
    """The reload step of Flush+Reload over all 256 slots in a mixed order; returns the fast ones."""
    fast = []
    for n in range(256):
        s = (n * 167 + 13) & 255
        lat = core.cache.load(PROBE + s * STRIDE)
        core.tick(lat)
        if lat + (rng.gauss(0, sd) if rng else 0.0) <= THRESHOLD:
            fast.append(s)
    return sorted(fast)


def read_byte(core, i, rounds=10, rng=None, sd=0.0, known=42):
    """Flush, call the victim, probe; repeat. The slot the architectural run touches (known) is ignored."""
    score = [0] * 256
    for _ in range(rounds):
        flush_probe(core.cache)
        core.cache.flush(Q_ADDR)
        core.gadget(i)
        for s in probe(core, rng, sd):
            if s != known:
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

<Quiz id="q3" />

## Who can run the gadget {#sandboxes}

The attacker needs three things: a store whose address it can delay, a later load of the same cell whose result flows into an address, and a stale value worth reading. In ordinary cross-process attacks all three must already exist in the victim's code, and the attacker must reach them with the right timing. Microsoft's analysis at disclosure stated that it was not aware of any exploitable instance of the pattern in its own software or cloud infrastructure.

The setting where all three are easy to provide is **language-based sandboxing**: a runtime that executes untrusted code inside the same address space as data that code must not read, and relies on the language or a verifier, rather than on page tables, to keep it out. A JavaScript engine compiles a web page's scripts into machine code that runs inside the browser's renderer process. The Linux kernel accepts eBPF programs from users, checks them with a verifier, and runs them inside the kernel. A WebAssembly runtime compiles modules that share a process with their host. In each case the attacker writes the code, so it can place a store and a load wherever it likes, delay the store's address with a pointer it has evicted, and run the pair as often as it wants. The safety argument of such a runtime is about architectural behaviour: every pointer the program dereferences was checked or rewritten first. A store that rewrites a pointer or clamps an index is exactly the kind of instruction that variant 4 lets a load run past.

Horn's report showed this for the kernel's eBPF, where the verifier tracks what each stack slot of a program holds. In May 2018 the kernel's verifier was changed to defend against the pattern: where a program's store overwrites a stack slot, the verifier makes the old contents harmless with an additional store whose address is known at once, so that a load running ahead of the program's own store finds that safe value instead of the old one. Browser vendors concluded more generally that software alone could not close every speculative leak inside a JavaScript engine, and they moved sites into separate processes (site isolation), which puts secrets of other sites into another address space where a same-process gadget cannot reach them.

For a kernel or hypervisor attacked from outside, variant 4 is less practical, because the attacker does not write the victim's code. It must find a store and a load in the victim, slow the store's address by evicting the line that holds it, and hope that the stale value is useful. That is why the defences below are usually applied per process, to the processes that run untrusted code.

<Quiz id="q4" />

## Speculative Store Bypass Disable {#ssbd}

Since variant 4 comes from a hardware prediction, the direct defence is to turn that prediction off. **Speculative Store Bypass Disable (SSBD)** is a processor control that keeps loads from executing ahead of older stores whose addresses are unknown. With it set, a load in the model waits until cycle 201 and receives 1200, as the SSBD runs above show. Each vendor provides the control in its own way, and the operating system decides when to set it.

**Intel.** Processors with the May 2018 microcode updates report SSBD through a CPUID feature bit and implement it as bit 2 of the `IA32_SPEC_CTRL` model-specific register, the same register that holds the indirect-branch controls of [variant 2](/spectre-branch-target-injection-and-bhi#controls). The bit applies to the hardware thread that sets it, and the kernel writes it on context switches for the tasks that need it. Intel's guidance also allows a targeted software fix: an [`LFENCE`](/spectre-v1-mitigations#barriers) placed after the store keeps the later load from executing until the store has computed its address.

**AMD.** Older AMD cores have no architectural register for it; the operating system sets a bit in a model-specific load-store configuration register whose position depends on the processor family, and virtual machines receive a separate, architectural `VIRT_SPEC_CTRL` register from the hypervisor. Newer cores implement bit 2 of `SPEC_CTRL` as Intel does.

**Arm.** Arm processors affected by variant 4 received a firmware call through which the kernel asks for the mitigation to be switched on or off. Armv8.5 made the control architectural as a processor state bit, SSBS (Speculative Store Bypass Safe), which the kernel sets for each task on return to it without a call into firmware; cores with the later FEAT_SSBS2 also let software read and write the bit directly with MSR and MRS, even in user mode. Its sense is the reverse of SSBD: when SSBS is 0, the hardware must not let a load bypass an older store in a way that could be exploited, and when it is 1, bypassing is allowed. Arm also defines two barriers for targeted use. SSBB, the speculative store bypass barrier, keeps a load after it from speculatively reading a value from before a store to the same address that comes before the barrier. PSSBB does the same for stores to the same physical address under different virtual addresses.

> [!REALRUN] On a real machine
> The two Arm barriers are not new opcodes. The GNU assembler for 64-bit Arm assembles them, together with the data synchronisation barrier `dsb` and the speculation barrier `sb` from [the Spectre v1 defences](/spectre-v1-mitigations#barriers), and the disassembler prints each encoding:
>
> ```sh title="barriers.sh"
> # Arm barrier instructions assembled for AArch64 and disassembled; nothing runs.
> cat > barriers.s <<'EOF'
>         .arch   armv8.5-a+sb
>         ssbb
>         pssbb
>         dsb     #0
>         dsb     #4
>         dsb     sy
>         sb
> EOF
> aarch64-linux-gnu-as -o barriers.o barriers.s || exit 1
> aarch64-linux-gnu-objdump -d barriers.o | sed -n 's/^ *[0-9a-f]*:\t//p' | expand -t 8
> ```
>
> ```text output-of="barriers"
> d503309f        ssbb
> d503349f        pssbb
> d503309f        ssbb
> d503349f        pssbb
> d5033f9f        dsb     sy
> d50330ff        sb
> ```
>
> `ssbb` is the encoding of `dsb #0` and `pssbb` that of `dsb #4`: two option values of the `dsb` instruction that earlier versions of the architecture left reserved. The architecture requires reserved `dsb` options to behave as a full system barrier, `dsb sy`, so on a core that predates SSBB the instruction still stops the bypass, at the much higher price of a full barrier.

**The operating system's policy.** Linux exposes the control per task. A process asks for the mitigation with the `prctl` system call (option `PR_SET_SPECULATION_CTRL` with `PR_SPEC_STORE_BYPASS`), and it can make the choice permanent and inherited by its children. The boot parameter `spec_store_bypass_disable=` chooses the system-wide policy: always on, always off, or per process. Until version 5.16 the default also turned SSBD on automatically for every process that used seccomp, the kernel's system-call filter that many sandboxes install. Since 5.16 the default is per process on request only, because many seccomp users ran trusted code and paid the cost for nothing. Hypervisors pass the control through to guests, so a guest kernel can apply the same policy.

![Four stacked boxes. Intel: SPEC_CTRL bit 2; fix in code, LFENCE after the store. AMD: on older cores a load-store configuration bit, in virtual machines VIRT_SPEC_CTRL, on newer cores SPEC_CTRL bit 2. Arm: a firmware call on affected cores; from Armv8.5 the PSTATE bit SSBS, where 0 is safe; fix in code, SSBB or PSSBB. Linux: per process with prctl, or system-wide at boot; before 5.16 also every seccomp process. A last line says each makes a load wait for older store addresses.](figures/ssbd.svg)

*Figure 4. The SSBD controls by vendor. Each makes a load wait for the addresses of older stores; they differ in where the switch lives and who flips it.*

<Quiz id="q5" />

## What SSBD costs {#cost}

SSBD turns off an optimisation that helps on almost every slow store. A load behind a store whose address is late usually does not depend on it, and with SSBD it waits anyway. In the memory pipeline chapter's model this cost appeared directly: an [independent load behind a slow store](/memory-pipeline-for-attackers#disambiguation) had its value at cycle 5 while speculating and at cycle 205 while waiting, 200 cycles later. In this chapter's model, call 1 without the defence ended at cycle 421 because of the squash, and the SSBD call ended at 411, ten cycles sooner, because waiting avoids the squash and the restart. When the load really depends on the store, the defence costs nothing. When the load is independent, it costs the full delay of the store's address.

On real processors the effect averages out over whole programs. Intel reported, at disclosure, a slowdown of about 2 to 8 percent with SSBD on, based on overall scores of benchmarks such as SYSmark 2014 SE and SPEC integer rate on client and server systems. Intel shipped the control off by default and recommended turning it on for software that relies on language-based security, such as managed runtimes and JIT engines. That pattern of a measurable cost everywhere and a benefit only for untrusted code inside a shared address space is the reason operating systems apply SSBD per process. Hardware proposals that leave disambiguation on and instead hold back what a bypassing load's value can reach, such as [speculative taint tracking](/hardware-defences-against-speculation#stt) and the bypass restriction of [NDA](/hardware-defences-against-speculation#nda), are compared in a later chapter.

A defence like this is evaluated in three ways. The first is a leakage test: rerun the attack with the defence and check that the stale value no longer reaches the cache, as the model's SSBD runs do. The second is a performance measurement on standard benchmarks with the control on and off, which gives figures such as Intel's. The third is coverage: deciding which processes need it, which is a question about the threat model rather than about the hardware.

<Quiz id="q7" />

## Predictive store forwarding {#psf}

AMD's Zen 3 cores, released in 2020, added an optimisation that goes one step further than memory disambiguation. **Predictive store forwarding (PSF)** predicts not only that a load is independent of the unknown stores but also, for loads that usually depend on a store, *which* older store will supply the data. The load receives that store's data immediately, before either address is known, and the core checks the guess once the addresses arrive. A correct guess saves the wait for the store's address; a wrong guess is repaired by a squash, as for a disambiguation mistake.

AMD published a security analysis of PSF in 2021. It names two ways the prediction goes wrong. First, a store and a load that depended on each other for a while stop doing so, because the address of one of them changes during the program. Second, the predictor tracks store and load pairs by parts of their instruction addresses, so two unrelated pairs can alias in its tables. In both cases the load transiently receives data from a store that writes somewhere else.

This differs from speculative store bypass in an important way. A bypassing load sees an *old* value of its own cell. A mispredicted PSF load sees a *new* value of a different cell. The third program models it. An array `a` starts at address 3200, and `a[0]` holds the index 3, which the program has already checked. A store writes the attacker's value 100 into `a[j]`, its address again slow, and a load reads `a[0]` and uses the result as an index into the 16-byte array `array1` at address 1000, as in the Spectre v1 chapter. Three training calls with $j = 0$ teach the model's pair predictor, a 2-bit counter, that this load takes its data from that store. Then the attacker calls with $j = 1$.

```python title="psf.py"
from specsim import Core, flush_probe, probe, Q_ADDR

def run(core, name, j, x):
    flush_probe(core.cache)
    core.cache.flush(Q_ADDR)                     # the store's address is slow
    log = core.psf_call(j, x)
    print(f'{name}, a[{j}] = {x}:\n  ' + '\n  '.join(log) + f'\n  probe slots cached: {probe(core)}')

for name, mode in (('PSF on', {}), ('PSFD set', {'psfd': True}), ('SSBD set', {'ssbd': True})):
    core = Core(psf=True, **mode)
    for _ in range(3):                           # training: the store and the load meet in a[0]
        core.cache.flush(Q_ADDR)
        core.psf_call(0, 5)
    run(core, name, 1, 100)
```

```text output-of="psf"
PSF on, a[1] = 100:
  load a[0] at 1 -> 100 forwarded at 5
  load array1[100] at 6 -> 83 at 10
  probe slot 83 at 11
  store address known at 201: a[1], not a[0], squash
  load a[0] again at 211 -> 3 at 215
  load array1[3] at 216 -> 4 at 220
  probe slot 4 at 221
  probe slots cached: [4, 83]
PSFD set, a[1] = 100:
  load a[0] at 1 -> 3 at 5 (independent, correct)
  load array1[3] at 6 -> 4 at 10
  probe slot 4 at 11
  probe slots cached: [4]
SSBD set, a[1] = 100:
  load a[0] waits until 201 -> 3 at 205
  load array1[3] at 206 -> 4 at 210
  probe slot 4 at 211
  probe slots cached: [4]
```

With PSF on, the load of `a[0]` receives 100 from the store to `a[1]` at cycle 5. The index 100 reaches 100 bytes past `array1`, the first byte of the secret, and probe slot 83 is cached before the squash at cycle 201. The index check on `a[0]` happened architecturally and was correct; the value the load used was never in `a[0]`. With PSF off (PSFD set), only ordinary disambiguation is left. The PSF example's model leaves out the wait table, so the load runs ahead, and because the store writes a different address the cache's value 3 is the correct answer and nothing is squashed. With the wait bit that the training squashes would set, the load would wait instead, as under SSBD, and also receive 3. With SSBD the load waits and gets 3.

![Two panels. Top, speculative store bypass: the store slot = 1200 has an unknown address and is skipped, so the load of the slot goes to the L1, where the slot holds 1100; the load sees 1100, an old value of the right cell. Bottom, predictive store forwarding: the store a[1] = 100 is the predicted source, and an arrow carries 100 straight to the load of a[0], which sees 100, a new value of the wrong cell; the L1 holds the correct 3 in a[0], which is not used. The last line says SSBD stops both and PSFD stops only the second.](figures/psf.svg)

*Figure 5. The two predictions compared. Bypass returns stale data from the right cell; a wrong forwarding prediction returns fresh data from the wrong cell.*

AMD's controls follow from this. PSF can be turned off alone with the PSFD bit, bit 7 of `SPEC_CTRL`, and setting SSBD turns PSF off as well, so processes already protected against variant 4 need nothing more. An attacker must train the predictor and then find or write code in which wrong-cell data is dangerous; AMD judged the risk low and recommended leaving PSF on in general. It pointed to software sandboxes, where untrusted code shares an address space with secrets, as the case in which disabling it should be considered, the same population that needs SSBD.

<Quiz id="q6" />

## Store bypass on RISC-V {#riscv}

The RISC-V instruction set defines no counterpart of SSBD, SSBS or SSBB. Whether a core lets loads run ahead of older stores with unknown addresses is an implementation choice. A strictly in-order core such as Ibex, which issues each load only after the older store has computed its address, has no window at all. The Berkeley out-of-order core BOOM does speculate: its load-store unit lets loads execute before older store addresses are known and searches for younger executed loads when a store's address arrives, squashing on a match, exactly the mechanism of this chapter. Because BOOM is open RTL, the window can be measured in simulation and a mode that makes loads wait can be added and evaluated; [transient execution on RISC-V cores](/transient-execution-on-riscv-cores#specdoctor) covers the published experiments. RISC-V International's security committee approved work on standard speculation barriers in 2025, so a portable fence may follow; until then each core documents its own behaviour.

## Exercise: a JIT that clamps an index {#exercise}

A JavaScript engine compiles `x = arr[i]` for a 16-element array. To defend against Spectre v1 it computes `i & 15`, stores the clamped index back into the stack slot that held `i`, and later reloads the slot and uses it as the index. The stack slot's address is known at once, but in one compiled function the store goes through a frame pointer that the engine reloads from memory first. An attacker controls `i`. Explain what speculative store bypass can do here, which value the reload can see, and which defences would work.

> [!SOLUTION] Show solution
>
> 1. The store of the clamped index has an address that depends on a reload of the frame pointer. If the attacker evicts the line holding that pointer, the store's address is late, and the reload of the slot, whose address is known, can run ahead of it.
> 2. A bypassing load returns the most recent value of the slot before the store it skipped. That value is the unclamped `i`, which the program wrote earlier. So the transient load of `arr[i]` uses the attacker's original index, for example $i = 100$, and reads 100 elements past the array's start, outside it, exactly as in Spectre v1, although every branch was predicted correctly.
> 3. The clamp itself is not wrong; it is undone by keeping the result in memory. Keeping the clamped index in a register removes the store and load pair and with it the bypass; this is the cheapest fix, and it is why a mask is best applied right before the access that uses it.
> 4. Where a value must pass through memory, a barrier between the store and the load (`LFENCE` on x86, SSBB on Arm) makes the reload wait for the store's address, at the cost of that wait on every execution.
> 5. Setting SSBD for the whole renderer process stops the pattern everywhere in that process, at the program-wide cost measured in the previous section; process isolation keeps other sites' secrets out of the reachable address space even if a gadget remains.

[Meltdown and its relatives](/meltdown-and-fault-based-transients) turn from wrong predictions to deferred faults, where the transient load is one that the processor knows will fault and still lets finish.

## Sources {#sources}

- Horn, "Speculative execution, variant 4: speculative store bypass", Google Project Zero issue 1528, 2018.
- Johnson, "Analysis and mitigation of speculative store bypass (CVE-2018-3639)", Microsoft Security Response Center blog, 2018.
- Intel, "Speculative Execution Side Channel Mitigations", white paper, revision 3.0, 2018, and Intel's disclosure statement of 21 May 2018.
- AMD, "Speculative Store Bypass Disable", white paper, 2018; AMD, "Security Analysis of AMD Predictive Store Forwarding", 2021.
- Arm, "Cache Speculation Side-channels", white paper, version 2.5, 2020; Arm Architecture Reference Manual for A-profile, FEAT_SSBS and the SSBB and PSSBB barriers.
- Canella, Van Bulck, Schwarz, Lipp, von Berg, Ortner, Piessens, Evtyushkin and Gruss, "A Systematic Evaluation of Transient Execution Attacks and Defenses", USENIX Security Symposium, 2019.
- The Linux kernel documentation, "Speculation Control" and the kernel parameter `spec_store_bypass_disable`.
- Kessler, "The Alpha 21264 Microprocessor", IEEE Micro, 1999; Compaq, "Alpha 21264/EV67 Microprocessor Hardware Reference Manual", 2000.
- The BOOM documentation, "The Load/Store Unit".
