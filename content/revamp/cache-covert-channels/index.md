---
title: "Cache Covert Channels: Encoding Bits, Bandwidth, Error Rate and the Microcontroller Case"
slug: "cache-covert-channels"
date: "2026-12-24"
updated: "2026-12-24"
description: "How two cooperating programs send bits through a shared cache: the sender and receiver protocol, synchronisation, framing and error correction, raw bit rate against capacity, the robust cloud channel of Maurice et al., the multi-tenant microcontroller channel of Buil et al., and the defences with their cost."
tags: [hardware-security, caches, side-channels, covert-channels, prime-probe, channel-capacity, error-correction, microcontrollers, webassembly]
series: "hardware-security"
series_order: 80
teaches: [hws-covert-channel-protocol, hws-covert-bandwidth-error, hws-mcu-cache-covert-channel]
mentions: [hws-bsc-capacity, hws-prime-probe]
prerequisites: [eviction-sets-and-llc-attacks]
merged_from: []
---

A covert channel is a side channel with a cooperating sender. One program, the sender or trojan, holds data it is not allowed to pass on; another, the receiver or spy, is allowed to talk to the outside world. If both share a cache, the sender can change which lines are cached and the receiver can time its own accesses to read that change. Both programs follow every permission check, and data still crosses the boundary.

