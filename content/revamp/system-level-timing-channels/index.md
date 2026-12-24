---
title: "Channels Beyond the Core: DRAM Rows, Frequency Scaling, Compression and Allocators"
slug: "system-level-timing-channels"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four optimisations outside the processor core make time depend on data: DRAM row buffers, power-limited frequency scaling, hardware graphics compression and the kernel's slab allocator. This chapter explains each channel with a small model, folds in DRAMA, Hertzbleed, GPU.zip and SLUBStick, and weighs the defences and their cost."
tags: [hardware-security, side-channels, dram, row-buffer, dvfs, hertzbleed, compression, gpu, slab-allocator]
series: "hardware-security"
series_order: 84
teaches: [hws-dram-row-buffer-channel, hws-frequency-scaling-channel, hws-compression-channel, hws-allocator-timing-channel]
mentions: [hws-row-buffer-hit-conflict, hws-dram-address-mapping-functions, hws-covert-channel-protocol, hws-bsc-capacity, hws-hw-and-hd-models, hws-constant-time-rules]
prerequisites: [beyond-the-cache-core-timing-channels]
merged_from: []
---

The timing channels of the previous chapters live inside a processor core and its caches. This chapter leaves the core. A memory module keeps the last row it read open, a power controller raises the clock while the chip draws little power, a graphics processor stores repetitive pixels in fewer bytes, and the kernel hands out memory faster when a free slot is at hand. Each optimisation speeds up the common case and makes time depend on data someone may want to keep secret.

Each section builds a small Python model of the channel, folds in the published attack (DRAMA, Hertzbleed, GPU.zip and SLUBStick), and ends with the defences and their cost. Every number measured on real hardware is the paper's own.

![Four panels, one per channel. DRAM row buffer: the optimisation keeps the last row open; time reveals whether someone opened another row of the bank; the observer is a program on any core or socket. Frequency scaling: the clock rises until a power limit; time reveals how much power the data drew; the observer can be remote. GPU compression: a tile is stored in fewer bytes when its pixels repeat; time reveals whether a pixel was black or white; the observer is a web page. Kernel allocator: a free slot is handed out quickly; time reveals that a slab was full; the observer is an unprivileged process.](figures/four-channels.svg)

*Figure 1. Four optimisations outside the core, what each makes time reveal, and who can measure it.*

