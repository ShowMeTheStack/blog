---
title: "When Optimisations Read Data: Data-Memory-Dependent Prefetchers (GoFetch) and Load Address/Value Prediction (SLAP, FLOP)"
slug: "data-dependent-prefetchers-and-value-prediction"
date: "2026-12-24"
updated: "2026-12-24"
description: "Some processors look at the values a program keeps in memory: a prefetcher that fetches whatever looks like a pointer, and predictors that guess a load's address or value. This chapter shows how each one breaks the constant-time model or opens a transient window, on small simulated models, and what DIT and the other defences cost."
tags: [hardware-security, transient-execution, prefetchers, gofetch, slap, flop, constant-time, apple-silicon, dit]
series: "hardware-security"
series_order: 95
teaches: [hws-dmp-prefetcher, hws-load-address-prediction, hws-load-value-prediction, hws-dit-and-dmp]
mentions: [hws-hardware-prefetcher-types, hws-dit-doit]
prerequisites: [load-value-injection]
merged_from: []
---

Constant-time code rests on a contract between the programmer and the processor. The programmer promises that no secret decides a branch, forms an address or feeds an instruction whose timing depends on its operands. In return, the time the code takes says nothing about the secret. The contract speaks only about what the program does with its data. This chapter is about three optimisations that look at what the data contains: a prefetcher that reads values in memory and fetches whatever they point to, a predictor that guesses the address a load will use, and a predictor that guesses the value a load will return. All three were found in Apple processors between 2022 and 2025, and each one led to a published attack.

The prefetcher came first. In 2022 Vicarte and colleagues showed with Augury (IEEE Symposium on Security and Privacy) that Apple's M1 has one, and in 2024 Chen and colleagues showed with GoFetch (USENIX Security) that it breaks constant-time cryptography. The predictors followed in two papers by Kim, Genkin, Yarom and, for the second, Chuang: SLAP on load address prediction (IEEE Symposium on Security and Privacy 2025) and FLOP on load value prediction (USENIX Security 2025). Every experiment in this chapter runs on small Python models of these mechanisms; none of them targets a real processor.