Covert channels matter in two ways. They break confinement directly: a confined browser plugin, a cloud tenant or a container on a microcontroller can leak whatever it can read. They also bound side channels: a victim that leaks by accident uses the same medium with an encoding it did not choose, so it can never leak faster than a cooperating sender, as [Side-channel fundamentals](/side-channel-fundamentals#covert) shows. Measuring how many bits per second a cooperating pair can push through a cache therefore tells a defender the worst case for that cache.

This chapter builds a cache covert channel on a simulated cache, turns it into a protocol that survives noise, measures its rate against its capacity, and then studies published channels in the cloud and on microcontrollers, with their defences.

**Prerequisites:** [Prime+Probe](/evict-time-and-prime-probe#prime-probe), [eviction sets](/eviction-sets-and-llc-attacks#eviction-set), the [cache model](/caches-for-attackers#replacement) used below, and the [binary symmetric channel](/side-channel-fundamentals#capacity).

## A covert channel through one cache set {#one-set}

The simplest channel uses one cache set that both programs can fill. The receiver owns $W$ lines that map to the set, one per way; the sender owns $W$ other lines that map to the same set. Finding such congruent lines is the [eviction-set problem](/eviction-sets-and-llc-attacks#eviction-set) of the previous chapter; here both sides have solved it.

Time is cut into **slots** of length $T$, one bit per slot.

1. **Prime.** The receiver reads its $W$ lines, so the set holds only receiver lines.
2. **Send.** To send a one, the sender reads its own $W$ lines during the slot, which evicts every receiver line. To send a zero, it does nothing.
3. **Probe.** At the end of the slot the receiver reads its lines again and times the whole read. Many misses mean a one, all hits a zero. The probe also loads the lines back, so it primes the set for the next slot.

This is Prime+Probe with the roles changed: the sender wants to be seen, so it can use the whole set and choose its timing.

The model below has 64 sets of $W = 4$ ways with 64-byte lines and LRU replacement. A probed line costs 40 cycles when it hits and 200 cycles when it misses, and each timed probe carries Gaussian noise with a standard deviation of 20 cycles. A probe of four hits takes $4 \times 40 = 160$ cycles and a probe of four misses $4 \times 200 = 800$ cycles. Other programs on the machine sometimes touch the set too. One foreign line evicts one receiver line and turns a quiet probe into $3 \times 40 + 200 = 320$ cycles, which is still far below 800.

![Top: four slots of length T carrying the bits 1, 0, 0, 1. In slots 0 and 3 the sender evicts the set in the middle of the slot, in slots 1 and 2 it is idle, and in slot 2 another program touches the set once. At each slot end the receiver probes: 800 cycles, 160, 320 and 800, decoded as 1, 0, 0, 1. Bottom: two slots carrying 1 and 0 in which the sender's eviction comes late, lands in the second slot, and the receiver reads 160 then 800, decoding 0 and 1.](figures/timeline.svg)

*Figure 1. A cache covert channel in time. Bottom: an eviction that comes late lands in the wrong slot and spoils two bits.*

The receiver must probe the most recently used line first, and so it reverses its order on every probe. With LRU, probing in loading order would turn one foreign line into four misses ([the probe-order cascade](/evict-time-and-prime-probe#prime-probe)); reversing makes a probe miss exactly once per line that was really evicted.

The program sends the byte `K` (binary 01001011) through this model with 4 µs slots on a busy machine, where other programs touch the set about once every 100 µs and the sender's accesses wander by 0.2 µs. The receiver decodes with a threshold it computes from the samples themselves, explained in [the threshold section](#threshold).

```python title="onebyte.py"
# Send the byte 'K' through one cache set and decode it (simulated, seed 2026).
from covert import transmit, decode, W, HIT, MISS

byte = ord("K")
bits = [(byte >> (7 - i)) & 1 for i in range(8)]       # most significant bit first
times = transmit(bits, T=4.0, lam=0.01, jit=0.2)       # 4 us slots, a busy machine
got, th = decode(times)

print(f"all hits {W * HIT} cycles, all misses {W * MISS} cycles")
print("slot  sent  probe time  decoded")
for i, (b, t, g) in enumerate(zip(bits, times, got)):
    print(f"{i:4}  {b:4}  {t:10.1f}  {g:7}")
print(f"threshold {th:.1f} cycles, received {chr(int(''.join(map(str, got)), 2))!r}")
```

```text id="onebyte-out"
all hits 160 cycles, all misses 800 cycles
slot  sent  probe time  decoded
   0     0       127.2        0
   1     1       787.8        1
   2     0       323.8        0
   3     0       126.9        0
   4     1       792.7        1
   5     0       153.6        0
   6     1       812.0        1
   7     1       772.1        1
threshold 487.0 cycles, received 'K'
```

Slot 2 shows a foreign access: one miss, about 320 cycles, correctly read as a zero. The full model is below.

<details><summary>Full program</summary>

```python title="covert.py" id="covert-full"
"""covert: a Prime+Probe covert channel on one set of the chapter's cache model.

Time runs in microseconds. In every slot of length T the sender either touches W lines
congruent to the receiver's set (bit 1) or does nothing (bit 0); at the end of the slot
the receiver probes its own W lines and times the probe. Noise, all simulated:
- other programs touch the set as a Poisson process with rate `lam` per microsecond;
- the sender's accesses come early or late by Gaussian jitter `jit` microseconds;
- with probability `lose` the receiver is descheduled and misses a probe entirely;
- each probe time carries Gaussian measurement noise of SIGMA cycles.
Latencies are a stated model (HIT and MISS cycles per probed line), not a measurement.
"""
import math
import random

from cachesim import Cache

S, W, B = 64, 4, 64            # 64 sets, 4 ways, 64-byte lines
SET = 5                        # the set the two sides agreed on
HIT, MISS, SIGMA = 40, 200, 20  # cycles per probed line; noise of one timed probe


def line(tag):
    """Base address of the line with this tag in set SET."""
    return (tag * S + SET) * B


def transmit(bits, T, lam=0.0, jit=0.0, lose=0.0, seed=2026):
    """Send `bits`, one per slot of T microseconds; return the receiver's probe times."""
    rng = random.Random(seed)
    cache = Cache(S, W, B)
    rx = [line(t) for t in range(W)]                 # the receiver's lines
    tx = [line(t) for t in range(100, 100 + W)]      # the sender's congruent lines
    for a in rx:
        cache.access(a)                              # prime
    ev = []
    for i, b in enumerate(bits):
        if b:
            ev.append(((i + 0.5) * T + rng.gauss(0, jit), 1, i))
        ev.append(((i + 1) * T, 2, i))
    t, other = 0.0, 1000
    while lam > 0:
        t += rng.expovariate(lam)
        if t >= len(bits) * T:
            break
        ev.append((t, 0, other))
        other += 1
    ev.sort()
    times, order = [], rx
    for _, kind, x in ev:
        if kind == 1:                                # the sender evicts the set
            for a in tx:
                cache.access(a)
        elif kind == 0:                              # someone else touches the set
            cache.access(line(x))
        elif rng.random() >= lose:                   # the receiver probes ...
            order = order[::-1]                      # ... most recently used line first
            misses = sum(not cache.access(a)[0] for a in order)
            times.append(W * HIT + misses * (MISS - HIT) + rng.gauss(0, SIGMA))
    return times


def kmeans(xs, k=2, rounds=50):
    """One-dimensional k-means: k centroids, sorted, starting evenly between min and max."""
    lo, hi = min(xs), max(xs)
    c = [lo + (hi - lo) * j / (k - 1) for j in range(k)]
    for _ in range(rounds):
        groups = [[] for _ in range(k)]
        for x in xs:
            groups[min(range(k), key=lambda j: abs(x - c[j]))].append(x)
        new = [sum(g) / len(g) if g else c[j] for j, g in enumerate(groups)]
        if new == c:
            break
        c = new
    return sorted(c)


def decode(times):
    """Two-means threshold halfway between the centroids; slow means 1."""
    c0, c1 = kmeans(times)
    th = (c0 + c1) / 2
    return [1 if x > th else 0 for x in times], th


def H(p):
    """Binary entropy in bits."""
    return 0.0 if p in (0.0, 1.0) else -p * math.log2(p) - (1 - p) * math.log2(1 - p)
```

</details>

The same protocol works with other primitives. With shared memory, such as a page of a common library, the sender loads one shared line for a one and the receiver reloads and flushes it, which is a [Flush+Reload](/flush-reload#cycle) channel: faster and less noisy, but it needs the shared page and a flush instruction. Prime+Probe needs neither, which is why the later channels use it.

<Quiz id="q1" />

## Agreeing on time: slots and synchronisation {#sync}

A channel needs both sides to agree on where each slot begins. On a desktop processor both can read a fast shared clock, such as the x86 time stamp counter or the RISC-V `rdtime` counter, and cut time into slots of $T$ at agreed multiples. Keeping that agreement while the operating system runs other work is harder. Three things go wrong, and each produces a different kind of error.

- **Jitter.** The sender's eviction comes a little early or late because of interrupts, other threads or its own cache misses. If it drifts across a slot boundary, the eviction is counted in the neighbouring slot, as in the bottom of Figure 1. A late one becomes a zero in its own slot and may turn a neighbouring zero into a one. These errors grow quickly once $T$ is only a few times the jitter.
- **Background activity.** Other programs touch the set at random times. The longer the slot, the more foreign lines arrive in it, and enough of them make a zero look like a one.
- **Lost slots.** When the receiver is descheduled for a whole slot, one probe never happens. The next probe sees the evictions of two slots at once, and from then on every reading belongs to a different slot than the receiver thinks. This happens when the receiver counts its probes, as this chapter's model does, or when the two sides have no clock they can compare, as with virtual machines or microcontroller containers. A receiver that stamps every probe with the shared clock can notice the gap and mark the slot as lost, an erasure at a known place, which a code handles far more easily. An unnoticed lost slot deletes a bit, and a sender that is descheduled can likewise insert one.

The first two produce **substitutions**: a bit arrives flipped in its correct place. The third produces **insertions and deletions**, which shift everything that follows. The difference decides which repairs work.

Two common methods work without a perfect shared clock. A **preamble** is a fixed bit pattern at the start of each block of data; the receiver searches for it and counts slots from there, so drift is corrected every block. A **handshake** uses a second channel in the other direction, often a second cache set: the receiver signals when it has read a block, and the sender waits for that signal before it sends the next one. Handshakes make the channel slower but self-clocking, and they also carry the acknowledgements that resending needs.

## Telling zero from one without a fixed threshold {#threshold}

The receiver must decide which probe times mean a one. A threshold halfway between "all hits" and "all misses" works in the model, but on a real system the two levels depend on the processor, the cache, the sender and the current noise, so a threshold chosen on one machine fails on another. The receiver can instead learn the threshold from what it receives.

**One-dimensional two-means clustering** does this. Put one centroid at the smallest sample and one at the largest. Assign every sample to the nearer centroid, move each centroid to the mean of its samples, and repeat until no sample changes side. The threshold is halfway between the two centroids.

Take six probe times, 150, 330, 790, 170, 810 and 780 cycles. The centroids start at 150 and 810. The samples 150, 170 and 330 are nearer 150, and 780, 790 and 810 are nearer 810, so the centroids move to

$$
\begin{aligned}
c_0 &= \tfrac{150 + 170 + 330}{3} = 216.7,\\
c_1 &= \tfrac{780 + 790 + 810}{3} = 793.3.
\end{aligned}
$$

No sample changes side, so the threshold is $(216.7 + 793.3)/2 = 505$ cycles. The sample 330, one foreign miss, stays in the 0 group. The full model's `kmeans` and `decode` functions do exactly this, and the run above found a threshold of 487.0 cycles.

Clustering needs a mix of both symbols in the samples, which a random message or a preamble of alternating bits provides. It also adapts: if the noise level changes, the receiver clusters the newest samples again. The same procedure with $k$ centroids separates $k$ levels, which the microcontroller channel later in this chapter uses to send several bits per symbol.

<Quiz id="q2" />

## Frames, codes and resending {#framing}

A covert channel that is to carry a file or a remote shell must deliver every bit, in order. Flipped bits call for an error-correcting code; shifted bits call for something else. The protocol here cuts the data into 32-bit payloads and wraps each in a **frame** with four parts.

- A **preamble**, the pattern 10110111 after a gap of four zeros, which the receiver searches for a few slots around the place where the frame should start. This realigns the receiver at every frame, so a lost slot damages one frame at most.
- A **sequence number** of 8 bits, so the receiver knows which part of the message a frame carries and can ignore duplicates.
- A **CRC**, here an 8-bit cyclic redundancy check over the sequence number and the payload. It detects damage but cannot repair it.
- An **error-correcting code** over the 8 + 32 + 8 = 48 bits of sequence number, payload and CRC. A Hamming(7,4) code adds three parity bits to every four data bits and repairs any single flipped bit among the seven. The 48 bits make 12 codewords, 84 bits in all, which are sent column by column, first bit of every codeword, then second bits, and so on, so that two adjacent flipped bits, which jitter often causes, fall into different codewords.

A frame is $4 + 8 + 84 = 96$ slots and carries 32 payload bits, so at best a third of the slots carry the message. Frames that fail the CRC are sent again; the acknowledgement travels back over the second channel, which the model treats as error-free.

![Top: the 48 protected bits, an 8-bit sequence number, 32 payload bits and an 8-bit CRC, become 12 Hamming codewords of 7 bits sent column by column. Middle: the frame on the wire, a gap of 4 slots, the 8-bit preamble 10110111 and 84 coded bits, 96 slots in all. Bottom: ten sent bits 1011010011; the probe after slot 3 is lost, the next reading covers slots 3 and 4 together, and three of the following readings disagree with the slots they are compared with.](figures/frame.svg)

*Figure 2. One frame, and why a lost probe defeats an error-correcting code.*

The key functions build a frame and take one apart:

```python id="framing-key"
def encode(seq, data, coded):
    body = bits_of(seq, 8) + data
    body += bits_of(crc8(body), 8)                  # 48 bits: seq, payload, CRC
    if coded:                                       # 12 codewords, sent column by column
        cw = [ham_enc(body[i:i + 4]) for i in range(0, 48, 4)]
        body = [cw[k][j] for j in range(7) for k in range(12)]
    return GAP + PRE + body


def unpack(body, coded):
    if coded:
        cw = [[body[j * 12 + k] for j in range(7)] for k in range(12)]
        body = [b for c in cw for b in ham_dec(c)]
    return value(body[:8]), body[8:40], crc8(body[:40]) == value(body[40:48])
```

The program sends a 1024-bit message as 32 frames through the cache model on the busy machine, now with one probe in 500 lost, at three slot lengths. For each it counts the frames that arrive intact without a code and with the Hamming code, and then runs the full protocol, resending until every frame passes its CRC.

```text id="framing-out"
message: 32 frames of 32 payload bits, 96 slots per coded frame
1.0 us slots, 1000.0 kbit/s raw
  no code:  7 of 32 frames intact, 8 probes lost
  Hamming: 16 of 32 frames intact, 8 probes lost
  resend: 32 of 32 right after 65 frames, goodput 164.1 kbit/s
1.4 us slots, 714.3 kbit/s raw
  no code: 23 of 32 frames intact, 5 probes lost
  Hamming: 23 of 32 frames intact, 11 probes lost
  resend: 32 of 32 right after 36 frames, goodput 211.6 kbit/s
2.0 us slots, 500.0 kbit/s raw
  no code: 27 of 32 frames intact, 6 probes lost
  Hamming: 25 of 32 frames intact, 10 probes lost
  resend: 32 of 32 right after 36 frames, goodput 148.1 kbit/s
```

At 1 µs slots, where jitter flips about 3% of the bits, the code more than doubles the intact frames, from 7 to 16. At 2 µs almost no bits flip, and the lost probes dominate: each one shifts the rest of its frame, the code meets many errors at once, and the coded frames, being longer, are hit more often, so the code makes things slightly worse. Only detection and resending deliver the whole message in every case.

The **goodput**, payload bits delivered per second, is far below the raw rate. At 1.4 µs it is

$$
\frac{1024}{36 \times 96 \times 1.4\ \mu\text{s}} = 211.6\ \text{kbit/s},
$$

where 36 frames were sent for 32 needed. The ceiling set by the frame layout alone is $714.3 / 3 = 238.1$ kbit/s, and resending four frames costs the rest. Faster slots lose more frames to errors, slower slots waste time, and the best slot length lies in between.

<details><summary>Full program</summary>

```python title="framing.py" id="framing-full"
# Frames over the simulated cache channel: a preamble finds each frame, a sequence
# number and a CRC-8 check it, an interleaved Hamming(7,4) code repairs single flipped
# bits, and frames that fail the CRC are sent again (simulated, seeds fixed).
import random
from covert import transmit, decode

PRE, GAP = [1, 0, 1, 1, 0, 1, 1, 1], [0, 0, 0, 0]
LAM, JIT, LOSE = 0.01, 0.25, 0.002                  # a busy machine


def bits_of(v, n):
    return [(v >> (n - 1 - i)) & 1 for i in range(n)]


def value(bs):
    return int("".join(map(str, bs)), 2)


def crc8(bs):                                       # polynomial x^8 + x^2 + x + 1
    r = 0
    for b in bs:
        r = ((r << 1) ^ (0x107 if (r >> 7) ^ b else 0)) & 0xFF
    return r


def ham_enc(d):                                     # 4 data bits -> positions 1..7
    p1, p2, p4 = d[0] ^ d[1] ^ d[3], d[0] ^ d[2] ^ d[3], d[1] ^ d[2] ^ d[3]
    return [p1, p2, d[0], p4, d[1], d[2], d[3]]


def ham_dec(c):                                     # repairs any one flipped bit
    s = 0
    for pos in range(1, 8):
        if c[pos - 1]:
            s ^= pos                                # the syndrome names the bad position
    c = c[:]
    if s:
        c[s - 1] ^= 1
    return [c[2], c[4], c[5], c[6]]


def encode(seq, data, coded):
    body = bits_of(seq, 8) + data
    body += bits_of(crc8(body), 8)                  # 48 bits: seq, payload, CRC
    if coded:                                       # 12 codewords, sent column by column
        cw = [ham_enc(body[i:i + 4]) for i in range(0, 48, 4)]
        body = [cw[k][j] for j in range(7) for k in range(12)]
    return GAP + PRE + body


def unpack(body, coded):
    if coded:
        cw = [[body[j * 12 + k] for j in range(7)] for k in range(12)]
        body = [b for c in cw for b in ham_dec(c)]
    return value(body[:8]), body[8:40], crc8(body[:40]) == value(body[40:48])


def receive(got, nframes, coded):
    """Look for each preamble a few slots around where it should start."""
    blen = 84 if coded else 48
    out, cur = [], len(GAP)
    for _ in range(nframes):
        hits = [j for j in range(max(0, cur - 3), cur + 4) if got[j:j + 8] == PRE]
        if hits and hits[0] + 8 + blen <= len(got):
            j = hits[0] + 8
            out.append(unpack(got[j:j + blen], coded))
            cur = j + blen + len(GAP)
        else:
            cur += len(GAP) + 8 + blen
    return out


def send(frames, coded, T, seed):
    bits = [b for seq, data in frames for b in encode(seq, data, coded)]
    times = transmit(bits, T, LAM, JIT, LOSE, seed)
    got, _ = decode(times)
    return receive(got, len(frames), coded), len(bits), len(bits) - len(times)


rng = random.Random(2026)
msg = [rng.randrange(2) for _ in range(1024)]
frames = [(i, msg[32 * i:32 * i + 32]) for i in range(32)]
print("message: 32 frames of 32 payload bits, 96 slots per coded frame")
for T in (1.0, 1.4, 2.0):
    print(f"{T} us slots, {1000 / T:.1f} kbit/s raw")
    for coded, name in [(False, "no code"), (True, "Hamming")]:
        rx, n, lost = send(frames, coded, T, seed=11)
        intact = sum((s, d) in frames for s, d, ok in rx)
        print(f"  {name}: {intact:2} of 32 frames intact, {lost} probes lost")
    todo, good, slots, sent = dict(frames), {}, 0, 0
    while todo:                                     # resend whatever failed the CRC
        rx, n, lost = send(sorted(todo.items()), True, T, seed=100 + sent)
        slots, sent = slots + n, sent + len(todo)
        for s, d, ok in rx:
            if ok and s in todo:
                good[s] = d
                del todo[s]
    right = sum(good[s] == d for s, d in frames)
    print(f"  resend: {right} of 32 right after {sent} frames, "
          f"goodput {1024 / (slots * T) * 1000:.1f} kbit/s")
```

</details>

> [!DEEPER] Going deeper
> In the Hamming(7,4) code the seven positions are numbered 1 to 7, the parity bits sit at the powers of two (positions 1, 2 and 4) and the data bits at positions 3, 5, 6 and 7. Each parity bit makes the XOR over the positions whose number contains its bit equal to zero. The data 1011 becomes the codeword 0110011. If position 5 flips, giving 0110111, the receiver XORs the numbers of all positions that hold a 1:
>
> $$
> 2 \oplus 3 \oplus 5 \oplus 6 \oplus 7 = 5,
> $$
>
> and this **syndrome** names the flipped position. A syndrome of 0 means no single flip. Two flips give the XOR of two positions, which names a third, wrong position, and the decoder then makes the codeword worse. That is why interleaving matters, and why a shifted frame, which looks like many flips, defeats the code. Codes built for insertions and deletions exist, but covert-channel protocols usually prefer framing, detection and resending, as networks do.

<Quiz id="q3" />

## Raw bit rate, error rate and capacity {#capacity}

Shorter slots send more bits per second and make more of them wrong. Two numbers describe a covert channel: the **raw bit rate** $R = 1/T$, and the **bit error rate** $p$ at that rate. Neither alone says how much information gets through. If errors are independent and equally likely for 0 and 1, the channel is a binary symmetric channel, whose capacity is $1 - H(p)$ bits per symbol, with $H(p) = -p\log_2 p - (1-p)\log_2(1-p)$ the binary entropy (derived in [Side-channel fundamentals](/side-channel-fundamentals#capacity)). The **information rate** is then

$$
R_{\text{info}} = R\,\bigl(1 - H(p)\bigr),
$$

the most that any code could deliver error-free at that slot length.

The program below measures $p$ on the cache model for slot lengths from 32 µs down to 0.25 µs on three machines: quiet (a foreign access every 500 µs on average, jitter 0.1 µs), busy (every 100 µs, jitter 0.25 µs) and noisy (every 25 µs, jitter 0.5 µs). Each point sends 20000 random bits.

```python title="sweep.py"
# Error rate and information rate of the simulated channel against slot length,
# on three machines (seeds fixed); draws Figures 3 and 4.
import random
from covert import transmit, decode, H
from sweepplot import draw

LEVELS = {"quiet": (0.002, 0.1), "busy": (0.01, 0.25), "noisy": (0.04, 0.5)}
SLOTS = [0.25, 0.35, 0.5, 0.7, 1, 1.4, 2, 2.8, 4, 5.6, 8, 11, 16, 23, 32]
rng = random.Random(2026)
bits = [rng.randrange(2) for _ in range(20000)]

res = {}
for name, (lam, jit) in LEVELS.items():
    for T in SLOTS:
        got, _ = decode(transmit(bits, T, lam, jit, seed=7))
        p = sum(a != b for a, b in zip(bits, got)) / len(bits)
        res[name, T] = (p, 1000 / T * (1 - H(p)))     # kbit/s through a BSC

print("   T    raw |  quiet p  info |   busy p  info |  noisy p  info")
for T in SLOTS:
    row = "".join(f" | {res[n, T][0]:8.4f} {res[n, T][1]:5.0f}" for n in LEVELS)
    print(f"{T:4}  {1000 / T:5.0f}{row}")
draw(res, LEVELS, SLOTS)
```

```text id="sweep-out"
   T    raw |  quiet p  info |   busy p  info |  noisy p  info
0.25   4000 |   0.1467  1594 |   0.3642   216 |   0.4380    44
0.35   2857 |   0.0590  1933 |   0.3027   330 |   0.4013    81
 0.5   2000 |   0.0083  1861 |   0.2119   510 |   0.3643   108
 0.7   1429 |   0.0002  1425 |   0.1163   687 |   0.3028   165
   1   1000 |   0.0000  1000 |   0.0318   797 |   0.2120   255
 1.4    714 |   0.0000   714 |   0.0028   694 |   0.1165   343
   2    500 |   0.0000   500 |   0.0001   499 |   0.0325   397
 2.8    357 |   0.0000   357 |   0.0001   357 |   0.0037   345
   4    250 |   0.0000   250 |   0.0002   249 |   0.0019   245
 5.6    179 |   0.0000   179 |   0.0003   178 |   0.0030   173
   8    125 |   0.0001   125 |   0.0008   124 |   0.0035   121
  11     91 |   0.0000    91 |   0.0009    90 |   0.0076    85
  16     62 |   0.0001    62 |   0.0019    61 |   0.0141    56
  23     43 |   0.0003    43 |   0.0029    42 |   0.0323    35
  32     31 |   0.0003    31 |   0.0035    30 |   0.0714    20
```

<details><summary>Full program</summary>

```python title="sweepplot.py" id="sweepplot-full"
"""Draws the two sweep figures from the computed results (deterministic SVG)."""
from svgplot import Figure

COLORS = {"quiet": "#1b7837", "busy": "#2166ac", "noisy": "#b2182b"}


def draw(res, levels, slots):
    raw = [1000 / T for T in slots]
    f = Figure(480, 430, "Bit error rate against raw bit rate",
               "Error rate of the simulated cache covert channel on a quiet, a busy and a noisy machine, "
               "for slot lengths from 32 down to 0.25 microseconds. Errors stay near zero at low rates "
               "and climb steeply once the slot is only a few times the sender's jitter.")
    p = f.panel(78, 24, 382, 320, (25, 4000), (0, 0.5), xlog=True)
    p.axes([31.25, 125, 500, 2000], [0, 0.1, 0.2, 0.3, 0.4, 0.5], "raw bit rate (kbit/s, log scale)",
           "bit error rate", xfmt=lambda v: f"{v:.0f}", yfmt=lambda v: f"{v:.1f}")
    for n in levels:
        ys = [res[n, T][0] for T in slots]
        p.line(raw, ys, COLORS[n])
        p.points(raw, ys, COLORS[n], r=3.5)
    p.label(32, 0.45, "quiet", COLORS["quiet"], bold=True)
    p.label(32, 0.40, "busy", COLORS["busy"], bold=True)
    p.label(32, 0.35, "noisy", COLORS["noisy"], bold=True)
    f.save("errors.svg")

    g = Figure(480, 440, "Information rate against raw bit rate",
               "Raw bit rate times the binary symmetric channel capacity 1 - H(p) for the same three machines. "
               "The dashed diagonal is an error-free channel. Each curve rises with the raw rate, peaks, "
               "and falls once errors grow faster than the rate.")
    q = g.panel(78, 24, 382, 330, (0, 4000), (0, 2000))
    q.axes([0, 1000, 2000, 3000, 4000], [0, 500, 1000, 1500, 2000], "raw bit rate (kbit/s)",
           "information rate (kbit/s)", xfmt=lambda v: f"{v:g}", yfmt=lambda v: f"{v:g}")
    q.line([0, 2000], [0, 2000], "#888888", width=1.5, dash="6 5")
    for n in levels:
        ys = [res[n, T][1] for T in slots]
        q.line(raw, ys, COLORS[n])
        q.points(raw, ys, COLORS[n], r=3.5)
    q.label(150, 1880, "quiet", COLORS["quiet"], bold=True)
    q.label(150, 1730, "busy", COLORS["busy"], bold=True)
    q.label(150, 1580, "noisy", COLORS["noisy"], bold=True)
    g.save("capacity.svg")
```

</details>

![Bit error rate against raw bit rate on a logarithmic axis from about 31 to 4000 kbit/s, one curve per machine. All three stay near zero at low rates; the noisy curve rises again slightly at the lowest rates. Above a knee the errors climb steeply: the noisy machine at about 500 kbit/s, the busy one at about 1000 and the quiet one at about 2000, reaching 0.44, 0.36 and 0.15 at 4000 kbit/s.](figures/errors.svg)

*Figure 3. Simulated bit error rate against raw bit rate. Errors explode once the slot is a few times the jitter.*

Each machine has a knee. Below it the slot is long compared with the jitter and errors are rare; above it the error rate climbs towards 0.5, where the output says nothing about the input. On the noisy machine the error rate also rises at the slowest rates, because a 32 µs slot collects so many foreign accesses that some zeros look like ones.

The information rate makes the trade-off exact. On the busy machine at 1 µs slots, $p = 0.0318$, so

$$
\begin{aligned}
H(0.0318) &= 0.2033,\\
R_{\text{info}} &= 1000 \times (1 - 0.2033)\\
&= 797\ \text{kbit/s}.
\end{aligned}
$$

That is the busy machine's best point. At 1.4 µs the channel is nearly error-free but carries only 694 kbit/s; at 0.7 µs it sends 1429 raw kbit/s but errors cut the information to 687. The quiet machine peaks at 1933 kbit/s with 0.35 µs slots and 5.9% errors, the noisy one at 397 kbit/s with 2 µs slots. In each case the best slot accepts a few percent of errors and lets coding remove them.

![Information rate against raw bit rate on linear axes up to 4000 kbit/s, with a dashed diagonal for an error-free channel. Each curve follows the diagonal and then bends away: the noisy machine peaks at about 400 kbit/s, the busy one at about 800 and the quiet one at about 1930, after which each falls as the raw rate keeps rising.](figures/capacity.svg)

*Figure 4. Information rate, raw rate times $1 - H(p)$. Each machine has a best slot length.*

The framed protocol of the previous section reached 211.6 kbit/s on the busy machine where the capacity bound allows 694 at the same slot length. Most of the gap comes from the frame layout, which spends two thirds of the slots on the gap, preamble, sequence number, CRC and code; resending costs the rest. Longer frames and stronger codes close part of the gap, but the bound has assumptions of its own. Errors here are not independent, since a late eviction spoils two neighbouring slots, and a channel with memory can carry more or less than the binary symmetric formula says. Lost slots are deletions, which the formula does not model at all. Adding deletions to the flipped bits can only lower the capacity, and even for a channel that only deletes bits no closed formula is known. The number to report for a real covert channel is therefore its measured goodput together with the error rate it achieved, with $R(1 - H(p))$ as an estimate of what better coding could reach.

**Problem.** One channel sends 500 kbit/s raw with 5% errors, another 250 kbit/s with 0.1% errors. Which carries more information?

> [!SOLUTION] Show solution
>
> 1. Compute the binary entropy of each error rate:
>
>    $$
>    \begin{aligned}
>    H(0.05) &= 0.2864,\\
>    H(0.001) &= 0.0114.
>    \end{aligned}
>    $$
>
> 2. Multiply each raw rate by $1 - H(p)$:
>
>    $$
>    \begin{aligned}
>    500 \times 0.7136 &= 356.8\ \text{kbit/s},\\
>    250 \times 0.9886 &= 247.1\ \text{kbit/s}.
>    \end{aligned}
>    $$
>
> 3. The faster, noisier channel carries more, about 1.4 times as much, provided the protocol has a code strong enough to remove 5% of errors.

<Quiz id="q4" />

## Robust channels in the cloud {#cloud}

Before 2017, published cache covert channels between virtual machines either assumed that an error-correcting code could simply be added on top, or concluded that the noise of a real cloud made such channels impractical. In 2017, Maurice, Weber, Schwarz, Giner, Gruss, Boano, Mangard and Römer showed that both assumptions were wrong (NDSS 2017, "Hello from the Other Side").

**Threat model.** Two virtual machines run on the same physical host in a public cloud, here Amazon EC2. They share no memory, so the channel uses [Prime+Probe on the shared last-level cache](/eviction-sets-and-llc-attacks#llc-prime-probe), and neither side has any privilege on the host. Before sending data, the two sides must find cache sets they both map to, which is the eviction-set problem across virtual machines.

**What they found about noise.** They characterised the noise from cache activity and interrupts and found that it does not look like independent bit flips. A sender or receiver that is interrupted or descheduled loses or gains whole bits, which is the insertion and deletion error of the previous sections. An error-correcting code applied directly therefore fails, as the coded frames failed at 2 µs above.

**What they built.** They borrowed techniques from wireless transmission protocols: the data is cut into packets, each packet carries what the receiver needs to find it and check it, errors inside a packet are corrected where possible, and packets that still fail are detected and sent again. The result sustained more than 45 KBps on Amazon EC2, about 360 kbit/s, without errors. To show that the channel was robust enough for an interactive protocol, they ran an SSH connection between two virtual machines over it, where earlier covert channels failed.

The lessons carry over to every cache channel: error rates measured in a quiet laboratory say little about a shared machine, synchronisation errors dominate under load, and reliable delivery comes from framing and resending around a modest code.

> [!DEEPER] Going deeper
> Removing timers does not remove the channel if hit or miss can be observed some other way, as [Prime+Abort](/flush-reload-variants#prime-abort) showed with TSX aborts. Thomas and Schwarz (IEEE S&P 2026) used the fact that many RISC-V cores do not keep the instruction cache coherent with stores: after code is overwritten, software must execute an explicit synchronisation instruction such as `fence.i` ([instruction fetch ordering](/riscv-csrs-fence-i-and-the-extension-landscape)) before the new bytes are guaranteed to run. If the old instruction is still in the instruction cache, the old instruction runs, and which one ran is visible in a register, so the receiver learns hit or miss without reading a clock. The channel needs code that is rewritten while it runs, so a system that forbids pages that are writable and executable at the same time makes it harder to build, since each rewrite then needs a permission change from the operating system.

<Quiz id="q5" />

## The microcontroller case {#mcu}

Microcontrollers increasingly run code from several parties at once. A host runs small isolated programs called **containers**, often compiled to WebAssembly (a portable bytecode), under a runtime such as WAMR or Wasmtime, or under an operating system that isolates applications, such as Tock OS or the Toit platform. Each container has its own permissions: one may read a sensor but not use the network, another may use the network but not the sensor. Memory isolation keeps them apart, but they still share the processor's cache.

In 2026, Buil, Lavandier, Baccelli and Gaber built a cache covert channel between such containers and measured it on four boards and four runtimes (WACE 2026, an ACM workshop on WebAssembly, cloud and edge computing).

**Threat model.** The attacker controls the code of at least two containers that passed the host's bytecode validation: a sender with access to a secret, for example sensor data, and a receiver with network access. The receiver can measure time, either through a timer function the host offers or indirectly over the network. Neither container can change its permissions, and the attacker has no physical access.

**What changes on a microcontroller.** Three things differ from a desktop processor.

- **The cache sits between the core and flash.** Code and constant data are read from flash through the cache, and RAM is not cached. The ESP32-C3, a RISC-V microcontroller, has one 16 KiB cache of 64 sets with 8 ways of 32-byte lines; the ESP32-C6, also RISC-V, has 32 KiB in 256 sets of 4 ways. A cache this small can be filled completely by reading one buffer of the same size.
- **Tenants take turns.** A WebAssembly host calls the containers' functions one after another on one core, so the receiver's probe, the sender's turn and the next probe follow each other in a fixed order. Toit and Tock containers run side by side and synchronise by sleeping.
- **Containers do not know their addresses.** A container cannot see where its data sits in flash, so it cannot pick cache sets. The channel therefore uses the whole cache: the receiver reads a buffer as large as the cache, and the sender, to send a one, reads its own buffer from flash and evicts part of the receiver's data. To send a zero it does nothing.

Making the flash reads happen took care. In WebAssembly, constant arrays compiled from C are copied into the container's linear memory, which lives in RAM. The authors used passive data segments and the `memory.init` instruction of the bulk-memory operations to read from flash on demand, which works only when the runtime executes the module from flash, as ahead-of-time (AoT) compiled WAMR and Wasmtime do. Toit and Tock containers read constant arrays from flash directly.

**Several bits per symbol.** The sender can vary how much of the cache it fills: with 2 bits per symbol, filling none, a third, two thirds or all of the sets sends 0, 1, 2 or 3. Since the sender cannot choose sets, $n$ bits need $2^n$ distinguishable fill levels. The receiver separates them by $k$-means clustering with $k = 2^n$, as in the [threshold section](#threshold), which also calibrates it automatically to each board.

![Top: a CPU core that runs one tenant at a time, a 16 KiB cache of 64 sets with 8 ways of 32-byte lines, and flash holding the receiver's 16 KiB buffer and the sender's buffer. Bottom: the 64 sets as a strip, once per 2-bit symbol; the sender touches 0 sets for symbol 0, 21 consecutive sets for 1, 43 for 2 and all 64 for 3, starting at an arbitrary set and wrapping around.](figures/mcu-cache.svg)

*Figure 5. The microcontroller channel: the whole cache is the medium, and the fill level is the symbol.*

The program models this on a 16 KiB cache like the ESP32-C3's: a cached line costs 0.05 µs, a line from flash 0.5 µs, each measurement carries Gaussian noise of 8 µs, and the timer counts whole microseconds. With LRU and a receiver that reads its buffer in order, one sender line in a set makes all eight receiver lines of that set miss, which amplifies the signal. Finally the host flushes the cache between tenants, the defence discussed in the next section.

```python id="mcu-key"
def run(n, symbols, flush=False):
    cache, L = Cache(S, W, B), 2 ** n
    for a in rx:
        cache.access(a)                   # prime
    sent, times = [], []
    for _ in range(symbols):
        v = rng.randrange(L)
        for j in range(round(v * S / (L - 1))):      # fill v/(L-1) of the sets
            cache.access((1 << 20) + (base + j) * B)
        if flush:                         # the host empties the cache between tenants
            cache = Cache(S, W, B)
        miss = sum(not cache.access(a)[0] for a in rx)   # probe, which primes again
        t = len(rx) * HIT + miss * (MISS - HIT) + rng.gauss(0, SIGMA)
        sent.append(v)
        times.append(int(t))              # a timer with 1 us resolution
    c = kmeans(times, L)
    got = [min(range(L), key=lambda j: abs(t - c[j])) for t in times]
    wrong = sum(bin(a ^ b).count("1") for a, b in zip(sent, got))
    return 1 - wrong / (n * symbols)
```

```text id="mcu-out"
probe 25.6 us with all hits, 256.0 us with all misses
1 bits/symbol,  2 levels: accuracy 100.00%
2 bits/symbol,  4 levels: accuracy 100.00%
3 bits/symbol,  8 levels: accuracy  98.33%
4 bits/symbol, 16 levels: accuracy  79.16%
5 bits/symbol, 32 levels: accuracy  69.89%
host flushes, 2 bits/symbol: accuracy  51.52%
```

The 230.4 µs between an empty and a full probe is split into $2^n - 1$ steps: 76.8 µs at 2 bits, 32.9 µs at 3 bits and 15.4 µs at 4 bits. Once a step is only about twice the noise, neighbouring levels overlap and accuracy falls. With hard decisions on each bit, treated as a binary symmetric channel, 3 bits per symbol give about $3 \times (1 - H(0.0167)) = 2.63$ bits of information per symbol and 4 bits only $4 \times (1 - H(0.2084)) = 1.05$, so for this simple decoder 3 bits per symbol is the best choice. The channel itself carries more: most errors land on a neighbouring level, and a receiver that decodes whole symbols, or a sender that labels the levels with a Gray code so that neighbouring levels differ in one bit, could get close to 3 bits per symbol at 3 or 4 bits in this model.

<details><summary>Full program</summary>

```python title="mcu.py" id="mcu-full"
# Whole-cache Prime+Probe between two tenants of a simulated microcontroller with a
# 16 KiB, 8-way cache in front of flash; n bits per symbol as 2^n fill levels.
import random
from cachesim import Cache
from covert import kmeans

S, W, B = 64, 8, 32                       # 64 sets x 8 ways x 32-byte lines = 16 KiB
HIT, MISS, SIGMA = 0.05, 0.5, 8.0         # us per line read; noise of one measurement
rng = random.Random(2026)
rx = [i * B for i in range(S * W)]        # the receiver's buffer: as big as the cache
base = rng.randrange(S)                   # where the sender's buffer starts: unknown to it


def run(n, symbols, flush=False):
    cache, L = Cache(S, W, B), 2 ** n
    for a in rx:
        cache.access(a)                   # prime
    sent, times = [], []
    for _ in range(symbols):
        v = rng.randrange(L)
        for j in range(round(v * S / (L - 1))):      # fill v/(L-1) of the sets
            cache.access((1 << 20) + (base + j) * B)
        if flush:                         # the host empties the cache between tenants
            cache = Cache(S, W, B)
        miss = sum(not cache.access(a)[0] for a in rx)   # probe, which primes again
        t = len(rx) * HIT + miss * (MISS - HIT) + rng.gauss(0, SIGMA)
        sent.append(v)
        times.append(int(t))              # a timer with 1 us resolution
    c = kmeans(times, L)
    got = [min(range(L), key=lambda j: abs(t - c[j])) for t in times]
    wrong = sum(bin(a ^ b).count("1") for a, b in zip(sent, got))
    return 1 - wrong / (n * symbols)


print(f"probe {S * W * HIT:.1f} us with all hits, {S * W * MISS:.1f} us with all misses")
for n in range(1, 6):
    print(f"{n} bits/symbol, {2 ** n:2} levels: accuracy {100 * run(n, 2000):6.2f}%")
print(f"host flushes, 2 bits/symbol: accuracy {100 * run(2, 2000, flush=True):6.2f}%")
```

</details>

**The published results.** The authors sent 25 messages of 128 bytes, 25600 bits, at one bit per symbol. The table lists the reported throughput and accuracy for a selection of boards and runtimes.

| Board and runtime | bit/s | Accuracy |
|---|---|---|
| ESP32-C3, WAMR AoT | 452.16 | 100.00% |
| ESP32-C6, WAMR AoT | 98.43 | 100.00% |
| ESP32-C6, Wasmtime | 75.25 | 99.95% |
| RP2350, Tock OS | 179.77 | 100.00% |
| ESP32-S3, Toit | 40.00 | 97.78% |

These rates are about 800 to 9000 times below the cloud channel's 360 kbit/s, because the slot is set by how often the host switches tenants. Toit containers were woken every 25 ms, one bit per wake-up, which gives exactly $1 / 0.025\ \text{s} = 40$ bit/s. Even the slowest channel is far above the 1 bit per second that the US Department of Defense's Orange Book of 1985 considered acceptable for most systems. Throughput grew linearly with the number of bits per symbol, but accuracy fell below 100% at 3 bits per symbol and dropped sharply at 4 and 5 bits, the same shape as in the model.

<Quiz id="q6" />

## Stopping the channel and what it costs {#defences}

Every cache covert channel needs three things: shared cache state that one side can change and the other can observe, an overlap or a hand-over between the two sides, and a way to tell a hit from a miss. A defence removes one of them; to evaluate it, run the channel with the defence on and check that accuracy falls to guessing, which is 50% for one bit per symbol, so that the capacity falls to zero.

Buil et al. tried five defences on the microcontrollers.

- **Disable the cache.** Every read then goes to flash and takes the same time, so the channel closes completely. The cost is large for every workload, and on the ESP32-C6 and ESP32-S3 disabling the cache means writing one-time-programmable memory, so it can never be undone. The RP2350 can switch its cache off and on at run time through a register.
- **Flush the cache between containers.** The host invalidates every line after each container runs. The receiver then always finds an empty cache, and the sender's changes are invisible. This also closes the channel completely.
- **Filter instructions.** The runtime can refuse modules that contain `memory.init`, which compilers rarely emit. This stops their implementation only; other instructions that read flash, present or future, may serve the same purpose.
- **Coarsen the timer.** Rounding the time a container can read to hundredths of a second slows the channel, but a coarse timer can be worked around, for example by interpolating between its ticks or by building a clock from a counting thread, as Schwarz, Maurice, Gruss and Mangard showed for JavaScript timers (Financial Cryptography 2017).
- **Remove timers.** This breaks legitimate programs, and a container with network access can still ask a remote party for the time.

The authors rated the first two as total protection and the last three as partial. They measured the cost of the total ones with 2 bits per symbol and a 1024-bit message, using the CoreMark benchmark for the effect on ordinary programs.

**Problem.** With Wasmtime on the RP2350, the channel took 29.45 s to send the message with 99.95% accuracy, and CoreMark scored 18.17. With flushing it took 29.96 s, accuracy fell to 49.67% and CoreMark still scored 18.17. With the cache disabled it took 1115.80 s, accuracy was 51.27% and CoreMark scored 0.3469. What does each defence cost?

> [!SOLUTION] Show solution
>
> 1. Flushing adds
>
>    $$
>    \begin{aligned}
>    29.96 - 29.45 &= 0.51\ \text{s},\\
>    \tfrac{0.51}{29.45} &= 1.7\%,
>    \end{aligned}
>    $$
>
>    to the running time, and CoreMark does not change.
>
> 2. Disabling the cache multiplies the running time by
>
>    $$
>    \tfrac{1115.80}{29.45} = 37.9,
>    $$
>
>    and the CoreMark score falls by
>
>    $$
>    1 - \tfrac{0.3469}{18.17} = 98.1\%.
>    $$
>
> 3. Both defences bring accuracy to about 50%, which is guessing, so both close the channel. Flushing does it at almost no cost; disabling the cache makes ordinary code about 50 times slower by CoreMark.

On the ESP32-C6 the flush cost more, 7.00 s against 6.51 s, a 7.5% longer run, still with no change in CoreMark and with accuracy down to 49.44%. Flushing needs board-specific code, because each board flushes its cache differently.

On application processors the same three ingredients suggest the same defences, discussed in [Defending caches](/defending-caches): **partitioning** gives each domain its own ways or its own sets ([way partitioning](/defending-caches#way-partitioning), [page colouring](/defending-caches#colouring)), so the sender cannot evict the receiver's lines at all; **flushing on a domain switch** removes the state that cannot be partitioned, such as the L1 caches; and **time protection** combines both with padding the switch to a fixed time, so that even the cost of the flush carries no information ([time protection](/defending-caches#time-protection)). Flushing alone works on a microcontroller because tenants take turns on one core. On a multicore processor two domains run at the same time, so a shared last-level cache must be partitioned, and on a core with simultaneous multithreading the two threads must belong to the same domain.

<Quiz id="q7" />

## A last exercise {#exercise}

A host runs two WebAssembly containers on an ESP32-C3-like board and switches from one container to the other every 4 ms, so each container runs for a 4 ms turn. The receiver can tell four fill levels apart with 99% accuracy per bit, and eight with 97%.

1. What raw bit rate does each choice give, if one symbol is sent per turn of the sender?
2. Which carries more information, treating each bit as a binary symmetric channel?
3. The host adds a cache flush after every container call, which costs 0.2 ms. What is the overhead, and what happens to the channel?

> [!SOLUTION] Show solution
>
> 1. A symbol needs one turn of the sender and one of the receiver, so one symbol is sent every 8 ms, 125 symbols per second. Four levels carry 2 bits, 250 bit/s raw; eight levels carry 3 bits, 375 bit/s raw.
>
> 2. Multiply by $1 - H(p)$ per bit:
>
>    $$
>    \begin{aligned}
>    1 - H(0.01) &= 0.9192,\\
>    250 \times 0.9192 &= 229.8,\\
>    1 - H(0.03) &= 0.8056,\\
>    375 \times 0.8056 &= 302.1,
>    \end{aligned}
>    $$
>
>    in bit/s, so eight levels carry more.
>
> 3. The flush adds 0.2 ms to every 4 ms turn, 5% overhead. The receiver now finds an empty cache after every sender turn whatever the sender did, so every symbol reads the same and the accuracy falls to guessing.

[Cache attacks on public-key code](/cache-attacks-on-public-key-code#granularity) turns to victims whose code leaks this way by accident.

## Sources {#sources}

- Maurice, Weber, Schwarz, Giner, Gruss, Boano, Mangard and Römer, "Hello from the Other Side: SSH over Robust Cache Covert Channels in the Cloud", NDSS 2017.
- Buil, Lavandier, Baccelli and Gaber, "Cache-based Covert Channel on Multi-Tenant Microcontrollers", WACE 2026 (ACM Workshop on WebAssembly, Cloud and Edge).
- Thomas and Schwarz, "RISCy Cache Coherence: Timer-Free Architectural Cache Attacks via Instruction/Data Cache Incoherence", IEEE S&P 2026.
- Schwarz, Maurice, Gruss and Mangard, "Fantastic Timers and Where to Find Them: High-Resolution Microarchitectural Attacks in JavaScript", Financial Cryptography and Data Security 2017.
- Ge, Yarom, Chothia and Heiser, "Time Protection: The Missing OS Abstraction", EuroSys 2019.
- US Department of Defense, "Trusted Computer System Evaluation Criteria" (the Orange Book), DoD 5200.28-STD, 1985.