**Prerequisites:** [timing channels inside the core](/beyond-the-cache-core-timing-channels), [the row buffer](/tlbs-prefetchers-and-dram-as-shared-state#row-buffer) and [DRAMA's address mapping](/tlbs-prefetchers-and-dram-as-shared-state#mapping).

## The DRAM row-buffer channel {#row-buffer-channel}

Every DRAM bank holds one row open in its row buffer. An access to that row is a row hit; an access to another row of the bank is a row conflict, which must precharge and open the new row first. In the DRAM model of the [row-buffer section](/tlbs-prefetchers-and-dram-as-shared-state#row-buffer), a hit takes 75 ns and a conflict 105 ns.

The row buffer belongs to no program: every program with memory in a bank shares it, from any core and, on a multi-socket server, from any processor. A sender and a receiver can agree to signal through it (a covert channel), or a spy can watch a victim that never agreed (a side channel).

### A covert channel through one bank {#covert}

In DRAMA's covert channel the sender and the receiver each hold an address in the same bank, in different rows. The receiver accesses its address over and over, flushing it from the cache each time so that every access reaches DRAM, and averages a few access times. While the sender is idle, the receiver's row stays open and its accesses are row hits. While the sender accesses its own row, each receiver access finds the wrong row open and is a row conflict. A low mean reads as 0 and a high mean as 1. The two programs share no memory, only the memory module.

Bits travel in agreed time slots, the [slot protocol](/cache-covert-channels#sync) of cache covert channels. If the two clocks are slightly apart, the first accesses of each slot still see the previous bit. Shorter slots send more bits per second and make more errors, and the best slot length maximises the [capacity of a binary symmetric channel](/side-channel-fundamentals#capacity), $C = R\,(1 - H(e))$, where $R$ is the raw bit rate, $e$ the bit error probability and $H(e) = -e\log_2 e - (1-e)\log_2(1-e)$.

The program below runs this channel on the DRAM model. The receiver's address is in row 0 and the sender's in row 1 of bank 0. The receiver times one access every 100 ns, with Gaussian timing noise of standard deviation 6 ns, and calls a mean above 90 ns a 1. The sender acts halfway between the receiver's accesses, and its slots start 150 ns late. A slot of $n$ accesses carries one bit, so the raw rate is one bit per $n \times 100$ ns.

```python id="rowchan-core"
def transmit(bits, n):
    """receiver takes n timed accesses per bit; returns the bits it decides"""
    dram, out = Dram(), []
    for k in range(len(bits)):
        total = 0.0
        for j in range(n):
            t = (k * n + j) * STEP - STEP // 2 - LAG     # when the sender acts, on its own clock
            if t >= 0 and bits[t // (n * STEP)]:
                dram.access(S)                           # sender active: open row 1
            total += dram.access(R)[1] + rng.gauss(0, NOISE)
        out.append(1 if total / n > THRESHOLD else 0)
    return out
```

<details><summary>Full program</summary>

```python id="rowchan-full"
# rowchan.py: a covert channel and a spy through one DRAM bank's row buffer (model in dram_model.py).
# The receiver times one access every 100 ns; the sender's bit slots start 150 ns late (imperfect sync).
import math
import random
from dram_model import Dram

SEED, BITS, NOISE, STEP, LAG, THRESHOLD = 2026, 4000, 6.0, 100, 150, 90.0
R, S = 0x00000, 0x22000                  # receiver row 0 and sender row 1, both in rank 0, bank 0
rng = random.Random(SEED)


def transmit(bits, n):
    """receiver takes n timed accesses per bit; returns the bits it decides"""
    dram, out = Dram(), []
    for k in range(len(bits)):
        total = 0.0
        for j in range(n):
            t = (k * n + j) * STEP - STEP // 2 - LAG     # when the sender acts, on its own clock
            if t >= 0 and bits[t // (n * STEP)]:
                dram.access(S)                           # sender active: open row 1
            total += dram.access(R)[1] + rng.gauss(0, NOISE)
        out.append(1 if total / n > THRESHOLD else 0)
    return out


def h(e):
    return 0.0 if e in (0.0, 1.0) else -e * math.log2(e) - (1 - e) * math.log2(1 - e)


print(f"seed {SEED}: {BITS} random bits per run, noise sd {NOISE:.0f} ns, sender lags {LAG} ns")
print(" n  raw Mbit/s  errors  error rate  capacity Mbit/s")
bits = [rng.randrange(2) for _ in range(BITS)]
for n in (2, 4, 6, 8, 12, 16):
    got = transmit(bits, n)
    errs = sum(a != b for a, b in zip(bits, got))
    raw = 1e3 / (n * STEP)                               # one bit every n * 100 ns
    e = errs / BITS
    print(f"{n:2}  {raw:10.3f}  {errs:6}  {e:10.4f}  {raw * (1 - h(e)):15.3f}")

# the spy: p shares bank 0, row 0 with the victim's private line t, on another 4 KiB page
T, P, PBAR = 0x00040, 0x01000, 0x22000
touched = [3, 8, 9, 14, 21, 27]
dram, seen = Dram(), []
for step in range(32):
    dram.access(PBAR)                                    # 1. close row 0 by opening row 1
    if step in touched:
        dram.access(T)                                   # 2. the victim may run
    if dram.access(P)[1] + rng.gauss(0, NOISE) < THRESHOLD:
        seen.append(step)                                # 3. a row hit: someone opened row 0
print(f"victim touched t at steps {touched}")
print(f"spy saw row hits at steps {seen}")
```

```python id="dram-model"
# dram_model.py: a DRAM address mapping and an open-page row-buffer model.
# The mapping is the one Pessl et al. (DRAMA, USENIX Security 2016) report for a Sandy Bridge
# machine with one channel and one dual-rank DDR3 DIMM: bits 0-2 pick the byte in an 8-byte
# word, bits 3-12 the column, BA0 = a13 ^ a17, BA1 = a14 ^ a18, BA2 = a15 ^ a19, rank = a16,
# and bits 17 and up the row. The timings are friendly teaching values, not a real part's.
T_PATH, T_CL, T_RCD, T_RP = 60, 15, 15, 15     # ns: fixed path, column read, activate, precharge


def bit(a, i):
    return (a >> i) & 1


def locate(a):
    """physical address -> (rank, bank, row, column)"""
    bank = (bit(a, 13) ^ bit(a, 17)) | (bit(a, 14) ^ bit(a, 18)) << 1 | (bit(a, 15) ^ bit(a, 19)) << 2
    return bit(a, 16), bank, a >> 17, (a >> 3) & 1023


class Dram:
    def __init__(self):
        self.open = {}                     # (rank, bank) -> row held in that bank's row buffer

    def access(self, a):
        rank, bank, row, _ = locate(a)
        held = self.open.get((rank, bank))
        self.open[(rank, bank)] = row      # open-page policy: the row stays open afterwards
        if held == row:
            return "hit", T_PATH + T_CL
        if held is None:
            return "empty", T_PATH + T_RCD + T_CL
        return "conflict", T_PATH + T_RP + T_RCD + T_CL
```

</details>

```text output-of="rowchan"
seed 2026: 4000 random bits per run, noise sd 6 ns, sender lags 150 ns
 n  raw Mbit/s  errors  error rate  capacity Mbit/s
 2       5.000    2014      0.5035            0.000
 4       2.500    1053      0.2632            0.421
 6       1.667      36      0.0090            1.543
 8       1.250       0      0.0000            1.250
12       0.833       0      0.0000            0.833
16       0.625       0      0.0000            0.625
victim touched t at steps [3, 8, 9, 14, 21, 27]
spy saw row hits at steps [3, 8, 9, 14, 21, 27]
```

With the 150 ns lag, the first two accesses of every slot see the previous bit. With 2 accesses per bit the receiver is right only by chance; with 4, half the samples are stale and about a quarter of the bits are wrong. With 6, the four fresh samples outvote the two stale ones, the error rate falls to 0.9%, and the capacity peaks at 1.543 Mbit/s of model time. Longer slots make no errors and only send more slowly.

**DRAMA's channel.** Pessl, Gruss, Maurice, Schwarz and Mangard built this channel in 2016 (DRAMA, USENIX Security). Each (processor, channel, DIMM, rank, bank) combination can carry its own bit, and they used 8 at once, so each slot carried 8 bits.

They reported up to 2.1 Mbit/s of capacity on a Haswell desktop (raw 2.4 Mbit/s, 1.8% bit errors), 1.6 Mbit/s between the two processors of a Haswell-EP server (raw 2.6 Mbit/s at 8.7% errors, for which the formula above gives only 1.5), and 309 kbit/s between two virtual machines on the desktop (raw 411 kbit/s, 4.1% errors). Cache covert channels built with [Flush+Reload](/flush-reload) (2.3 Mbit/s) and [Flush+Flush](/flush-reload-variants#flush-flush) (3.8 Mbit/s) are faster, but they need shared memory, as does the cache attack that Irazoqui and colleagues showed across processors through cache coherence (2016).

> [!DEEPER] Going deeper
>
> Neither side of DRAMA's channel knows physical addresses, so both used 2 MiB pages, whose lowest 21 bits are the same in the virtual and the physical address, enough to pick banks with the reverse-engineered mapping. Between virtual machines, a hypervisor that backs guest memory with 1 GiB pages keeps the lowest 30 bits equal.

<Quiz id="q1" />

### Spying on private memory through a shared row {#spy}

A row holds data from more than one page. DRAM rows are typically 8 KiB and pages 4 KiB, and the XOR mapping often spreads one page over several banks. On DRAMA's Haswell-EP server every eighth 64-byte piece of a page lands in the same bank, so $4096/8 = 512$ bytes of a page go to one row and $8192/512 = 16$ different pages share each row. A spy owning one of those pages shares a row, though no memory, with the victim.

The spy picks an address $p$ in the same bank and row as the victim's target $t$, and a conflict address $\bar p$ in the same bank and another row. Then it repeats three steps:

1. Access $\bar p$, which closes the target row.
2. Wait while the victim runs.
3. Time an access to $p$. A row hit means that something opened the target row in the meantime, most likely the victim reading $t$ or a neighbour in the same row.

![Top panel, the covert channel in one bank. In a 0 slot the sender is idle and the receiver's accesses are row hits of 75 ns; in a 1 slot the sender opens its row before each receiver access, so the receiver sees row conflicts of 105 ns. Bottom panel, the spy: the victim's line t and the spy's line p lie in row 0 on different pages, and p-bar in row 1. Step 1 opens row 1, step 2 lets the victim run, step 3 times p, a hit meaning that row 0 was opened.](figures/row-channel.svg)

*Figure 2. The covert channel (top) and the spy's three steps (bottom) in one bank.*

The end of the program above runs 32 rounds with a victim that reads $t$ in six of them, and the spy sees exactly those six. Each probe must decide from a single access, because the spy's own access to $p$ reopens the row; with 6 ns of noise against a 30 ns gap, one probe suffices in the model.

The spy does not know which of its addresses share a row with the victim's data, so DRAMA uses a template attack: allocate a large part of memory in 4 KiB pages, trigger the event to watch (a keystroke, say), record the row-hit ratio of every address, and discard addresses that also hit without the event. On an Ivy Bridge laptop, scanning 7 GB, the authors found 1195 addresses with row hits; 59 hit with or without the event, leaving $1195 - 59 = 1136$ that hit only after a keystroke in Firefox's address bar. One address, found in less than 2 seconds, gave no false row hit in 80 seconds and missed none of 40 keystrokes on an otherwise idle system.

The row is also a finer probe than [a cache set](/eviction-sets-and-llc-attacks#llc-prime-probe). That laptop had 8 GB of DRAM and a 3 MB last-level cache of 2 slices with 2048 sets each, so $2^{33}/(64 \times 2 \times 2048) = 32768$ memory lines compete for each cache set, while one 8 KiB row holds only $8192/64 = 128$ lines, 256 times fewer.

<Quiz id="q2" />

### Stopping the row-buffer channel {#row-defences}

DRAMA's authors weighed the obvious defences. Forbidding `clflush` leaves eviction as a slower route to DRAM, which may make the covert channel impractical but leaves the spy working. Other timers replace a restricted cycle counter, cache-miss counts may not tell the attack from ordinary programs, and equalising every DRAM access costs too much. The defences that work separate the parties or remove the row state.

- **Separate processors.** A cloud provider can run each virtual machine on its own processor with only its local memory, a non-interleaved NUMA configuration, which splits the server into single-processor systems and loses many of its advantages.
- **Separate banks.** The operating system can give each security domain its own banks when it hands out physical pages, as Yun and colleagues' bank-aware allocator PALLOC does for real-time isolation (RTAS 2014). Each domain then has fewer banks and less memory parallelism.
- **Close every row.** A memory controller with a closed-page policy precharges after each access, so every access costs what an empty bank costs, 90 ns in the model, and hits and conflicts look alike. The price is every 75 ns row hit the open-page policy exists to provide.

Activating a row very often also disturbs its neighbours, the [Rowhammer effect](/rowhammer-mechanism), which DRAMA's address functions made practical on DDR4.

## Frequency scaling turns power into time {#dvfs}

[Constant-time code](/constant-time-programming#rules) keeps the number of cycles independent of secrets. A remote observer measures seconds, which are cycles divided by the clock frequency. If the frequency depends on the data, so does the time, even for code that follows every constant-time rule.

Intel processors scale voltage and frequency together in P-states, operating points 100 MHz apart. Under heavy load a processor runs at its highest turbo frequency, briefly above its thermal design power; once it reaches a power or thermal limit, the hardware lowers the frequency to stay at the limit. With Turbo Boost disabled, the highest P-state is the base frequency.

The dynamic power of CMOS logic is $P = \alpha C V^2 f$, where the [activity factor](/why-power-leaks#dynamic-power) $\alpha$ is the fraction of the capacitance $C$ that switches each cycle. Switching depends on data: more 1 bits (a higher [Hamming weight](/why-power-leaks#hw-hd)) and more bits changing between values (a higher Hamming distance) move more charge. The voltage $V$ rises with $f$ across P-states, so power grows roughly with the cube of the frequency, and at a power limit the controller settles at a lower frequency for data that switches more.

Wang, Paccagnella, He, Shacham, Fletcher and Kohlbrenner measured this on Intel desktop processors in 2022 (Hertzbleed, USENIX Security). On an i7-9700 with a 65 W design power, an all-core stress test ran at 4.5 GHz for about 8 seconds and then alternated between 3.9 and 4.0 GHz. With the instruction loop fixed and only the data changed, a loop of shifts on a register holding 16, 32 or 48 one bits alternated between 4.3 and 4.4 GHz and spent more time at 4.3 GHz the more one bits it held. Hamming weight and Hamming distance had separate, additive effects.

![A chain of six boxes. The secret data sets the switching activity, the switching activity sets the power drawn, the controller compares the average power with the limit and picks a P-state, and the frequency sets how many seconds a fixed number of cycles takes, which a remote client times. An arrow from the frequency back to the power closes the loop.](figures/dvfs-loop.svg)

*Figure 3. The frequency channel. A constant number of cycles becomes a data-dependent number of seconds.*

### A model of a power-limited core {#dvfs-model}

The program below models a core whose power at $f$ GHz, while it computes on 64-bit words of Hamming weight $w$, is $P(f, w) = (0.75 + 0.002\,w)\,f^3$ watts, under a limit of 60 W. The P-states run from 3.0 to 4.5 GHz in 100 MHz steps. Every millisecond the controller picks the fastest P-state that its saved budget allows, then adds the watts it stayed below the limit to the budget, which is roughly how a running-average power limit behaves. The job is $10^9$ cycles of constant-time work.

```python title="dvfs.py"
# dvfs.py: a toy power-limited frequency controller. Power grows with the Hamming weight w of the
# data the core computes on, the controller holds average power at the limit, and a job of a fixed
# number of cycles therefore takes a data-dependent time. All constants are teaching values.
STEPS = [round(0.1 * i, 1) for i in range(30, 46)]   # P-states 3.0 to 4.5 GHz in 100 MHz steps
LIMIT, MS, JOB = 60.0, 4000, 1e9                    # watts, control intervals of 1 ms, cycles


def power(f, w):
    return (0.75 + 0.002 * w) * f ** 3              # watts at f GHz; more 1 bits, more switching


def run(w, turbo=True):
    budget, time_at = 0.0, {}
    for _ in range(MS):
        if turbo:                                   # the fastest P-state the saved budget allows
            f = max(s for s in STEPS if power(s, w) <= LIMIT + budget)
        else:
            f = STEPS[0]                            # frequency pinned at the base, 3.0 GHz
        time_at[f] = time_at.get(f, 0) + 1
        budget += LIMIT - power(f, w)               # watts under the limit, summed over intervals
    mean_f = sum(f * n for f, n in time_at.items()) / MS
    return time_at, mean_f, JOB / (mean_f * 1e9) * 1e3


for turbo in (True, False):
    print("frequency follows power" if turbo else "frequency fixed at 3.0 GHz")
    for w in (0, 16, 32, 48, 64):
        time_at, mean_f, ms = run(w, turbo)
        top = sorted(time_at.items(), key=lambda x: -x[1])[:2]
        states = ", ".join(f"{f:.1f} GHz {n / MS:4.0%}" for f, n in sorted(top))
        print(f"  w = {w:2}: {states:24} mean {mean_f:.3f} GHz, job {ms:.1f} ms")
```

```text output-of="dvfs"
frequency follows power
  w =  0: 4.3 GHz  91%, 4.4 GHz   9% mean 4.309 GHz, job 232.1 ms
  w = 16: 4.2 GHz  51%, 4.3 GHz  49% mean 4.249 GHz, job 235.4 ms
  w = 32: 4.1 GHz   7%, 4.2 GHz  93% mean 4.193 GHz, job 238.5 ms
  w = 48: 4.1 GHz  61%, 4.2 GHz  39% mean 4.139 GHz, job 241.6 ms
  w = 64: 4.0 GHz  12%, 4.1 GHz  88% mean 4.088 GHz, job 244.6 ms
frequency fixed at 3.0 GHz
  w =  0: 3.0 GHz 100%             mean 3.000 GHz, job 333.3 ms
  w = 16: 3.0 GHz 100%             mean 3.000 GHz, job 333.3 ms
  w = 32: 3.0 GHz 100%             mean 3.000 GHz, job 333.3 ms
  w = 48: 3.0 GHz 100%             mean 3.000 GHz, job 333.3 ms
  w = 64: 3.0 GHz 100%             mean 3.000 GHz, job 333.3 ms
```

For $w = 0$, 4.3 GHz draws $0.75 \times 4.3^3 = 59.63$ W, under the limit, and 4.4 GHz draws 63.89 W, over it, so the controller alternates between them. Over a long run the average power equals the limit, so the share $x$ of time at 4.4 GHz satisfies

$$
\begin{aligned}
63.89\,x + 59.63\,(1 - x) &= 60,\\
x &= 0.087,
\end{aligned}
$$

the 9% the program prints. The mean frequency is 4.309 GHz, and the job takes $10^9 / (4.309 \times 10^9)$ seconds, 232.1 ms. For $w = 64$ the pair is 4.0 and 4.1 GHz and the job takes 244.6 ms, 5.4% longer, although it executed exactly the same cycles. With turbo disabled, the frequency stays at 3.0 GHz, the power stays under the limit, and every job takes 333.3 ms: the leak is gone, and the fastest job has become 44% slower.

### Hertzbleed: remote key extraction from constant-time code {#hertzbleed}

The controller averages power over milliseconds, millions of cycles, so an attack needs a secret that controls the power of a long computation. Hertzbleed found one in SIKE, a post-quantum key encapsulation scheme then in NIST's standardisation process, in two constant-time implementations: Cloudflare's CIRCL and Microsoft's PQCrypto-SIDH.

**Threat model.** A remote client sends chosen ciphertexts to a server that decapsulates each with its static 378-bit secret key $m$ (SIKE-751) and replies only that it has finished.

**Mechanism.** Decapsulation computes $P + [m]Q$ for two points from the ciphertext with a Montgomery three-point ladder. An attacker who knows the lowest $i$ bits of $m$ can choose the points so that, if bit $m_i$ differs from $m_{i-1}$, round $i + 1$ of the ladder produces an anomalous zero, after which every intermediate value of the ladder and of the isogeny computation is zero. Computing on zeros draws less power, the frequency rises, and decapsulation finishes sooner. One key bit decides whether thousands of field operations run on zeros.

**The attack, bit by bit.** The client sends many copies of the challenge ciphertext at once and times the replies. A total time below a cutoff, profiled with random ciphertexts, means a zero appeared and $m_i \ne m_{i-1}$; otherwise $m_i = m_{i-1}$. A long run of bits with no speedup means an earlier bit was probably wrong, since a wrong prefix never produces the zero, and the attack backtracks. Over a local network with a 688 µs round trip, it recovered the full key from CIRCL in 36 hours and from PQCrypto-SIDH in 89 hours.

Intel says all its processors are affected, the authors confirmed AMD's Zen 2 and Zen 3, and neither vendor planned a microcode patch. SIKE itself later fell to a purely mathematical attack (Castryck and Decru, 2022), so the lasting lesson is the pattern: a secret that decides whether a long computation runs on special values such as zeros becomes a power difference, then a frequency difference, then a time difference measurable over the network.

> [!DEEPER] Going deeper
>
> The frequency can also be read without timing anything. Read from an unprivileged operating-system interface, it broke kernel address randomisation in 2 minutes in the Hertzbleed paper: prefetching mapped kernel addresses gave a steady 4.04 GHz and unmapped ones 4.24 GHz. A covert channel switching between high-power and low-power loops reached 30 bit/s with 0.03% errors.
>
> The same authors later showed that Hertzbleed is not limited to SIKE or to cryptography ("DVFS Frequently Leaks Secrets", IEEE S&P 2023): the CPU's frequency also reflects work done by the integrated GPU, which let a web page steal pixels from a cross-origin iframe in Chrome. Taneja and colleagues ("Hot Pixels", USENIX Security 2023) reached similar results with frequency, power and temperature on GPUs and Arm systems-on-chip. Earlier software power attacks read the processor's energy counters directly and were stopped by [restricting those counters](/software-visible-power-channels#defences); the frequency channel needs no counter, which is why it survives that defence. The [software-visible power channels](/software-visible-power-channels#platypus) chapter covers the counter-based attacks.

### Fixing the frequency, or the data {#dvfs-defences}

There are two places to break the loop of Figure 3.

- **Fix the frequency.** Disabling Turbo Boost, or SpeedStep and its hardware-controlled successor HWP, in the firmware keeps the frequency at the base, so it never settles at a power limit. The performance loss is significant (44% for the fastest job in the model), and the fix may fail where an attacker can lower the power limits: in concurrent work, Liu and colleagues lowered them with privileged access and extracted AES-NI keys.
- **Fix the data.** The SIKE implementations adopted a check proposed by De Feo and colleagues that rejects the attack ciphertexts: before the ladder, validate that the ciphertext holds two linearly independent points of the correct order. It cost 5% in CIRCL and 11% in PQCrypto-SIDH. In general, [masking](/masking-in-software) and [blinding](/cache-attacks-on-public-key-code#blinding) decorrelate the operands from the secret, so the power averaged over a millisecond no longer depends on it.

Instruction-timing promises (RISC-V Zkt, Arm DIT, Intel DOIT) count cycles per instruction, so none covers this channel, as Intel's own guidance states ([what the timing promises cover](/crypto-instructions-and-accelerators#dit-doit)).

<Quiz id="q3" />

<Quiz id="q4" />

## Compression makes size and time depend on content {#compression}

Moving data costs more than computing on it, so systems compress web responses, swapped pages and images. A compressed object's size, and the time to move it, depend on how redundant the content is. Kelsey described the leak in 2002, and later HTTPS attacks used it: chosen text placed next to a secret in a compressed message comes out shorter when a guess repeats part of the secret. Software compression can be switched off for secret data; compression done invisibly by hardware cannot. Compressed caches were shown to leak in research (Tsai and colleagues, "Safecracker", ASPLOS 2020), and GPU.zip found such compression already shipping in graphics hardware.

### How an integrated GPU compresses a tile {#gpu-compression}

GPUs store images as surfaces laid out in tiles, so that nearby pixels share cache lines; on Intel's integrated GPUs a 64-byte line holds a 4 × 4 window of 4-byte RGBA pixels. Every major GPU vendor compresses surfaces losslessly without software asking. This saves no memory, since metadata is added, but cuts memory traffic for surfaces whose pixels repeat. The GPU.zip authors reverse-engineered two schemes: Intel's 8th-generation and later integrated GPUs try to store a pair of lines, a 4 × 8 window of 32 pixels, in one line, and AMD's try to store four lines, an 8 × 8 window, in one, two or three.

Intel's 8th-generation rule works channel by channel. For each of R, G, B and A, the prediction is the smallest value in the window, each pixel stores its residual above that minimum, and $\ell(X)$ is the number of bits needed for the largest residual of channel $X$, or 0 when all values are equal. A 48-bit header holds, per channel, a skip bit, the 8-bit prediction and $\ell(X) - 1$ in 3 bits. That leaves

$$
\left\lfloor \frac{8 \times 64 - 48}{32} \right\rfloor = \lfloor 14.5 \rfloor = 14
$$

whole bits per pixel, since 15 would need $32 \times 15 + 48 = 528$ bits, more than a line's 512. The pair fits in one line exactly when $\ell(R) + \ell(G) + \ell(B) + \ell(A) \le 14$.

Three windows show the rule at work.

- **All black**, every pixel (0, 0, 0, 255): every $\ell$ is 0, and the pair is stored in 64 bytes.
- **A red gradient**, red from 100 to 115 and the other channels constant: the largest residual, 15, needs 4 bits, so the pair still fits in 64 bytes.
- **Noise** in R, G and B with opaque alpha: residuals near 255 need 8 bits in each of three channels, 24 in all, more than 14, so the pair takes 128 bytes.

![Three windows of 4 by 8 pixels, each with its residual widths. All black: R, G, B and A widths 0, total 0, stored in one 64-byte line. Red gradient: R width 4, the others 0, total 4, one line. Noise: R, G and B widths 8, A width 0, total 24, more than the budget of 14, stored in two lines of 128 bytes.](figures/gpu-tiles.svg)

*Figure 4. Intel's pair rule on three windows. Only windows whose residuals fit 14 bits per pixel move half the bytes.*

### GPU.zip: stealing pixels across origins {#gpu-zip}

In 2024, Wang, Paccagnella, Gang, Vasquez, Kohlbrenner, Shacham and Fletcher turned this into an attack on the web (GPU.zip, IEEE S&P).

**Threat model.** The victim visits the attacker's web page, which embeds in a cross-origin iframe a site where the victim is logged in, such as Wikipedia showing the user name. The same-origin policy stops the page from reading the iframe's pixels, but it may apply SVG filters to the iframe, filters made constant-time after Paul Stone's 2013 timing attack on them.

**Mechanism.** The page runs a pipeline of filters for each target pixel.

1. Isolate one pixel of the iframe, binarise it to black or white, and enlarge it to 2000 × 2000 pixels; the result is still cross-origin and unreadable.
2. Generate deterministic noise (the `feTurbulence` filter) and multiply it with the enlarged pixel (`feBlend` in multiply mode), repeated over many layers. A black pixel gives all-black layers; a white pixel gives noise.
3. The GPU compresses the black layers and cannot compress the noise, so DRAM traffic and last-level-cache occupancy differ. The authors measured about half the traffic for compressible layers.
4. Time the frames with `requestAnimationFrame`, or time a walk over the last-level cache afterwards, and compare with thresholds profiled on pixels of known colour.

The program below runs the pipeline on the pair rule. The surface is 64 × 64 pixels, 128 windows; each of 10 layers is written and read once per frame at 8 GB/s, with a fixed 100 µs per frame and Gaussian noise of standard deviation 10 µs; the attacker averages 8 frames per pixel. The secret is a 5 × 5 letter, `#` for white.

```python id="gpuzip-core"
def pair_bytes(pixels):
    """bytes a 32-pixel window takes: 64 if R, G, B and A residual widths sum to at most 14 bits"""
    need = sum((max(ch) - min(ch)).bit_length() for ch in zip(*pixels))
    return 64 if need <= 14 else 128


def frame_us(white):
    """one frame of the filter stack: black stays black, white becomes turbulence noise"""
    moved = 0
    for _ in range(PAIRS):
        if white:
            window = [tuple(rng.randrange(256) for _ in range(3)) + (255,) for _ in range(32)]
        else:
            window = [(0, 0, 0, 255)] * 32
        moved += 2 * LAYERS * pair_bytes(window)          # every layer writes and reads the surface
    return FIXED_US + moved / BYTES_PER_NS / 1e3 + rng.gauss(0, NOISE)
```

<details><summary>Full program</summary>

```python id="gpuzip-full"
# gpuzip.py: pixel stealing through a model of Intel's 8th-generation iGPU compression (GPU.zip,
# IEEE S&P 2024). A 4x8 window of 32 RGBA pixels (two 64-byte lines) is stored in one line when
# its residuals fit 14 bits per pixel; rendering time follows the bytes moved, plus Gaussian noise.
import random

SEED, LAYERS, FRAMES, NOISE = 2026, 10, 8, 10.0       # noise sd in microseconds per frame
PAIRS, BYTES_PER_NS, FIXED_US = 128, 8, 100.0         # a 64 x 64 pixel surface, 8 GB/s, frame overhead
rng = random.Random(SEED)
SECRET = ["..#..", ".#.#.", "#...#", "#####", "#...#"]   # the cross-origin pixels, # is white


def pair_bytes(pixels):
    """bytes a 32-pixel window takes: 64 if R, G, B and A residual widths sum to at most 14 bits"""
    need = sum((max(ch) - min(ch)).bit_length() for ch in zip(*pixels))
    return 64 if need <= 14 else 128


def frame_us(white):
    """one frame of the filter stack: black stays black, white becomes turbulence noise"""
    moved = 0
    for _ in range(PAIRS):
        if white:
            window = [tuple(rng.randrange(256) for _ in range(3)) + (255,) for _ in range(32)]
        else:
            window = [(0, 0, 0, 255)] * 32
        moved += 2 * LAYERS * pair_bytes(window)          # every layer writes and reads the surface
    return FIXED_US + moved / BYTES_PER_NS / 1e3 + rng.gauss(0, NOISE)


black = sum(frame_us(False) for _ in range(FRAMES)) / FRAMES   # profiling with known pixels
white = sum(frame_us(True) for _ in range(FRAMES)) / FRAMES
cut = (black + white) / 2
print(f"seed {SEED}: profiled black {black:.1f} us, white {white:.1f} us, threshold {cut:.1f} us")
right = 0
for row in SECRET:
    guess = ""
    for px in row:
        t = sum(frame_us(px == "#") for _ in range(FRAMES)) / FRAMES
        guess += "#" if t > cut else "."
        right += guess[-1] == px
    print(f"  {row}   {guess}")
print(f"{right} of {sum(map(len, SECRET))} pixels right")
```

</details>

```text output-of="gpuzip"
seed 2026: profiled black 118.9 us, white 135.3 us, threshold 127.1 us
  ..#..   ..#..
  .#.#.   .#.#.
  #...#   #...#
  #####   #####
  #...#   #...#
25 of 25 pixels right
```

A black frame moves $128 \times 64 \times 2 \times 10 = 163840$ bytes, 20.48 µs at 8 GB/s, and a white frame twice that, 40.96 µs. The 20 µs gap is twice the noise of one frame, and averaging 8 frames shrinks the noise by $\sqrt{8}$, so every pixel comes out right.

**Results.** In Chrome (April 2023), the attack reconstructed cross-origin test patterns on integrated GPUs from Intel, AMD, Apple and Arm, and on Nvidia discrete GPUs. Stealing a Wikipedia user name while other tabs played video took 30 minutes at 97.0% accuracy on an AMD Ryzen 7 4800U and 215 minutes at 98.3% on an Intel i7-8700. Firefox and Safari were not affected, because they lack at least one of the three things the attack needs: cross-origin iframes loaded with the user's cookies, SVG filters on iframes, and filter rendering on the GPU.

### Defences against compression channels {#compression-defences}

- **The victim site.** A site that refuses to be framed by other origins, with the `X-Frame-Options` header or the `frame-ancestors` directive of its Content Security Policy, cannot be targeted this way.
- **The browser.** Lacking any one of the three conditions, as Firefox and Safari do, closes this attack.
- **The GPU.** The vendors, told in March 2023, largely declined to act: one called the channel outside its threat model, another said mitigation was the job of software. Disabling compression gives up its bandwidth, and secret algorithms did not stop reverse engineering. A lossy fallback with a fixed ratio would degrade images and could leave other channels such as Hertzbleed. Intel GPUs compress surfaces in one tiling format and not the other, which lets software opt a buffer out today, a trick the next GPU may not honour.
- **A contract.** The authors propose that hardware give software a policy such as "disable data-dependent compression" for chosen buffers, the switch software compression has always had.

<Quiz id="q5" />

## The kernel allocator's fast and slow paths {#allocator}

Kernel exploits often depend on where objects sit in the kernel heap. User programs cannot see that layout, but they can time allocations, which reveal the allocator's state.

Linux's page allocator, a buddy allocator, hands out runs of $2^n$ pages. On top of it, the SLUB allocator keeps caches of fixed-size objects in slabs. The generic cache kmalloc-256, for example, serves requests of up to 256 bytes from slabs of one 4096-byte page, $4096/256 = 16$ objects each, in the kernels SLUBStick studied; larger caches use several pages per slab. An allocation looks in five places in order: the per-CPU free list, the free list of the CPU's current slab, the CPU's partial slabs, the memory node's partial slabs, and finally the page allocator for a fresh page. Each level is slower, the last much slower. When freeing leaves more empty slabs than the node's partial list may hold, SLUB returns their pages to the page allocator, which can reuse them for anything, page tables included.

![A bar chart of 40 simulated allocation times. Most bars are near 1350 ticks; three, at allocations 2, 18 and 34, rise above the dashed threshold at 2000 ticks, where the current slab was full and a fresh page came from the page allocator. Braces group allocations 2 to 17 and 18 to 33 as the 16 objects of one slab each.](figures/slab-timing.svg)

*Figure 5. Allocation times on the toy kmalloc-256 cache. A slow allocation marks the first object of a new slab.*

### Timing allocations from user space {#timing-allocations}

Most system calls that allocate an object also do other work, which hides the allocation time, so SLUBStick separates the two jobs. An allocation call creates the object the attacker keeps, and right after it the attacker times a measurement call: a system call that allocates a buffer of the same size, copies user data into it, fails a validity check and frees it again. The `add_key` system call with an invalid description is one example, and the authors found such a call for every generic cache from kmalloc-8 to kmalloc-4096. On an Intel i7-1260P, fast allocations from kmalloc-256 took 1359 ± 34 ticks of the time-stamp counter and slow ones more than 2439.

The program below models this on kmalloc-256 with friendly numbers: fast allocations take 1350 ticks and slow ones 2700, with noise of standard deviation 60 ticks, and the attacker calls anything above 2000 slow. The current slab has a few free slots, a number the attacker does not know.

```python title="slab.py"
# slab.py: the allocator timing channel SLUBStick uses, on a toy kmalloc-256 cache. A slab is one
# 4 KiB page of 16 objects; an allocation that finds no free slot takes a fresh page (slow path).
import random

SEED, PER_SLAB, ALLOCS = 2026, 4096 // 256, 40
FAST, SLOW, NOISE, CUT = 1350, 2700, 60, 2000          # timer ticks; the attacker's threshold is CUT
rng = random.Random(SEED)
free_left = rng.randrange(1, PER_SLAB)                # free slots in the current slab: unknown to the attacker

times, slab_of, slab = [], [], 0
for i in range(ALLOCS):
    if free_left == 0:                                # slow path: a new page from the page allocator
        slab, free_left, base = slab + 1, PER_SLAB, SLOW
    else:
        base = FAST
    free_left -= 1
    slab_of.append(slab)
    times.append(base + rng.gauss(0, NOISE))

slow = [i for i, t in enumerate(times) if t > CUT]   # the attacker sees only the times
groups = [list(range(a, b)) for a, b in zip([0] + slow, slow + [ALLOCS])]
print(f"seed {SEED}: {PER_SLAB} objects per slab, {ALLOCS} timed allocations")
print("slow allocations at", slow, "taking", [round(times[i]) for i in slow], "ticks")
for g in groups:
    print(f"  objects {g[0]:2}-{g[-1]:2} share a slab")
print("groups match the true slabs:", all(len({slab_of[i] for i in g}) == 1 for g in groups))
```

```text output-of="slab"
seed 2026: 16 objects per slab, 40 timed allocations
slow allocations at [2, 18, 34] taking [2611, 2826, 2642] ticks
  objects  0- 1 share a slab
  objects  2-17 share a slab
  objects 18-33 share a slab
  objects 34-39 share a slab
groups match the true slabs: True
```

The slow allocations at 2, 18 and 34, 16 apart, mark the slab boundaries. Objects 2 to 17 fill one slab, so the attacker knows which 16 objects to free to empty it and release its page.

### SLUBStick: from timing to a reliable cross-cache attack {#slubstick}

Linux keeps security-critical objects, such as credentials, in caches separate from ordinary objects, so a bug that corrupts a few bytes of an object in a generic cache cannot reach them directly. A cross-cache attack goes around this separation through page reuse: empty the slab that holds the buggy object so that its page returns to the page allocator, then have a different, sensitive user reuse the page while the bug still writes into it. Before SLUBStick, such attacks on generic caches succeeded only about 40% of the time, often crashing the machine, because other allocations hid when a slab was full or empty.

In 2024, Maar, Gast, Unterguggenberger, Oberhuber and Mangard made the step reliable with the timing channel (SLUBStick, USENIX Security). The attacker is an unprivileged local user; the kernel has one heap bug (a double free, a use-after-free or a limited out-of-bounds write) and all the usual hardening, from write-xor-execute to kernel control-flow integrity. Grouping objects by slab tells the attacker which objects to free to recycle the target page and when that happens. The page is then reclaimed as a page table, and the limited write changes one page-table entry, giving read and write access to arbitrary physical memory. Recycling and reclaiming succeeded 99.3% to 99.9% of the time for caches with one-page slabs and 82.1% to 93.5% for multi-page slabs. They showed privilege escalation and container escape with a synthetic bug and 9 real vulnerabilities on x86-64 and 64-bit Arm. PSPRAY (Lee and colleagues, USENIX Security 2023) had used allocator timing earlier, through a call that newer kernels moved to a separate cache.

### Defences for the allocator {#allocator-defences}

Making every allocation as slow as the slowest path would throw away the reason for the free lists, so the defences target what the signal enables.

- **Existing hardening.** Randomised free lists, protected slab metadata, quarantines for freed objects, heap separation and random assignment of allocation sites to generic caches all appear ineffective against SLUBStick; the timing channel even reveals whether two allocation sites share a cache.
- **Type-based caches.** AUTOSLAB, in the commercial grsecurity patches, gives each allocation type its own cache, but many useful primitives share the type `char *`, so that cache remains exploitable.
- **No page reuse across caches.** SLAB_VIRTUAL, proposed by Rizzo and Horn in 2023, gives each cache its own virtual addresses, so a stale pointer into a freed slab never reaches another cache's objects. Kernel maintainers objected to its overhead and its incompatibility with DMA, and excluding DMA memory would leave more than 350 allocation sites unprotected.
- **Protected page tables.** Several research designs keep page tables where ordinary kernel writes cannot reach them.

The authors conclude that none of these gives complete protection. The underlying cause is the memory-safety bug itself, the subject of [memory-safety errors](/memory-safety-errors-on-riscv) and of capability hardware such as [CHERI](/cheri-capabilities).

<Quiz id="q6" />

## The common thread and what defences cost {#common-thread}

Each channel comes from an optimisation whose whole benefit is treating some data differently, so removing the data dependence removes the benefit.

| Channel | What sets the time | Defence | Its cost |
|---|---|---|---|
| DRAM row buffer | another program's row in the bank | separate sockets or banks; closed rows | memory parallelism; every row hit |
| Frequency scaling | power drawn by the data | fixed frequency; masked or validated inputs | turbo performance; cipher overhead |
| GPU compression | redundancy of the pixels | refuse framing; opt-out switch | none for the site; vendor work |
| Kernel allocator | whether the slab is full | separate pages per cache | memory overhead; DMA support |

The working defences fall into three groups: separate the parties (banks, sockets, unframeable pages, slabs that never change cache), change the data so that the dependence carries nothing secret (masking, blinding, input validation), or give software a switch for sensitive data (a fixed frequency, skipping compression). [Constant-time programming](/beyond-the-cache-core-timing-channels#defences) governs one program's instructions and addresses; these channels need guarantees from the system around it.

> [!DEEPER] Going deeper
>
> Not every channel outside the cache is a system-level one. A 2023 preprint by Jin and colleagues ("Timing the Transient Execution: A New Side-Channel Attack on Intel CPUs") found that a change to the flags register during transient execution makes a later conditional jump slightly slower, and used this instead of a cache line to carry the result of a Meltdown-style read. Like the four channels here, it leaves no footprint that cache defences watch, and the authors' proposed fixes act on the jump itself: delaying it or rewriting the flags before it. The [transient-execution model](/transient-execution-attacks-model) explains the attacks that such a channel serves.

<Quiz id="q7" />

## A last exercise {#exercise}

A two-socket cloud server with turbo enabled runs customer A's virtual machine on socket 0, serving TLS to the internet, with its memory interleaved over both sockets' DRAM, and customer B's machine on socket 1. Neither has a GPU. For each channel, can B, or any internet client, use it against A, and what closes it?

> [!SOLUTION] Show solution
>
> 1. **DRAM row buffer.** A's memory is interleaved over both sockets' DRAM, so B's memory shares banks with it, and DRAMA's channels work across processors. B can use it. A non-interleaved NUMA configuration that keeps each machine on its own socket and that socket's memory closes it.
> 2. **Frequency scaling.** Socket 0's frequency depends on the power A's code draws. B on the other socket does not see that frequency directly, but any internet client can time A's TLS handshakes, which is the Hertzbleed setting. Fixing the frequency on socket 0, or masking and validating inputs in A's cryptographic code, closes it.
> 3. **GPU compression.** The attack needs a browser rendering a framed page on a GPU. Neither machine has one, so it does not apply here.
> 4. **Kernel allocator.** Each virtual machine runs its own kernel, so B cannot time allocations in A's kernel. The channel matters for programs that share one kernel, such as containers, where SLUBStick showed container escape.

The [next chapter](/timing-and-cache-attacks-interview-questions) collects interview questions on all the timing and cache channels of these two parts.