**Prerequisites:** [load value injection](/load-value-injection) and the [transient-execution model](/transient-execution-attacks-model#five-steps), the [constant-time rules](/constant-time-programming#rules), [conventional hardware prefetchers](/tlbs-prefetchers-and-dram-as-shared-state#prefetchers), and [Prime+Probe](/evict-time-and-prime-probe#prime-probe).

## Prefetchers that read memory contents {#dmp}

A conventional prefetcher watches the addresses a program uses. The next-line, [stride](/tlbs-prefetchers-and-dram-as-shared-state#prefetchers) and stream prefetchers all predict the next address from earlier addresses, so what they fetch depends only on the program's access pattern. Constant-time code already makes that pattern independent of secrets, which is why these prefetchers do not hurt it.

Linked data structures defeat address-based prefetchers. A loop that walks an array of pointers and follows each one, `sum += *aop[i]`, reads `aop` with a regular stride, but the targets `*aop[i]` can lie anywhere. To fetch them early, the hardware has to read the pointer values themselves. A **data memory-dependent prefetcher (DMP)** does exactly that: it examines the contents of memory and prefetches addresses it finds there. Yu, Hughes, Satish and Devadas proposed one such design in 2015, the indirect memory prefetcher (IMP, at the MICRO symposium), for access patterns of the form `A[B[i]]`.

![A row of twelve boxes is an array of pointers in memory. The program reads and follows the first four entries, and its loop ends there. A stride prefetcher would fetch only further entries of the array itself. The DMP follows the remaining eight entries down to the lines they point to, although the program never read those entries.](figures/dmp-aop.svg)

*Figure 1. A stride prefetcher follows addresses; an array-of-pointers DMP follows the values stored at them, including values past the end of the array.*

Augury, by Vicarte, Flanders, Paccagnella, Garrett-Grossman, Morrison, Fletcher and Kohlbrenner, found the first DMP in a shipping processor. Apple's A14 and M1 have an array-of-pointers DMP on their performance (Firestorm) cores; the efficiency (Icestorm) cores lack it. Once the program has followed the first few entries of a pointer array in order, the DMP runs ahead along the array and dereferences later entries itself. It has no idea where the array ends. In Augury's measurements, it ran up to 8 entries past the last entry the program used, for strides from 512 to 8192 bytes.

The program never read those entries, even speculatively. Augury therefore called the leak one of **data at rest**: after the loop, the cache holds the line that an out-of-bounds word points to, and an attacker who times accesses to candidate lines learns the word. Augury could leak only values that are themselves pointers, and it built no end-to-end attack.

## What the M1 DMP checks before it fetches {#activation}

GoFetch, by Chen, Wang, Shome, Fletcher, Kohlbrenner, Paccagnella and Genkin, reverse engineered the same DMP in more detail and found that it fires far more often than Augury's pattern suggested. Four findings matter for security.

1. **No dereference is needed.** The DMP still fired when the loop only read the array entries without following them. Even a single load was enough: every pointer-like word in the line it brought in was dereferenced.
2. **The trigger is an L1 fill caused by a load.** When a load brings a line into the L1 data cache, the DMP scans the line once, at every 8-byte-aligned position. A line already scanned is marked so that it is not scanned again until it leaves the cache. A store in place of the load triggered nothing.
3. **The pointer test compares regions.** The DMP ignores the top byte, bits 63 to 56, as Arm's top-byte-ignore rule does for addresses. It then treats a word as a pointer only if the word's bits 55 to 32 equal bits 55 to 32 of the address where the word is stored. The word and its own location must lie in the same 4 GiB-aligned region of the address space.
4. **What it fetches.** For a word that passes, the DMP translates the address, filling the TLB on a miss, prefetches the target line and the line after it into L2, and records both in a **history filter**. A target that is still in the filter is not fetched again.

![A 64-byte line in region 1 drawn as eight rows, one per 8-byte word. Each row splits the word into its top byte (ignored), bits 55 to 32 (its region) and bits 31 to 0. The regions are 0, 1, 2, 1, 65537, 1, a random value and 0. Words 1, 3 and 5 have region 1, the same as the line, and are marked follow; the other five are marked ignore.](figures/pointer-test.svg)

*Figure 2. The region test applied to one line. Only the middle 24 bits of each word decide whether the DMP follows it.*

Think of the region of an address as its value divided by 4 GiB, after the top byte is dropped. The program below applies the test to the eight words of one 64-byte line in region 1, which runs from 4 GiB up to 8 GiB.

```python title="pointer_check.py"
# pointer_check.py: which words of one 64-byte line would the toy DMP treat as pointers?
# The test (GoFetch's model of the M1 DMP): ignore bits 63:56; a word is a pointer candidate
# when its bits 55:32 equal those of the word's own address (the same 4 GiB region).
LINE_ADDR = 0x1_0000_1000              # the line lies in region 1 (from 4 GiB up to 8 GiB)
WORDS = [0x2A,                         # a small integer
         0x1_0000_2040,                # an address in region 1
         0x2_0000_2040,                # an address in region 2
         0xAB00_0001_0000_3000,        # region 1 with a tag in the top byte
         0x0001_0001_0000_3000,        # region 1 but with bit 48 set
         0x1_FFFF_FFC0,                # the last line of region 1
         0x9E37_79B9_7F4A_7C15,        # key material
         0x0]                          # zero


def region(x):
    return (x & ((1 << 56) - 1)) >> 32


for i, w in enumerate(WORDS):
    pos = LINE_ADDR + 8 * i
    if region(w) == region(pos):
        verdict = f"prefetch line {(w & ((1 << 56) - 1)) // 64 * 64:#_x}"
    else:
        verdict = "ignored"
    print(f"word {i}: {w:#021_x} region {region(w):#x} -> {verdict}")
print(f"chance that a random word passes: 1 in {2 ** 24:,}")
```

```text output-of="pointer_check.py"
word 0: 0x0000_0000_0000_002a region 0x0 -> ignored
word 1: 0x0000_0001_0000_2040 region 0x1 -> prefetch line 0x1_0000_2040
word 2: 0x0000_0002_0000_2040 region 0x2 -> ignored
word 3: 0xab00_0001_0000_3000 region 0x1 -> prefetch line 0x1_0000_3000
word 4: 0x0001_0001_0000_3000 region 0x10001 -> ignored
word 5: 0x0000_0001_ffff_ffc0 region 0x1 -> prefetch line 0x1_ffff_ffc0
word 6: 0x9e37_79b9_7f4a_7c15 region 0x3779b9 -> ignored
word 7: 0x0000_0000_0000_0000 region 0x0 -> ignored
chance that a random word passes: 1 in 16,777,216
```

Words 1 and 5 are ordinary addresses in region 1, and word 3 is one with a tag in its top byte, which the test drops. Word 2 points into region 2 and is ignored. Word 4 is ignored too: bit 48 lies inside the compared field, so its region is 65537 rather than 1. Zero and the small integer have region 0, while the line that holds them is in region 1.

The last line explains why the DMP rarely fires on data by accident. A uniformly random word passes with probability $2^{-24}$, because 24 bits must match, and so key material almost never looks like a pointer. The danger lies in a value that an attacker can steer.

<Quiz id="q1" />

## Why constant-time code is no longer enough {#ct-broken}

The constant-time rules forbid three uses of a secret: deciding a branch, forming an address and feeding a variable-time instruction. A secret may still be stored and loaded back, because the rules assume the memory system treats stored values as opaque bytes. A DMP breaks that assumption. A stored value that is later loaded can become an address that the hardware fetches, and if the value depends on a secret, the cache does too.

GoFetch's first demonstration uses the conditional swap from OpenSSL, a basic constant-time operation that exchanges two arrays when a secret bit is 1. It turns the bit into a mask of all ones or all zeros and swaps with XOR, so the same loads and stores happen in the same order for either value of the bit:

$$
\begin{aligned}
d &= (a_i \oplus b_i) \wedge \mathit{mask},\\
a_i &\leftarrow a_i \oplus d,\qquad b_i \leftarrow b_i \oplus d.
\end{aligned}
$$

Suppose the attacker supplies the contents of `b` and puts one pointer in it, aimed at a line of the attacker's choosing. After the swap, the pointer sits in `a` if the secret bit is 1 and stays in `b` if it is 0. The swap code never dereferences it. But the next time a load fills `a` into L1, the DMP scans it, and if the pointer is there, the DMP fetches the target line. The attacker shares no memory with the victim, so it watches the target line's cache set with Prime+Probe.

![Two columns, secret bit 0 and secret bit 1. In both, the attacker's pointer starts in b and the swap runs the same loads and stores. With bit 0 the pointer stays in b, the refill of a finds nothing, and the target line stays out of the cache. With bit 1 the pointer moves to a, the DMP scans a on its refill, follows the pointer, and the target line arrives in L2, which the attacker's probe sees as a slower probe of its own lines.](figures/ct-swap.svg)

*Figure 3. The same instructions run for both values of the secret, but where the pointer ends up decides whether the DMP fetches the target.*

The model below runs this on a toy machine whose DMP applies the test from the previous section on every L1 fill. The victim writes its inputs with stores, which never trigger a scan, so the only scan of `a` happens after the attacker evicts its line and the victim's next pass loads it again. GoFetch needed the same precondition: the attacker must arrange for the DMP to fire on `a` and not on `b`.

```python title="ctswap.py"
# ctswap.py: a constant-time conditional swap on the toy DMP machine, with the DMP on and off.
from dmp import Machine, LINE

A, B = 0x1_0000_1000, 0x1_0000_2000        # the victim's arrays a and b, 4 words each
TARGET = 0x1_0000_8000                     # a line the attacker chose; b[0] points to it


def ct_swap(m, secret, a, b, n):
    mask = -secret & ((1 << 64) - 1)       # all ones if secret is 1, zero if it is 0
    for i in range(n):
        x, y = m.load(a + 8 * i), m.load(b + 8 * i)
        d = (x ^ y) & mask
        m.store(a + 8 * i, x ^ d)
        m.store(b + 8 * i, y ^ d)


for dmp in (True, False):
    for secret in (0, 1):
        m = Machine(dmp=dmp)
        for i in range(4):                 # the victim stores its inputs: a = 5, 6, 7, 8
            m.store(A + 8 * i, 5 + i)      # and b = the attacker's pointer, then zeros
            m.store(B + 8 * i, TARGET if i == 0 else 0)
        ct_swap(m, secret, A, B, 4)
        m.evict(A)                         # attacker: evict a's line
        m.load(A)                          # victim: its next pass over a refills it
        seen = TARGET // LINE in m.l2      # attacker: probe the target line's set
        print(f"DMP {'on ' if dmp else 'off'}  secret {secret}  target line fetched: {seen}")
```

```text output-of="ctswap.py"
DMP on   secret 0  target line fetched: False
DMP on   secret 1  target line fetched: True
DMP off  secret 0  target line fetched: False
DMP off  secret 1  target line fetched: False
```

With the DMP on, the target line arrives exactly when the secret bit is 1. With the DMP off, it never arrives, and the swap is constant time again. The code obeys all three constant-time rules in both runs; only the hardware differs.

<details><summary>Full program</summary>

```python title="dmp.py"
"""dmp.py: a toy machine with a data memory-dependent prefetcher (DMP), used by the chapter's simulations.

A model of no real processor. It follows the behaviour Chen et al. (GoFetch, USENIX Security 2024) reverse
engineered on Apple's M1: when a load fills a line into L1, the DMP scans the line's eight 8-byte words. A word
whose bits 55:32 equal those of its own address (the same 4 GiB region; bits 63:56 are ignored) is treated as a
pointer: the line it points to and the next line are prefetched into L2, unless the history filter holds the
target line. Stores never trigger a scan, and prefetched lines are not scanned. Machine(dmp=False) is the same
machine with the DMP switched off, as setting DIT does on an M3.
"""
LINE, WORD = 64, 8
LOW56 = (1 << 56) - 1          # bits 63:56 (the top byte) are ignored
HISTORY = 8                    # history filter entries in the toy; real filters are larger


def region(x):
    """bits 55:32 of an address or value: which 4 GiB region it falls in"""
    return (x & LOW56) >> 32


def looks_like_pointer(value, position):
    """the activation test: the value and the address holding it share a 4 GiB region"""
    return region(value) == region(position)


class Machine:
    def __init__(self, dmp=True):
        self.mem = {}                       # word address -> 64-bit value
        self.l1, self.l2 = set(), set()     # cached line numbers
        self.dmp = dmp
        self.history = []                   # recently prefetched lines, oldest first
        self.prefetches = []                # (line scanned, target line) for every DMP prefetch

    def store(self, addr, value):
        """write-allocate store: the line is now cached, and stores never trigger a scan"""
        self.mem[addr] = value & ((1 << 64) - 1)
        self.l1.add(addr // LINE)
        self.l2.add(addr // LINE)

    def load(self, addr):
        line = addr // LINE
        if line not in self.l1:             # an L1 fill: the DMP scans the new line
            self.l1.add(line)
            self.l2.add(line)
            if self.dmp:
                self.scan(line)
        return self.mem.get(addr, 0)

    def scan(self, line):
        for i in range(LINE // WORD):
            pos = line * LINE + i * WORD
            value = self.mem.get(pos, 0)
            if looks_like_pointer(value, pos):
                target = (value & LOW56) // LINE
                if target not in self.history:
                    for t in (target, target + 1):      # the target line and its neighbour, into L2
                        self.l2.add(t)
                        self.history.append(t)
                    self.history = self.history[-HISTORY:]
                    self.prefetches.append((line, target))

    def evict(self, addr):
        """the attacker's eviction set pushes this line out of L1 and L2"""
        self.l1.discard(addr // LINE)
        self.l2.discard(addr // LINE)
```

</details>

<Quiz id="q2" />

## Turning one bit into a key {#chosen-input}

One swap leaks one bit to an attacker who planted a pointer. Real cryptographic code rarely keeps attacker input unchanged next to a secret choice, so GoFetch uses a chosen-input attack. The attacker crafts inputs so that a pointer-like value appears in memory only when a guess about the key is right.

**Threat model.** The attacker is an unprivileged process on the same machine, on a core that shares the victim's L2. It can ask the victim to perform private-key operations, it shares no memory with the victim, and the victim is constant-time code with no other known leak. On macOS, unprivileged code gets only a 42 ns timer, which the authors found too coarse for Prime+Probe. The attacker therefore counts time with a second thread that increments a shared variable in a tight loop.

**The Go RSA example.** RSA decryption in Go uses the Chinese remainder theorem, and its first step reduces the ciphertext modulo the secret prime: $t_0 = c \bmod p$, kept as an array of 64-bit words. If $c < p$, then $t_0 = c$, with every word the attacker chose intact. If $c \ge p$, then $t_0 = c - \ell p$ for some unknown $\ell$, and the words look random. Whether a pointer planted in $c$ survives into $t_0$ therefore answers the question "is $c < p$?", and a series of such questions finds $p$ one bit at a time, from the top.

For a 2048-bit modulus with a 1024-bit $p$, the ciphertext that tests bit $n$ of $p$ is built as follows:

1. 1024 leading zero bits, so that $c$ is about the size of $p$;
2. the $n - 1$ bits of $p$ found so far, then a 1 in position $n$;
3. zeros, ending with 16 bits that are always zero;
4. seven 64-bit pointers in the lowest 448 bits.

If the DMP fires, $c < p$ and bit $n$ of $p$ is 1; if it stays silent, the bit is 0. The attack stops at $n = 560$ and recovers the rest with Coppersmith's method, which factors the modulus once a large enough part of $p$ is known. Each bit took 32 Prime+Probe measurements, and the whole attack took 49 minutes on average.

**Problem.** Why does the attack stop at bit 560 instead of continuing into the zeros above the pointers? Assume the unknown bits of $p$ are uniformly random, and bound the chance that the attacker misreads bit $n$.

> [!SOLUTION] Show solution
>
> 1. The pointers fill the lowest 448 bits of the 1024-bit field of $p$, so the positions above them run from 1 to $1024 - 448 = 576$. Stopping at $n = 560$ leaves the 16 always-zero bits, positions 561 to 576, between the guessed prefix and the pointers: $560 + 16 = 576$.
> 2. If bit $n$ of $p$ is 0, then $c$, which has a 1 there, is larger than $p$, and the DMP stays silent. That reading is always right.
> 3. If bit $n$ of $p$ is 1, then $c < p$ unless every bit of $p$ from position $n + 1$ to position 576 is also 0. In that case the comparison is decided by the pointer bits, and the DMP may stay silent although the bit is 1. The comparison reaches the pointer bits with probability
>
>    $$
>    P(n) = 2^{-(576 - n)},
>    $$
>
>    which bounds the chance of a misread from above. This is GoFetch's bound; real pointers have zero high bits, so $p$'s random low bits are almost always larger and the true chance is far smaller.
>
> 4. At $n = 560$ the bound is $2^{-16}$, about 1 in 65536. Two bits later it would be $2^{-14}$, and at $n = 575$ it would be one half. Stopping at 560 keeps every bit reliable, and Coppersmith's method needs no more.

The toy below runs the same attack on a 128-bit $p$ kept in two 64-bit words. The high word of each ciphertext carries the bits found so far, a 1 and zeros, and the low word carries one pointer. It stops after 48 bits, which leaves 16 zero bits above the pointer, as in the paper. The attacker's probe of the target's cache set is simulated with Gaussian noise and decided by the median of 32 probes.

```python title="rsa_toy.py"
# rsa_toy.py: learn the top 48 bits of a secret 128-bit factor p from DMP activations (simulated).
# A probe of the target's set takes 600 cycles, or 700 if the DMP fetched the target line, plus
# Gaussian noise (sd 60); the attacker compares the median of 32 probes with 650. Seed 2026.
import random, statistics
from dmp import Machine, LINE
from toyrsa import secret_prime

T0, PTR = 0x1_0000_4000, 0x1_0000_8000     # where t0 lives; the pointer the attacker plants
rng = random.Random(2026)
p = secret_prime(rng, 128)


def median_probe(c):
    m = Machine()                          # a fresh machine: the history filter starts empty
    t0 = c % p
    m.store(T0, t0 & ((1 << 64) - 1))
    m.store(T0 + 8, t0 >> 64)
    m.evict(T0)
    m.load(T0)                             # the victim reads t0 back for the next step
    fetched = PTR // LINE in m.l2
    return statistics.median(600 + 100 * fetched + rng.gauss(0, 60) for _ in range(32))


known = 1                                  # the top bit of p is 1
for n in range(1, 48):
    c = ((known << 1 | 1) << (127 - n)) | PTR   # known bits, a 1, zeros, the pointer
    known = known << 1 | (median_probe(c) > 650)
print(f"recovered top 48 bits: {known:#_x}")
print(f"true top 48 bits:      {p >> 80:#_x}")
print(f"queries: 47, all bits correct: {known == p >> 80}")
```

```text output-of="rsa_toy.py"
recovered top 48 bits: 0xf38b_2ffc_80a4
true top 48 bits:      0xf38b_2ffc_80a4
queries: 47, all bits correct: True
```

The prime comes from a small helper that draws a random odd 128-bit number with the seed and steps to the next probable prime. Each query costs the victim one decryption; with noise this small, the median of 32 probes never mistakes one case for the other in this run.

The paper broke four implementations this way, each with inputs crafted for its scheme so that an intermediate becomes pointer-like exactly when a guess holds. The times below are the authors' means over three runs. Online time is spent co-located with the victim, building eviction sets and collecting DMP activations; offline time is post-processing such as lattice reduction.

| Target | Online | Offline |
|---|---|---|
| Go RSA-2048 decryption | 49 min | about 0 |
| OpenSSL Diffie-Hellman, 2048-bit | 138 min | about 0 |
| CRYSTALS-Kyber-512 | 59 min | 286 min |
| CRYSTALS-Dilithium-2 | 595 min | 274 min |

The authors also found the same exploitable behaviour on the M2 and M3. Intel's 13th-generation Raptor Lake cores have a DMP as well, but it fired only on the original array-of-pointers pattern in their tests, and they judged it robust to these attacks.

<Quiz id="q3" />

## Load address prediction: SLAP {#lap}

A chain of dependent loads, such as `p = p->next` in a linked list, runs one load at a time, because each address is the value returned by the previous load. If the addresses happen to follow a pattern, the core can guess the next one and issue the load before the previous one returns. González and González studied this load address prediction in 1997. SLAP showed that Apple's M2 and later processors do it.

The discovery was a timing experiment. A loop of dependent loads ran over a buffer, once with addresses that advance by a fixed stride and once with random addresses. On the M1, and on the efficiency cores of the M2 and M3, both versions took the same time. On the performance cores of the M2 the striding version pulled ahead after about 120 iterations, and on the M3 after about 320. The authors found the **load address predictor (LAP)** on the M2, M3 and M4 and on the A15, A16 and A17 phone processors, and they reported these properties:

- it keeps state per load instruction and learns a constant stride, and it activated reliably after 500 or more striding loads;
- it predicts only strides of at most 255 bytes;
- when the predicted address is cached, the core loads from it and forwards the value to dependent instructions before the real address is known;
- the [transient window](/out-of-order-execution-for-attackers#window) before the real address arrives and the core squashes the wrong work lasted up to 600 cycles.

Take a buffer at address 1000 that the attacker's code walks with a stride of 64: ten loads by the same instruction read 1000, 1064 and so on up to 1576. The next time the instruction runs, its real address is 5000, which the core must first compute from an earlier slow load. The LAP predicts $1576 + 64 = 1640$, the first word after the buffer, where another website's string happens to lie. The core reads that byte, and a dependent load touches the probe slot it selects. When the real address 5000 arrives the core squashes the work, but the probe line stays cached. Like Augury, this reads data at rest: the program never asked for byte 1640.

**Spectre-LAP.** A direct read reaches only 255 bytes past the last training address. With one more level of indirection it reaches anywhere: the attacker places the address of a secret within the LAP's reach, lets the predicted load fetch that address, and has a second, dependent load dereference it under speculation. The same trick can call a function under speculation that the program never calls. Because a speculative load finishes only on a mapped address, the gadget also tells mapped from unmapped addresses, which broke address-space layout randomisation on macOS.

**SLAP in Safari.** JavaScript has no pointers, so the browser attack is limited to the direct 255-byte reach. The authors found that Safari's engine trains the LAP well on string accesses, and Safari had no site isolation, so pages from different sites could share one renderer process and even one heap. With careful heap massaging they placed strings of a target page within 255 bytes of their own, and leaked email content from Gmail and recommendations that fingerprint a user's Amazon and Reddit activity.

## Load value prediction: FLOP {#lvp}

Many loads return the same value again and again. Lipasti, Wilkerson and Shen measured this value locality in 1996 and proposed predicting the value itself, so that dependent instructions need not wait for the load. FLOP showed that Apple's M3, M4 and A17 Pro do so; no commercial processor did when [LVI](/load-value-injection#direction) was published. Their **load value predictor (LVP)**, as the authors characterised it:

- learns constant values only, not strides, and keeps state per load instruction, for up to 72 instructions;
- predicts any value for loads of 4 bytes or less, but predicts an 8-byte load only when its value is zero, which the authors guess is meant to stop it from predicting pointers;
- mispredicted reliably after 250 training loads;
- opened windows of up to 330 cycles before the real value arrived and the core squashed the dependent work.

An LVP misprediction needs a load whose value has changed since training and whose real value is slow to arrive, for example because its line was flushed. Type checks in a JavaScript engine provide such loads. The engine reads an object's type tag and uses a field in a type-specific way only if the tag is right. The attacker runs the check many times on string objects, so the LVP learns "string". Then it passes an array of raw data instead. While the real tag is still on its way, the core runs the string path on the array, treats an attacker-written slot as the string's data pointer, and reads from any 64-bit address it names. A dependent load sends the byte into the cache before the squash.

With this type confusion, the FLOP-Data attack on Safari read location history from Google Maps, inbox content from Proton Mail and events from iCloud Calendar. FLOP-Control in Chrome used two nested mispredictions on WebAssembly's indirect calls: one picked the wrong entry from the function table, the other let the argument check pass, so a function expecting a pointer received an attacker's integer. It leaked card details and billing addresses from Square storefronts.

The model below runs both predictors on the worked examples. The LAP part walks the buffer above; the LVP part trains a type check on nine string objects whose data is a zero byte, then passes an array object whose slot holds the address 7000, where a byte 71 lies. Every legitimate path touches probe slot 0, so a second warm slot is the leak.

```python title="predictors.py"
# predictors.py: transient reads through a toy load address predictor and load value predictor.
from predict import Core

mem = {1000 + 64 * i: 0 for i in range(10)}    # attacker's buffer: 10 words, stride 64, all zero
mem[1640] = 83                                 # one stride past the buffer: another site's byte
mem[5000] = 0                                  # a harmless word the last call really reads
for i in range(9):                             # string objects: type 1, data pointer to a zero byte
    mem[2000 + 16 * i], mem[2008 + 16 * i] = 1, 6000
mem[6000] = 0
mem[3000], mem[3008] = 2, 7000                 # an array object: type 2, a slot the attacker filled
mem[7000] = 71                                 # the byte at the address the attacker chose

for dit in (False, True):
    core = Core(mem, dit=dit)
    for i in range(10):                        # LAP training: the same load walks the buffer
        core.gadget_stride(pc=0x10, addr=1000 + 64 * i)
    core.gadget_stride(pc=0x10, addr=5000)     # real address 5000, predicted 1640
    lap = sorted(core.cache)
    core.cache.clear()
    for i in range(9):                         # LVP training: the type load returns 1 nine times
        core.gadget_type(pc=0x20, obj=2000 + 16 * i)
    core.gadget_type(pc=0x20, obj=3000)        # real type 2, predicted 1
    print(f"DIT {'on ' if dit else 'off'}  LAP warm slots {lap}  LVP warm slots {sorted(core.cache)}")
```

```text output-of="predictors.py"
DIT off  LAP warm slots [0, 83]  LVP warm slots [0, 71]
DIT on   LAP warm slots [0, 83]  LVP warm slots [0]
```

The toy predictors activate after 8 repeats, far fewer than the hardware needs, and the DIT switch models what the papers report for the M3: setting the bit turns the LVP off and leaves the LAP running. The [defences section](#defences) returns to this difference.

<details><summary>Full program</summary>

```python title="predict.py"
"""predict.py: a toy core with a load address predictor (LAP) and a load value predictor (LVP).

A model of no real processor. Every load instruction (named by its pc) has one entry in each predictor.
The LAP learns the stride between the addresses one load uses; once the same stride has repeated TRAIN times,
and only for strides of at most 255 bytes, it predicts last address + stride. The LVP learns the value one load
returns; once the same value has repeated TRAIN times it predicts that value. A predicted load lets dependent
instructions run at once on the predicted address or value. When the real address or value arrives and differs,
the core squashes them, but the cache lines they filled stay. Core(dit=True) models an Apple M3 with DIT set:
the LVP is off and the LAP is not, as Kim et al. report (FLOP and SLAP).
"""
TRAIN = 8               # toy threshold; SLAP reports 500 or more striding loads, FLOP 250 constant ones
MAX_STRIDE = 255        # SLAP: the LAP predicts only strides of at most 255 bytes
LINE = 64


class Core:
    def __init__(self, mem, dit=False):
        self.mem, self.dit = mem, dit
        self.cache = set()                      # cached probe slots (one line per byte value)
        self.lap, self.lvp = {}, {}             # pc -> (last address, stride, repeats), pc -> (value, repeats)

    def predicted_address(self, pc, addr):
        last, stride, n = self.lap.get(pc, (None, 0, 0))
        guess = last + stride if n >= TRAIN and abs(stride) <= MAX_STRIDE else None
        if last is not None:
            n = n + 1 if addr - last == stride else 1
            stride = addr - last
        self.lap[pc] = (addr, stride, n)
        return guess

    def predicted_value(self, pc, value):
        old, n = self.lvp.get(pc, (None, 0))
        guess = old if n >= TRAIN and not self.dit else None
        self.lvp[pc] = (value, n + 1 if value == old else 1)
        return guess

    def touch(self, byte):
        self.cache.add(byte)                    # the transmit load: probe slot byte * LINE

    def gadget_stride(self, pc, addr):
        """y = mem[addr]; probe[y * 64]. With an address prediction, the dependent load runs first on the guess."""
        guess = self.predicted_address(pc, addr)
        if guess is not None and guess != addr:
            self.touch(self.mem.get(guess, 0))  # transient: squashed when addr arrives
        self.touch(self.mem.get(addr, 0))

    def gadget_type(self, pc, obj):
        """if (obj->type == STRING) probe[*obj->data * 64]. The type load is slow; the LVP may predict it."""
        real = self.mem[obj]
        guess = self.predicted_value(pc, real)
        if guess == 1 and real != 1:
            self.touch(self.mem.get(self.mem[obj + 8], 0))   # transient: the array's slot used as a pointer
        if real == 1:
            self.touch(self.mem.get(self.mem[obj + 8], 0))
```

</details>

![Four stages of a load stacked top to bottom: address generation, the L1 data cache, the returned value and the dependent instructions. The LAP feeds a predicted address into the L1 access before the real address is known. The DMP watches lines filled into L1 and scans them for pointer-like words. The LVP feeds a predicted value to the dependent instructions before the real value arrives. A note at the bottom says that when the real address or value differs, the core squashes the dependent work, and cache lines filled meanwhile stay.](figures/load-path.svg)

*Figure 4. Where each mechanism sits on the path of one load. The two predictors open transient windows; the DMP needs no misprediction at all.*

<Quiz id="q4" />

## Data speculation next to Spectre and LVI {#compare}

The three mechanisms differ in what they guess and in what an attacker must do to make them leak. The table puts them next to [load value injection](/load-value-injection#direction), the closest older attack.

| | DMP (GoFetch) | LAP (SLAP) | LVP (FLOP) | LVI |
|---|---|---|---|---|
| Acts on | values in a line filled into L1 | the next address of one load | the next value of one load | a value left in a buffer |
| Set up by | nothing beyond a load | a run of constant strides | a run of constant values | attacker data stored into the buffer, by the attacker or by victim code |
| Misprediction needed | no | yes | yes | a faulting or assisted load |
| What leaks | whether a stored value is pointer-like | data at rest near the trained buffer | memory read by the confused code | data the victim's gadget reaches |

Spectre variants 1 and 2 and the return-stack variants make the processor guess control flow wrongly. Speculative store bypass (variant 4) guesses that a load does not depend on an earlier store. SLAP and FLOP guess a load's address or value, and in all three of these data cases the control flow stays correct. The Spectre half of the [classification tree](/transient-execution-attacks-model#taxonomy) is sorted by the predictor that guessed wrong, and the LAP and the LVP would sit there as two more predictors. LVI also feeds a wrong value to a transient load, but the value comes from a microarchitectural buffer the attacker filled, directly or through victim code (the [poison phase](/load-value-injection#phases)), whereas the LVP replays a value from the load's own history that the attacker trained. The DMP stands apart: nothing is mispredicted and nothing is squashed. It turns a stored value into a cache footprint on the correct path, which is why a constant-time program that runs no speculative gadget at all can still leak.

## Defences and what they cost {#defences}

Where the papers tested a switch (DIT for the two predictors, and the in-order bit), the authors repeated their reverse-engineering experiment with it set and checked whether the speedup disappeared and the covert channel carried only dummy values. The DMP switches are reported more briefly, and the software and hardware measures further down are proposals the papers did not evaluate.

**DIT and the DMP.** [Arm's DIT bit](/crypto-instructions-and-accelerators#dit-doit) is a processor-state flag that any program can set at the lowest privilege level, and the operating system saves it per thread. The architecture defines it as a timing promise: while it is 1, the listed data-processing instructions take time independent of their operands, and every load and store takes time independent of the value it loads or stores. It does not mention prefetchers, so switching a DMP off under DIT is Apple's implementation choice and is not required by the architecture. GoFetch found that on the M3, setting DIT also switches off the DMP while the bit is set, and that on the M1 and M2 it does not. Apple's choice makes DIT the switch for both operand timing and the DMP, and it is a natural one: a constant-time library that sets DIT around its secret-handling code gains DMP protection there with a one-line change, while other programs keep the prefetcher's speed. On the M1 and M2 the only known switch is a bit in one of Apple's implementation-specific HID registers, which only the kernel can write and which macOS gave software no way to set when the GoFetch authors reported it in April 2024. Intel's DOIT mode, which only the operating system can turn on, disables the Raptor Lake DMP.

**DIT and the predictors.** FLOP found that DIT also turns off the LVP on the M3. The authors patched Safari to set DIT in its rendering process and measured a 4.5% slowdown on the Speedometer 3.0 browser benchmark, and 0.6% on average on a native Unix benchmark suite. DIT does not stop the LAP: SLAP's speedup was still there with the bit set on the M2 and M3. After publication, the SLAP authors reported that clearing Arm's speculative-store-bypass-safe (SSBS) bit, which is set by default, stops the LAP. Like DIT, it needs software changes. The bit belongs to the [speculative store bypass](/speculative-store-bypass#ssbd) defences.

**Running secrets where the mechanism is absent.** The M1's efficiency cores (E-cores) have no DMP, the efficiency cores of the M2 and M3 have no LAP, and the M3's have no LVP, so moving secret-handling code there, for example by asking macOS to run the thread at background priority, avoids the mechanisms measured absent on that chip; GoFetch did not report whether the M2's and M3's efficiency cores have a DMP. It needs no change to the cryptographic code, but it costs speed, and both papers call it brittle, because a future chip may add the mechanism to its efficiency cores without notice.

**Software changes.** Blinding keeps secret-dependent values from ever forming an attacker-chosen pattern: a Diffie-Hellman implementation can mask its secret with a fresh random number for every exchange. It needs a change in every implementation and costs a lot for some schemes. In browsers, site isolation keeps pages from different sites in different processes, so another site's strings never share an address space with the attacker's script. Partitioning the JavaScript heap by several pages per site moves them out of the LAP's 255-byte reach. FLOP also suggested more randomness in Safari's types and allocations and, for Chrome, keeping WebAssembly structures in a reserved region addressed by 32-bit offsets, so a confused access cannot name an arbitrary 64-bit address.

**Switching everything off.** SLAP found a bit described as forcing the oldest instruction to run in order, which disables out-of-order execution and with it the LAP. On the M2 it dropped a PassMark benchmark score from 8098 to 2873, a slowdown of about 2.8 times, and macOS offers no way to set it.

**Hardware.** The authors of all three papers ask for a wider [hardware-software contract](/hardware-defences-against-speculation#contracts): a documented switch for each data-dependent optimisation, a way to limit a DMP to memory marked as non-sensitive, or hardware that knows which data is secret and stops speculation that touches it. [Hardware defences against speculation](/hardware-defences-against-speculation) covers designs of that last kind.

![A table with the three mechanisms as rows and four kinds of defence as columns. DMP: DIT turns it off on the M3 but not on the M1 or M2; the M1's efficiency cores lack it; a register bit that only the kernel can set disables it on the M1 and M2; blinding helps. LAP: DIT has no effect; the efficiency cores of the M2 and M3 lack it; clearing the SSBS bit stops it; site isolation and splitting the heap help in browsers. LVP: DIT turns it off on the M3, at a cost of 4.5% in a browser benchmark; it is absent on the M3 efficiency cores; no other switch is reported; site isolation helps in browsers.](figures/defences.svg)

*Figure 5. Which defence covers which mechanism. DIT is the user-level switch where it works, and it does not cover the LAP.*

**Problem.** A constant-time signing library runs on an M2 and an M3. It sets DIT around signing and never branches on or indexes with secrets. For each processor, which of the three mechanisms can still leak during signing, and what would close the gap?

> [!SOLUTION] Show solution
>
> 1. On the M3, DIT switches off the DMP and the LVP for the signing thread. The LAP stays on, so a striding load in the library could still be mispredicted into data near it. Clearing the speculative-store-bypass-safe bit around signing, or running the thread on an efficiency core, closes that gap.
> 2. The M2 has no LVP: FLOP found it on the M3, M4 and A17 and not on the M2, A15 or A16. DIT does not turn off the DMP on the M2, so if an attacker can steer a secret-dependent value into a pointer-like form, the DMP can still leak it. The LAP is also present and also unaffected by DIT.
> 3. For the M2, the remaining options are blinding the values the attacker could steer, running signing on an efficiency core, which removes the LAP (whether the M2's efficiency cores have a DMP was not reported), and keeping attackers off the cores that share its cache.

<Quiz id="q5" />

<Quiz id="q6" />

## Where the toy models stop {#limits}

The models keep only what the attacks need. The toy DMP scans 64-byte lines with an 8-entry history filter, and each query of the RSA toy starts with an empty filter. The real attack has to get past a larger filter and build eviction sets for lines inside another process, which GoFetch did with a new method it calls compound eviction sets. The probe in the toy is one noisy number per measurement, where the real attacker times a whole eviction set with a counting thread. The toy predictors use one counter per instruction and a threshold of 8, while the real ones need hundreds of training loads and have internals the papers could only partly infer. None of this changes the logic of the attacks, but it is why the published attacks took minutes to hours instead of milliseconds.

The next chapter turns to [open RISC-V cores](/transient-execution-on-riscv-cores#why-rtl), where researchers can read the RTL and fuzz it for leaks like these before a chip is built.

<Quiz id="q7" />

## Sources {#sources}

- Vicarte, Flanders, Paccagnella, Garrett-Grossman, Morrison, Fletcher and Kohlbrenner, "Augury: Using Data Memory-Dependent Prefetchers to Leak Data at Rest", IEEE Symposium on Security and Privacy 2022.
- Chen, Wang, Shome, Fletcher, Kohlbrenner, Paccagnella and Genkin, "GoFetch: Breaking Constant-Time Cryptographic Implementations Using Data Memory-Dependent Prefetchers", USENIX Security 2024.
- Kim, Genkin and Yarom, "SLAP: Data Speculation Attacks via Load Address Prediction on Apple Silicon", IEEE Symposium on Security and Privacy 2025.
- Kim, Chuang, Genkin and Yarom, "FLOP: Breaking the Apple M3 CPU via False Load Output Predictions", USENIX Security 2025.
- Yu, Hughes, Satish and Devadas, "IMP: Indirect Memory Prefetcher", MICRO 2015.
- Lipasti, Wilkerson and Shen, "Value Locality and Load Value Prediction", ASPLOS 1996.
- González and González, "Speculative Execution via Address Prediction and Data Prefetching", International Conference on Supercomputing 1997.
