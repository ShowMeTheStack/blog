---
title: "CHERI II: Compressed Bounds, Representability and Alignment Requirements"
slug: "cheri-compressed-bounds"
date: "2026-12-23"
updated: "2026-12-23"
description: "A capability cannot carry a full base and a full top next to its address, so CHERI stores the bounds like a floating-point number: a shared exponent and two short mantissas. This chapter encodes and decodes bounds by hand in the CHERIoT and CHERI-128 formats, derives the representable range, and computes what the rounding costs an allocator."
tags: [hardware-security, cheri, cheriot, capabilities, bounds-compression, memory-safety, risc-v, allocators]
series: "Hardware Security"
series_order: 36
teaches: [hws-cheri-concentrate, hws-representable-range, hws-bounds-alignment-padding]
mentions: [hws-capability-fields]
prerequisites: [cheri-capabilities]
merged_from: []
---

A [CHERI capability](/cheri-capabilities#fields) carries an address, a base, a top, permissions, an object type and a tag. The base and the top are what make a buffer overflow trap, so the obvious design stores them in full: a 64-bit address, a 64-bit base and a 64-bit top. That capability would be 192 bits before a single permission bit, and every pointer in the program would be three times the size of the integer pointer it replaces. Real CHERI designs hold the whole capability in 128 bits, and [CHERIoT](/cheriot-for-microcontrollers#format), the version for microcontrollers, holds it in 64. The bounds have to be compressed, and the compression decides three things a programmer meets directly: which bounds can be represented exactly, how far a pointer may stray out of bounds before the hardware gives up on it, and how much memory an allocator must waste to keep its objects exactly bounded.

This chapter works through the scheme that every current CHERI design uses, CHERI Concentrate, published by Jonathan Woodruff and colleagues in IEEE Transactions on Computers in 2019. The worked examples use the CHERIoT 64-bit format because its numbers are small enough to follow by hand; the 128-bit format of the CHERI instruction-set specification follows with its own examples, since it adds one idea, a representable region that also extends below the base. The [CHERIoT chapter](/cheriot-for-microcontrollers#bounds) later packs these fields, with the permissions and object type, into a complete capability word.

## Why the bounds must be compressed {#why-compress}

Count the bits in a CHERIoT capability. The address takes 32 bits. The other 32 bits must hold one reserved bit, 6 bits of compressed permissions, a 3-bit object type for sealing, and whatever remains describes the bounds: 22 bits for a base and a top that are each 32 bits wide on their own. The 128-bit format has the same shape at a larger scale, as [CHERI I](/cheri-capabilities#fields) listed: a 64-bit address, 16 permission bits, a flag bit, an 18-bit object type, 2 reserved bits, and 27 bits left for two 64-bit bounds.

![Two capability layouts drawn as rows of labelled fields. Top, the CHERIoT 64-bit capability: a metadata word with a reserved bit, 6 permission bits, a 3-bit object type, a 4-bit exponent E, a 9-bit top T and a 9-bit base B, above a 32-bit address word. Bottom, the CHERI-128 capability: 16 permission bits, 2 reserved bits, a flag, an 18-bit object type, the internal-exponent bit, 12 stored bits of T and 14 stored bits of B, above a 64-bit address. Both show the 1-bit tag kept outside the data bits.](figures/cap-formats.svg)

*Figure 1. The two formats. In both, the bounds fields are far narrower than two full bounds, so the base and the top are reconstructed from the address rather than stored.*

The way out is the same trick that lets a 32-bit `float` stand for numbers up to $10^{38}$: keep only the most significant digits and remember where the point goes. Bounds get an **exponent** $e$ and two short **mantissas**, $B$ for the base and $T$ for the top, and are stored relative to the address the capability already carries. The price, as with floating point, is precision: a large object can only start and end on multiples of $2^e$. Small objects, which are most of what a program allocates, lose nothing at all.

## Bounds as a floating-point number {#floating-bounds}

Write any 32-bit address $a$ as three slices, from the top down:

$$
a = a_{\text{top}} \,\|\, a_{\text{mid}} \,\|\, a_{\text{low}},
\qquad
a_{\text{mid}} = a[e{+}8 : e],
$$

where $a_{\text{mid}}$ is a 9-bit window starting at bit $e$, $a_{\text{low}}$ is the $e$ bits below it, and $a_{\text{top}}$ is everything above. The CHERIoT capability stores the window of the base as $B$ and the window of the top as $T$, 9 bits each, together with the 4-bit field $E$ that says where the window sits. Nothing below the window is stored, so a bound is always a multiple of $2^e$; nothing above the window is stored either, and those bits are borrowed from the address when the bound is needed. For $e = 0$ the window is the low 9 bits and every byte boundary can be expressed, but the length can be at most $2^9 - 1 = 511$ bytes. Each step of $e$ doubles both the reach and the coarseness: the longest length at exponent $e$ is $511 \cdot 2^e$, and both bounds must be multiples of $2^e$.

| $e$ | alignment $2^e$ | longest length $511 \cdot 2^e$ |
|---|---|---|
| 0 | 1 | 511 |
| 1 | 2 | 1022 |
| 4 | 16 | 8176 |
| 9 | 512 | 261632 |
| 14 | 16384 | 8372224 |

The field $E$ has four bits, so it can only count to 15, and $e = 14$ reaches almost 8 MiB. A root capability must cover the whole 32-bit address space, so the format defines the value 15 as a special case: it stands for $e = 24$, at which a 9-bit top of $2^8 = 256$ units reaches $256 \cdot 2^{24} = 2^{32}$. The decoded top is therefore a 33-bit number, and the root capability has $B = 0$, $T = \mathtt{0x100}$ and $E = 15$.

![An address split into three slices: a_top above bit e+9, a 9-bit window a_mid from bit e+8 down to bit e, and e low bits. Below it the base is formed from a_top, the field B in the window position and zeros in the low bits, and the top from a_top, the field T and zeros. The example uses a = 0x1003 with e = 1, giving a_top = 4, a_mid = 1 and a_low = 1, and the fields B = 1 and T = 502 give base 0x1002 and top 0x13EC in the lower rows.](figures/window.svg)

*Figure 2. The window. The stored fields replace the middle slice of the address, the low $e$ bits become zero, and the top slice is borrowed from the address.*

Take a 1000-byte buffer whose capability has $e = 1$, $B = 1$ and $T = 502$, held at address $a = \mathtt{0x1003}$. The window is bits 9 down to 1, so $a_{\text{top}} = a \gg 10 = 4$, $a_{\text{mid}} = (a \gg 1) \,\&\, \mathtt{0x1FF} = 1$ and $a_{\text{low}} = 1$. The base is $4 \cdot 1024 + 1 \cdot 2 = \mathtt{0x1002}$ and the top is $4 \cdot 1024 + 502 \cdot 2 = \mathtt{0x13EC}$, which is 1002 bytes above the base. The address itself is one byte above the base, exactly where a program that asked for a buffer at `0x1003` expects it. The capability gained one byte of slack below and one above, and the [set-bounds section](#set-bounds) shows where they came from.

<Quiz id="q1" />

## Decoding: putting the window back {#decoding}

Borrowing $a_{\text{top}}$ from the address works as long as the address, the base and the top all lie in the same block of $2^{e+9}$ bytes, the block in which the window counts from 0 to 511. They often do not. A 100000-byte object has $e = 8$ and lives in blocks of $2^{17} = 131072$ bytes; the object can easily start in one block and end in the next, and the address can be in either. The fix is a correction of $-1$, $0$ or $+1$ to the borrowed top slice, chosen by comparing the three windows.

![A number line divided into two blocks of 2^17 bytes, from 0 to 0x20000 and from 0x20000 to 0x40000 at the right. The object spans 0x12300 to 0x2AA00 across the block boundary. Two addresses are marked: 0x12345 in the lower block, where a_mid = 0x123 equals B so the base needs no correction and the top, whose window 0xAA is below B, gets +1; and 0x20100 in the upper block, where a_mid = 1 is below B, so the base gets −1 and the top gets 0.](figures/blocks.svg)

*Figure 3. One object, two blocks. Whether a window value is smaller than $B$ tells the decoder which block that bound or address is in.*

The rule rests on an invariant the hardware maintains for every tagged capability: the address never lies below the base, and it never lies $2^{e+9}$ bytes or more above it. Under that invariant the window comparisons are decisive. If $a_{\text{mid}} < B$, the address cannot be in the base's block (there it would be at or above $B$), so it is in the next block and the base's top slice is one less than the address's: $c_b = -1$. If $T < B$, the top has wrapped into the block after the base's. The correction for the top combines both facts:

$$
c_b = \begin{cases} -1 & a_{\text{mid}} < B \\ 0 & \text{otherwise} \end{cases}
$$

$$
c_t = \begin{cases} -1 & a_{\text{mid}} < B,\ T \ge B \\ +1 & a_{\text{mid}} \ge B,\ T < B \\ 0 & \text{otherwise.} \end{cases}
$$

Then

$$
\begin{aligned}
\text{base} &= (a_{\text{top}} + c_b) \,\|\, B \,\|\, 0^{e},\\
\text{top} &= (a_{\text{top}} + c_t) \,\|\, T \,\|\, 0^{e}.
\end{aligned}
$$

In code, with `MW = 9` for the mantissa width:

```python id="decode-cheriot"
def decode(a, E, B, T):
    """Base and top of a capability whose address is a and whose fields are E, B, T."""
    e = eff_exp(E)
    a_top, a_mid = a >> (e + MW), (a >> e) & (2**MW - 1)
    c_b = -1 if a_mid < B else 0          # the address is in the block above the base
    if a_mid < B and T >= B:
        c_t = -1                          # address above, top in the base's block
    elif a_mid >= B and T < B:
        c_t = 1                           # address with the base, top in the block above
    else:
        c_t = 0
    base = ((a_top + c_b) << (e + MW)) | (B << e)
    top = ((a_top + c_t) << (e + MW)) | (T << e)
    return base, top
```

Follow the 100000-byte object of Figure 3, whose fields turn out to be $e = 8$, $B = \mathtt{0x123}$ and $T = \mathtt{0xAA}$. At address $\mathtt{0x12345}$ the top slice is $a_{\text{top}} = 0$ and the window is $a_{\text{mid}} = \mathtt{0x123}$, equal to $B$, so $c_b = 0$ and the base is $\mathtt{0x123} \cdot 256 = \mathtt{0x12300}$. The top's window $\mathtt{0xAA}$ is smaller than $B$, so $c_t = +1$ and the top is $1 \cdot 2^{17} + \mathtt{0xAA} \cdot 256 = \mathtt{0x2AA00}$. Now move the address to $\mathtt{0x20100}$, inside the object but in the upper block: $a_{\text{top}} = 1$, $a_{\text{mid}} = 1 < B$, so $c_b = -1$ brings the base back to $\mathtt{0x12300}$, and since both the address and the top are in the upper block, $c_t = 0$ gives $\mathtt{0x2AA00}$ again. The bounds do not depend on where in the object the address points, which is the whole point of the correction.

<Quiz id="q2" />

## Encoding a request: CSetBounds {#set-bounds}

Programs do not fill in $E$, $B$ and $T$ themselves. The instruction `CSetBounds` takes a capability whose address is the requested base $b$ and a requested length $l$, and derives a new capability covering $[b, b + l)$, or the smallest representable range around it. The derivation can only shrink the bounds of its input, so the result also obeys [monotonicity](/cheri-capabilities#monotonicity). It runs in four steps.

![A flowchart with four boxes in a column: choose e from the length, round the base down and the top up to multiples of 2^e, test whether the rounded length exceeds 511 units, and if it does go back with e + 1, otherwise emit E, B and T.](figures/csetbounds.svg)

*Figure 4. The set-bounds algorithm. The loop runs a second time only when rounding has pushed the length past 511 units.*

**Step 1, choose the exponent.** The length must fit in 9 bits at scale $2^e$, so $e$ is the position of the highest set bit of $l$ minus 8, and 0 if that is negative. For a 32-bit length this is $e = 23 - \mathrm{clz}(l)$, where $\mathrm{clz}$ counts leading zero bits. A length of 1000 has its highest bit at position 9, so $e = 1$; a length of 100000 has it at position 16, so $e = 8$. An $e$ above 14 becomes 24, encoded as $E = 15$.

**Step 2, round.** The base is rounded down to a multiple of $2^e$ and the top $b + l$ is rounded up. Rounding outward never excludes a requested byte.

**Step 3, check.** The rounded length, in units of $2^e$, must still be at most 511. Rounding can add almost two units, so a request near the limit can overflow it. For a length of 1022 at base $\mathtt{0x1001}$ the first pass gives $e = 1$, base $\mathtt{0x1000}$ and top $\mathtt{0x1400}$: 512 units, one too many. The loop runs again with $e = 2$ and succeeds with 256 units.

**Step 4, extract.** $B$ and $T$ are the windows of the rounded base and top at bit $e$.

```python id="setbounds-cheriot"
def set_bounds(b, length):
    """CSetBounds: choose the smallest exponent, round the bounds, return (E, B, T, base, top)."""
    t = b + length
    e = max(0, length.bit_length() - MW)      # 23 - clz(length): the length must fit 9 bits at scale 2^e
    while True:
        e_eff = 24 if e > 14 else e
        base, top = align_down(b, 2**e_eff), align_up(t, 2**e_eff)
        Bw, Tw = (base >> e_eff) & (2**(MW+1) - 1), (top >> e_eff) & (2**(MW+1) - 1)
        if (Tw - Bw) & (2**(MW+1) - 1) <= 2**MW - 1 or e_eff == 24:
            break                             # the rounded length still fits in 511 units
        e += 1                                # rounding made it 512 units: one step coarser
    E = 15 if e_eff == 24 else e_eff
    return E, Bw & (2**MW - 1), Tw & (2**MW - 1), base, top
```

The windows are taken one bit wider than the stored field so that the subtraction in step 3 sees a length of 512; the extra bit is dropped at the end. Here is the function on six requests, followed by the decode of the result at the requested base:

```text id="out-requests"
  base=0x01000 len=   200: e= 0 B=0x000 T=0x0c8 -> [0x01000, 0x010c8) len=   200 pad=   0 rep=[0x01000, 0x01200)
  base=0x01000 len=  1000: e= 1 B=0x000 T=0x1f4 -> [0x01000, 0x013e8) len=  1000 pad=   0 rep=[0x01000, 0x01400)
  base=0x01003 len=  1000: e= 1 B=0x001 T=0x1f6 -> [0x01002, 0x013ec) len=  1002 pad=   2 rep=[0x01002, 0x01402)
  base=0x02000 len=  4100: e= 4 B=0x000 T=0x101 -> [0x02000, 0x03010) len=  4112 pad=  12 rep=[0x02000, 0x04000)
  base=0x01001 len=  1022: e= 2 B=0x000 T=0x100 -> [0x01000, 0x01400) len=  1024 pad=   2 rep=[0x01000, 0x01800)
  base=0x12345 len=100000: e= 8 B=0x123 T=0x0aa -> [0x12300, 0x2aa00) len=100096 pad=  96 rep=[0x12300, 0x32300)
```

Read the third line, the buffer of Figure 2. The request is 1000 bytes at $\mathtt{0x1003}$, so $e = 1$ and both bounds must be even. The base rounds down to $\mathtt{0x1002}$, the top $\mathtt{0x1003} + 1000 = \mathtt{0x13EB}$ rounds up to $\mathtt{0x13EC}$, and the windows are $B = (\mathtt{0x1002} \gg 1) \,\&\, \mathtt{0x1FF} = 1$ and $T = (\mathtt{0x13EC} \gg 1) \,\&\, \mathtt{0x1FF} = \mathtt{0x1F6} = 502$. The encoded length is $502 - 1 = 501$ units of 2 bytes, within the limit, and the capability covers 1002 bytes: one byte of padding at each end. The first two lines show that the same lengths at an aligned base are exact, and the fourth shows what alignment costs when the request is a little above a power of two: 4100 bytes need $e = 4$, so the top $\mathtt{0x3004}$ rounds up to $\mathtt{0x3010}$ and the capability is 12 bytes longer than asked.

The `pad` column is the difference between the length granted and the length requested. It is never negative and, as the [alignment section](#alignment) shows, never large in proportion.

<Quiz id="q3" />

## The representable range {#representable-range}

C programs move pointers out of bounds all the time without dereferencing them: a loop that stops at `p == end` holds a pointer one past the end, which the C standard allows, and real programs go further and compute `p = buf + n` before checking `n`, which the standard does not permit but every conventional machine lets through. CHERI therefore allows the address to leave the bounds, and only the load or store traps. The decoding rule puts a limit on this freedom. The corrections of the [decoding section](#decoding) are right only while the address stays within $2^{e+9}$ bytes above the base, so the format defines the **representable range** of a capability as the set of addresses for which decoding still returns the original bounds. In CHERIoT it is

$$
[\,\text{base},\ \text{base} + 2^{e+9}\,),
$$

with every address representable when $e = 24$. The range always contains the top, so a pointer one past the end is always safe, and it contains nothing below the base: apart from the $e = 24$ case, an address below the base is never representable in CHERIoT. For the 1000-byte buffer at $\mathtt{0x1003}$, the range is $[\mathtt{0x1002}, \mathtt{0x1402})$, which is 22 bytes beyond the top $\mathtt{0x13EC}$. For the 100000-byte object it is $[\mathtt{0x12300}, \mathtt{0x32300})$, and the pointer may wander $\mathtt{0x32300} - \mathtt{0x2AA00} = 30976$ bytes past the end.

What happens when an address leaves the range is the part that matters for security. The instructions that set an address, `CSetAddr`, `CIncAddr` (CHERIoT's name for the `CIncOffset` of [CHERI I](/cheri-capabilities#monotonicity)), `AUIPCC` and `AUICGP`, check the new address against the range and clear the tag of the result if it is outside. The capability keeps its new address, so an integer computation still produces the integer a programmer expects, but it can no longer authorise a memory access. Nothing is decoded wrongly and no bounds are silently widened; the invariant of monotonicity holds because an untagged capability has no authority at all.

```python id="walk"
def set_addr(cap, new_a):
    """CSetAddr: the address changes; the tag is cleared if the new address leaves the range."""
    tag, a, E, B, T = cap
    lo, hi = rep_range(decode(a, E, B, T)[0], E)
    return (tag and lo <= new_a < hi, new_a, E, B, T)
```

Walking a pointer over the 1000-byte buffer:

```text id="out-walk"
  base+1010: tag=1 addr=0x13f4 bounds=[0x1002, 0x13ec)
  base+1023: tag=1 addr=0x1401 bounds=[0x1002, 0x13ec)
  base+1024: tag=0 addr=0x1402 (untagged: the bounds no longer mean anything)
  base   -1: tag=0 addr=0x1001 (untagged: the bounds no longer mean anything)
```

The address $\mathtt{0x13F4}$ is 8 bytes past the top: out of bounds, so a load through it traps, but still tagged, so moving it back inside restores a working pointer. At $\mathtt{0x1402}$ the address reaches the end of the range and the tag goes. Note the asymmetry: one byte below the base is already fatal. A C idiom such as computing `p - 1` before a loop that increments first does not survive on CHERIoT, and the CHERIoT paper by Saar Amar and colleagues at MICRO 2023 reports that, in the embedded code they compiled, including a TPM reference stack and the mbedTLS library, this limited range caused no problems. Desktop CHERI, as the next section shows, pays bits for a more generous range.

<Quiz id="q4" />

## The 128-bit format: CHERI-128 {#cheri-128}

The CHERI instruction-set specification (version 9, 2023) uses CHERI Concentrate with a 64-bit address and a mantissa width of $MW = 14$. Two details differ from CHERIoT. First, there is no separate exponent field. A bit $I_E$ (the internal exponent) chooses between two layouts: with $I_E = 0$ the exponent is zero, $B$ has all 14 bits and $T$ has 12 stored bits; with $I_E = 1$ the low 3 bits of $T$ and the low 3 bits of $B$ together hold a 6-bit exponent $E$, and the bounds lose that precision. Second, the top two bits of $T$ are never stored. The encoder chooses $E$ so that the highest set bit of the length lands on bit 12 of the decoded top, so $T[13{:}12]$ can be recomputed as $B[13{:}12]$ plus that known bit plus a carry, and the carry is 1 exactly when the stored part of $T$ is smaller than the stored part of $B$. That is how the format fits a 14-bit $B$ and a 14-bit $T$ into 27 bits including $I_E$.

For the exponent the rule is

$$
E = 52 - \mathrm{clz}(l[64{:}13]),
$$

so every length below $2^{13} = 8192$ bytes has $E = 0$. Lengths below 4096 take $I_E = 0$ and are exact at any base. Lengths from 4096 up to 8191 also have $E = 0$ but need $I_E = 1$ to mark the extra length bit, and with the exponent stored in the low bits of the fields the bounds must be multiples of $2^{E+3} = 8$. For larger lengths the alignment is $2^{E+3}$. There is therefore a jump from byte precision straight to 8-byte alignment at 4096 bytes, and above that the alignment doubles with every doubling of the length.

The representable range is the second difference. With 14 window bits and lengths that use at most 13 of them, CHERI Concentrate has room to let the address roam on both sides of the object. It fixes a **representable limit** $R$ inside the window, three bits wide and computed from the top three bits of $B$:

$$
R = B[13{:}11] - 1 \pmod 8 .
$$

The representable space is the $2^{E+14}$ bytes starting at the address whose window begins with $R$, at or below the base. Anything with a window smaller than $R$ is in the upper segment of that space, above the block boundary (the dashed line in Figure 5), and the corrections compare three-bit slices of the address, $B$ and $T$ against $R$ instead of comparing whole windows against $B$. Because $R$ is one step of $2^{E+11}$ below the base's slice, the guarantee is at least $\tfrac{1}{8}$ of the space below the base and at least $\tfrac{1}{4}$ of it above the top.

![A vertical address line for a 0x6000-byte object at 0x1E000 in the CHERI-128 format with E = 2. The representable space of 2^16 bytes runs from 0x1C000 to 0x2C000; the object occupies 0x1E000 to 0x24000 inside it, 0x2000 bytes above the bottom of the space and 0x8000 bytes below its end. The block boundary at 0x20000 separates the lower and upper segments of the space.](figures/rep-range.svg)

*Figure 5. The representable space of CHERI-128 extends on both sides of the object. The limit $R$ marks its bottom edge, below the base.*

```python id="decode-128"
def decode128(a, IE, Tf, Bf):
    """Base and top of a CHERI-128 capability: Tf is the 12 stored T bits, Bf the 14 stored B bits."""
    if IE:                                # internal exponent: E lives in the low 3 bits of T and B
        E = ((Tf & 7) << 3) | (Bf & 7)
        T, B = Tf & ~7, Bf & ~7
        carry, lmsb = ((T >> 3) & 0x1FF) < ((B >> 3) & 0x1FF), 1
    else:
        E, T, B = 0, Tf, Bf
        carry, lmsb = T < (B & 0xFFF), 0
    T |= (((B >> 12) + carry + lmsb) & 3) << 12          # the two inferred top bits of T
    a_top, a_mid = a >> (E + M128), (a >> E) & (2**M128 - 1)
    R = ((B >> 11) - 1) & 7                               # the representable limit, 3 bits
    A3, B3, T3 = a_mid >> 11, B >> 11, T >> 11
    c_t = (-1 if A3 < R else 0) + (1 if T3 < R else 0)
    c_b = (-1 if A3 < R else 0) + (1 if B3 < R else 0)
    base = ((a_top + c_b) << (E + M128)) | (B << E)
    top = ((a_top + c_t) << (E + M128)) | (T << E)
```

The same requests encoded in this format, with the representable range and how far it reaches below the base and above the top:

```text id="out-128"
  base=0x01001 len=   1000: IE=0 E= 0 -> [0x01001, 0x013e9) len=   1000 pad=   0 rep=[0x00800, 0x04800) below=0x801 above=0x3417
  base=0x02000 len=   4100: IE=1 E= 0 -> [0x02000, 0x03008) len=   4104 pad=   4 rep=[0x01800, 0x05800) below=0x800 above=0x27f8
  base=0x1e000 len=  24576: IE=1 E= 2 -> [0x1e000, 0x24000) len=  24576 pad=   0 rep=[0x1c000, 0x2c000) below=0x2000 above=0x8000
  base=0x12345 len= 100000: IE=1 E= 4 -> [0x12300, 0x2aa00) len= 100096 pad=  96 rep=[0x08000, 0x48000) below=0xa300 above=0x1d600
  base=0x400000 len=1048577: IE=1 E= 8 -> [0x400000, 0x500800) len=1050624 pad=2047 rep=[0x380000, 0x780000) below=0x80000 above=0x27f800
```

The first line is the 1000-byte buffer again, now at the odd base $\mathtt{0x1001}$: exact, with no padding, and with 2049 bytes of representable space below the base and 13335 above the top. The third line is the example drawn in the specification, a $\mathtt{0x6000}$-byte object at $\mathtt{0x1E000}$. Its length has its highest bit at position 14, so $E = 2$ and the space is $2^{16}$ bytes; the base's slice $B[13{:}11]$ is 7, so $R = 6$, and the space begins at the address with window slice 6 below the base, $\mathtt{0x1C000}$. That leaves $\mathtt{0x2000} = 8192$ bytes below the base, exactly $\tfrac{1}{8}$ of the space, and $\mathtt{0x8000}$ bytes above the top, which exceeds the guaranteed $\tfrac{1}{4}$ because the object is short compared with the space.

Compare the fourth line with the CHERIoT result for the same request: the bounds are the same, but CHERI-128 reaches them at $E = 4$ with 128-byte alignment where CHERIoT needed 256-byte alignment at $e = 8$. With $I_E = 1$ the 128-bit format keeps 11 bits of $B$ and 9 stored bits of $T$ above the exponent, and the inferred top bits give its lengths one more bit of precision than CHERIoT's 9-bit fields. Arm's [Morello](/cheri-capabilities#pure-vs-hybrid) processor uses a variant of this encoding with different precision constants.

<Quiz id="q5" />

<Quiz id="q6" />

## Alignment, padding and the allocator {#alignment}

Both formats make the same promise in different units: an object whose length has $k$ significant bits needs its bounds aligned to about $2^{k-9}$ bytes. For CHERIoT the exact rule is alignment $2^e$ with $e = 23 - \mathrm{clz}(l)$, and the request is exactly representable only if the base and the top are both multiples of $2^e$. For CHERI-128 it is alignment 1 below 4096 bytes and $2^{E+3}$ above.

![Two staircases on logarithmic axes, request length on the horizontal axis from 2^4 to 2^24 bytes and required alignment on the vertical axis from 2^0 to 2^24. The CHERIoT line is flat at 1 until 512 bytes and then rises one step per doubling of the length. The CHERI-128 line is flat at 1 until 4096 bytes, jumps to 8 and then rises one step per doubling, staying one step below the CHERIoT line until 8 MiB, where the CHERIoT line jumps to 16 MiB because the exponent field saturates at e = 24.](figures/alignment.svg)

*Figure 6. Required alignment against request length. Each doubling of the length doubles the alignment once the mantissa is full; at 8 MiB CHERIoT runs out of exponent and snaps to 16 MiB.*

The waste this causes is bounded. In CHERIoT the base moves down by less than $2^e$ and the top moves up by less than $2^e$, so the padding is less than $2 \cdot 2^e$; and the length is at least $2^{e+8}$, because that is what made $e$ the chosen exponent. The padding is therefore less than $2^{e+1} / 2^{e+8} = 1/128$ of the request when the first exponent is kept. When rounding forces the second pass, the length is at least $510 \cdot 2^e + 2$ and the padding at most $4 \cdot 2^e - 2$, so the ratio stays below $1/127$. Either way the waste is under 0.8 percent for every length below $2^{22}$ bytes, 4 MiB. From there up to $511 \cdot 2^{14}$ bytes, a little under 8 MiB, the exponent is already 14, the largest the field encodes directly, and the bound still holds whenever the rounded length fits in 511 units; when it does not, and for every larger request, the only exponent left is 24, the bounds snap to multiples of 16 MiB, and a request of 9 MiB at an aligned base receives 16 MiB. Objects of that size do not occur on the microcontrollers CHERIoT targets, but the rule is worth knowing. The CHERIoT paper reports the average internal fragmentation from this rounding as $1/2^9$, about 0.19 percent, and contrasts it with the 12.5 percent that a direct port of the desktop format to 64-bit capabilities would have cost, because squeezing an 11-bit permission field in would have left as few as 3 bits for $B$ and $T$.

Padding is the small problem. The larger one is what the padding bytes belong to. If an allocator hands out 4100 bytes at $\mathtt{0x2000}$ and the next object starts at $\mathtt{0x3004}$, the capability for the first object covers $[\mathtt{0x2000}, \mathtt{0x3010})$ and reaches 12 bytes into the second object. The bounds check passes for a store to those bytes. Spatial safety between objects therefore depends on the allocator: every object must be placed so that its rounded bounds contain nothing but itself. The standard arrangement is to round the requested size up to a representable length and to align the base to that length's alignment, which pads between objects with memory that belongs to nobody. Two instructions exist for exactly this. `CRoundRepresentableLength` returns the smallest length at or above its argument for which exact bounds are possible, and `CRepresentableAlignmentMask` returns the mask that aligns a base down for that length; both exist in CHERIoT and, as `CRRL` and `CRAM`, in the 128-bit specification. A heap allocator can call them once per allocation, and a compiler can emit them for large stack arrays. With the size and base adjusted this way, the instruction `CSetBoundsExact` can be used instead of `CSetBounds`. Instead of rounding, it clears the tag of the result when the bounds cannot be exact (both CHERIoT and the 128-bit specification do this; neither instruction raises an exception), so an object that would have overlapped a neighbour yields an unusable pointer at the point of its creation and the first load through it traps.

Figure 6 and the `pad` columns above give the cost for several sizes. A 200-byte or 1000-byte allocation at an aligned base costs nothing; 4100 bytes cost 12 bytes in CHERIoT and 4 in CHERI-128; 100000 bytes cost 96 in both, because the base $\mathtt{0x12345}$ happened to need the same rounding; one byte more than 1 MiB costs 2047 bytes at 2048-byte alignment in CHERI-128. The relative cost shrinks as objects grow, and in both formats it never exceeds a few parts in a thousand once the allocator aligns the base. The real bill an allocator pays is the alignment itself: a 1 MiB object must start on a 2048-byte boundary, which fragments the heap in ways a conventional allocator does not have to consider.

> [!DEEPER] Going deeper: the fast representability check
>
> Clearing the tag when the address leaves the range means that every `CIncAddr` must test the new address against the range. Decoding the full base to do so would put a 32-bit or 64-bit add on the critical path of every pointer increment. CHERI Concentrate avoids it with a test on the increment $i$ and the address window alone. First, $i$ must be smaller in magnitude than the space $s = 2^{E+MW}$: all bits of $i$ above the window must be equal, which is a single reduction. Second, the window of $i$ must not carry the window of the address across $R$: for $i \ge 0$ the test is $i_{\text{mid}} < R - a_{\text{mid}} - 1$, and for $i < 0$ it is $i_{\text{mid}} \ge R - a_{\text{mid}}$ with $R \ne a_{\text{mid}}$. The subtraction of one and the exclusion of $R = a_{\text{mid}}$ are conservative: the test ignores a possible carry from the low bits, so it refuses a few increments that would in fact have been representable rather than ever accept one that is not. For $E \ge 50$ in the 128-bit format every increment is accepted, since the space then covers the address space. The paper proves in HOL4 that this check and the decoder agree, and reports that it runs within the delay of an ordinary add, which is why compressed capabilities can be stored in the register file without a decoded copy beside them.

<Quiz id="q7" />

## Where the scheme shows its edges {#edges}

Three consequences of the encoding surface as bugs in ported code, and they are worth recognising on sight. The first is a pointer that goes out of range and comes back: `p = buf + big; ... p -= big;` works on a conventional machine and yields a tagged pointer only if `big` kept the address inside the representable range. On CHERIoT, where an ordinary capability has no range below its base, `p = buf - 1` is already untagged. The second is a sub-object capability: narrowing a pointer to a field or a slice with `CSetBounds` rounds outward in units of $2^e$, so a 10000-byte slice of a large array may receive a capability that reaches a few bytes into the neighbouring elements. The slice is still inside the parent object, so monotonicity holds, but the bounds are coarser than the programmer asked for, and `CSetBoundsExact` is the way to find out. The third is the allocator contract: a heap that does not round sizes with `CRoundRepresentableLength` can place two objects so that one capability covers the start of the other, and no later check will notice.

> [!DEEPER] Going deeper: one flipped bit in the bounds fields
>
> The decoder trusts its fields. A bit changed by a fault, a voltage glitch or a flipped bit in storage, therefore changes the bounds silently as long as the tag survives, which is what the fault studies quoted in [the next chapter](/cheri-sealing-and-temporal-safety#faults) assume. Take the 1000-byte buffer with $e = 1$, $B = 1$ and $T = 502$ at address $\mathtt{0x1003}$. Flipping bit 1 of $E$ makes $e = 3$. The window moves 2 bits up, so $a_{\text{mid}}$ becomes 0, below $B$, and the decoded bounds are $[\mathtt{0x8}, \mathtt{0xFB0})$: 4008 bytes of unrelated memory near address zero. The representable range is now $[\mathtt{0x8}, \mathtt{0x1008})$, which still contains the address, so the pointer can be moved into its new bounds and used. Flipping bit 8 of $T$ gives $T = 246$ and the bounds $[\mathtt{0x1002}, \mathtt{0x11EC})$: the object shrinks to 490 bytes, which breaks the program but grants nothing. Flipping bit 0 of $B$ gives $B = 0$ and the bounds $[\mathtt{0x1000}, \mathtt{0x13EC})$, 2 bytes more below the base. In the 128-bit format a flip in $B[13{:}12]$ moves the base and the top together, because $T[13{:}12]$ is derived from $B[13{:}12]$: the 1000-byte buffer at $\mathtt{0x1001}$ with bit 12 of $B$ flipped decodes to $[\mathtt{0x1}, \mathtt{0x3E9})$, the same 1000 bytes at a different place. Parity or an error-correcting code over the capability bits, checked when a capability is loaded, is the usual answer, and the next chapter quotes the studies that counted how many faults an attacker needs.

An exercise to finish with. A CHERIoT program asks for 3000 bytes at base $\mathtt{0x5007}$. Find $e$, the rounded bounds, the padding and the representable range, then decide what happens to the tag when the pointer is moved 3200 bytes above the rounded base.

> [!SOLUTION] Show solution
>
> 1. The highest set bit of 3000 is bit 11 ($2^{11} = 2048 \le 3000 < 4096$), so $e = 11 - 8 = 3$: alignment 8 bytes, longest length $511 \cdot 8 = 4088$.
> 2. The base $\mathtt{0x5007}$ rounds down to $\mathtt{0x5000}$. The top is $\mathtt{0x5007} + 3000 = \mathtt{0x5BBF}$, which rounds up to $\mathtt{0x5BC0}$.
> 3. The length is $\mathtt{0x5BC0} - \mathtt{0x5000} = 3008$ bytes, or 376 units of 8, within 511; the padding is $3008 - 3000 = 8$ bytes, 7 below and 1 above.
> 4. The representable range is $[\mathtt{0x5000}, \mathtt{0x5000} + 2^{12}) = [\mathtt{0x5000}, \mathtt{0x6000})$.
> 5. Moving the address to $\mathtt{0x5000} + 3200 = \mathtt{0x5C80}$ puts it 192 bytes past the top but still below $\mathtt{0x6000}$, so the tag survives; a load through it traps on the bounds check. An increment of 4096 or more from the base would clear the tag.

The next chapter, [sealing and temporal safety](/cheri-sealing-and-temporal-safety#sealing), uses the object-type field that this chapter left alone and shows how a capability that has become unrepresentable or untagged relates to [revocation](/cheri-sealing-and-temporal-safety#use-after-free).

<Quiz id="q8" />

<details><summary>Full program</summary>

```python title="ccbounds.py"
"""Compressed capability bounds, two formats side by side.

Part 1: a CHERIoT-style 64-bit capability (32-bit address, 4-bit exponent E, 9-bit B and T).
Part 2: the CHERI-128 format of the CHERI ISA (64-bit address, internal-exponent bit, 14-bit mantissa).
Everything is integer arithmetic; the program also draws figures/alignment.svg from its own numbers.
"""
import random

# ---------------------------------------------------------------- part 1: the CHERIoT-style format
MW = 9                                   # mantissa width: B and T are 9-bit windows


def eff_exp(E):
    """The effective exponent: the 4-bit field 15 stands for 24, so a root can span 2^32 bytes."""
    return 24 if E == 15 else E


def decode(a, E, B, T):
    """Base and top of a capability whose address is a and whose fields are E, B, T."""
    e = eff_exp(E)
    a_top, a_mid = a >> (e + MW), (a >> e) & (2**MW - 1)
    c_b = -1 if a_mid < B else 0          # the address is in the block above the base
    if a_mid < B and T >= B:
        c_t = -1                          # address above, top in the base's block
    elif a_mid >= B and T < B:
        c_t = 1                           # address with the base, top in the block above
    else:
        c_t = 0
    base = ((a_top + c_b) << (e + MW)) | (B << e)
    top = ((a_top + c_t) << (e + MW)) | (T << e)
    return base, top


def align_down(x, step):
    return x - x % step


def align_up(x, step):
    return -align_down(-x, step)


def set_bounds(b, length):
    """CSetBounds: choose the smallest exponent, round the bounds, return (E, B, T, base, top)."""
    t = b + length
    e = max(0, length.bit_length() - MW)      # 23 - clz(length): the length must fit 9 bits at scale 2^e
    while True:
        e_eff = 24 if e > 14 else e
        base, top = align_down(b, 2**e_eff), align_up(t, 2**e_eff)
        Bw, Tw = (base >> e_eff) & (2**(MW+1) - 1), (top >> e_eff) & (2**(MW+1) - 1)
        if (Tw - Bw) & (2**(MW+1) - 1) <= 2**MW - 1 or e_eff == 24:
            break                             # the rounded length still fits in 511 units
        e += 1                                # rounding made it 512 units: one step coarser
    E = 15 if e_eff == 24 else e_eff
    return E, Bw & (2**MW - 1), Tw & (2**MW - 1), base, top


def rep_range(base, E):
    """Addresses whose decode gives the same bounds: [base, base + 2^(e+9)), everything if e = 24."""
    e = eff_exp(E)
    return (0, 2**32) if e == 24 else (base, base + 2**(e + MW))


def set_addr(cap, new_a):
    """CSetAddr: the address changes; the tag is cleared if the new address leaves the range."""
    tag, a, E, B, T = cap
    lo, hi = rep_range(decode(a, E, B, T)[0], E)
    return (tag and lo <= new_a < hi, new_a, E, B, T)


def show_cap(cap):
    tag, a, E, B, T = cap
    if not tag:
        return 'tag=0 addr=%#x (untagged: the bounds no longer mean anything)' % a
    return 'tag=1 addr=%#x bounds=[%#x, %#x)' % ((a,) + decode(a, E, B, T))


# ---------------------------------------------------------------- part 2: CHERI-128 (CHERI ISA v9)
M128 = 14                                # mantissa width of the 128-bit format


def decode128(a, IE, Tf, Bf):
    """Base and top of a CHERI-128 capability: Tf is the 12 stored T bits, Bf the 14 stored B bits."""
    if IE:                                # internal exponent: E lives in the low 3 bits of T and B
        E = ((Tf & 7) << 3) | (Bf & 7)
        T, B = Tf & ~7, Bf & ~7
        carry, lmsb = ((T >> 3) & 0x1FF) < ((B >> 3) & 0x1FF), 1
    else:
        E, T, B = 0, Tf, Bf
        carry, lmsb = T < (B & 0xFFF), 0
    T |= (((B >> 12) + carry + lmsb) & 3) << 12          # the two inferred top bits of T
    a_top, a_mid = a >> (E + M128), (a >> E) & (2**M128 - 1)
    R = ((B >> 11) - 1) & 7                               # the representable limit, 3 bits
    A3, B3, T3 = a_mid >> 11, B >> 11, T >> 11
    c_t = (-1 if A3 < R else 0) + (1 if T3 < R else 0)
    c_b = (-1 if A3 < R else 0) + (1 if B3 < R else 0)
    base = ((a_top + c_b) << (E + M128)) | (B << E)
    top = ((a_top + c_t) << (E + M128)) | (T << E)
    if E < 51 and (((top >> 63) & 3) - ((base >> 63) & 1)) > 1:
        top ^= 1 << 64                                    # the 65-bit top wraps the address space
    return base, top, E


def set_bounds128(b, length):
    """CSetBounds for CHERI-128: returns (IE, Tf, Bf, base, top, E)."""
    t = b + length
    E = (length >> 13).bit_length()           # 52 - clz(length[64:13])
    IE = 0 if E == 0 and not (length >> 12) & 1 else 1
    if not IE:
        return 0, t & 0xFFF, b & 0x3FFF, b, t, 0
    while True:
        g = E + 3                             # bounds are multiples of 2^(E+3)
        base, top = align_down(b, 2**g), align_up(t, 2**g)
        if top - base < 2**(E + 13):          # the length's top bit must sit at bit E+12
            break
        E += 1
    Bf = (((base >> g) & 0x7FF) << 3) | (E & 7)
    Tf = (((top >> g) & 0x1FF) << 3) | (E >> 3)
    return 1, Tf, Bf, base, top, E


def rep_range128(base, E, Bf, IE):
    """[rb, rb + 2^(E+14)): rb is the address at or below the base whose middle bits start with R."""
    B = Bf & ~7 if IE else Bf
    R = ((B >> 11) - 1) & 7
    s = 2**(E + M128)
    rb = align_down(base, s) | (R << (E + 11))
    if rb > base:
        rb -= s
    return rb, rb + s


# ---------------------------------------------------------------- the figure: alignment against length
def alignment_svg(path):
    """Alignment required for exact bounds, both formats, on log2 axes (a staircase each)."""
    W, H, L, Rm, Tm, Bm = 520, 300, 70, 20, 40, 64
    def x(k): return L + (k - 4) * (W - L - Rm) / 20.0           # k = log2(length), 4..24
    def y(j): return H - Bm - j * (H - Tm - Bm) / 24.0           # j = log2(alignment), 0..24
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d">' % (W, H),
           '<title>Alignment required for exact bounds against request length</title>',
           '<desc>Two staircases on log2 axes. CHERIoT (9-bit mantissa) needs alignment 2 from 512 bytes, '
           'doubling with every doubling of the length until 8 MiB, where the exponent field saturates and the '
           'alignment jumps to 16 MiB. CHERI-128 is exact below 4096 bytes and then needs 8-byte alignment, '
           'also doubling with the length.</desc>',
           '<rect width="%d" height="%d" fill="#ffffff"/>' % (W, H)]
    for j in range(0, 25, 4):
        out.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#dddddd"/>' % (L, y(j), W - Rm, y(j)))
        out.append('<text x="%g" y="%g" font-size="16" text-anchor="end" fill="#333333">2^%d</text>' % (L - 6, y(j) + 5, j))
    for k in range(4, 25, 4):
        out.append('<text x="%g" y="%g" font-size="16" text-anchor="middle" fill="#333333">2^%d</text>' % (x(k), H - Bm + 26, k))
    out.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#333333"/>' % (L, y(0), W - Rm, y(0)))
    out.append('<line x1="%g" y1="%g" x2="%g" y2="%g" stroke="#333333"/>' % (L, y(0), L, y(24)))
    for name, colour, step in (('CHERIoT', '#1f77b4', lambda k: max(0, k - 8) if k < 23 else 24),
                               ('CHERI-128', '#d62728', lambda k: 0 if k < 12 else k - 9)):
        pts = []
        for k in range(4, 24):
            pts += ['%g,%g' % (x(k), y(step(k))), '%g,%g' % (x(k + 1), y(step(k)))]
        out.append('<polyline points="%s" fill="none" stroke="%s" stroke-width="3"/>' % (' '.join(pts), colour))
    out.append('<text x="%g" y="%g" font-size="16" fill="#1f77b4">CHERIoT</text>' % (x(9.3), y(5.6)))
    out.append('<text x="%g" y="%g" font-size="16" fill="#d62728">CHERI-128</text>' % (x(17.0), y(5.2)))
    out.append('<text x="%g" y="%g" font-size="16" text-anchor="middle" fill="#333333">request length (bytes)</text>' % ((L + W - Rm) / 2, H - 6))
    out.append('<text x="22" y="%g" font-size="16" fill="#333333" text-anchor="middle" transform="rotate(-90 22 %g)">alignment (bytes)</text>' % (y(12), y(12)))
    out.append('</svg>')
    with open(path, 'w') as f:
        f.write('\n'.join(out) + '\n')


# ---------------------------------------------------------------- main
REQUESTS = [(0x1000, 200), (0x1000, 1000), (0x1003, 1000), (0x2000, 4100), (0x1001, 1022), (0x12345, 100000)]

if __name__ == '__main__':
    print('CHERIoT-style: request -> fields -> decoded bounds')
    for b, n in REQUESTS:
        E, B, T, base, top = set_bounds(b, n)
        d = decode(b, E, B, T)
        lo, hi = rep_range(base, E)
        print('  base=%#07x len=%6d: e=%2d B=%#05x T=%#05x -> [%#07x, %#07x) len=%6d pad=%4d rep=[%#07x, %#07x)%s'
              % (b, n, eff_exp(E), B, T, base, top, top - base, top - base - n, lo, hi, '' if d == (base, top) else ' MISMATCH'))
    print('root: E=15 B=0 T=0x100 at address 0 decodes to [%#x, %#x)' % decode(0, 15, 0, 0x100))

    print('pointer walk on the 1000-byte buffer at 0x1003')
    E, B, T, base, top = set_bounds(0x1003, 1000)
    p = (1, base, E, B, T)
    for step in (1010, 1023, 1024, -1):
        q = set_addr(p, base + step)
        print('  base%+5d: %s' % (step, show_cap(q)))

    print('CHERI-128: request -> fields -> decoded bounds -> representable range')
    for b, n in [(0x1001, 1000), (0x2000, 4100), (0x1E000, 0x6000), (0x12345, 100000), (0x400000, 1048577)]:
        IE, Tf, Bf, base, top, E = set_bounds128(b, n)
        d = decode128(b, IE, Tf, Bf)
        rb, rt = rep_range128(base, E, Bf, IE)
        print('  base=%#07x len=%7d: IE=%d E=%2d -> [%#07x, %#07x) len=%7d pad=%4d rep=[%#07x, %#07x) below=%#x above=%#x%s'
              % (b, n, IE, E, base, top, top - base, top - base - n, rb, rt, base - rb, rt - top,
                 '' if d[:2] == (base, top) else ' MISMATCH'))

    rng = random.Random(2026)                      # seeded: the self-check is the same on every run
    bad = 0
    for _ in range(20000):
        n = rng.randrange(1, 2**rng.randrange(1, 31))
        b = rng.randrange(0, 2**32 - n)
        E, B, T, base, top = set_bounds(b, n)
        ok = decode(b, E, B, T) == (base, top) and base <= b and b + n <= top and (top - base <= 511 * 2**eff_exp(E) or eff_exp(E) == 24)
        for a in (base, top - 1, rep_range(base, E)[1] - 1):
            ok = ok and decode(a, E, B, T) == (base, top)
        IE, Tf, Bf, base, top, E2 = set_bounds128(b, n)
        rb, rt = rep_range128(base, E2, Bf, IE)
        ok = ok and decode128(b, IE, Tf, Bf)[:2] == (base, top) and base <= b and b + n <= top
        ok = ok and all(decode128(a, IE, Tf, Bf)[:2] == (base, top) for a in (rb, base, top, rt - 1))
        ok = ok and decode128(rb - 1, IE, Tf, Bf)[:2] != (base, top) and decode128(rt, IE, Tf, Bf)[:2] != (base, top)
        bad += not ok
    print('self-check: 20000 random requests, both formats, mismatches=%d' % bad)
    alignment_svg('alignment.svg')
```

</details>

## Sources {#sources}

- J. Woodruff, A. Joannou, H. Xia, A. Fox, R. Norton, T. Bauereiss, D. Chisnall, B. Davis, K. Gudka, N. W. Filardo, A. T. Markettos, M. Roe, P. G. Neumann, R. N. M. Watson and S. W. Moore, "CHERI Concentrate: Practical Compressed Capabilities", IEEE Transactions on Computers, 2019.
- S. Amar, D. Chisnall, T. Chen, N. W. Filardo, B. Laurie, K. Liu, R. Norton, S. W. Moore, Y. Tao, R. N. M. Watson and H. Xia, "CHERIoT: Complete Memory Safety for Embedded Devices", IEEE/ACM International Symposium on Microarchitecture (MICRO), 2023.
- R. N. M. Watson et al., *CHERI Instruction-Set Architecture (Version 9)*, University of Cambridge Computer Laboratory technical report UCAM-CL-TR-987, 2023: the chapter on capability compression and the `CRRL` and `CRAM` instructions.
- *CHERIoT Architecture Specification*, version 1.0: the sections on the capability encoding, bounds, the set-bounds operation and representability checks.
