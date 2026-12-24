---
title: "Masking I: Boolean Secret Sharing, Masked AES Tables and the Probing Model"
slug: "masking-in-software"
date: "2026-12-24"
updated: "2026-12-24"
description: "Masking splits every secret value into random shares so that no single point of a power trace depends on it. This chapter builds Boolean masking, a masked AES S-box table and the ISW AND gadget, states the probing model, and shows on simulated traces why a first-order attack fails and a second-order attack still succeeds."
tags: [hardware-security, side-channels, power-analysis, masking, secret-sharing, probing-model, aes, isw]
series: "hardware-security"
series_order: 116
teaches: [hws-boolean-masking, hws-masked-sbox-table, hws-isw-and-gadget, hws-probing-model, hws-masking-order]
mentions: [hws-cpa, hws-tvla]
prerequisites: [electromagnetic-analysis]
merged_from: []
---

[Correlation power analysis](/correlation-power-analysis) works because one sample of a power trace depends on one intermediate value, such as $v = S(p \oplus k)$, and the attacker can predict that value for every key guess. [Hiding countermeasures](/hiding-countermeasures), the subject of a later chapter, make the dependence weaker. Masking removes it from every single sample: the device never computes on $v$ itself, only on random pieces of it, called shares, that change with every encryption.

The idea appeared in 1999 in two papers: Goubin and Patarin proposed splitting the variables of DES into parts (CHES), and Chari, Jutla, Rao and Rohatgi analysed secret sharing as a countermeasure and showed why noise makes it effective (CRYPTO). In 2003 Ishai, Sahai and Wagner gave it a precise security model, the probing model, and a way to compute any circuit on shares (CRYPTO).

This chapter builds Boolean masking from the definition, masks the AES S-box with a recomputed table, works the ISW AND gadget by hand, explains what the order of a masking means and what it costs, and attacks a masked implementation on simulated traces: first-order CPA fails, second-order CPA succeeds with more traces, and the extra cost grows with the noise. It ends with the ways masked software leaks anyway. All traces are simulated with a Hamming-weight leakage model and Gaussian noise; no device is measured.

## Splitting a secret into shares {#shares}

**The definition.** Boolean masking of order $d$ represents a secret value $v$ by $d + 1$ shares $v_0, v_1, \dots, v_d$ whose XOR is $v$:

$$
v = v_0 \oplus v_1 \oplus \dots \oplus v_d .
$$

The first $d$ shares are fresh uniformly random values, called masks, drawn for every encryption, and the last share is $v$ XORed with all of them. For $d = 1$ the two shares are $v \oplus m$ and $m$.

Take the AES S-box output $v = \mathtt{0xd4}$ and the mask $m = \mathtt{0xa7}$. The device holds $v \oplus m = \mathtt{0x73}$ and $m = \mathtt{0xa7}$, and never the byte $\mathtt{0xd4}$. In the next encryption the mask is different, and so are both shares, even if $v$ is the same.

![Top: the byte v = 0xd4, Hamming weight 4, is split into the shares 0x73 and 0xa7, Hamming weights 5 and 5, whose XOR is 0xd4 again. Bottom: two bar charts of the masked share over all 256 masks, for v = 0x00 and v = 0xff. Both are flat: every byte value occurs once, so the mean Hamming weight is 4 in both cases.](figures/shares.svg)

*Figure 1. One byte split into two shares, and the distribution of the masked share over all masks: the same flat distribution whatever the secret is.*

**Why one share reveals nothing.** Fix $v$. The map $m \mapsto v \oplus m$ is a bijection on bytes, so for every byte $s$,

$$
\Pr[v \oplus m = s] = \Pr[m = s \oplus v] = \frac{1}{256} .
$$

The masked share is uniform whatever $v$ is, exactly as a one-time pad ciphertext is uniform whatever the message is. The mask share is uniform by construction. For $d + 1$ shares the same argument shows that any $d$ of them are jointly uniform and independent of $v$: the missing share absorbs the secret. Only the XOR of all $d + 1$ depends on $v$.

A power sample that leaks the Hamming weight of one share therefore has the same distribution for every $v$, and its mean does not move with the secret. The program checks this over all 256 masks for four secrets with Hamming weights 0, 4, 6 and 8. Its last column, the average of the product of the two shares' centred Hamming weights, is used [later in the chapter](#second-order). This program and the later ones import a small helper module, `masklib`, which builds the AES S-box from its definition and holds a Hamming-weight table, the ISW gadget, the trace simulator and the CPA routine; its full source is in the Full program box at the end of the [ISW section](#isw).

```python title="shares.py"
"""One share alone, and two shares together, over all 256 masks."""
from masklib import HW

for v in (0x00, 0x0F, 0xED, 0xFF):
    share = [v ^ m for m in range(256)]                 # the masked value for every mask m
    uniform = sorted(share) == list(range(256))         # each byte value exactly once?
    mean = sum(HW[s] for s in share) / 256
    prod = sum((HW[v ^ m] - 4) * (HW[m] - 4) for m in range(256)) / 256
    print(f"v = 0x{v:02x} (HW {HW[v]}): share uniform {uniform}, "
          f"mean HW {mean:.2f}, mean centred product {prod:+.2f}")
```

```text output-of="shares"
v = 0x00 (HW 0): share uniform True, mean HW 4.00, mean centred product +2.00
v = 0x0f (HW 4): share uniform True, mean HW 4.00, mean centred product +0.00
v = 0xed (HW 6): share uniform True, mean HW 4.00, mean centred product -1.00
v = 0xff (HW 8): share uniform True, mean HW 4.00, mean centred product -2.00
```

**Linear operations are free.** If $f$ is linear over XOR, $f(a \oplus b) = f(a) \oplus f(b)$, so the device can apply $f$ to each share separately and the results are shares of $f(v)$. AddRoundKey (XOR one share with the key), ShiftRows (moving bytes) and MixColumns (a linear map over $\mathrm{GF}(2^8)$) are all linear, and so is the bitwise NOT, which flips one share only. The cost is doing each operation $d + 1$ times. The difficulty lies in the nonlinear parts: the AES S-box in software, and the AND gate in a circuit or a bitsliced implementation. Computing them on shares without ever forming $v$ is what the rest of the chapter is about.

<Quiz id="q1" />

## The probing model {#probing}

