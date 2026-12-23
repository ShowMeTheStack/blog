---
title: "Physical Attacks on Memory: Cold Boot, Bus Probing, Interposers and the Memory-Encryption Threat Model"
slug: "physical-attacks-on-memory"
date: "2026-12-23"
updated: "2026-12-23"
description: "Why DRAM keeps its contents for seconds or minutes after the power is cut, how cold boot attacks, bus probes and interposers reach data outside the processor, why memory scrambling does not protect it, and the threat model a memory encryption engine has to answer."
tags: [hardware-security, dram, data-remanence, cold-boot, bus-probing, interposer, memory-scrambling, memory-encryption, threat-model]
series: "hardware-security"
series_order: 138
teaches: [hws-dram-remanence, hws-cold-boot-attack, hws-bus-probing, hws-memory-encryption-threat-model]
mentions: [dram-cell-and-refresh, hws-key-zeroisation-and-remanence]
prerequisites: [fault-countermeasures-in-software]
merged_from: []
---

Everything a processor writes to main memory leaves the chip. Disk-encryption keys, encrypted virtual machines and enclave data all sit in DRAM modules on the motherboard, a few centimetres of copper away from the processor. Page tables, PMP, enclaves and every other protection of the earlier parts of this series live inside the processor package. An attacker who can touch the machine works outside it, where none of those checks apply.

This chapter studies that attacker: the slow fading of DRAM after power is removed, the cold boot attack built on it, why memory scramblers give no protection, what a probe or interposer on the memory bus records, and what changes when the attacker can also write. It ends with the threat model that the memory encryption engines of the next chapters answer.

