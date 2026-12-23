---
title: "CHERIoT: Capabilities for Microcontrollers, the RTOS Compartment Model and Its Cost"
slug: "cheriot-for-microcontrollers"
date: "2026-12-23"
updated: "2026-12-23"
description: "CHERIoT shrinks a CHERI capability to 64 bits plus a tag so that a 32-bit microcontroller can check every pointer in hardware. This chapter decodes the format field by field, works through the load filter that kills pointers to freed memory, explains how the CHERIoT RTOS builds compartments from sealed capabilities and a 355-instruction switcher, and compares the area and cycle costs with a 16-entry PMP."
tags: [hardware-security, cheri, cheriot, capabilities, memory-safety, compartmentalisation, risc-v, ibex, pmp, temporal-safety]
series: "Hardware Security"
series_order: 38
teaches: [hws-cheriot-capability-format, hws-cheriot-load-filter, hws-cheriot-revocation-bits, hws-cheriot-rtos-compartments, hws-cheriot-vs-pmp-cost]
mentions: [hws-cheri-temporal-safety, hws-sentries, hws-pmp-entry-budget]
prerequisites: [cheri-sealing-and-temporal-safety]
merged_from: []
---

A microcontroller has no MMU and a few hundred kibibytes of SRAM. Its isolation hardware is a [PMP with 16 entries on most cores](/pmp-in-practice-reconfiguration-and-limits#entry-budget) (the privileged specification allows 0, 16 or 64), rewritten on every task switch and silent about a stale pointer into freed memory. CHERI capabilities would fix both problems, but the 128-bit capabilities of the [earlier CHERI chapters](/cheri-capabilities#fields) were designed for 64-bit application cores.

CHERIoT (Amar et al., MICRO 2023, from Microsoft Research and the University of Cambridge) redesigns CHERI for 32-bit cores: a 64-bit capability plus one tag bit, permissions in 6 bits, bounds with a 9-bit mantissa, and a load filter that stops use after free without sweeping memory first. On top of it, CHERIoT RTOS (Amar et al., SOSP 2025) builds compartments from sealed capabilities and a switcher of about 355 instructions.

**Prerequisites:** the three CHERI chapters, for [bounds, permissions, tags and monotonicity](/cheri-capabilities), [compressed bounds](/cheri-compressed-bounds) and [sealing, sentries and revocation by sweeping](/cheri-sealing-and-temporal-safety). Field widths and encodings below follow version 1.0 of the CHERIoT architecture specification; earlier drafts differed in details.

## A capability in 64 bits {#format}

A CHERIoT capability is a 64-bit value that the hardware interprets as six fields, plus a tag bit stored outside the 64 bits. The lower 32 bits hold the address, the integer that ordinary RISC-V instructions see. The upper 32 bits hold the metadata: one reserved bit R, a 6-bit compressed permission field p, a 3-bit object type for sealing, a 4-bit exponent E and the two 9-bit bounds fields T (top) and B (base).

![The 64-bit CHERIoT capability. The upper word, bits 63 to 32, is split into R (1 bit), p (6 bits, permissions), otype (3 bits), E (4 bits, exponent), T (9 bits, top) and B (9 bits, base). The lower word, bits 31 to 0, is the address. A separate box labelled tag, 1 bit, sits beside the two words with the note: kept with the register or the memory slot, never inside the 64 bits.](figures/cap-format.svg)

*Figure 1. The CHERIoT capability format of specification version 1.0: a metadata word above the address word, and a tag bit kept outside both.*

Each of the 16 integer registers of RV32E becomes a 65-bit register. In memory, one tag bit accompanies every 8-byte aligned slot. Only a capability store of a tagged value sets the bit; a store of ordinary data, for example a 32-bit store-word, clears the tag of the slot it lands in, as in [CHERI I](/cheri-capabilities#tag). An integer instruction produces an untagged value, so arithmetic cannot manufacture a pointer, and overwriting half of a pointer with data leaves an untagged value that traps on use.

Every load, store and instruction fetch goes through the [same check](/cheri-capabilities#fields): the capability must be tagged and unsealed, must carry the permission the access needs, and its bounds must cover every byte of the access. The program counter is itself a capability, the [PCC](/cheri-capabilities#pure-vs-hybrid), so code runs only inside its own bounds; the trap vector and saved exception PC are capability registers too, writable only by code whose PCC carries the SR permission, which after boot is the switcher alone.

<Quiz id="q1" />

## Twelve permissions in six bits {#permissions}

The specification defines 12 architectural permissions. Four concern data and code: LD (load), SD (store), EX (execute) and SR (access system registers, meaningful only on the PCC). Five govern capabilities as values: MC (load or store capabilities, as opposed to bare data), GL (global), SL (may store local capabilities), LM (load mutable) and LG (load global). Three concern sealing: SE (seal), US (unseal) and U0, a software-defined bit.

Many of the 4096 combinations are useless (SR without EX, or SL without SD), so the hardware stores the set in a 6-bit field with six formats. Bits 4 and 3 (and sometimes bit 2) identify the format, which grants some permissions implicitly; the remaining bits say which optional permissions are present, and bit 5 is GL in every format.

| Format | Bits 5 to 0 | Implicit |
|---|---|---|
| cap-read-write | GL 1 1 SL LM LG | LD, MC, SD |
| cap-read-only | GL 1 0 1 LM LG | LD, MC |
| cap-write-only | GL 1 0 0 0 0 | SD, MC |
| data-only | GL 1 0 0 LD SD | none |
| executable | GL 0 1 SR LM LG | EX, LD, MC |
| sealing | GL 0 0 U0 SE US | none |

No single format holds every permission, so reset provides three roots spanning the whole address space: a memory root (cap-read-write with every optional bit), an executable root (with SR, LM, LG and GL), which is the initial PCC, and a sealing root.

**A worked derivation.** A caller holds a buffer pointer in the cap-read-write format with every optional bit set, so $p = 111111_2$, and wants to hand the callee a pointer that can read the buffer, cannot write it and cannot keep anything reachable from it. It executes [`CAndPerm`](/cheri-capabilities#permissions) with a mask that clears SD, SL, LM, LG and GL. The permissions that survive are LD and MC. The format that fits is cap-read-only: bits GL 1 0 1 LM LG become 0 1 0 1 0 0, so $p = 010100_2$, which is 0x14. A store through the result traps, and, for the reasons in the next paragraph, every capability loaded through it arrives read-only and local.

### Global, local and the two deep permissions {#deep}

A capability without GL is [local](/cheri-capabilities#permissions). It may be stored only through a capability that has SL; a store through any other capability writes it with the tag cleared. In CHERIoT RTOS, SL is granted only on thread stacks, register save areas and trusted stacks, and ordinary code reaches only its stack. The RTOS hands every thread its stack capability with GL cleared, so each pointer derived from it is local as well. A pointer to a stack object therefore cannot be parked in a global or on the heap, which is the whole of CHERIoT's temporal safety for stacks.

GL and SL are a shallow rule: they say where this capability may be stored, nothing about what it reaches. Two deep permissions fix that. If LM is clear, every tagged, unsealed capability loaded through this one has SD and LM cleared, so read-only-ness spreads through the whole structure reachable from the pointer, a transitive `const`. If LG is clear, every tagged capability loaded through this one has GL cleared, and an unsealed one loses LG as well (a sealed one keeps its LG until it is unsealed), so everything reachable through the argument becomes local and cannot be kept past the call. The worked derivation cleared both, so one `CAndPerm` produced a pointer through which the callee can read the buffer during the call and keep nothing from it.

<Quiz id="q2" />

## Bounds with a 9-bit mantissa {#bounds}

A 32-bit base and a 32-bit top would need 64 bits on their own, so CHERIoT stores the bounds the way [CHERI Concentrate](/cheri-compressed-bounds#floating-bounds) does: a shared exponent $e$ and two 9-bit windows $B$ and $T$ cut out of the base and the top at bit position $e$, with $E = 15$ standing for $e = 24$ so that one capability can span the whole 32-bit space. [CHERI II](/cheri-compressed-bounds#decoding) derived the decoding rule for this format; the worked example needs it, so here it is. Writing $a_{top} = a[31{:}e{+}9]$ for the high bits of the address and $a_{mid} = a[e{+}8{:}e]$ for its 9-bit window,

$$
\begin{aligned}
\text{base} &= (a_{top} + c_b)\,\|\,B\,\|\,0^{e},\\
\text{top} &= (a_{top} + c_t)\,\|\,T\,\|\,0^{e},
\end{aligned}
$$

where $\|$ is bit concatenation, $0^{e}$ is $e$ zero bits, and the corrections repair the borrowed high bits when the address, base and top do not all lie in the same $2^{e+9}$-byte block: $c_b = -1$ when $a_{mid} < B$, $c_t = -1$ when $a_{mid} < B$ and $T \ge B$, and $c_t = +1$ when $a_{mid} \ge B$ and $T < B$; otherwise they are 0.

Bounds are therefore multiples of $2^e$, and the longest range at exponent $e$ is $511 \cdot 2^e$ bytes ([CHERI II](/cheri-compressed-bounds#floating-bounds) tabulates the alignment and reach for several $e$). `CSetBounds` runs the [four-step algorithm](/cheri-compressed-bounds#set-bounds) of that chapter: pick $e = 23 - \mathrm{clz}(l)$, clamped at 0, for the requested length $l$; round the base down and the top up to multiples of $2^e$; and if the rounding pushed the encoded length $T - B$ past 511 units, raise $e$ by one and repeat.

**A worked encoding.** Request base 0x8101 and length 1000, so the requested top is 0x84E9.

1. $1000$ needs 10 bits, so $\mathrm{clz}(1000) = 22$ and $e = 1$: 2-byte alignment, maximum length 1022.
2. The base is odd and rounds down to 0x8100; the top is odd and rounds up to 0x84EA.
3. $B$ is bits 9 to 1 of the base, $B = 0\text{x}080$. $T$ is bits 9 to 1 of the top, $T = 0\text{x}075$ (0x84EA shifted right by one is 0x4275, whose low 9 bits are 0x075).
4. The encoded length is $(T - B) \bmod 512 = 501 \le 511$, so $e$ stays 1.
5. Decode with $a = 0\text{x}8101$: $a_{top} = a \gg 10 = 0\text{x}20$ and $a_{mid} = 0\text{x}080 = B$, so $c_b = 0$. Since $T < B$, the top has wrapped into the next 1024-byte block and $c_t = +1$. The base is $(0\text{x}20 \ll 10) \,|\, (B \ll 1) = 0\text{x}8100$ and the top is $(0\text{x}21 \ll 10) \,|\, (T \ll 1) = 0\text{x}84EA$.

The capability covers 1002 bytes, one more than asked at each end. Its address may move within the [representable range](/cheri-compressed-bounds#representable-range) $[\text{base}, \text{base} + 2^{e+9}) = [0\text{x}8100, 0\text{x}8500)$ and still decode to the same bounds; `CSetAddr`, `CIncAddr`, `AUIPCC` and `AUICGP` clear the tag if the new address leaves that range. One byte past the end is always representable and nothing below the base is; CHERI II works out why, contrasts this one-sided range with the two-sided one of [CHERI-128](/cheri-compressed-bounds#cheri-128), and quotes the MICRO paper's finding that embedded code did not need more.

![A number line divided into 1024-byte blocks at 0x8000, 0x8400 and 0x8800. The requested range 0x8101 to 0x84E9 is drawn as a bar, with the rounded bounds 0x8100 and 0x84EA marked. The base lies in the first block and the top in the second, so the top's high bits need the correction plus one. The representable range 0x8100 to 0x8500 is drawn as a lighter bar spanning both blocks.](figures/bounds-decode.svg)

*Figure 2. The worked encoding. B and T are 9-bit windows at bit 1; the top has wrapped into the next 1024-byte block, which the correction $c_t = +1$ repairs.*

The program below encodes the request, packs the fields into a 64-bit word, decodes it back and applies the permission derivation of the previous section; it models the encoding only.

```python id="capdecode-core"
def set_bounds(base, length):
    """CSetBounds: choose E, B, T for [base, base + length); returns (E, B, T, exact)."""
    top = base + length
    e = max(0, 23 - clz32(length))
    e = e if e <= 14 else 24
    while True:
        B, T = (base >> e) & 0x3FF, (top >> e) & 0x3FF  # one bit wider than stored
        lost_base = base & ((1 << e) - 1) != 0
        lost_top = top & ((1 << e) - 1) != 0
        if lost_top:
            T = (T + 1) & 0x3FF                              # round the top up
        exact = not lost_base and not lost_top
        if ((T - B) & 0x3FF) > 511 and e != 24:              # rounding overflowed 511 units
            e = e + 1 if e + 1 <= 14 else 24
            continue
        return (15 if e == 24 else e), B & 0x1FF, T & 0x1FF, exact


def decode_bounds(a, E, B, T):
    """Insert B and T into the address at bit e, correcting the high bits; returns (base, top)."""
    e = 24 if E == 15 else E
    atop, amid = a >> (e + 9), (a >> e) & 0x1FF
    cb = -1 if amid < B else 0
    ct = -1 if (amid < B and T >= B) else (1 if (amid >= B and T < B) else 0)
    base = ((atop + cb) << (e + 9)) | (B << e)
    top = ((atop + ct) << (e + 9)) | (T << e)
    return base, top
```

<details><summary>Full program</summary>

```python id="capdecode-full"
"""A CHERIoT 64-bit capability, encoded and decoded.

Field widths follow the CHERIoT Architecture specification, version 1.0: metadata word R(1) p(6) otype(3)
E(4) T(9) B(9) above a 32-bit address; the tag bit lives outside the 64 bits. This is a model of the
encoding, not of any core.
"""
PERMS = ['GL', 'LG', 'SD', 'LM', 'SL', 'LD', 'MC', 'SR', 'EX', 'US', 'SE', 'U0']   # architectural bit 0..11

# compressed formats: (name, test on bits 4..0, implicit permissions, names of bits 2, 1, 0)
FORMATS = [
    ('cap-read-write', lambda f: f >> 3 == 0b11,            {'LD', 'MC', 'SD'}, ('SL', 'LM', 'LG')),
    ('cap-read-only',  lambda f: f >> 2 == 0b101,           {'LD', 'MC'},       (None, 'LM', 'LG')),
    ('cap-write-only', lambda f: f == 0b10000,              {'SD', 'MC'},       (None, None, None)),
    ('data-only',      lambda f: f >> 2 == 0b100,           set(),              (None, 'LD', 'SD')),
    ('executable',     lambda f: f >> 3 == 0b01,            {'EX', 'LD', 'MC'}, ('SR', 'LM', 'LG')),
    ('sealing',        lambda f: f >> 3 == 0b00,            set(),              ('U0', 'SE', 'US')),
]


def decode_perms(p):
    """The 6-bit field -> (format name, set of architectural permissions)."""
    for name, test, implicit, optional in FORMATS:
        if test(p & 0x1F):
            perms = set(implicit)
            if p & 0x20:
                perms.add('GL')
            for bit, perm in zip((4, 2, 1), optional):
                if perm and p & bit:
                    perms.add(perm)
            return name, perms
    raise ValueError(p)


def encode_perms(perms):
    """CAndPerm: the best-fitting format for a set of permissions -> (6-bit field, format name)."""
    best = None
    for name, test, implicit, optional in FORMATS:
        if not implicit <= perms:
            continue
        kept = implicit | ({'GL'} & perms) | {q for q in optional if q in perms}
        if best is None or len(kept) > len(best[2]):
            best = (name, optional, kept)
    name, optional, kept = best
    fixed = {'cap-read-write': 0b11000, 'cap-read-only': 0b10100, 'cap-write-only': 0b10000,
             'data-only': 0b10000, 'executable': 0b01000, 'sealing': 0b00000}[name]
    field = fixed | (0x20 if 'GL' in kept else 0)
    for bit, perm in zip((4, 2, 1), optional):
        if perm in kept:
            field |= bit
    return field, name


def clz32(x):
    return 32 - x.bit_length()


def set_bounds(base, length):
    """CSetBounds: choose E, B, T for [base, base + length); returns (E, B, T, exact)."""
    top = base + length
    e = max(0, 23 - clz32(length))
    e = e if e <= 14 else 24
    while True:
        B, T = (base >> e) & 0x3FF, (top >> e) & 0x3FF  # one bit wider than stored
        lost_base = base & ((1 << e) - 1) != 0
        lost_top = top & ((1 << e) - 1) != 0
        if lost_top:
            T = (T + 1) & 0x3FF                              # round the top up
        exact = not lost_base and not lost_top
        if ((T - B) & 0x3FF) > 511 and e != 24:              # rounding overflowed 511 units
            e = e + 1 if e + 1 <= 14 else 24
            continue
        return (15 if e == 24 else e), B & 0x1FF, T & 0x1FF, exact


def decode_bounds(a, E, B, T):
    """Insert B and T into the address at bit e, correcting the high bits; returns (base, top)."""
    e = 24 if E == 15 else E
    atop, amid = a >> (e + 9), (a >> e) & 0x1FF
    cb = -1 if amid < B else 0
    ct = -1 if (amid < B and T >= B) else (1 if (amid >= B and T < B) else 0)
    base = ((atop + cb) << (e + 9)) | (B << e)
    top = ((atop + ct) << (e + 9)) | (T << e)
    return base, top


def pack(p, otype, E, T, B, a):
    meta = (p << 25) | (otype << 22) | (E << 18) | (T << 9) | B
    return (meta << 32) | a


def unpack(word):
    meta, a = word >> 32, word & 0xFFFFFFFF
    return {'R': meta >> 31, 'p': (meta >> 25) & 0x3F, 'otype': (meta >> 22) & 7, 'E': (meta >> 18) & 0xF,
            'T': (meta >> 9) & 0x1FF, 'B': meta & 0x1FF, 'a': a}


def show(word):
    f = unpack(word)
    name, perms = decode_perms(f['p'])
    base, top = decode_bounds(f['a'], f['E'], f['B'], f['T'])
    e = 24 if f['E'] == 15 else f['E']
    print(f"fields: R={f['R']} p=0x{f['p']:02x} otype={f['otype']} E={f['E']}"
          f" T=0x{f['T']:03x} B=0x{f['B']:03x} a=0x{f['a']:x}")
    print(f"  {name}: {' '.join(q for q in PERMS if q in perms)}")
    print(f"  bounds [0x{base:x}, 0x{top:x}) length {top - base};"
          f" representable [0x{base:x}, 0x{base + (1 << (e + 9)):x})")


if __name__ == '__main__':
    base, length = 0x8101, 1000
    E, B, T, exact = set_bounds(base, length)
    print(f"request [0x{base:x}, 0x{base + length:x}) length {length}:"
          f" clz={clz32(length)} e={E} B=0x{B:03x} T=0x{T:03x} exact={exact}")
    cap = pack(0x3F, 0, E, T, B, base)
    show(cap)
    p2, name = encode_perms(decode_perms(0x3F)[1] - {'SD', 'SL', 'LM', 'LG', 'GL'})
    print(f"CAndPerm clearing SD SL LM LG GL: p=0x{p2:02x} ({name})")
    show(pack(p2, 0, E, T, B, base))
    print("more requests:")
    for b, l in [(0x1000, 600), (0x8100, 511), (0x8100, 512), (0x9000, 64), (0, 1 << 32)]:
        E, B, T, exact = set_bounds(b, l)
        lo, hi = decode_bounds(b, E, B, T)
        print(f"  base 0x{b:x} len {l:>10}: E={E:>2} B=0x{B:03x} T=0x{T:03x}"
              f" exact={str(exact):5} -> [0x{lo:x}, 0x{hi:x}) len {hi - lo}")
```

</details>

```text output-of="capdecode"
request [0x8101, 0x84e9) length 1000: clz=22 e=1 B=0x080 T=0x075 exact=False
fields: R=0 p=0x3f otype=0 E=1 T=0x075 B=0x080 a=0x8101
  cap-read-write: GL LG SD LM SL LD MC
  bounds [0x8100, 0x84ea) length 1002; representable [0x8100, 0x8500)
CAndPerm clearing SD SL LM LG GL: p=0x14 (cap-read-only)
fields: R=0 p=0x14 otype=0 E=1 T=0x075 B=0x080 a=0x8101
  cap-read-only: LD MC
  bounds [0x8100, 0x84ea) length 1002; representable [0x8100, 0x8500)
more requests:
  base 0x1000 len        600: E= 1 B=0x000 T=0x12c exact=True  -> [0x1000, 0x1258) len 600
  base 0x8100 len        511: E= 0 B=0x100 T=0x0ff exact=True  -> [0x8100, 0x82ff) len 511
  base 0x8100 len        512: E= 1 B=0x080 T=0x180 exact=True  -> [0x8100, 0x8300) len 512
  base 0x9000 len         64: E= 0 B=0x000 T=0x040 exact=True  -> [0x9000, 0x9040) len 64
  base 0x0 len 4294967296: E=15 B=0x000 T=0x100 exact=True  -> [0x0, 0x100000000) len 4294967296
```

A length of 511 is the largest that keeps byte precision; 512 forces $e = 1$ even for an aligned request. The last line is the memory root, $E = 15$, $B = 0$ and $T = 0\text{x}100$, which decodes to the whole address space, so the decoded top is a 33-bit value.

<Quiz id="q3" />

## Sealing, sentries and the interrupt bit {#sealing}

The 3-bit otype field makes a capability sealed: it can be passed around and compared but cannot be dereferenced or modified until a capability with US whose bounds contain the otype unseals it. [Sealing](/cheri-sealing-and-temporal-safety#sealing) and [sentries](/cheri-sealing-and-temporal-safety#sentries) work as in CHERI; CHERIoT adds a tiny type space with meanings baked in. Executable capabilities use otypes 1 to 7 and non-executable ones 9 to 15 (stored as 1 to 7, with bit 3 implied by the format); 0 means unsealed and 8 is unused. Types 6 and 7 are software-chosen seals on code, and 9 to 15 on data. Because seven data types are too few, the RTOS allocator reserves one hardware type and hands out software-sealed objects whose header names the unsealing key.

Types 1 to 5 are sentries, sealed entry capabilities that `CJALR` unseals as it jumps, and each sets the interrupt state of the code it enters: type 1 inherits the current `mstatus.MIE`, type 2 disables interrupts and type 3 enables them on a forward jump, and types 4 and 5 disable or enable interrupts on a return. A call through the link register `cra` seals the return address as a backward sentry recording the caller's interrupt state, and a return must use a backward sentry. The two kinds are separate because, if a caller could pass an interrupt-disabling callee as its own return target, the callee would return into itself forever with interrupts off.

## The load filter and the revocation bits {#load-filter}

Spatial checks do nothing against a pointer whose object has been freed and reallocated. The [CHERI revocation chapter](/cheri-sealing-and-temporal-safety#revocation) killed such pointers by sweeping all of memory for capabilities into quarantined memory before reusing it. CHERIoT keeps the idea but moves the test into the load path, so a stale pointer dies the moment it is loaded, before any sweep; it is the microcontroller form of the per-page load barrier that [Cornucopia Reloaded](/cheri-sealing-and-temporal-safety#cornucopia) added on application cores.

The hardware keeps one revocation bit for every 8-byte granule of heap, in a bitmap that the allocator reaches through memory-mapped addresses. After `CLC` (capability load) fetches a tagged capability, the pipeline reads the revocation bit of the granule that holds the capability's base, and clears the tag if the bit is set. The base is tested rather than the address because the address may legally sit one byte past the end of the object, in the next granule, whereas the base stays inside; monotonicity guarantees that every usable derivative of an allocator-issued pointer has its base inside the allocation. Code, globals and MMIO need no bits, since nothing there is ever revoked.

![A 5-stage pipeline drawn as five boxes, IF, ID, EX, MEM and WB. A capability load issues its memory read in EX and receives the 65-bit word in MEM, where the base is computed and a second read goes to the revocation bitmap; the bit comes back in WB, which clears the tag before the register write. Below the pipeline, a heap of eight granules shows an object in granules 0 to 2 with its three revocation bits set after free, and a stale capability in a global whose tag is drawn crossed out as it is loaded.](figures/load-filter.svg)

*Figure 3. The load filter in a classic 5-stage pipeline. The base is known in MEM and the revocation bit arrives in WB, so no stall is needed when the bitmap has its own read port.*

The MICRO paper places the bitmap read in the MEM and WB stages, where a 5-stage pipeline already holds the loaded word and can compute the base off the critical path. Its CoreMark runs show the cost. On the five-stage Flute core the overhead was 5.73% with capabilities and still 5.73% with the load filter. On Ibex, capabilities alone cost 13.18%, which the paper puts down to its 32-bit memory bus needing two accesses per pointer, and the load filter raised it to 21.28%, because the shorter pipeline cannot hide the extra load-to-use latency.

The model below keeps a 256-byte heap in 8-byte granules, a revocation bit per granule, and a dictionary of memory slots holding capabilities. Its `clc` is the load filter, `free` paints the bits and quarantines the object, and `sweep` is a revocation pass.

```python id="loadfilter-core"
def clc(slot):
    """Capability load: the load filter clears the tag if the granule of the BASE is revoked."""
    c = mem[slot]
    if c.tag and revbits[granule(c.base)]:
        c = replace(c, tag=False)
    return c


def csc(slot, c):
    mem[slot] = c
```

```python id="loadfilter-free"
def free(c):
    """Paint the revocation bits of the object, then quarantine it with the current epoch."""
    for g in range(granule(c.base), granule(c.top)):
        revbits[g] = 1
    quarantine.append((epoch, c))


def sweep():
    """A revocation pass: load and store back every capability word; the load filter does the work."""
    global epoch
    epoch += 1                                    # a sweep has started
    for slot in list(mem):
        csc(slot, clc(slot))
    epoch += 1                                    # the sweep is complete
```

<details><summary>Full program</summary>

```python id="loadfilter-full"
"""A toy CHERIoT heap: revocation bits, the load filter and quarantine by epoch.

A model of the mechanism (specification version 1.0, section on temporal safety; Amar et al., MICRO 2023),
not of any core: capabilities are Python objects, memory is a dictionary of capability-sized slots, and the
heap is 256 bytes in 8-byte granules. Nothing here is random.
"""
from dataclasses import dataclass, replace

GRANULE, HEAP_BASE, HEAP_SIZE = 8, 0x8000, 256
revbits = [0] * (HEAP_SIZE // GRANULE)        # one revocation bit per granule
mem = {}                                      # slot name -> capability stored there
quarantine = []                               # (epoch when freed, capability)
freelist = []                                 # chunks released from quarantine
epoch, bump = 0, HEAP_BASE


@dataclass(frozen=True)
class Cap:
    tag: bool
    base: int
    top: int
    addr: int

    def __str__(self):
        return f"{'T' if self.tag else '-'} [0x{self.base:x},0x{self.top:x}) @0x{self.addr:x}"


def granule(a):
    return (a - HEAP_BASE) // GRANULE


def clc(slot):
    """Capability load: the load filter clears the tag if the granule of the BASE is revoked."""
    c = mem[slot]
    if c.tag and revbits[granule(c.base)]:
        c = replace(c, tag=False)
    return c


def csc(slot, c):
    mem[slot] = c


def malloc(size):
    """Reuse a released chunk that fits, else take fresh memory; the result is bounded to the object."""
    global bump
    size = -(-size // GRANULE) * GRANULE          # round up to whole granules
    for c in freelist:
        if c.top - c.base >= size:
            freelist.remove(c)
            return Cap(True, c.base, c.base + size, c.base)
    c = Cap(True, bump, bump + size, bump)
    bump += size
    return c


def free(c):
    """Paint the revocation bits of the object, then quarantine it with the current epoch."""
    for g in range(granule(c.base), granule(c.top)):
        revbits[g] = 1
    quarantine.append((epoch, c))


def sweep():
    """A revocation pass: load and store back every capability word; the load filter does the work."""
    global epoch
    epoch += 1                                    # a sweep has started
    for slot in list(mem):
        csc(slot, clc(slot))
    epoch += 1                                    # the sweep is complete


def release():
    """Chunks whose quarantine age is 3 or more have been swept: clear their bits and reuse them."""
    global quarantine
    out = [c for (e, c) in quarantine if epoch - e >= 3]
    for c in out:
        for g in range(granule(c.base), granule(c.top)):
            revbits[g] = 0
    quarantine = [(e, c) for (e, c) in quarantine if epoch - e < 3]
    freelist.extend(out)
    return out


def bits():
    return ''.join(str(b) for b in revbits[:8])


if __name__ == '__main__':
    p = malloc(24)
    q = replace(p, addr=p.addr + 8)               # a derived pointer into the middle of the object
    csc('global', p)
    csc('stack', q)
    print(f"malloc(24) -> {p}; stored in 'global' and, moved by 8, in 'stack'")
    print(f"load 'stack' before free: {clc('stack')}  bits[0:8]={bits()}")
    free(p)
    print(f"free(p) at epoch {epoch}: bits[0:8]={bits()}, quarantine holds {len(quarantine)} chunk")
    print(f"load 'global' after free: {clc('global')}")
    print(f"load 'stack'  after free: {clc('stack')}"
          f"  (base 0x{q.base:x} is revoked, the address is not checked)")
    r = malloc(16)
    print(f"malloc(16) during quarantine -> {r} (fresh memory, no reuse)")
    for n in range(2):
        sweep()
        print(f"sweep {n + 1} done: epoch={epoch}, 'global' holds {mem['global']},"
              f" released={len(release())}")
    print(f"bits[0:8]={bits()}; next malloc(24) -> {malloc(24)}")
    heap = 228 * 1024
    nbits, nbytes = heap // GRANULE, heap // GRANULE // 8
    print(f"bitmap for a {heap // 1024} KiB heap: {nbits} bits = {nbytes} bytes"
          f" = 1/{GRANULE * 8} = {100 / (GRANULE * 8):.4f}% of the heap")
```

</details>

```text output-of="loadfilter"
malloc(24) -> T [0x8000,0x8018) @0x8000; stored in 'global' and, moved by 8, in 'stack'
load 'stack' before free: T [0x8000,0x8018) @0x8008  bits[0:8]=00000000
free(p) at epoch 0: bits[0:8]=11100000, quarantine holds 1 chunk
load 'global' after free: - [0x8000,0x8018) @0x8000
load 'stack'  after free: - [0x8000,0x8018) @0x8008  (base 0x8000 is revoked, the address is not checked)
malloc(16) during quarantine -> T [0x8018,0x8028) @0x8018 (fresh memory, no reuse)
sweep 1 done: epoch=2, 'global' holds - [0x8000,0x8018) @0x8000, released=0
sweep 2 done: epoch=4, 'global' holds - [0x8000,0x8018) @0x8000, released=1
bits[0:8]=00000000; next malloc(24) -> T [0x8000,0x8018) @0x8000
bitmap for a 228 KiB heap: 29184 bits = 3648 bytes = 1/64 = 1.5625% of the heap
```

The run shows the invariant the MICRO paper states: no capability to freed memory can be loaded into a register. The 24-byte object occupies three granules, `free` sets their three bits, and both copies of the pointer, at the object's start and 8 bytes into it, come back untagged before any sweep: use after free is impossible from the moment `free()` returns.

<Quiz id="q4" />

### Quarantine, epochs and the sweep {#revocation}

The filter stops stale pointers from being used, but tagged copies still sit in memory, and clearing the chunk's bits to hand it out again would revive them. So the allocator quarantines the chunk until a sweep has visited every capability slot. A sweep is the loop in `sweep`: load each capability word and store it back, and the load filter strips the tags. It may run in software, with interrupts disabled in small batches, or in a background revoker, a two-stage state machine that uses the load-store unit whenever the main pipeline leaves it idle; the MICRO paper exposes it as an MMIO device with four registers, start and end for the range, a read-only epoch and a write-only kick that begins a pass. A store from the pipeline to a word the revoker has in flight must make the revoker reload that word.

The epoch counter goes up once when a sweep starts and once when it ends, so an even value means idle and an odd value means a pass is in progress. A chunk freed at epoch $e$ is safe to reuse once the current epoch is at least $e + 3$: if it was freed during a pass that had already visited its slots, that pass must end ($e + 1$) and a whole further pass must start ($e + 2$) and finish ($e + 3$). The allocator applies this one test to every chunk and does not record whether a pass was running at the moment of the free, so a chunk freed while the revoker is idle also waits for the second pass. The run shows this: the chunk was freed at epoch 0 while the revoker was idle, the first sweep already left both copies untagged, but at epoch 2 the age is only 2 and nothing is released; after the second the epoch is 4, the chunk returns to the free list with its bits cleared, and the next `malloc(24)` reuses it.

The price of the bitmap is one bit per 64 bits of heap. For the 228 KiB heap of the SOSP paper's allocator benchmark that is $228 \cdot 1024 / 8 = 29{,}184$ bits, or 3648 bytes, which is $1/64 = 1.5625\%$ of the heap, the figure the MICRO paper gives. Stacks need no bits: stack pointers are local and the switcher zeroes stack memory on every compartment call and return.

<Quiz id="q5" />

## CHERIoT RTOS: compartments, threads and the switcher {#rtos}

Capabilities isolate objects; an operating system must turn that into isolation between pieces of software. CHERIoT RTOS (Amar et al., SOSP 2025) does it with two reachability roots per compartment and a small privileged core. Its threat model trusts the hardware, assumed correct and free of side channels, and that core alone: any other compartment may be malicious or backdoored, and physical attacks are out of scope.

A **compartment** is defined by two capabilities: a PCC that reaches its code, read-only data and import table, and a CGP, the capability global pointer, that reaches its writable globals. Everything it can touch is reachable from these two or from its arguments. A **thread** owns a stack, a register set and a trusted stack, a record of cross-compartment calls and saved registers that only the switcher can reach. Threads own no code and compartments own no registers, so execution is always a thread inside a compartment. A **shared library** is half a compartment: code and read-only data with no writable globals, called directly with the caller's CGP, without the switcher.

The [trusted computing base](/threat-models-and-the-tcb#tcb) has four parts, each trusted for a different property.

| Component | Reaches | Trusted for |
|---|---|---|
| Loader | the root capabilities at boot; builds every initial capability, then erases itself | everything, but only during boot |
| Switcher | trusted stacks and register save areas; the only code with SR after boot; about 355 instructions | isolation between compartments and threads |
| Allocator | the heap and the revocation bitmap | spatial and temporal safety of the heap |
| Scheduler | its own compartment plus sealed capabilities to the threads' save areas | availability only |

The scheduler decides which thread runs next, but the capabilities it holds to the threads are sealed, so a bug in it cannot read a thread's registers or stack.

### Import and export tables {#tables}

Each compartment has an **export table**: a header with a copy of its PCC and CGP and the offset of its error handler (or $-1$), then one 32-bit entry per exported function: a 16-bit offset of the entry point from the start of the compartment's code, an 8-bit minimum stack size the function needs, and 8 flag bits of which bits 0 to 2 give the number of argument registers used, bit 3 says the function runs with interrupts enabled and bit 4 with interrupts disabled. Exported functions must therefore sit in the first 64 KiB of a compartment's code.

Each compartment also has an **import table**, the only place that may hold capabilities pointing outside the compartment when the system starts; the loader fills it before anything else runs, and afterwards it is reachable only through the read-only PCC. An entry is one of three things: a sealed capability to another compartment's export table, with its address pointing at the chosen entry; a sentry to a shared-library function; or a capability to an MMIO region, which may be as small as one byte, so a compartment can poll a UART's status register without reading its data register. The first entry is the sentry for the switcher itself. Because every cross-compartment reference sits in these tables, the linker can report the whole compartment graph without analysing code, and the SOSP paper has a policy step refuse a firmware image in which more than one compartment calls the network stack.

### What a compartment call does {#call}

![Compartment A on the left and compartment B on the right, the switcher in the middle. A loads a sealed capability to B's export entry and the switcher sentry from its import table, puts the sealed capability in C6 and jumps. The switcher, with interrupts disabled, unseals the entry, reads B's PCC and CGP, pushes A's callee-saved registers and return capability on the trusted stack, zeroes the unused registers, shrinks the stack capability so A's frames are out of reach, zeroes the part of the stack it hands over, and jumps to B's entry with B's interrupt state. The return path reverses it and zeroes the stack B used.](figures/compartment-call.svg)

*Figure 4. A cross-compartment call through the switcher.*

The caller loads two things from its import table: the sealed capability for the target entry, which goes into register C6, and the switcher sentry, which it jumps to. The switcher then performs in software the steps of the generic [compartment call](/cheri-sealing-and-temporal-safety#compartment-call) of CHERI III. Arguments travel in C10 to C15 as in the RV32E ABI, and stack-passed arguments through C5, because the callee cannot see the caller's stack. The switcher runs with interrupts disabled. It unseals the entry, reads the target's PCC, CGP, entry offset, argument count and interrupt flag, saves the caller's callee-saved registers and return capability on the trusted stack, zeroes every register that is not an argument, CGP or stack pointer, shrinks the stack capability so the caller's frames are out of the callee's reach, zeroes the stack memory it hands over, and jumps to the entry point with the interrupt state the export entry demands. The return reverses the steps and zeroes the stack the callee used.

Zeroing is the expensive step, and two CSRs cut it down. The stack high water mark `mshwm` (0xBC1) and its base `mshwmb` (0xBC2) are 16-byte aligned registers that only code with SR may touch; on every store whose address lies in $[\text{mshwmb}, \text{mshwm})$ the hardware lowers `mshwm` to that address, so it records the lowest stack address written since it was reset. The RTOS keeps the stack between the two registers zero, so a call zeroes only what was used. On an Arty A7-100T FPGA at 33 MHz with 256 KiB of SRAM, with code compiled for size, the SOSP paper measures an empty compartment call at 209 cycles on average, a call that uses 256 B of stack at 452 cycles, and the worst case, 1 KiB zeroed on both sides, at 1284 cycles for the round trip.

The whole base system is 25.9 KB of code, 18.4 KB without the loader, and 3.7 KB of data; moving a function into its own compartment costs about 83 B of tables and metadata. The paper's end-to-end example, a JavaScript application talking MQTT over TLS, has 13 compartments and needs 243 KB of memory, with the CPU 46.5% busy on average, mostly waiting for the network.

Every compartment a thread calls uses that thread's stack, so a malicious caller can pass, as an argument, a pointer into the part of the stack the callee is about to use; a callee that writes through it corrupts its own frames. Callees therefore validate pointer arguments with the RTOS's check-pointer call, which rejects pointers into the callee's own stack along with arguments that lack the needed permissions or length.

<Quiz id="q6" />

### Faults, micro-reboots and heap quotas {#faults}

A capability fault inside a compartment traps into the switcher, which can run the compartment's error handler, named in its export table. The handler may repair the register state and resume, or unwind the trusted stack and return an error to the caller; a compartment with no handler is unwound, which the SOSP paper measures at 109 cycles. Because a compartment's state is reachable only through its CGP and the heap, it can be micro-rebooted alone: new calls are blocked, threads inside it unwound, its heap allocations freed and its globals reset from read-only initial values. The paper crashes the TCP/IP compartment of its example and measures the micro-reboot at 0.27 s.

The heap is shared by all compartments and defended by the allocator rather than by partitioning. Allocation capabilities are static sealed objects that carry a quota, so a compartment can allocate only through one it has been given, and the auditing step can check the total of all quotas. A claim pins an object the claimant did not allocate so that its owner cannot free it; the memory is released only when every claim is gone.

> [!DEEPER] Going deeper
> **What the ISA leaves to the programmer.** The specification lists caveats that the hardware cannot remove. Sealing, deep immutability and locality protect data only where code applies them: a pointer that a compartment returns to a caller should be sealed unless the compartment is correct for every bit pattern the caller could write through it, a `const` pointer must be made deeply immutable by hand, because C lets `const` be cast away, and an argument the callee has no reason to keep should be passed local. Zero-length capabilities make poor tokens. If an allocator hands out adjacent objects $[a, b)$ and $[b, c)$, the zero-length capability $[b, b)$ can be derived from either, so an allocator that trusts the base of a capability passed to `free` could release the wrong object, and a revocation sweep cannot tell which object such a capability belongs to; the specification recommends validating lengths and, for tokens, a capability of length one derived from the sealing root with SE and US cleared, with U0 as the software-defined bit. Capabilities with no permissions can be derived from a memory root or the sealing root alike, and sealing capabilities are never revoked, so they are discouraged as well.
>
> **Inside CHERIoT-Ibex.** The data bus of CHERIoT-Ibex is 33 bits wide, 32 bits of data plus a tag. A capability is written as two 32-bit halves with the tag stored beside each, and a load ANDs the two stored bits to recover the architectural tag, so an ordinary 32-bit store into either half clears it without widening the bus. This is why a pointer load or store costs two bus accesses on Ibex. The core replaces `mtvec` and `mepc` by the capability registers MTCC and MEPCC, which only code with SR can reach.
>
> **Availability.** Any function that runs with interrupts disabled, and every thread that can reach one, belongs to the trusted computing base for availability, because it can delay interrupt delivery; the specification asks that every such path be audited against the system's real-time bounds. Where availability is critical, the scheduler can be replaced by a simpler or formally verified one, since it is trusted for nothing else and has a narrow interface to the rest of the TCB.

## What it costs against PMP {#cost}

Two syntheses put numbers on the hardware. The MICRO paper implemented CHERIoT in Ibex and synthesised variants of it in a 28 nm process at 300 MHz. A bare RV32E Ibex came to 26,988 GE, where [one GE](/synthesis-cost-and-fpga-flows#gate-equivalents) is the area of a two-input NAND cell. A 16-entry PMP took it to 55,905 GE, 2.07 times the baseline. Capabilities instead gave 58,110 GE (2.15 times), the load filter 58,431 GE (2.17 times) and the background revoker 61,422 GE (2.28 times). Either protection more than doubles a core this small; CHERIoT with the load filter costs about 4.5% more than the PMP and with the hardware revoker a little under 10% more. The paper calls its power figures preliminary pre-silicon estimates, and its CoreMark overheads were worst-case numbers taken with two known compiler bugs.

Riedel and colleagues at lowRISC (2025) repeated the comparison, synthesising the production Ibex with its instruction-cache logic in the open FreePDK45 library. Their baseline is a richer core, RV32E with the M, C and B extensions, at 57.3 kGE (thousands of GE); with a 16-entry PMP including [Smepmp](/smepmp-machine-mode-lockdown) it is 81.4 kGE, 42% more, and with CHERIoT 90.3 kGE, 57% more, so the CHERIoT core is 11% larger than the PMP core. The PMP block alone is 17.5 kGE, about the size of the ALU, and the CSR block grows from 7.4 to 13.7 kGE to hold the entry registers. On the CHERIoT side the new execution block is 12.3 kGE, the background revocation engine 3.2 kGE and the load filter 1.1 kGE, the CSRs grow to 14.5 kGE, and the register file doubles from 5.7 to 12.2 kGE because every register is now 65 bits wide. The doubled register file is what makes CHERIoT the larger core.

![Three bars for the Ibex configurations of Riedel et al. 2025, in kGE: baseline 57.3, with a 16-entry PMP 81.4, with CHERIoT 90.3. The PMP and CHERIoT bars are labelled with their overhead over the baseline, 42% and 57%.](figures/area-compare.svg)

*Figure 5. Core area of Ibex in the three configurations synthesised by Riedel et al. (2025), FreePDK45, core plus instruction-cache logic. The two syntheses cannot be compared: different baselines, processes and flows.*

At the [system level](/synthesis-cost-and-fpga-flows#system-overhead) the difference nearly vanishes: in the [OpenTitan](/case-study-opentitan) Earl Grey chip, whose logic area is dominated by cryptographic accelerators, the same authors estimate the whole-chip cost at 0.6% for PMP and 1% for CHERIoT, the baseline core being only 2.8% of the chip's logic area.

| | 16-entry PMP | CHERIoT |
|---|---|---|
| Unit of protection | address range, [16 at a time](/pmp-in-practice-reconfiguration-and-limits#entry-budget) | any object, as many as there are pointers |
| On a switch | rewrite the entries that differ | nothing; the callee's PCC and CGP are its rights |
| Sharing a buffer | carve an entry, or copy the data | pass a capability with the bounds and permissions you choose |
| Use after free | not addressed | deterministic: load filter plus quarantine |
| Memory cost | none | pointers double in size; 1 tag bit per 64 bits; a 1.56% bitmap on the heap |
| Software cost | a trusted component owns the entries | recompile; allocator and switcher in the TCB |

CHERIoT does not need a PMP underneath. The specification makes PMP optional and expects it to add little next to capabilities; the compartment model above uses no PMP entry, and the switcher's authority comes from sealed capabilities and the SR permission, which a PMP cannot express.

<Quiz id="q7" />

<Quiz id="q8" />

## Where capabilities stop {#bus}

Everything above is enforced on the core's own loads, stores and fetches. A DMA engine on the same bus holds no capabilities; it writes whatever address its descriptor names. CHERIoT gives compartments MMIO capabilities to a device's registers, so only the owner can program it, but the device's transfers are checked by nothing unless the SoC adds a bus-level check, an [IOMMU](/dma-attacks-and-iommus#iommu) on application-class cores or a small [protection table](/iopmp-protection-for-bus-initiators) in front of each initiator on microcontrollers. The [next chapter](/dma-attacks-and-iommus#core-side) starts there, with a DMA engine as the attacker.

## Sources {#sources}

- CHERIoT Architecture specification, version 1.0 (Amar, Anderson, Chen, Chisnall, Domke, Filardo, Liu, Norton, Tao, Vijayaraghavan, Watson, Xia), cheriot.org.
- S. Amar et al., "CHERIoT: Complete Memory Safety for Embedded Devices", 56th IEEE/ACM International Symposium on Microarchitecture (MICRO), 2023.
- S. Amar et al., "CHERIoT RTOS: An OS for Fine-Grained Memory-Safe Compartments on Low-Cost Embedded Devices", 31st ACM Symposium on Operating Systems Principles (SOSP), 2025.
- S. Riedel, M. van der Maas, J. Thomson, A. Kurth and P. Vogel, "Area Comparison of CHERIoT and PMP in Ibex", arXiv preprint 2505.08541, 2025.