A security claim needs a model of what the attacker sees. Ishai, Sahai and Wagner's **$t$-probing model** gives the attacker $t$ probes. Before an execution, the attacker chooses $t$ wires of the circuit (in software, $t$ intermediate values of the program), and during the execution it learns the exact values on those wires, without noise. The implementation is **$t$-probing secure** if the joint distribution of every set of $t$ intermediate values is independent of the secret; equivalently, a simulator that does not know the secret can produce values with exactly the same distribution.

Boolean masking of order $d$ aims at $d$-probing security. With $d + 1$ shares, $d$ probes on the shares see uniform values, as shown above. The work lies in making every intermediate value of the computation, not only the shares at its inputs and outputs, satisfy the same condition.

The model is useful because a probe corresponds to one point of a power trace. A first-order attack, such as CPA on one sample, uses the leakage of one intermediate value, and a $d$-probing secure implementation leaves no set of up to $d$ values whose joint distribution depends on the secret. To succeed, the attacker must combine the leakage of at least $d + 1$ values, an attack of order $d + 1$. The order of the masking and the order of the attack that breaks it differ by one: first-order masking, with two shares, is broken by a second-order attack.

Two features of the model matter later. First, probes are exact, while real leakage is noisy; [the noise](#second-order) is what makes combining $d + 1$ leakages expensive. Second, a probe sees one value, while a real device can leak a function of two values at once, for example the change when a register is overwritten. The [last section](#pitfalls) shows that this breaks the model's promise.

> [!DEEPER] Going deeper
> The probing model looks unrealistic: a real attacker sees a noisy function of every value, while a probe sees a few values exactly. Two results connect the two pictures. In 2013 Prouff and Rivain proved that masking is secure in a model of noisy leakage, where every intermediate value leaks a noisy function of itself, and that the information an attacker gets falls exponentially with the number of shares when the noise is large enough (EUROCRYPT). In 2014 Duc, Dziembowski and Faust showed that security in the probing model implies security in that noisy model, with a loss that depends on the noise level and the size of the values (EUROCRYPT). Probing proofs are therefore the standard way to argue about masked designs, and a proof in the probing model is the first thing to ask of any masking claim.

## Masking the S-box with a recomputed table {#masked-table}

Software AES looks up $S(x)$ in a 256-byte table. A masked implementation must look up a masked input and get a masked output, without unmasking in between. The classic solution for first-order masked software is a **masked table** built for the masks of the current encryption.

**The idea.** Choose an input mask $m_{\text{in}}$ and an output mask $m_{\text{out}}$, and fill a fresh table $T$ so that, for every byte $x$,

$$
T[x \oplus m_{\text{in}}] = S(x) \oplus m_{\text{out}} .
$$

A device that holds the masked input $x \oplus m_{\text{in}}$ looks it up and obtains $S(x) \oplus m_{\text{out}}$: the S-box output under a new mask. The table index and the table entry are both masked values, uniform for every $x$.

![Left: the masks m_in = 0x3c and m_out = 0xa7 feed a loop over all 256 values of x, which writes S(x) xor m_out at position x xor m_in of the table T. Right: the encryption computes (p xor m_in) xor k = 0x25, looks up T at 0x25 and obtains 0x73, which is S(0x19) = 0xd4 masked with 0xa7 again. A note says the recomputation runs once per encryption and the lookups run 160 times.](figures/masked-table.svg)

*Figure 2. A masked S-box table. It is recomputed for every new pair of masks, and each lookup turns one mask into the other.*

**A worked example.** In the FIPS 197 example the first plaintext byte is $p = \mathtt{0x32}$ and the first key byte is $k = \mathtt{0x2b}$, so the S-box input is $x = \mathtt{0x19}$ and $S(x) = \mathtt{0xd4}$. With $m_{\text{in}} = \mathtt{0x3c}$ and $m_{\text{out}} = \mathtt{0xa7}$:

1. Mask the plaintext before the key touches it: $p \oplus m_{\text{in}} = \mathtt{0x0e}$.
2. Add the key: $\mathtt{0x0e} \oplus \mathtt{0x2b} = \mathtt{0x25}$, which equals $x \oplus m_{\text{in}}$.
3. Look up $T[\mathtt{0x25}] = S(\mathtt{0x25} \oplus \mathtt{0x3c}) \oplus \mathtt{0xa7} = S(\mathtt{0x19}) \oplus \mathtt{0xa7} = \mathtt{0x73}$.

The unmasked byte $\mathtt{0xd4}$ is never formed. The order of steps 1 and 2 matters: adding the key first would leave $p \oplus k$ unmasked in a register.

```python title="masked_sbox.py"
"""A first-order masked S-box lookup with a table recomputed for this encryption's masks."""
from masklib import SBOX

p, k = 0x32, 0x2B             # first plaintext and key bytes of the FIPS 197 example
m_in, m_out = 0x3C, 0xA7      # this encryption's masks (fresh random bytes in practice)

T = [0] * 256                 # recompute: T[x ^ m_in] = S(x) ^ m_out for every x
for x in range(256):
    T[x ^ m_in] = SBOX[x] ^ m_out

xm = (p ^ m_in) ^ k           # mask the plaintext first, then add the key
y = T[xm]                     # one lookup, masked on the way in and on the way out
print(f"masked input  0x{xm:02x}")
print(f"table output  0x{y:02x}")
print(f"unmasked      0x{y ^ m_out:02x}   reference S(p ^ k) = 0x{SBOX[p ^ k]:02x}")
ok = all(T[(q ^ m_in) ^ k] ^ m_out == SBOX[q ^ k] for q in range(256))
print(f"all 256 plaintext bytes agree: {ok}")
```

```text output-of="masked_sbox"
masked input  0x25
table output  0x73
unmasked      0xd4   reference S(p ^ k) = 0xd4
all 256 plaintext bytes agree: True
```

**The rest of the round.** A typical first-order masked AES in software masks all 16 state bytes with the same $m_{\text{in}}$ before SubBytes, so one table serves all 16 lookups, which then leave every byte masked with $m_{\text{out}}$. ShiftRows only moves bytes. MixColumns needs care: a common implementation first computes $a_0 \oplus a_1 \oplus a_2 \oplus a_3$ for each column, and with four bytes under the same mask the four masks cancel and that value appears unmasked. The usual fix is to remask the four rows with four different masks $m_1, \dots, m_4$ before MixColumns, and to compute the output masks by applying MixColumns to $(m_1, m_2, m_3, m_4)$ once per encryption. The next AddRoundKey adds a round key that has been prepared so that the state is again masked with $m_{\text{in}}$ for the next round's lookups. Such a scheme draws $2 + 4 = 6$ random bytes per encryption.

**The cost.** Recomputing the table takes 256 reads, 256 writes and 256 bytes of RAM per encryption, more work than the 160 S-box lookups of AES-128 themselves ($10$ rounds of $16$ bytes). The masks must be fresh for every encryption, because a mask that repeats lets an attacker average over the encryptions that share it.

**The limits.** The table masks one value with one share, so it gives first-order security only. Masked tables for higher orders exist but are much more expensive, which is one reason the higher-order schemes of the [next sections](#order) compute the S-box algebraically instead.

<Quiz id="q2" />

## A masked AND: the ISW gadget {#isw}

Bitsliced software and hardware compute the S-box as a circuit of XOR and AND gates. XOR is linear and is computed share by share. AND is not: on two shares $a = a_0 \oplus a_1$ and $b = b_0 \oplus b_1$,

$$
\begin{aligned}
a \wedge b &= (a_0 \oplus a_1)(b_0 \oplus b_1)\\
&= a_0 b_0 \oplus a_0 b_1 \oplus a_1 b_0 \oplus a_1 b_1 ,
\end{aligned}
$$

and the two cross products $a_0 b_1$ and $a_1 b_0$ mix shares of the same secret. The obvious split, $c_0 = a_0 b_0 \oplus a_0 b_1$ and $c_1 = a_1 b_0 \oplus a_1 b_1$, gives correct shares of $a \wedge b$, but $c_0 = a_0 (b_0 \oplus b_1) = a_0 b$: whenever $b = 0$ this wire is always 0, while for $b = 1$ it is uniform, so the distribution a single probe sees depends on $b$.

**The construction.** Ishai, Sahai and Wagner fix this with one fresh random bit $z$ for every pair of shares. For $d = 1$:

$$
\begin{aligned}
c_0 &= a_0 b_0 \oplus z,\\
c_1 &= a_1 b_1 \oplus \big((z \oplus a_0 b_1) \oplus a_1 b_0\big).
\end{aligned}
$$

The XOR of the two outputs is $a_0 b_0 \oplus a_1 b_1 \oplus a_0 b_1 \oplus a_1 b_0 = a \wedge b$, because $z$ appears twice and cancels.

![The ISW AND gadget for two shares. Inputs a0 = 1, a1 = 0, b0 = 0, b1 = 1 and the random bit z = 1. Four AND gates compute a0b0 = 0, a0b1 = 1, a1b0 = 0 and a1b1 = 0. On the left, c0 = a0b0 xor z = 1. On the right, z xor a0b1 = 0, then xor a1b0 = 0, then xor a1b1 gives c1 = 0. The outputs satisfy c0 xor c1 = 1 = a and b.](figures/isw-gadget.svg)

*Figure 3. The ISW AND gadget for $d = 1$, evaluated on $a = 1$, $b = 1$. The random bit enters both output shares, and the cross products are added to it one at a time.*

**A worked evaluation.** Take $a = 1$ shared as $a_0 = 1$, $a_1 = 0$, and $b = 1$ shared as $b_0 = 0$, $b_1 = 1$, with $z = 1$.

1. The four products are $a_0 b_0 = 0$, $a_0 b_1 = 1$, $a_1 b_0 = 0$ and $a_1 b_1 = 0$.
2. $c_0 = 0 \oplus 1 = 1$.
3. $z \oplus a_0 b_1 = 1 \oplus 1 = 0$; adding $a_1 b_0 = 0$ keeps 0; adding $a_1 b_1 = 0$ gives $c_1 = 0$.
4. $c_0 \oplus c_1 = 1 = a \wedge b$.

**The brackets matter.** The gadget adds the cross products to $z$ one at a time. Computing $a_0 b_1 \oplus a_1 b_0$ first and then adding $z$ gives the same outputs but creates a wire that leaks. When $a = b = 0$, the shares satisfy $a_0 = a_1$ and $b_0 = b_1$, so $a_0 b_1 \oplus a_1 b_0 = 2 a_0 b_0 = 0$ always. When $a = b = 1$ the same wire equals $a_0 \oplus b_0$, which is 0 or 1 with probability $\tfrac12$ each. One probe on it distinguishes the two cases. In software this is a warning about compilers: an optimiser that reassociates XORs can create exactly this value.

**The general gadget.** For $d + 1$ shares, draw a random $z_{i,j}$ for every pair $i < j$ and set

$$
\begin{aligned}
z_{j,i} &= (z_{i,j} \oplus a_i b_j) \oplus a_j b_i,\\
c_i &= a_i b_i \oplus \textstyle\bigoplus_{j \ne i} z_{i,j}.
\end{aligned}
$$

Every pair contributes $z_{i,j} \oplus z_{j,i} = a_i b_j \oplus a_j b_i$ to the XOR of the outputs, so the outputs XOR to $\bigoplus_i a_i b_i \oplus \bigoplus_{i<j} (a_i b_j \oplus a_j b_i) = a \wedge b$. The gadget uses $(d+1)^2$ ANDs, $d(d+1)/2$ random bits and $2d(d+1)$ XORs. For $d = 1$ that is 4 ANDs, 1 random bit and 4 XORs; for $d = 2$ it is 9, 3 and 12.

**Checking the claims exhaustively.** For small $d$ every case can be enumerated. A first program evaluates the gadget for every sharing and every random value: 32 runs for $d = 1$, 512 for $d = 2$ and 16384 for $d = 3$, all correct. A second program lists every intermediate value of the gadget, including the input shares, the random bits and the output of every AND, and compares the distribution of every set of probed values for the four inputs $(a, b)$:

- For $d = 1$ the gadget has 13 wires. None of the 13 single wires depends on $(a, b)$, so the gadget is 1-probing secure. With the brackets changed, exactly one wire does: $a_0 b_1 \oplus a_1 b_0$.
- For $d = 1$, 22 of the 78 pairs of wires depend on $(a, b)$, for example the two input shares $a_0, a_1$, so two probes break it.
- For $d = 2$ the gadget has 30 wires. No single wire and none of the 435 pairs depends on $(a, b)$, so it is 2-probing secure; 197 of the 4060 triples do.

<details><summary>Full program</summary>

```python title="isw.py"
"""The ISW AND gadget: the worked example, then correctness over every input and random bit."""
from itertools import product
from masklib import isw_mult

c = isw_mult([1, 0], [0, 1], {(0, 1): 1})      # a = 1 ^ 0, b = 0 ^ 1, z = 1
print(f"worked example: c = {c}, c0 ^ c1 = {c[0] ^ c[1]}")

for d in (1, 2, 3):
    n, pairs = d + 1, [(i, j) for i in range(d + 1) for j in range(i + 1, d + 1)]
    runs = bad = 0
    for bits in product((0, 1), repeat=2 * n + len(pairs)):
        a, b, rb = bits[:n], bits[n:2 * n], bits[2 * n:]
        c = isw_mult(a, b, dict(zip(pairs, rb)))
        runs += 1
        bad += (sum(c) % 2) != ((sum(a) % 2) & (sum(b) % 2))
    print(f"d = {d}: {n} shares, random bits {len(pairs)}, {runs} runs, wrong results {bad}")
```

```text output-of="isw"
worked example: c = [1, 0], c0 ^ c1 = 1
d = 1: 2 shares, random bits 1, 32 runs, wrong results 0
d = 2: 3 shares, random bits 3, 512 runs, wrong results 0
d = 3: 4 shares, random bits 6, 16384 runs, wrong results 0
```

```python title="probes.py"
"""Exhaustive probing check: which sets of wires have a distribution that depends on (a, b)?"""
from collections import Counter
from itertools import combinations, product
from masklib import isw_mult


def wires(a, b, r, bad):
    if bad:                                    # d = 1 with the cross products added first
        s = (a[0] & b[1]) ^ (a[1] & b[0])
        return [*a, *b, r[0, 1], a[0] & b[0], a[1] & b[1], a[0] & b[1], a[1] & b[0], s, r[0, 1] ^ s,
                (a[0] & b[0]) ^ r[0, 1], (a[1] & b[1]) ^ r[0, 1] ^ s]
    w = [*a, *b, *r.values()]
    isw_mult(a, b, r, wires=w)                 # appends every intermediate value
    return w


def check(d, order, bad=False):
    n, pairs = d + 1, [(i, j) for i in range(d + 1) for j in range(i + 1, d + 1)]
    runs = {}                                  # (a, b) -> list of wire vectors, one per run
    for a, b in product((0, 1), repeat=2):
        runs[a, b] = []
        for bits in product((0, 1), repeat=2 * d + len(pairs)):
            sa = (*bits[:d], (a + sum(bits[:d])) % 2)          # d free shares fix the last one
            sb = (*bits[d:2 * d], (b + sum(bits[d:2 * d])) % 2)
            runs[a, b].append(wires(sa, sb, dict(zip(pairs, bits[2 * d:])), bad))
    nw = len(runs[0, 0][0])
    leaky = sum(len({frozenset(Counter(tuple(w[i] for i in S) for w in runs[ab]).items())
                     for ab in runs}) > 1 for S in combinations(range(nw), order))
    return nw, leaky


for d, order, bad in ((1, 1, False), (1, 1, True), (1, 2, False), (2, 1, False), (2, 2, False), (2, 3, False)):
    nw, leaky = check(d, order, bad)
    name = "cross products first" if bad else "ISW order"
    print(f"d = {d}, {name}: {nw} wires, sets of {order}: {leaky} depend on (a, b)")
```

```text output-of="probes"
d = 1, ISW order: 13 wires, sets of 1: 0 depend on (a, b)
d = 1, cross products first: 13 wires, sets of 1: 1 depend on (a, b)
d = 1, ISW order: 13 wires, sets of 2: 22 depend on (a, b)
d = 2, ISW order: 30 wires, sets of 1: 0 depend on (a, b)
d = 2, ISW order: 30 wires, sets of 2: 0 depend on (a, b)
d = 2, ISW order: 30 wires, sets of 3: 197 depend on (a, b)
```

```python title="masklib.py"
"""AES S-box, Hamming weights, the ISW multiplication, simulated masked traces and CPA (numpy)."""
import numpy as np


def gmul(a, b):
    """Multiplication in GF(2^8) with the AES polynomial x^8 + x^4 + x^3 + x + 1."""
    r = 0
    while b:
        if b & 1:
            r ^= a
        a = ((a << 1) ^ 0x11B) if a & 0x80 else a << 1
        b >>= 1
    return r


def _sbox():
    """The AES S-box from its definition: inverse in GF(2^8), then the affine map."""
    inv = [0] + [next(y for y in range(1, 256) if gmul(x, y) == 1) for x in range(1, 256)]
    rot = lambda v, s: ((v << s) | (v >> (8 - s))) & 0xFF
    return [b ^ rot(b, 1) ^ rot(b, 2) ^ rot(b, 3) ^ rot(b, 4) ^ 0x63 for b in inv]


SBOX = np.array(_sbox())
HW = np.array([bin(v).count("1") for v in range(256)])
assert SBOX[0x00] == 0x63 and SBOX[0x53] == 0xED     # two entries of the FIPS 197 table


def isw_mult(a, b, r, mul=lambda x, y: x & y, wires=None):
    """ISW multiplication of the sharings a and b (d + 1 shares each).

    r[(i, j)] for i < j are fresh random values; mul is AND for bits or gmul for bytes.
    If wires is a list, every intermediate value is appended to it, in the order computed."""
    n = len(a)
    rec = wires.append if wires is not None else (lambda v: None)
    z = {}
    for i in range(n):
        for j in range(i + 1, n):
            z[i, j] = r[i, j]
            p = mul(a[i], b[j])                     # first add one cross product ...
            rec(p)
            t = r[i, j] ^ p
            rec(t)
            q = mul(a[j], b[i])                     # ... then the other: the brackets matter
            rec(q)
            z[j, i] = t ^ q
            rec(z[j, i])
    c = []
    for i in range(n):
        acc = mul(a[i], b[i])
        rec(acc)
        for j in range(n):
            if j != i:
                acc ^= z[i, j]
                rec(acc)
        c.append(acc)
    return c


def simulate(n, key, sigma, rng, masked, samples=10, mask_at=3, leak_at=6):
    """n traces; sample leak_at carries HW(S(p ^ key)), or HW(S(p ^ key) ^ m) with HW(m) at mask_at."""
    pts = rng.integers(0, 256, n)
    v = SBOX[pts ^ key]
    traces = HW[rng.integers(0, 256, (n, samples))].astype(float)   # unrelated activity
    if masked:
        m = rng.integers(0, 256, n)                                  # fresh mask per encryption
        traces[:, mask_at] = HW[m]
        traces[:, leak_at] = HW[v ^ m]
    else:
        traces[:, leak_at] = HW[v]
    traces += rng.normal(0.0, sigma, (n, samples))
    return pts, traces


def hypotheses(pts, model=HW):
    """N x 256 matrix: the predicted leakage of every trace under every key guess."""
    guesses = np.arange(256)
    return model[SBOX[pts[:, None] ^ guesses[None, :]]].astype(float)


def cpa(H, T):
    """Pearson correlation of every column of H with every column of T (256 x samples)."""
    Hc = H - H.mean(axis=0)
    Tc = T - T.mean(axis=0)
    den = np.outer(np.sqrt((Hc ** 2).sum(axis=0)), np.sqrt((Tc ** 2).sum(axis=0)))
    return (Hc.T @ Tc) / den


def centred_product(T, a, b):
    """Second-order preprocessing: the product of two samples after subtracting their means."""
    return ((T[:, a] - T[:, a].mean()) * (T[:, b] - T[:, b].mean()))[:, None]


def rank(R, key):
    """Position of the true key when guesses are sorted by their largest |r| (1 = best; ties count against it)."""
    score = np.abs(R).max(axis=1)
    return int((score >= score[key]).sum())
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## The order $d$ and what it costs {#order}

**Shares and probes.** Order $d$ means $d + 1$ shares and security against $d$ probes. Ishai, Sahai and Wagner's proof used $2t + 1$ shares to resist $t$ probes. In 2010 Rivain and Prouff proved that the multiplication gadget with $d + 1$ shares already resists $d$ probes (CHES), which is the share count used today. A design called "second-order masked" has 3 shares and is broken in principle by a third-order attack; a design with 2 shares is first-order secure only, whatever its documentation says about attack orders.

**Cost growth.** Linear operations cost $d + 1$ times the unmasked work. Each AND costs $(d+1)^2$ ANDs and $d(d+1)/2$ random bits, so a circuit of $n$ logic gates becomes one of $O(n d^2)$ logic gates, the bound of the ISW paper. Randomness grows quadratically too, and on small devices generating it is often the largest cost.

**Higher-order masked AES.** Rivain and Prouff applied the ISW construction to bytes, with multiplication in $\mathrm{GF}(2^8)$ in place of AND, and masked the AES S-box algebraically. The S-box is an affine map applied to the inverse $x^{-1} = x^{254}$, and they compute $x^{254}$ with four multiplications:

$$
\begin{aligned}
x^{3} &= x^{2} \cdot x, & x^{15} &= x^{12} \cdot x^{3},\\
x^{252} &= x^{240} \cdot x^{12}, & x^{254} &= x^{252} \cdot x^{2}.
\end{aligned}
$$

The powers $x^2$, $x^{12} = (x^3)^4$ and $x^{240} = (x^{15})^{16}$ are repeated squarings. Squaring is linear in $\mathrm{GF}(2^8)$, because $(a \oplus b)^2 = a^2 \oplus b^2$ in characteristic 2, so squarings are applied share by share. The affine map is linear plus a constant, which is added to one share only. Only the four multiplications need the ISW gadget.

One AES-128 encryption has 160 S-boxes, so it needs $4 \times 160 = 640$ secure multiplications, each with $(d+1)^2$ field multiplications and $d(d+1)/2$ random bytes:

| $d$ (shares) | field mults | random bytes |
|---|---|---|
| 1 (2) | 2560 | 640 |
| 2 (3) | 5760 | 1920 |
| 3 (4) | 10240 | 3840 |

These counts cover the S-box multiplications only. The scheme also refreshes the shares of $x^2$ and $x^{12}$ before they are multiplied with values they depend on, the key schedule adds 40 more S-boxes if it runs on the fly, and the linear layers cost $d + 1$ times their unmasked work.

> [!DEEPER] Going deeper
> The refreshing step turned out to be the weak point of the original scheme. The gadget is proven secure when its two inputs are independent sharings, but $x^2$ and $x$ are related, so Rivain and Prouff refreshed the shares of $x^2$ with a simple procedure that XORs fresh random values into the shares. In 2013 Coron, Prouff, Rivain and Roche showed that this refresh is too weak at higher orders: an attack of order lower than $d + 1$ exists against the composed S-box, and they gave corrected constructions, at extra cost (FSE). The lesson is general. Proving each gadget secure is not enough; the way gadgets are wired together must be proven too, which led to the [composable security notions](/masking-in-hardware#robust-probing) used in later masking work.

<Quiz id="q5" />

## First-order CPA on masked traces {#first-order}

**The simulated device.** Each trace has 10 samples. In the unmasked device, sample 6 is $\mathrm{HW}(v)$ with $v = S(p \oplus \mathtt{0x2b})$. In the masked device, sample 3 is the Hamming weight of a fresh mask $m$ and sample 6 is $\mathrm{HW}(v \oplus m)$, as in software that handles the two shares in different instructions. Every other sample is the Hamming weight of an unrelated random byte. All samples carry Gaussian noise with standard deviation $\sigma = 1$, plaintexts are uniformly random, and the generator has a fixed seed, so every run gives the same traces.

```python title="masked_cpa.py"
"""First-order CPA on unmasked and masked simulated traces, then second-order CPA on the masked ones."""
import numpy as np
from masklib import simulate, hypotheses, cpa, centred_product, rank

KEY, SIGMA, N = 0x2B, 1.0, 2000
rng = np.random.default_rng(2026)                        # fixed seed
print(f"seed 2026, N = {N}, sigma = {SIGMA}, mask at sample 3, masked value at sample 6")

pts, T = simulate(N, KEY, SIGMA, rng, masked=False)
R = cpa(hypotheses(pts), T)
print(f"unmasked, first order:  rank {rank(R, KEY)}, r = {R[KEY, 6]:+.3f}")

pts, T = simulate(N, KEY, SIGMA, rng, masked=True)
H = hypotheses(pts)
R1 = cpa(H, T)
print(f"masked, first order:    rank {rank(R1, KEY)}, true key's largest |r| = "
      f"{np.abs(R1[KEY]).max():.3f}, largest |r| of any guess = {np.abs(R1).max():.3f}")
R2 = cpa(H, centred_product(T, 3, 6))
wrong = np.abs(np.delete(R2[:, 0], KEY)).max()
print(f"masked, second order:   rank {rank(R2, KEY)}, r = {R2[KEY, 0]:+.3f}, "
      f"largest wrong |r| = {wrong:.3f}, theory {-1 / (np.sqrt(2) * (2 + SIGMA**2)):+.3f}")
```

```text output-of="masked_cpa"
seed 2026, N = 2000, sigma = 1.0, mask at sample 3, masked value at sample 6
unmasked, first order:  rank 1, r = +0.817
masked, first order:    rank 69, true key's largest |r| = 0.049, largest |r| of any guess = 0.080
masked, second order:   rank 1, r = -0.262, largest wrong |r| = 0.117, theory -0.236
```

On the unmasked device the correct key ranks first with $r = 0.817$, close to the value $1/\sqrt{1 + \tfrac12 \sigma^2} = 0.816$ that the [CPA chapter](/correlation-power-analysis#theory) derives for an 8-bit Hamming-weight leak. On the masked device first-order CPA fails: the correct key ranks 69th, and no guess, the correct one included, gets beyond the noise floor of about $0.08$ for 2000 traces (top of Figure 4). More traces do not help, because the expected correlation of every guess with every sample is exactly 0: the shares are uniform, as the first section showed. A first-order [leakage assessment](/leakage-assessment-tvla) on these traces would pass for the same reason.

![Two panels of correlation against key guess for 2000 simulated masked traces. Top, first-order CPA at the sample of the masked value: every guess, the true key 0x2b included, stays close to zero. Bottom, second-order CPA on the centred product of samples 3 and 6: the true key 0x2b stands out at about -0.26 and the wrong guesses stay much closer to zero.](figures/cpa-orders.svg)

*Figure 4. First-order CPA sees nothing in the masked traces; second-order CPA on the product of the two shares' samples finds the key.*

## Second-order attacks and the role of noise {#second-order}

**Combining two samples.** The secret is hidden in the relation between the two shares, so the attacker combines the two samples where they leak. The [CPA chapter](/correlation-power-analysis#defences) previewed this attack in a few lines; this section works it out in full. In 2000 Messerges showed such a second-order attack on masked software (CHES): he combined the two samples with their absolute difference. The combination that pairs best with CPA is the **centred product**: subtract each sample's mean over all traces and multiply,

$$
y = (t_3 - \bar t_3)(t_6 - \bar t_6) .
$$

**Why it works.** Look at one bit position $i$. If $v_i = 0$ the two share bits are equal, and the product of $(m_i - \tfrac12)$ and $(v_i \oplus m_i - \tfrac12)$ is $+\tfrac14$; if $v_i = 1$ they differ and the product is $-\tfrac14$. Products of different bit positions average to zero, because their mask bits are independent. Summing the eight bits,

$$
\mathbb{E}[y \mid v] = \frac{8 - 2\,\mathrm{HW}(v)}{4} = 2 - \frac{\mathrm{HW}(v)}{2} ,
$$

which the [first program](#shares) confirmed exactly for weights 0, 4, 6 and 8: $+2$, $0$, $-1$ and $-2$. The combined leakage is again linear in $\mathrm{HW}(v)$, with a negative slope, so ordinary CPA with the Hamming-weight model works on $y$, and the correct key has a negative correlation. In the simulation it ranks first with $r = -0.262$ (bottom of Figure 4).

**How strong the second-order correlation is.** The covariance of $y$ with $\mathrm{HW}(v)$ is $-\tfrac12 \operatorname{Var}(\mathrm{HW}(v)) = -\tfrac12 \times 2 = -1$. For uniform $v$ the two shares are independent uniform bytes, so the two centred samples are independent, each with variance $2 + \sigma^2$, and $\operatorname{Var}(y) = (2 + \sigma^2)^2$. Therefore

$$
\begin{aligned}
\rho_2 &= \frac{-1}{\sqrt{2}\,(2 + \sigma^2)},\\
\rho_2 &\approx -0.236 \quad (\sigma = 1).
\end{aligned}
$$

The simulated $-0.262$ differs from it by about one standard deviation of a correlation estimated from 2000 traces, which is roughly $(1 - \rho_2^2)/\sqrt{N} \approx 0.02$.

**Noise is what makes masking work.** The traces an attack needs grow as $1/\rho^2$, as the [chapter on trace counts](/success-rate-key-rank-and-trace-counts#formula) derives. The unmasked correlation is $\rho_1 = 1/\sqrt{1 + \tfrac12 \sigma^2}$, so the ratio of the two trace counts is

$$
\frac{\rho_1^2}{\rho_2^2} = \frac{2}{2 + \sigma^2} \cdot 2 (2 + \sigma^2)^2 = 4 (2 + \sigma^2) .
$$

The unmasked attack needs a number of traces that grows as $\sigma^2$, the masked one as $\sigma^4$. Without noise the factor is only 8, at $\sigma = 1$ it is 12, and at $\sigma = 4$ it is 72.

The same argument works for any order. With $d + 1$ shares the attacker multiplies $d + 1$ centred samples; for each bit only the product of the $d + 1$ share bits survives, with mean $\pm 2^{-(d+1)}$, and the correlation becomes

$$
|\rho_{d+1}| = \frac{2^{1/2 - d}}{(2 + \sigma^2)^{(d+1)/2}} ,
$$

so the trace count grows as $2^{2d-1}(2 + \sigma^2)^{d+1}$, that is as $\sigma^{2(d+1)}$ for large noise. Each extra share multiplies the attacker's work by $4(2 + \sigma^2)$. This is the effect Chari, Jutla, Rao and Rohatgi identified in 1999: in their model, where each share leaks with Gaussian noise, the number of traces needed to distinguish grows exponentially in the number of shares. Without noise the factor is only $2^3 = 8$ per share in this model, and masking buys little.

**A simulated campaign.** To check the scaling, a program runs 100 attacks for each trace count on a grid with steps of 8% and reports the smallest count at which at least 90% of the attacks rank the key first. The column $N_1$ is first-order CPA on the leaking sample of the unmasked device; $N_2$ is second-order CPA on the centred product of the two share samples of the masked one.

| $\sigma$ | $N_1$ | $N_2$ | $N_2/N_1$ |
|---|---|---|---|
| 0 | 6 | 149 | 24.8 |
| 1 | 19 | 375 | 19.7 |
| 2 | 55 | 1388 | 25.2 |
| 4 | 174 | 12929 | 74.3 |

For the four rows the formula $4(2 + \sigma^2)$ predicts ratios of 8, 12, 24 and 72. At $\sigma = 2$ and $\sigma = 4$ the measured ratios, 25.2 and 74.3, are close to the predicted 24 and 72. At small $\sigma$ the unmasked correlation is large, where $1/\rho^2$ underestimates how quickly a strong correlation wins, so the measured ratio is larger than the formula. Doubling $\sigma$ from 2 to 4 multiplies the unmasked count by $174/55 \approx 3.2$ and the masked count by $12929/1388 \approx 9.3$, close to the predicted factors $18/6 = 3$ and $(18/6)^2 = 9$ (Figure 5). With no noise at all, 149 traces break the masked device.

![Log-log plot of the traces needed for 90% success against the noise standard deviation 1, 2 and 4. The unmasked first-order attack needs 19, 55 and 174 traces; the masked second-order attack needs 375, 1388 and 12929. The masked line is about twice as steep.](figures/trace-counts.svg)

*Figure 5. Traces for a 90% success rate. Masking multiplies the count by a factor that itself grows with the noise.*

<details><summary>Full program</summary>

```python title="trace_counts.py"
"""Traces needed for a 90% success rate: first-order CPA unmasked, second-order CPA masked."""
import numpy as np
from masklib import SBOX, HW

KEY, ATTACKS, GOAL = 0x2B, 100, 0.9
rng = np.random.default_rng(7)                                  # fixed seed
GRID = sorted({int(round(4 * 1.08 ** i)) for i in range(140)})  # candidate trace counts


def success_by_n(sigma, masked, nmax):
    """For every N in GRID up to nmax: the share of ATTACKS attacks that rank the key first."""
    grid = [n for n in GRID if n <= nmax]
    wins = np.zeros(len(grid))
    for _ in range(ATTACKS):
        p = rng.integers(0, 256, nmax)
        v = SBOX[p ^ KEY]
        if masked:
            m = rng.integers(0, 256, nmax)
            a = HW[m] + rng.normal(0, sigma, nmax)               # the mask's sample
            b = HW[v ^ m] + rng.normal(0, sigma, nmax)           # the masked value's sample
        else:
            a = np.ones(nmax)
            b = HW[v] + rng.normal(0, sigma, nmax)
        H = HW[SBOX[p[:, None] ^ np.arange(256)[None, :]]].astype(float)
        cols = np.stack([a * b, a, b, np.ones(nmax)], axis=1)
        sums, sq, start = np.zeros((256, 4)), np.zeros(256), 0
        for g, n in enumerate(grid):                             # running sums, segment by segment
            sums += H[start:n].T @ cols[start:n]
            sq += (H[start:n] ** 2).sum(axis=0)
            start = n
            sa, sb, sab = a[:n].sum(), b[:n].sum(), (a[:n] * b[:n]).sum()
            if masked:   # sum of h * (a - mean a)(b - mean b), then subtract h's mean times the products' sum
                hy = sums[:, 0] - sb / n * sums[:, 1] - sa / n * sums[:, 2] + sa * sb / n**2 * sums[:, 3]
                sy = sab - sa * sb / n
            else:
                hy, sy = sums[:, 2], sb
            cov = hy - sums[:, 3] * sy / n
            score = np.abs(cov) / np.sqrt(np.maximum(sq - sums[:, 3] ** 2 / n, 1e-12))
            wins[g] += (score >= score[KEY]).sum() == 1
    rate = wins / ATTACKS
    return next(n for n, s in zip(grid, rate) if s >= GOAL)


print(f"seed 7, {ATTACKS} attacks per point, success = key ranked first, goal {GOAL:.0%}")
print("sigma  unmasked  masked  ratio  4(2+sigma^2)")
RESULTS = {}
for sigma in (0.0, 1.0, 2.0, 4.0):
    n1 = success_by_n(sigma, False, 400)
    n2 = success_by_n(sigma, True, 40000)
    RESULTS[sigma] = (n1, n2)
    print(f"{sigma:5.1f}  {n1:8d}  {n2:6d}  {n2 / n1:5.1f}  {4 * (2 + sigma**2):12.0f}")
```

```text output-of="trace_counts"
seed 7, 100 attacks per point, success = key ranked first, goal 90%
sigma  unmasked  masked  ratio  4(2+sigma^2)
  0.0         6     149   24.8             8
  1.0        19     375   19.7            12
  2.0        55    1388   25.2            24
  4.0       174   12929   74.3            72
```

</details>

**When the attacker does not know where the shares are.** The simulation told the attacker that the shares leak at samples 3 and 6. A real attacker tries every pair of samples: 45 pairs in a trace of 10 samples, and $499\,500$ in a trace of 1000. The search costs computation and raises the noise floor, since the best of many wrong pairs is larger than the best of one, but it does not change the scaling. In hardware, where both shares often switch in the same clock cycle, one sample carries both, and the attacker squares that centred sample instead; the [leakage assessment chapter](/leakage-assessment-tvla#higher-order) works through that univariate case.

<Quiz id="q6" />

<Quiz id="q7" />

## Where masked software leaks anyway {#pitfalls}

A masking scheme that is secure in the probing model can still leak at first order, because a processor does not leak one value at a time. Balasch, Gierlichs, Grosso, Reparaz and Standaert studied this in 2014 (CARDIS). They argued that when shares meet in the same register or bus, a leak of the transition between two values combines two shares in one sample, so careless implementations can lose half of their security order, and they confirmed it on two microcontrollers with both handwritten and compiled code.

The program below simulates three ways a register write can leak, each as the Hamming distance between the old and the new value, with the same noise as before:

1. **Share over share.** The register holds the mask $m_{\text{out}}$ and is overwritten with $S(x) \oplus m_{\text{out}}$. The change is $S(x)$ itself.
2. **One mask in and out.** A table built with $m_{\text{in}} = m_{\text{out}}$ makes the output overwrite the input with the same mask, and the change $x \oplus S(x)$ is unmasked.
3. **Two masks, register cleared.** With different masks and the register cleared before each write, the change is just the masked value.

```python title="transition.py"
"""Masked software that leaks at first order anyway: a register that keeps the old value leaks the change."""
import numpy as np
from masklib import SBOX, HW, cpa, rank

KEY, N, SIGMA = 0x2B, 2000, 1.0
rng = np.random.default_rng(11)                          # fixed seed
p, m_in, m_out = (rng.integers(0, 256, N) for _ in range(3))
x, noise = p ^ KEY, rng.normal(0, SIGMA, N)
cases = {                                                # what one register write leaks: HW(old ^ new)
    "share over share   ": (HW[(SBOX[x] ^ m_out) ^ m_out], HW[SBOX]),
    "one mask, in = out ": (HW[(x ^ m_in) ^ (SBOX[x] ^ m_in)], HW[np.arange(256) ^ SBOX]),
    "two masks, cleared ": (HW[SBOX[x] ^ m_out], HW[SBOX]),
}
for name, (leak, model) in cases.items():
    guesses = p[:, None] ^ np.arange(256)[None, :]       # x for every key guess
    R = cpa(model[guesses].astype(float), (leak + noise)[:, None])
    print(f"{name} rank {rank(R, KEY):3d}, r = {R[KEY, 0]:+.3f}")
```

```text output-of="transition"
share over share    rank   1, r = +0.815
one mask, in = out  rank   1, r = +0.827
two masks, cleared  rank  23, r = -0.039
```

The first two cases fall to plain first-order CPA, as if there were no mask; the third resists it. Real code has many such places: a register reused by the compiler, a load that overwrites a share, the memory bus carrying two shares one after the other. The defences are to keep shares in separate registers, clear or precharge registers with random values between shares, write the critical parts in assembly and check the result, or mask at a higher order than the target so that halving still leaves enough.

**The table recomputation leaks too.** Recomputing the masked table handles $m_{\text{in}}$ and $m_{\text{out}}$ in all 256 iterations of the loop, so one trace contains 256 leaks of the same two masks. In 2013 Tunstall, Whitnall and Oswald showed that an attacker can combine these leaks to recover the masks, which makes the masking of the round function pointless, and that this is most likely on exactly the small, noisy devices where masking is needed (FSE). Randomising the order of the recomputation makes the attack harder but not impossible; later work attacked shuffled recomputation with higher-order, multivariate methods.

**Randomness.** Every argument in this chapter assumes masks that are uniform, independent and fresh for every encryption. A weak or stuck random number generator, masks reused across encryptions, or one mask shared by all bytes of a computation that later XORs them together cancels the protection. The random source is part of the countermeasure, and an evaluation tests it.

**How masked software is evaluated.** Designers first check the probing security of the algorithm, gadget by gadget and in composition, then test the implementation: a first-order leakage assessment must pass, and a second-order test on the paired samples must show the leakage that is expected to remain, together with the trace count it needs. Second-order CPA on the paired samples, with the number of traces it needs at the device's real noise, is the figure of merit for a first-order design. In hardware, [glitches](/masking-in-hardware#glitches) add a further source of leakage that software rarely has; [masking in hardware](/masking-in-hardware) treats it, together with threshold implementations and domain-oriented masking.

<Quiz id="q8" />

## A last exercise {#exercise}

A first-order masked AES runs on a device whose measurement noise has $\sigma = 3$ in Hamming-weight units, with the two shares leaking at different samples. An unmasked version of the same code falls to first-order CPA with about 120 traces. Estimate how many traces second-order CPA needs against the masked version, and how many a third-order attack would need against a second-order masking (three shares) on the same device.

> [!SOLUTION] Show solution
>
> 1. Each extra share multiplies the trace count by
>
>    $$
>    4 (2 + \sigma^2) = 4 \times (2 + 9) = 44 .
>    $$
>
> 2. The first-order masked version therefore needs about
>
>    $$
>    120 \times 44 = 5280
>    $$
>
>    traces for second-order CPA.
>
> 3. A second share of masks multiplies by 44 again:
>
>    $$
>    5280 \times 44 = 232\,320 .
>    $$
>
> 4. These estimates use the $1/\rho^2$ rule, which is accurate when the correlations are small, as they are here: $\rho_2 = 1/(\sqrt2 \times 11) \approx 0.064$. At $\sigma = 2$ and $\sigma = 4$ the simulated campaign matched the rule within about 5%. Any transition leak that combines two shares in one sample would undo one factor of 44.

## Sources {#sources}

- Chari, Jutla, Rao and Rohatgi, "Towards Sound Approaches to Counteract Power-Analysis Attacks", CRYPTO 1999.
- Goubin and Patarin, "DES and Differential Power Analysis: The 'Duplication' Method", CHES 1999.
- Messerges, "Using Second-Order Power Analysis to Attack DPA Resistant Software", CHES 2000.
- Ishai, Sahai and Wagner, "Private Circuits: Securing Hardware against Probing Attacks", CRYPTO 2003.
- Mangard, Oswald and Popp, *Power Analysis Attacks: Revealing the Secrets of Smart Cards*, Springer, 2007, the chapter on masking.
- Rivain and Prouff, "Provably Secure Higher-Order Masking of AES", CHES 2010.
- Prouff and Rivain, "Masking against Side-Channel Attacks: A Formal Security Proof", EUROCRYPT 2013.
- Coron, Prouff, Rivain and Roche, "Higher-Order Side Channel Security and Mask Refreshing", FSE 2013.
- Tunstall, Whitnall and Oswald, "Masking Tables: An Underestimated Security Risk", FSE 2013.
- Duc, Dziembowski and Faust, "Unifying Leakage Models: From Probing Attacks to Noisy Leakage", EUROCRYPT 2014.
- Balasch, Gierlichs, Grosso, Reparaz and Standaert, "On the Cost of Lazy Engineering for Masked Software Implementations", CARDIS 2014.
- NIST, FIPS 197, *Advanced Encryption Standard (AES)*, the S-box and the cipher example.