**Prerequisites:** [the DRAM cell and refresh](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#dram-cell), the fault-injection part of this series up to [software countermeasures](/fault-countermeasures-in-software), and for the last section [cipher modes for memory and storage](/cipher-modes-for-memory-and-storage).

## The attacker outside the package {#trust-boundary}

A threat model starts with the line between what is trusted and what is not. Here that line is the processor package (Figure 1). The cores, caches and memory controller inside it are assumed out of reach, because reading or changing them needs invasive work on the die. Outside is everything on the board: the memory modules (DIMMs), the bus to the controller, and the small serial presence detect (SPD) chip on each module, which tells the firmware at boot how the module is organised.

![On the left, a dashed green box labelled processor package, trusted, holding two boxes: cores and caches, and the memory controller. A thick line labelled memory bus runs from the memory controller to a grey box on the right labelled DIMM, which holds three DRAM chips and a small box labelled SPD. Red marker A sits by the DIMM, marker B on the bus and marker C on the SPD chip. A legend below reads: A, cold boot: chill, cut power, read elsewhere; B, probe or interposer on the bus; C, rewritten SPD: aliased addresses.](figures/threat-model.svg)

*Figure 1. The trust boundary for physical memory attacks, and the three places where the attacker reaches memory.*

The physical attacker comes in three strengths, and each later section studies one of them.

- A **snapshot attacker** gets the machine, or only its memory, once: a stolen laptop that was asleep or screen-locked, or a server module removed by an insider. The cold boot attack is the classic case (marker A).
- A **passive bus attacker** records the traffic between controller and memory with a probe or an interposer board placed between the module and its slot (marker B). It sees every command and data transfer, and changes nothing.
- An **active attacker** also changes what memory holds or returns: it overwrites a line, copies one line over another, puts back an old value, or, in the SPD attack (marker C), makes the controller address memory wrongly.

A device with direct memory access (DMA) also bypasses the core's checks, but it enters through the processor's interconnect, where an IOMMU can stop it ([DMA attacks and IOMMUs](/dma-attacks-and-iommus)). Every defence below assumes that secrets kept inside the package stay secret, and treats everything crossing the boundary as readable and changeable unless something inside the package protects it.

## DRAM remanence {#remanence}

A [DRAM cell](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#dram-cell) stores a bit as charge on a capacitor. The charge leaks away, so the controller refreshes every row within a retention period, 64 ms for DDR4. That period is set by the weakest cells in the chip; a typical cell keeps its charge for seconds.

When the power goes, refresh stops and each charged cell drifts towards its **ground state**, the value it reads once the charge has gone. Whether the ground state is 0 or 1 depends on whether one plate of the capacitor is tied to ground or to the supply, and chip designs alternate this between blocks of cells, so a fully decayed chip shows a fixed pattern of stripes. A cell already holding its ground-state value cannot become wrong; only the others can flip, and almost every flip goes towards the ground state.

The survival of stored data after power is removed is called **data remanence**. Static RAM and flash have their own forms of it, which [keys in hardware](/keys-in-hardware#zeroisation) covers; this chapter is about DRAM.

In 2008 Halderman, Schoen, Heninger, Clarkson, Paul, Calandrino, Feldman, Appelbaum and Felten measured DRAM remanence on six machines with SDRAM, DDR and DDR2 modules made between 1999 and 2007 ("Lest We Remember: Cold Boot Attacks on Encryption Keys", USENIX Security). They filled memory with a pseudorandom pattern, cut the power for a chosen time and counted the bits that differed when it came back. With about as many zeros as ones in the pattern, half the bits already sat in their ground state, so a fully decayed memory shows an error rate of about 50%. Their main findings were these.

- At operating temperature, between 25.5 °C and 44.1 °C on their machines, the fastest module lost all its data in about 2.5 seconds and the slowest took 35 seconds on average.
- Every module decayed along the same S-shaped curve: slow decay at first, then rapid decay, then slow again. They fitted the curves with a logistic function.
- Newer, denser modules tended to decay faster than older ones.
- Cooling slowed the decay dramatically. With modules cooled to about −50 °C by an inverted can of compressed-air duster, an attacker who cut the power for 60 seconds would still read 99.9% of the bits correctly on every module they tested.
- One module, cooled, unplugged and kept in liquid nitrogen at about −196 °C for 60 minutes, showed only 0.17% decay.
- The order in which cells decayed was largely the same from run to run. A few cells, typically about 0.05%, decayed to the opposite of the ground state of the cells around them.

<Quiz id="q1" />

## A model of decay with time and temperature {#decay-model}

A small model with four assumptions shows how time and temperature interact. Its numbers are simulated.

1. Half the cells hold their charged value. The other half are already in the ground state and stay correct.
2. Manufacturing variation makes some cells leak faster than others, so a charged cell keeps its value for a random time around a median $M$. The fraction of charged cells that have decayed after $t$ seconds is the S-shaped curve

$$
D(t) = \frac{t^K}{t^K + M^K},
$$

which is 0 at $t = 0$, exactly one half at $t = M$ and close to 1 for large $t$. The exponent $K$ sets how steep the middle part is; the model uses $K = 4$. On a logarithmic time axis this curve is the logistic function.

3. The bit error rate is $E(t) = \tfrac{1}{2} D(t)$, because only the charged half can be wrong.
4. Leakage current grows exponentially with temperature, so retention falls exponentially as the chip warms. The model takes $M = 10$ s at 30 °C and doubles $M$ for every 10 °C of cooling:

$$
M(T) = 10\ \text{s} \times 2^{(30 - T)/10}.
$$

A small example with these numbers: at 30 °C and $t = 5$ s,

$$
D = \frac{5^4}{5^4 + 10^4} = \frac{625}{10625} = \frac{1}{17},
$$

so $E = 1/34 \approx 2.94\%$ and about 97% of the bits are still right. Five seconds later, at $t = M = 10$ s, the error rate has reached 25%. Cooling the module by 30 °C multiplies $M$ by $2^3 = 8$, to 80 s, and the same 25% now takes 80 seconds. The program prints the error rate at three temperatures.

```python title="remanence.py"
# A model of DRAM remanence (simulated): the share of bits that read back wrong after t seconds without power.
# Assumptions: half the cells hold their charged value, the other half are already in the ground state; a charged
# cell keeps its value for a random time with median M seconds, spread as a log-logistic curve of steepness K;
# M is 10 s at 30 C and doubles for every 10 C of cooling.
M_AT_30C = 10.0      # median retention of a charged cell at 30 C, seconds
K = 4                # steepness of the decay curve
STEP_C = 10.0        # cooling by this many degrees doubles M


def median_retention(temp_c):
    return M_AT_30C * 2 ** ((30 - temp_c) / STEP_C)


def error_rate(t, temp_c):
    m = median_retention(temp_c)
    decayed = t**K / (t**K + m**K)      # share of charged cells that have reached the ground state
    return 0.5 * decayed                # only the charged half can be wrong


if __name__ == "__main__":
    print("seconds      30 C       0 C     -50 C   (bit error rate, %)")
    for t in (1, 5, 10, 20, 60, 300, 1800):
        e = [100 * error_rate(t, c) for c in (30, 0, -50)]
        print(f"{t:7d} {e[0]:9.3g} {e[1]:9.3g} {e[2]:9.3g}")
```

```text id="remanence-out"
seconds      30 C       0 C     -50 C   (bit error rate, %)
      1     0.005  1.22e-06  1.16e-12
      5      2.94  0.000763  7.28e-10
     10        25    0.0122  1.16e-08
     20      47.1     0.195  1.86e-07
     60        50        12  1.51e-05
    300        50      49.7   0.00943
   1800        50        50      9.82
```

At 30 °C the memory is gone in under a minute. At 0 °C a minute leaves 12% of the bits wrong, and at −50 °C five minutes leave fewer than one bit in ten thousand wrong. Temperature only rescales time in this model, so on a logarithmic time axis cooling slides the same curve to the right (Figure 2). Since $D$ grows like $t^K$ at the start, the early error rate falls by a factor of $2^K = 16$ for each 10 °C of cooling.

![A plot of bit error rate in percent, from 0 to 50, against seconds without power on a logarithmic axis from 1 to 3600. Three S-shaped curves rise from 0 towards 50 percent (the −50 °C curve reaches about 40 percent at the right edge): a red one labelled 30 °C crossing 25 percent at 10 seconds, a blue one labelled 0 °C crossing it at 80 seconds, and a green one labelled −50 °C crossing it at 2560 seconds.](figures/decay-curves.svg)

*Figure 2. The model's bit error rate against time without power, at three temperatures (simulated). Each curve is the same shape shifted along the time axis.*

<details><summary>Full program</summary>

```python title="decay_figure.py"
# Draws decay-curves.svg from the remanence model: bit error rate against time without power, log time axis.
import math
from remanence import error_rate, median_retention

W, H = 480, 320
X0, X1, Y0, Y1 = 64, 460, 270, 30          # plot area: x for 1 s .. 3600 s, y for 0 % .. 50 %
T_MAX = 3600
TEMPS = [(30, "#c0392b"), (0, "#2471a3"), (-50, "#117a65")]


def px(t):
    return X0 + (X1 - X0) * math.log10(t) / math.log10(T_MAX)


def py(pct):
    return Y0 - (Y0 - Y1) * pct / 50


out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="Helvetica, Arial, sans-serif">',
       '<title>DRAM bit error rate against time without power, at three temperatures (simulated)</title>',
       '<desc>Three S-shaped curves from the chapter\'s remanence model on a logarithmic time axis from 1 to 3600 '
       'seconds. Each rises from 0 towards 50 percent (the minus 50 degree curve reaches about 40 percent at the '
       'right edge). The 30 degree curve crosses 25 percent at 10 seconds, the 0 degree '
       'curve at 80 seconds and the minus 50 degree curve at 2560 seconds: cooling slides the same curve to the right.'
       '</desc>',
       f'<rect x="0" y="0" width="{W}" height="{H}" fill="#ffffff"/>']
for pct in (10, 20, 30, 40, 50):
    out.append(f'<line x1="{X0}" y1="{py(pct):.1f}" x2="{X1}" y2="{py(pct):.1f}" stroke="#e5e5e5" stroke-width="1"/>')
for t in (10, 100, 1000):
    out.append(f'<line x1="{px(t):.1f}" y1="{Y0}" x2="{px(t):.1f}" y2="{Y1}" stroke="#e5e5e5" stroke-width="1"/>')
out.append(f'<line x1="{X0}" y1="{Y0}" x2="{X1}" y2="{Y0}" stroke="#333333" stroke-width="1.5"/>')
out.append(f'<line x1="{X0}" y1="{Y0}" x2="{X0}" y2="{Y1}" stroke="#333333" stroke-width="1.5"/>')
for temp, colour in TEMPS:
    pts = []
    for i in range(201):
        t = 10 ** (math.log10(T_MAX) * i / 200)
        pts.append(f"{px(t):.1f},{py(100 * error_rate(t, temp)):.1f}")
    out.append(f'<polyline points="{" ".join(pts)}" fill="none" stroke="{colour}" stroke-width="3"/>')
for pct in (0, 10, 20, 30, 40, 50):
    out.append(f'<text x="{X0 - 8}" y="{py(pct) + 5:.1f}" font-size="15" text-anchor="end" fill="#333333">{pct}</text>')
for t in (1, 10, 100, 1000):
    out.append(f'<text x="{px(t):.1f}" y="{Y0 + 20}" font-size="15" text-anchor="middle" fill="#333333">{t}</text>')
out.append(f'<text x="{(X0 + X1) / 2:.0f}" y="{H - 10}" font-size="15" text-anchor="middle" fill="#333333">'
           'seconds without power (log scale)</text>')
out.append(f'<text x="18" y="{(Y0 + Y1) / 2:.0f}" font-size="15" text-anchor="middle" fill="#333333" '
           f'transform="rotate(-90 18 {(Y0 + Y1) / 2:.0f})">bit error rate (%)</text>')
for temp, colour in TEMPS:
    m = median_retention(temp)
    label = f"{temp} °C".replace("-", "−")
    out.append(f'<text x="{min(px(m) - 8, px(1000) - 6):.1f}" y="{py(25) - 6:.1f}" font-size="16" font-weight="bold" '
               f'text-anchor="end" fill="{colour}">{label}</text>')
out.append("</svg>")
with open("decay-curves.svg", "w") as f:
    f.write("\n".join(out) + "\n")
print("wrote decay-curves.svg with", len(TEMPS), "curves")
```

</details>

The model gets the shape and the direction right, and the numbers only roughly. The table compares its bit error rates with four rows of the cooling measurements of Halderman et al. Warm means the module's normal operating temperature.

| Module | Off for | Warm | −50 °C, measured | −50 °C, model |
|---|---|---|---|---|
| A (SDRAM) | 60 s | 41% | no errors | 0.0000151% |
| A (SDRAM) | 300 s | 50% | 0.000095% | 0.00943% |
| C (DDR) | 120 s | 41% | 0.00105% | 0.000241% |
| D (DDR2) | 80 s | 50% | 0.18% | 0.0000477% |

The model predicts more decay than module A showed, and far less than module D, the fastest-decaying module in the study. Modules differ by more than ten times at operating temperature (2.5 seconds against 35), so $M$ belongs to the module and has to be measured, and one doubling rule cannot fit every module's temperature dependence. The model also ignores the order of decay and the cells that flip the wrong way. For a defender the lesson is the shape: a cold module loses almost nothing for a long time, and then everything.

<Quiz id="q2" />

## The cold boot attack {#cold-boot}

Halderman et al. turned remanence into an attack on disk encryption. Their attacker has brief physical access to a computer that is running, asleep or screen-locked with its encrypted disk mounted, so the disk key is in memory. It needs no account and no software bug. The attack has four steps.

1. **Cut the power without a clean shutdown.** Pressing reset or briefly removing power (a cold boot) gives the operating system no chance to erase its keys. Chilling the modules first buys minutes instead of seconds.
2. **Read memory before it decays.** The attacker boots a tiny imaging program from a USB drive or over the network. The program is only a few kilobytes long, so it overwrites almost nothing, and it copies memory out; their network imager ran at up to 300 Mb/s, about 30 seconds for 1 GB. The firmware's own boot code overwrote only a few megabytes near the bottom of the address space.
3. **Move the module if the machine resists.** If the machine refuses to boot foreign code, or wipes memory at start-up, the attacker chills the module, pulls it, and reads it in a machine of their own.
4. **Find and repair the keys** in an image of gigabytes in which some bits have decayed.

The fourth step holds the paper's main idea. Software that uses AES usually keeps the expanded key schedule, the 11 round keys of AES-128, 176 bytes in all, computed once to save time. Each round key is a fixed function of the one before, so the schedule is highly redundant and works like an error-correcting code. A search tool slides a window over the image and asks whether the bytes are close to a valid schedule, which finds keys wherever the software put them. Decay also helps the decoder. In a region whose ground state is 0, a bit that reads 0 may be a 1 that decayed, but a bit that reads 1 is almost certainly a true 1, because flips away from the ground state are rare. The authors modelled the image as a binary asymmetric channel: a 1 decays to 0 with probability $\delta_0$, and a 0 flips to 1 with a much smaller probability $\delta_1$, below 0.1% in their tests.

Their AES decoder repaired keys with $\delta_0 = 0.15$ and $\delta_1 = 0.001$ in a fraction of a second, and about half of the keys with $\delta_0 = 0.3$ within 30 seconds. With it they recovered the disk keys of BitLocker, FileVault, TrueCrypt, dm-crypt and Loop-AES. BitLocker in its basic mode, which opens the disk with the TPM alone, fared worst: the machine mounts the disk at boot without any secret from the user, so even a laptop that had been off for a long time could be switched on and attacked.

> [!DEEPER] Going deeper
> The redundancy argument is easiest to see in the older DES key schedule, which Halderman et al. analysed first. DES makes 16 round keys of 48 bits each from a 56-bit key, and every key bit appears in about 14 of the 16 round keys, so each key bit is stored as a repetition code of length 14. The decoder reads a key bit as 0 only if at least 11 of its 14 copies read 0; the threshold comes from weighing the two error probabilities, and it sits high because a stray 0 is far more likely than a stray 1. In a block with ground state 0, $\delta_0 = 0.1$ and $\delta_1 = 0.001$, a true 1 is misread if 11 or more of its copies decay,
>
> $$
> \sum_{j=11}^{14} \binom{14}{j}\, 0.1^{j}\, 0.9^{14-j} \approx 2.7 \times 10^{-9},
> $$
>
> and a true 0 is misread if 4 or more copies flip up, with probability about $9.9 \times 10^{-10}$. By the union bound, all 56 key bits decode correctly except with probability at most $56 \times 2.7 \times 10^{-9} \approx 1.5 \times 10^{-7}$. Even at $\delta_0 = 0.5$, half the 1 bits decayed, the paper reports a better than 98% chance of decoding the key without any search. AES's schedule is not a simple repetition code, so the AES decoder instead guesses small slices of the key, ranks the guesses by how likely they are to have decayed into the observed bytes, and checks the best combinations against the whole schedule.

<Quiz id="q3" />

## Defences against cold boot {#cold-boot-defences}

A key in use has to be stored somewhere. The defences differ in where they put it and which step of the attack they remove, and several fail against an attacker who moves the module.

- **Erase keys when they are not needed.** Software overwrites keys it no longer needs and keeps them out of swap, and the operating system clears freed memory. This is cheap, but it cannot protect a key still in use, such as that of a mounted disk.
- **Wipe memory at boot.** Firmware can clear all of memory before it loads anything, and servers with ECC memory do so anyway, because ECC needs initialised check bits. The Trusted Computing Group's Platform Reset Attack Mitigation specification makes the wipe conditional: the operating system sets a flag while secrets are in memory and clears it on a clean shutdown, and firmware that finds the flag set at boot overwrites memory first. A wipe stops the reboot attack at a cost in boot time; a module moved to another machine is never wiped.
- **Control what can boot.** A firmware password and disabled booting from external media keep the imaging program out. The module can still be moved.
- **Choose safe power states.** A locked screen or a sleeping laptop keeps its keys in memory. Hibernation with a secret entered at resume, or switching the machine off and guarding it for a minute or so while memory fades, are safe, at a cost in convenience.
- **Protect the modules physically.** Memory soldered to the board or encased in epoxy is hard to move, and tamper-responding hardware security modules erase memory when a sensor sees the case opened or the temperature drop. This costs money and serviceability, and soldered memory can still be probed.
- **Keep the key out of DRAM.** Halderman et al. suggest avoiding precomputed key schedules, or storing a key as $K \oplus H(R)$ next to a large random buffer $R$, so that a few decayed bits of $R$ make $K$ unrecoverable. TRESOR (Müller, Freiling and Dewald, USENIX Security 2011) keeps the AES key in the x86 debug registers and recomputes the round keys inside the processor with the AES instructions for every block. Self-encrypting drives hold the disk key in the drive controller. These protect the key, while the data it decrypts still sits in DRAM in plaintext.
- **Encrypt memory with a key that never leaves the package.** This is the structural answer. AMD's Secure Memory Encryption puts an AES engine in each memory controller, and its key is randomly generated on each system reset, held in hardware and never visible to software; AMD describes full memory encryption as strong protection against cold boot and DRAM interface snooping. Intel's Total Memory Encryption is similar: AES-XTS under a key from a random number generator in the processor, which software cannot read. A module read after a reset, or in another machine, holds only ciphertext under a key that no longer exists. The cost is the cipher's latency, tens of processor cycles, added to every read that misses in the last-level cache, which the [next chapter](/memory-encryption-engines-confidentiality#latency) works out. Write-backs are encrypted too, but nothing waits for them.

A TPM does not help here: it can refuse to release a key after a suspicious boot, but cannot protect the key once it is in RAM. These defences are evaluated by re-running the attack: image the module after each kind of reset and after a transplant, warm and cooled, and search the image for keys and known data.

<Quiz id="q4" />

## Scrambling is not encryption {#scrambling}

On DDR3 machines, Gruhn and Müller later found that cold boot images looked random. The reason is **memory scrambling**, which Intel and other vendors build into memory controllers from DDR3 on.

A scrambler exists for electrical reasons. Long runs of zeros or ones make many bus lines switch together, causing current spikes and electromagnetic interference, so the controller XORs every word it writes with a pseudorandom bit stream and XORs the same stream again when it reads. In 2016 Bauer, Gruhn and Freiling worked out how Intel's DDR3 scrambler behaves ("Lest We Forget: Cold-Boot Attacks on Scrambled DDR3 Memory", DFRWS EU). Linear-feedback shift registers generate the stream from a short seed, which firmware chooses at power-up, mixed with some bits of the address. A linear-feedback shift register (LFSR) is a shift register whose new input bit is the XOR of a few of its own bits, so every bit it produces is a linear function of the seed. The seed changes only on a cold start, so pressing reset keeps it, and a module moved to another machine is read through a different stream.

That design removes bias but is weak as encryption. The generator is linear. The stream repeats after a short distance: on every machine they tested, the difference between the streams of two boots repeated every 64 bytes. And memory is full of known contents, above all zero pages, which under a repeating stream become copies of the stream itself. Their attack descrambled a whole image with 64 bytes of known plaintext per memory channel, 128 bytes for a dual-channel machine, and with the algebra of the generators only 25 bytes per channel. DDR3 also decayed faster than older memory: at operating temperature, about 30 °C, they recovered nothing, and even with the modules cooled to about −30 °C the data lasted about 10 seconds.

The program below models the weakness on a toy image of 160 lines of 64 bytes, a picture made of zero lines and lines of text. Its scrambler XORs every line with the same 64-byte stream from a 16-bit LFSR. For comparison it also encrypts the image with a keyed pad that differs at every address, HMAC-SHA-256 standing in for AES.

```python title="scrambler.py"
# A toy DDR scrambler and a keyed encryption on the same 10 KiB memory image (simulated; seeds and key fixed).
from collections import Counter
from memmodel import LINE, encrypt, lines, picture_memory, scramble

mem = picture_memory()                        # 160 lines of 64 bytes: zero lines and lines of text
boot1 = scramble(mem, seed=0xACE1)            # what the DIMM holds after the first boot
image = scramble(boot1, seed=0x1D2B)          # read back after a reboot with a new seed
enc = encrypt(mem, key=b"chip-secret-key!")   # keyed pads that differ at every address

for name, data in [("plaintext", mem), ("scrambled", boot1), ("re-read", image), ("encrypted", enc)]:
    print(f"{name:10s} lines {len(lines(data))}, distinct {len(set(lines(data)))}")

guess, count = Counter(lines(image)).most_common(1)[0]   # most common line: a zero line under the keystream
recovered = bytes(b ^ guess[i % LINE] for i, b in enumerate(image))
print(f"most common re-read line occurs {count} times")
print("XOR with it recovers the plaintext:", recovered == mem)
```

```text id="scrambler-out"
plaintext  lines 160, distinct 2
scrambled  lines 160, distinct 2
re-read    lines 160, distinct 2
encrypted  lines 160, distinct 160
most common re-read line occurs 135 times
XOR with it recovers the plaintext: True
```

The image has 2 distinct lines, and so does its scrambled form: every zero line became the stream $K_0$ and every text line the text XOR $K_0$. Reading the module after a reboot with a new seed gives $P \oplus K_0 \oplus K_1$, still 2 distinct lines, because both streams repeat every 64 bytes. The most common line, 135 of the 160, is a zero line, so it equals $K_0 \oplus K_1$, and XORing the image with it returns the plaintext exactly. The keyed encryption gives 160 distinct lines. Figure 3 draws the images; it is the failure of ECB in [cipher modes](/cipher-modes-for-memory-and-storage#ecb), at the size of a cache line.

![Three panels of 16 by 10 cells, one cell per 64-byte line. Left, the plaintext: a yellow key shape on a blue background of zero lines. Middle, the scrambled image: the same key shape in pale green on purple, because every line was XORed with the same stream. Right, the encrypted image: every cell has its own colour and no shape remains.](figures/scrambler-picture.svg)

*Figure 3. A toy memory image in plaintext, scrambled and encrypted (simulated). Each cell is coloured by a hash of its line, so equal lines have equal colours.*

<details><summary>Full program</summary>

```python title="memmodel.py"
# Toy models for the scrambling section (simulated). A scrambler XORs every 64-byte line with the same keystream,
# made by a 16-bit LFSR from a seed chosen at power-up; the encryption stand-in XORs each 32-byte half-line with
# HMAC-SHA-256(key, address), a keyed pad that differs at every address (a real engine uses AES).
import hashlib
import hmac

LINE = 64
ART = ["................",
       "..###...........",
       ".#...#..........",
       ".#...##########.",
       ".#...#.....#.#..",
       "..###......#.#..",
       "................",
       "................",
       "................",
       "................"]
TEXT = b"PASSWORD" * (LINE // 8)          # one line of text; free memory is zero lines


def picture_memory():
    return b"".join(TEXT if ch == "#" else bytes(LINE) for row in ART for ch in row)


def lines(data):
    return [data[i:i + LINE] for i in range(0, len(data), LINE)]


def lfsr_stream(seed, n):
    """n bytes from the Fibonacci LFSR x^16 + x^14 + x^13 + x^11 + 1, eight steps per byte."""
    s, out = seed, bytearray()
    for _ in range(n):
        byte = 0
        for _ in range(8):
            bit = (s ^ (s >> 2) ^ (s >> 3) ^ (s >> 5)) & 1
            s = (s >> 1) | (bit << 15)
            byte = (byte << 1) | (s & 1)
        out.append(byte)
    return bytes(out)


def scramble(data, seed):
    ks = lfsr_stream(seed, LINE)          # the same 64 bytes for every line
    return bytes(b ^ ks[i % LINE] for i, b in enumerate(data))


def encrypt(data, key):
    pads = b"".join(hmac.digest(key, a.to_bytes(8, "little"), hashlib.sha256) for a in range(0, len(data), 32))
    return bytes(b ^ p for b, p in zip(data, pads))
```

```python title="scrambler_figure.py"
# Draws scrambler-picture.svg: the memory image of scrambler.py as plaintext, scrambled and encrypted.
# Each cell is one 64-byte line, coloured by bytes 8 to 10 of its SHA-256 hash, so equal lines share a colour.
import hashlib
from memmodel import ART, encrypt, lines, picture_memory, scramble

COLS, ROWS = len(ART[0]), len(ART)
W, H, CELL, GAP, X0, Y0 = 560, 170, 10, 25, 15, 34
mem = picture_memory()
panels = [("Plaintext", mem), ("Scrambled", scramble(mem, seed=0xACE1)),
          ("Encrypted", encrypt(mem, key=b"chip-secret-key!"))]

out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="Helvetica, Arial, sans-serif">',
       '<title>A memory image of 64-byte lines: plaintext, scrambled and encrypted (simulated)</title>',
       '<desc>Three panels of 16 by 10 cells, each cell one 64-byte line. Left, the plaintext: a key shape drawn with '
       'lines of text on a background of zero lines. Middle, the scrambled image: every line was XORed with the same '
       '64-byte keystream, so the key shape is still there in two new colours. Right, the image encrypted with '
       'address-dependent keyed pads: every cell has its own colour and no shape remains.</desc>',
       f'<rect x="0" y="0" width="{W}" height="{H}" fill="#ffffff"/>']
titles = []
for p, (name, data) in enumerate(panels):
    x0 = X0 + p * (COLS * CELL + GAP)
    for i, line in enumerate(lines(data)):
        h = hashlib.sha256(line).digest()
        r, g, b = (60 + v * 3 // 4 for v in h[8:11])
        x, y = x0 + (i % COLS) * CELL, Y0 + (i // COLS) * CELL
        out.append(f'<rect x="{x}" y="{y}" width="{CELL}" height="{CELL}" fill="#{r:02x}{g:02x}{b:02x}"/>')
    titles.append(f'<text x="{x0 + COLS * CELL / 2:.0f}" y="24" font-size="18" text-anchor="middle" '
                  f'fill="#222222">{name}</text>')
out += titles
out.append(f'<text x="{W / 2:.0f}" y="{Y0 + ROWS * CELL + 26}" font-size="18" text-anchor="middle" fill="#444444">'
           'one cell = one 64-byte line; equal lines, equal colours</text>')
out.append("</svg>")
with open("scrambler-picture.svg", "w") as f:
    f.write("\n".join(out) + "\n")
print("wrote scrambler-picture.svg:", COLS, "by", ROWS, "cells per panel")
```

</details>

In 2017 Yitbarek, Aga, Das and Austin showed that the improved DDR4 scramblers of sixth-generation Intel Core (Skylake) processors still do not protect against cold boot attacks ("Cold Boot Attacks are Still Hot", HPCA), and pointed to the fix: a real stream cipher such as ChaCha8 can generate its keystream while the DRAM row is being opened, adding no visible latency. The difference lies in the function behind the pad. A scrambler's stream is linear, short and shared by many lines. An encryption pad comes from a cipher under a secret key and depends on the full address, and in [counter mode](/memory-encryption-engines-confidentiality#ctr-line) on a version too, so equal plaintext lines give unrelated ciphertext.

<Quiz id="q5" />

## Probing the memory bus {#bus-probing}

A DDR bus carries commands as well as data. To read a line, the controller sends an activate (ACT) naming a rank, bank group, bank and row; a read (RD) or write (WR) naming a column, followed by a 64-byte burst of data; and a precharge (PRE) that closes the row. Once the controller's [address-mapping function](/tlbs-prefetchers-and-dram-as-shared-state#mapping) is known, a recorder turns each command sequence back into a physical address.

![Top: a green box labelled processor, encrypts data, joined by a line labelled bus to a red box labelled interposer, into which a grey box labelled DIMM is plugged. A red line drops from the interposer to a red box labelled logic analyser. Bottom: a table of four recorded commands with columns command, address fields and data. ACT: bank 2, row 417, no data. RD: bank 2, column 8, ciphertext. RD: bank 2, column 9, ciphertext. PRE: bank 2, no data. A red note says addresses travel in the clear.](figures/bus-probe.svg)

*Figure 4. An interposer between the module and its slot copies every bus signal to a logic analyser. With memory encryption the data is ciphertext, but the addresses of every access still travel in the clear.*

Memory encryption stops a probe from reading data, but the sequence of addresses is itself a side channel. In 2006 Gao, Yang, Chrobak, Zhang, Nguyen and Lee described the problem for secure processors that encrypt memory (PACT). Loops repeat addresses and branches choose between them, so the sequence reveals control flow: a square-and-multiply loop that calls the multiply routine only for exponent bits equal to 1 shows those bits on the bus, as in a [timing attack](/timing-attacks-on-software). Hiding the pattern means moving data around. HIDE (Zhuang, Zhang and Pande, ASPLOS 2004) permutes memory blocks within a chunk, and Gao et al. found that it multiplies memory accesses by 12 to 32 for page sizes of 4 KB to 64 KB. Their own scheme permutes only blocks already held on chip and cuts memory traffic by a factor of 10 compared with HIDE. The general answer is oblivious RAM (ORAM), which makes the address sequence independent of the data at a cost of many memory accesses per access.

In 2020 Lee, Jung, Fang, Tsai and Popa demonstrated the address channel against Intel SGX ("An Off-Chip Attack on Hardware Enclaves via the Memory Bus", USENIX Security), in an attack they called Membuster. In the SGX threat model only the package and the enclave are trusted; the attacker, a cloud insider for example, controls the operating system and has physical access. It fits a DIMM interposer before boot and records DDR4 commands with a logic analyser. Only last-level cache misses reach the bus, so the attacker uses the operating system to make the victim's interesting accesses miss more often. This slows the victim far less than page-fault attacks do (up to 21% for the spell checker in their measurements, and not at all for the key-value store), so it is hard to notice. With a spell checker (Hunspell) and a key-value store (Memcached) inside enclaves, the recorded addresses gave back 96% of the words of a random document and 82% of the Memcached queries.

The equipment is the main barrier. The command and address signals of DDR4-2400 run at 1200 MHz and the paper counts 32 of them, so recording them needs

$$
\begin{aligned}
&1.2 \times 10^{9}\ \text{/s} \times 32\ \text{bit} \\
&= 3.84 \times 10^{10}\ \text{bit/s} \\
&= 4.8 \times 10^{9}\ \text{B/s} \approx 4.47\ \text{GiB/s}.
\end{aligned}
$$

The data bus transfers twice per clock and is 64 bits wide, four times as much, 17.88 GiB/s. An analyser with 64 GiB of capture memory therefore holds about $64 / 4.47 \approx 14.3$ seconds of addresses. The paper quotes 170,000 US dollars to buy an analyser with 64 GiB of capture memory, and 6,500 dollars a month to rent a smaller one.

The authors found no reliable way to detect or stop Membuster with on-chip measures, since partitioning the cache or catching page faults changes nothing on the bus. The defences they list are all expensive: oblivious algorithms inside the enclave, ORAM underneath it, or a CPU-to-DRAM interface that encrypts addresses and needs decryption logic on the memory side.

<Quiz id="q6" />

## Active attackers: writes, replays and aliases {#active-attacks}

An attacker who can drive the bus or reach the cells can do three things to an encrypted line (Figure 5). **Spoofing** writes chosen or random bits. **Splicing** copies a valid ciphertext from one address to another. **Replay** puts back a ciphertext the line held earlier. Encryption alone detects none of them, because the controller decrypts whatever it reads. A spoofed line decrypts to random-looking plaintext that the program uses silently, a replayed line to old, valid plaintext, and a spliced line under an address tweak, as in XTS, to garbage that nobody notices.

![Three rows. Spoofing: a grey box, line 1000: C, has an arrow to a red box, line 1000: random; below, stopped by a MAC over the data. Splicing: a grey box, line 2000: D, has an arrow to a red box, line 1000: D; below, stopped by a MAC that covers the address. Replay: a grey box, saved: old C, old tag, has an arrow to a red box, line 1000: old C, old tag; below, stopped only by a version the attacker cannot roll back.](figures/line-attacks.svg)

*Figure 5. The three active attacks on one memory line and the check that stops each.*

Active attacks on the bus itself are hard, because an interposer has to meet DDR timing. De Meulemeester, Wilke, Oswald, Eisenbarth, Verbauwhede and Van Bulck noted in 2025 that the DDR4 interposer of earlier work needs continuous physical access and may not even be fast enough to manipulate or replay data. Their own attack, BadRAM (IEEE S&P), reaches the same capability without touching the bus. It rewrites the module's SPD chip, with a Raspberry Pi Pico and a memory socket costing about 10 US dollars in all, so that the module reports one more address bit than it has. The controller then uses a "ghost" bit that the DRAM ignores, and two physical addresses that differ only in that bit select the same cells. Software allowed to write one address writes the cells of the other, past every access check, and can copy old ciphertext out through an alias and write it back later. On AMD SEV-SNP this broke the memory integrity guarantees and the attestation of encrypted virtual machines, as [the SEV chapter](/confidential-vms-amd-sev#badram) explains. Classic SGX, whose memory engine checks integrity and freshness, detected the tampering, though the aliases still revealed which lines were written. Intel's Scalable SGX and TDX already checked for aliases at boot, and AMD added such a check in a firmware update. A boot-time check costs only boot time, but cannot see changes made later.

## The threat model memory encryption must answer {#threat-model}

The attacks of this chapter become a short list of requirements. The table pairs each attacker with the property it violates, the mechanism that restores it, and the chapter that builds it.

| Attacker and action | Property needed | Mechanism | Where it is built |
|---|---|---|---|
| Snapshot: reads all of DRAM once | Confidentiality | Encryption under a key kept in the package, fresh at each boot | [Memory encryption engines I](/memory-encryption-engines-confidentiality#placement) |
| Passive probe: reads data on the bus | Confidentiality | The same encryption | [Memory encryption engines I](/memory-encryption-engines-confidentiality) |
| Passive probe: reads addresses and timing | Access-pattern hiding | Oblivious code, ORAM | Outside memory encryption engines |
| Active: spoofing | Integrity | A MAC over each line | [Memory encryption engines II](/memory-integrity-and-replay-protection#line-mac) |
| Active: splicing | Integrity bound to the address | The MAC (and the tweak) covers the address | [Memory encryption engines II](/memory-integrity-and-replay-protection#line-mac) |
| Active: replay | Freshness | A version per line, kept on chip or under a tree whose root is on chip | [Memory encryption engines II](/memory-integrity-and-replay-protection#replay) and [III](/counter-trees-and-sgx-mee#counter-tree) |
| Aliasing through the SPD | One address per cell | An alias check at boot, plus integrity and freshness | [Confidential VMs](/confidential-vms-amd-sev#badram) |

The rows build on each other. A MAC stops spoofing, but only a MAC over the address as well as the data stops splicing. Even that leaves replay open, because an old line with its old MAC is still a valid pair. Freshness needs a version per line that the attacker cannot roll back, kept inside the package or in DRAM under a tree of MACs whose root stays inside. Each property has a cost. Encryption adds the cipher's latency to reads. A tag of, say, 8 bytes per 64-byte line adds 12.5% of metadata to every line. A version tree adds extra memory accesses whenever a miss also misses in the on-chip cache of versions and tree nodes. Deterministic encryption such as XTS also leaves one leak open: a line rewritten with the same data gets the same ciphertext, which [cipher modes](/cipher-modes-for-memory-and-storage#xts-limits) discusses and [the next chapter](/memory-encryption-engines-confidentiality#xts-line) shows on a cache line. Deployed engines choose different rows of this table.

Attacks on the die, side channels in the engine, DMA and Rowhammer stay outside this model and have their own defences, although an engine that checks integrity turns a Rowhammer flip in an encrypted line into a detected error.

<Quiz id="q7" />

## A last exercise {#last-exercise}

A company designs a network gateway with external DDR4 memory. To protect it, the memory controller encrypts every line with AES-XTS under a 128-bit key that is fused into every chip at manufacture, the same key for all units. There is no MAC, and the gateway boots any firmware image found on its USB port. Using the threat model above, say which attackers this design stops and which it does not, and propose fixes.

> [!SOLUTION] Show solution
>
> 1. **Snapshot attacker, module moved.** A module read in another machine shows only ciphertext, so the design stops this attacker as long as the key stays secret. But the key is the same in every unit and never changes, so extracting it from one chip, with the invasive methods of [keys in hardware](/keys-in-hardware), opens every gateway's memory. Fix: generate a random key inside the chip at every reset, as AMD's and Intel's engines do.
> 2. **Snapshot attacker, reboot.** The attacker presses reset and boots an imaging program from USB. The key survives the reset and the engine decrypts every read for whatever software runs, so the program reads plaintext. Fix: a fresh key per reset makes the old memory unreadable, and secure boot keeps foreign firmware out.
> 3. **Passive bus attacker.** Data on the bus is ciphertext, but the addresses are visible. Whether that matters depends on the firmware: code whose memory accesses depend on secrets has to be written to be oblivious.
> 4. **Active attacker.** Without a MAC, spoofed lines decrypt to random data and spliced lines to garbage, and both go unnoticed. Replayed lines decrypt to their old values. Fix: a MAC per line over the address and the data, with a version per line kept on chip or under a tree.
> 5. **Aliasing.** A module with a rewritten SPD creates aliases that firmware will not notice. Fix: check the memory configuration for aliases at boot, before the protected software starts.

The fixes in steps 1 and 2 cost almost nothing, and those in steps 4 and 5 cost memory, bandwidth and boot time. The [next chapter](/memory-encryption-engines-confidentiality) starts with the cheapest row of the threat model: where the encryption engine sits, how XTS and counter mode encrypt a line, and how many cycles a read pays for it.
