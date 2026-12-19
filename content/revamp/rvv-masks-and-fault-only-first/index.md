---
title: "The Vector Extension IV: Masks, Comparisons and Fault-Only-First Loads (strlen)"
slug: "rvv-masks-and-fault-only-first"
date: "2026-12-22"
updated: "2026-12-22"
description: "How RVV keeps one mask bit per element in v0, what a masked instruction does with the elements it skips, how compares build masks and the mask instructions combine, count and search them, and how fault-only-first loads let a vector strlen run up to the last readable byte without crashing."
tags: [riscv, rvv, vector-extension, masks, predication, if-conversion, fault-only-first, strlen]
series: "riscv"
series_order: 15
teaches: [rvv-mask-register-layout, rvv-masked-execution, rvv-compare-to-mask, rvv-mask-instructions, rvv-vid-viota-vmerge, rvv-fault-only-first, rvv-vector-strlen]
mentions: [lanes-strip-mining-masks, rvv-tail-mask-policy, rvv-strip-mining-loop]
prerequisites: [rvv-strided-indexed-and-segment-access]
merged_from: []
---

The vector loops so far treat every element alike and know in advance how many elements there are. Two common kinds of loop break both assumptions. A loop with an `if` in its body must do something to some elements and leave the others alone, and a loop such as `strlen` stops at a point that depends on the data, so it cannot know its length before it starts.

The vector extension handles the first kind with **masks**: one bit per element, produced by a compare and consumed by any instruction that should act only on some elements. It handles the second with **fault-only-first loads**, which read as far as memory allows and report how far that was. This chapter covers both and ends with the vector `strlen` from the specification, run against a string that ends at the last readable byte of memory.

**Prerequisites:** [the strip-mining loop](/rvv-strip-mining-and-arithmetic#strip-mining-loop) and the [operand forms](/rvv-strip-mining-and-arithmetic#operand-forms) of vector arithmetic, [tail and mask policies](/rvv-vector-model#tail-mask) from the vector model, and [masks in general](/data-level-parallelism#strip-mining) from the architecture series.

## Where a mask lives {#mask-layout}

A mask records, for each element, whether an instruction should act on it. RVV has no separate mask registers: a mask is held in an ordinary vector register, and the rule for where each element's bit goes is the simplest possible.

> [!DEFINITION] Mask register layout
> The mask bit for element $i$ is bit $i$ of the register, whatever SEW and LMUL are. A mask always occupies a single vector register.

Take VLEN = 128 with `e32, m1`. A register holds 4 elements of 32 bits, and a mask for them needs only bits 0 to 3 of a mask register. The value 5, binary 0101, enables elements 0 and 2 (Figure 1). With `e8, m1` the same register would hold 16 elements and the mask would use bits 0 to 15. The data element grows or shrinks with SEW, but its mask bit stays at the position given by its index.

![Two registers drawn 128 bits wide with bit 0 on the right. The upper one, v1, holds four 32-bit elements, element 0 on the right and element 3 on the left. The lower one, v0, uses only its four lowest bits, which hold 0, 1, 0 and 1 from bit 3 down to bit 0. Lines join each bit to the element with the same index. Elements 0 and 2, whose bits are 1, are marked active. Bits 127 to 4 of v0 are not used.](figures/mask-layout.svg)

*Figure 1. With SEW = 32 and VLEN = 128, mask bits 0 to 3 of `v0` belong to elements 0 to 3. The mask 0101 enables elements 0 and 2.*

One register is always enough. The largest number of elements an instruction can process, [VLMAX](/rvv-vector-model#vlmax), is $\text{LMUL} \times \text{VLEN}/\text{SEW}$, which is greatest with SEW = 8 and LMUL = 8:

$$
\text{VLMAX} \le \frac{8 \times \text{VLEN}}{8} = \text{VLEN}.
$$

So a mask never has more bits than a register holds. Even when the data occupies a group of eight registers, its mask fits in one, and the mask register is never a group. For the register-overlap rules the specification treats a mask as having an element width of 1 bit.

Two unit-stride instructions move masks between registers and memory. `vlm.v vd, (rs1)` loads $\lceil \text{vl}/8 \rceil$ bytes into `vd`, and `vsm.v vs3, (rs1)` stores that many bytes. With `vl` = 4 that is one byte, and with `vl` = 20 it is three, the last of them only partly used. They behave like byte loads and stores, so a packed bit array in memory, one bit per element, becomes a mask with one instruction. The programs in this chapter use `vlm.v` to set up a mask and `vsm.v` to print one.

> [!DEEPER] Going deeper: why one bit per element
>
> Early drafts of the extension gave each element a mask field of SEW/LMUL bits, so the position of element $i$'s bit depended on `vtype`. A mask computed under one setting then meant something different under another. With one bit per element a mask means the same under every setting that keeps `vl`. The specification's mixed-width example relies on this: it compares 8-bit values under `e8, m1`, switches to `e32, m4`, which has the same VLMAX because SEW/LMUL is 8 in both, and uses the same `v0` to choose 32-bit elements. Old code and articles that describe a mask "element" as several bits wide come from those drafts.

<Quiz id="q1" />

## Masked execution {#masked-execution}

A mask is useful only if instructions obey it. Almost every vector instruction, arithmetic, load or store, has a masked form, written by adding `v0.t` as the last operand. `vadd.vv v3, v1, v2, v0.t` adds element $i$ only where bit $i$ of `v0` is 1. The `.t` stands for "true": the instruction acts where the mask bit is 1. In the encoding this is the single bit `vm`, 0 for masked and 1 for unmasked, so there is no field to name another register: **the mask of a masked instruction is always `v0`**. Other registers can hold masks while a program builds them, but a mask must be in `v0` when an instruction uses it.

Within one instruction, the specification divides the destination elements into the sets the [vector model](/rvv-vector-model#tail-mask) introduced:

- **Body** elements are those from `vstart` up to `vl` − 1. Among them, **active** elements have their mask bit set (or the instruction is unmasked) and **inactive** elements have it clear.
- **Tail** elements are those from `vl` upwards.
- **Prestart** elements, below `vstart`, are untouched. In ordinary code `vstart` is 0 and there are none.

Active elements compute, read or write memory, and may raise exceptions. Inactive elements raise no exceptions, and a masked load or store does not access memory for them. A masked load may therefore point at addresses that would fault, provided their mask bits are clear. What lands in an inactive destination element depends on the mask policy `vma` in `vtype`, just as tail elements follow `vta`:

- **Mask-undisturbed** (`mu`): an inactive element keeps the value it had.
- **Mask-agnostic** (`ma`): an inactive element either keeps its value or is overwritten with all ones. The hardware may choose element by element.

The following kernel adds `a` = 1, 2, 3, 4 to `b` = 10, 20, 30, 40 under the mask 0101, once with `tu, mu` and once with `ta, ma`. Both destinations start as 9 in every element, and `vl` is 3, so element 3 is a tail element.

```asm id="masked-kernel"
# void masked(int *out, const int *a, const int *b, const unsigned char *m)
# out[0..3] = vadd under tu, mu; out[4..7] = the same vadd under ta, ma
        .text
        .globl  masked
masked:
        vsetivli zero, 4, e32, m1, ta, ma  # 4 elements of 32 bits
        vle32.v  v1, (a1)               # a = 1 2 3 4
        vle32.v  v2, (a2)               # b = 10 20 30 40
        vlm.v    v0, (a3)               # the mask: one byte, bits 0 and 2
        vmv.v.i  v3, 9                  # old destination contents: 9 9 9 9
        vmv.v.i  v4, 9
        vsetivli zero, 3, e32, m1, tu, mu  # vl = 3, element 3 is tail
        vadd.vv  v3, v1, v2, v0.t       # only where the mask bit is 1
        vsetivli zero, 3, e32, m1, ta, ma
        vadd.vv  v4, v1, v2, v0.t
        vsetivli zero, 4, e32, m1, ta, ma  # store all four elements
        vse32.v  v3, (a0)
        addi     a0, a0, 16
        vse32.v  v4, (a0)
        ret
```

<details><summary>Full program</summary>

`vmv.v.i` copies an immediate into every element. The driver passes the mask as the single byte 5 and prints both results in element order.

```c title="masked_main.c"
#include <stdio.h>

void masked(int *out, const int *a, const int *b, const unsigned char *m);

int main(void) {
    int a[4] = {1, 2, 3, 4}, b[4] = {10, 20, 30, 40}, out[2][4];
    unsigned char m = 0x5;              /* elements 0 and 2 active */
    masked(&out[0][0], a, b, &m);
    static const char *name[2] = {"tu, mu", "ta, ma"};
    printf("elements  0  1  2  3\n");
    for (int r = 0; r < 2; r++) {
        printf("%s ", name[r]);
        for (int i = 0; i < 4; i++)
            printf("%3d", out[r][i]);
        printf("\n");
    }
    return 0;
}
```

</details>

Under QEMU with VLEN = 128 it prints:

```text id="masked-out"
elements  0  1  2  3
tu, mu  11  9 33  9
ta, ma  11  9 33  9
```

Elements 0 and 2 are active and receive $1 + 10 = 11$ and $3 + 30 = 33$. Element 1 is inactive and element 3 is in the tail, and under `tu, mu` both keep their 9. Under `ta, ma` QEMU also keeps the old values, which is one of the two allowed behaviours. QEMU can be told to take the other one: with its CPU options `rvv_ta_all_1s` and `rvv_ma_all_1s` turned on, the same binary prints 11, −1, 33 and −1 on the second line, all ones in elements 1 and 3. Running vector code that way once is a cheap test that it never reads an agnostic element.

![Five rows of four 32-bit elements, element 3 on the left and element 0 on the right. Row a holds 4, 3, 2, 1. Row b holds 40, 30, 20, 10. The mask row holds 0, 1, 0, 1 and vl is 3, so element 3 is shaded as tail. The old destination holds 9 in every element. The result under tu, mu holds 9, 33, 9, 11, with element 1 hatched as inactive and keeping 9. The result under ta, ma holds 9 or all ones, 33, 9 or all ones, 11.](figures/masked-lanes.svg)

*Figure 2. `vadd.vv v3, v1, v2, v0.t` with the mask 0101 and `vl` = 3. Active elements get the sum; the inactive element 1 and the tail element 3 follow `vma` and `vta`.*

The choice of policy is about speed, for the reason the [vector model](/rvv-vector-model#tail-mask) gave: a machine that renames vector registers must copy the old contents of every undisturbed element into the new physical register, which costs time that is wasted if nothing reads them. Code should ask for `mu` only when it really needs the old values, as when a masked operation merges new results into a register that already holds the others, and `ma` otherwise. The specification chose all ones rather than zeros as the overwrite value to keep software from depending on it.

Two rules about `v0` catch people out.

- **The destination of a masked instruction cannot overlap `v0`**, unless the instruction writes a mask (a compare) or the scalar result of a reduction. `vadd.vv v0, v1, v2, v0.t` is a reserved encoding. The rule lets a trapped instruction [restart part way through](/rvv-strided-indexed-and-segment-access#traps) with the mask still intact.
- **Mask results are always tail-agnostic.** An instruction that writes a mask may fill the bits beyond `vl` with ones, or with what it would have computed there, whatever `vta` says. Code that uses a mask must therefore never look at its bits beyond `vl`.

<Quiz id="q2" />

## Compares write masks {#compares}

A mask usually comes from a comparison. The integer compares test each element and write 1 to the destination mask bit where the test holds and 0 where it does not:

| Test | Signed | Unsigned | Forms |
|---|---|---|---|
| equal | `vmseq` | `vmseq` | `.vv`, `.vx`, `.vi` |
| not equal | `vmsne` | `vmsne` | `.vv`, `.vx`, `.vi` |
| less than | `vmslt` | `vmsltu` | `.vv`, `.vx` |
| less or equal | `vmsle` | `vmsleu` | `.vv`, `.vx`, `.vi` |
| greater than | `vmsgt` | `vmsgtu` | `.vx`, `.vi` |

The operand order is the usual one: `vmslt.vx v0, v8, t0` sets bit $i$ where `v8[i]` < `t0`. The destination can be any vector register, and the mask always fills a single register whatever LMUL is. As with scalar `slt` and `sltu`, the signed and unsigned versions differ on negative numbers: the 32-bit pattern of −1 is the largest unsigned value, so `vmsltu.vx` against 5 gives 0 for it where `vmslt.vx` gives 1.

The table has gaps, and the gaps are deliberate, because each missing form can be had from one that exists.

- **Greater than between two vectors** needs no instruction of its own: $a > b$ is $b < a$, so `vmslt.vv` with its sources swapped does it. The specification defines `vmsgt.vv` and `vmsge.vv` as assembler pseudoinstructions that swap the operands, and the GNU assembler accepts them.
- **Less than an immediate** is less-or-equal to the immediate minus 1. The 5-bit immediate of `vmsle.vi` runs from −16 to 15, so `vmslt` against a constant from −15 to 16 is one instruction.
- **Greater or equal to a register** has no instruction. When `x` is not the smallest value, `addi t0, x, -1` followed by `vmsgt.vx` against `t0` does it. In general, `vmslt.vx` followed by inverting the mask does.

Floating-point compares are `vmfeq`, `vmfne`, `vmflt` and `vmfle` with `.vv` and `.vf` forms, plus `vmfgt` and `vmfge`, which exist only as `.vf`. They follow the [scalar rules for NaN](/riscv-floating-point-f-and-d#arithmetic): `vmfne` writes 1 when either operand is a NaN, and the others write 0. `vmfeq` and `vmfne` raise the invalid-operation flag only for a signaling NaN, while the ordered compares `vmflt`, `vmfle`, `vmfgt` and `vmfge` raise it for any NaN.

A compare can itself be masked, and its destination may then be `v0`, the very mask it is obeying. Under `mu`, inactive bits keep their value, so a masked compare into `v0` combines two conditions. The specification computes $(a < b) \wedge (b < c)$ in two instructions this way: an unmasked `vmslt.vv v0, va, vb`, then `vmslt.vv v0, vb, vc, v0.t`. Elements where the first test failed are inactive in the second and keep their 0; the others are overwritten with the second test.

<Quiz id="q3" />

## Mask logic, counting and finding {#mask-instructions}

Real conditions combine tests, and loops need answers about the whole mask: how many elements passed, and where the first one is. A small family of instructions works on masks as bit vectors.

**Logic.** Eight instructions combine two mask registers bit by bit: `vmand.mm`, `vmnand.mm`, `vmandn.mm`, `vmxor.mm`, `vmor.mm`, `vmnor.mm`, `vmorn.mm` and `vmxnor.mm`. The `n` after `and` or `or` inverts the second source, so `vmandn.mm vd, vs2, vs1` computes `vs2 & ~vs1`. Together with forms that name one source twice, they produce all 16 logical functions of two inputs. The assembler adds four shorthands: `vmmv.m` copies a mask, `vmclr.m` clears one, `vmset.m` sets every bit, and `vmnot.m vd, vs` inverts one. Mask logic always works on single registers whatever LMUL is, is always unmasked, and writes its tail agnostically.

**Counting and finding.** Two instructions turn a mask into a number in an `x` register.

- `vcpop.m rd, vs2` counts the 1 bits among the first `vl` bits.
- `vfirst.m rd, vs2` writes the index of the lowest 1 bit among the first `vl` bits, or −1 if there is none.

Both look only at body elements, so the tail of a mask never confuses them. Both write `rd` even when `vl` is 0, with 0 and −1. Since no vector is ever $2^{63}$ elements long, any negative result means "none", and a loop tests it with `bltz`.

**Prefix masks.** Three instructions mark the elements around the first 1 of a mask: `vmsbf.m` sets every bit before it, `vmsif.m` sets every bit up to and including it, and `vmsof.m` sets only that bit. If the source has no 1, `vmsbf.m` and `vmsif.m` set every bit and `vmsof.m` sets none. They exist for loops that stop at a data-dependent element. Once `vmseq` has flagged the zero byte of a string, `vmsif.m` gives exactly the bytes a `strcpy` must write, and `vmsbf.m` gives those before the terminator.

The kernel below applies all of these to eight bytes, x = 3, 8, 0, 5, 0, 6, 1, 0 in elements 0 to 7. Mask `z` marks the zeros and mask `g` the values greater than 4.

```asm id="maskops-kernel"
# void maskops(unsigned char *m, long *s, unsigned char *e, const signed char *x)
# m: seven masks, one byte each; s: three scalars; e: viota and vid results
        .text
        .globl  maskops
maskops:
        vsetivli  zero, 8, e8, m1, ta, ma  # 8 elements of 8 bits
        vle8.v    v1, (a3)               # x
        vmseq.vi  v2, v1, 0              # z: x[i] == 0
        vmsgt.vi  v3, v1, 4              # g: x[i] > 4
        vmor.mm   v4, v2, v3             # z or g
        vmnot.m   v5, v2                 # not z
        vmsbf.m   v6, v2                 # 1s before the first 1 of z
        vmsif.m   v7, v2                 # 1s up to and including it
        vmsof.m   v8, v2                 # only the first 1 of z
        vcpop.m   t0, v2                 # how many 1s in z
        vfirst.m  t1, v2                 # index of the first 1 in z
        vmclr.m   v9                     # an empty mask
        vfirst.m  t2, v9                 # no 1 anywhere: -1
        viota.m   v10, v2                # 1s of z below each element
        vid.v     v11                    # each element's index
```

<details><summary>Full program</summary>

The kernel goes on to store each mask with `vsm.v`, one byte each, the scalars with `sd`, and the last two vectors with `vse8.v`. The driver prints every row with element 7 on the left, the way the specification draws registers, so each mask reads as a binary number.

```asm title="maskops.S"
# void maskops(unsigned char *m, long *s, unsigned char *e, const signed char *x)
# m: seven masks, one byte each; s: three scalars; e: viota and vid results
        .text
        .globl  maskops
maskops:
        vsetivli  zero, 8, e8, m1, ta, ma  # 8 elements of 8 bits
        vle8.v    v1, (a3)               # x
        vmseq.vi  v2, v1, 0              # z: x[i] == 0
        vmsgt.vi  v3, v1, 4              # g: x[i] > 4
        vmor.mm   v4, v2, v3             # z or g
        vmnot.m   v5, v2                 # not z
        vmsbf.m   v6, v2                 # 1s before the first 1 of z
        vmsif.m   v7, v2                 # 1s up to and including it
        vmsof.m   v8, v2                 # only the first 1 of z
        vcpop.m   t0, v2                 # how many 1s in z
        vfirst.m  t1, v2                 # index of the first 1 in z
        vmclr.m   v9                     # an empty mask
        vfirst.m  t2, v9                 # no 1 anywhere: -1
        viota.m   v10, v2                # 1s of z below each element
        vid.v     v11                    # each element's index
        vsm.v     v2, (a0)               # store the masks, one byte each
        addi      a0, a0, 1
        vsm.v     v3, (a0)
        addi      a0, a0, 1
        vsm.v     v4, (a0)
        addi      a0, a0, 1
        vsm.v     v5, (a0)
        addi      a0, a0, 1
        vsm.v     v6, (a0)
        addi      a0, a0, 1
        vsm.v     v7, (a0)
        addi      a0, a0, 1
        vsm.v     v8, (a0)
        sd        t0, 0(a1)              # the three scalars
        sd        t1, 8(a1)
        sd        t2, 16(a1)
        vse8.v    v10, (a2)              # viota, then vid
        addi      a2, a2, 8
        vse8.v    v11, (a2)
        ret
```

```c title="maskops_main.c"
#include <stdio.h>

void maskops(unsigned char *m, long *s, unsigned char *e, const signed char *x);

static void row(const char *name, const int *v) {
    printf("%-11s", name);
    for (int i = 7; i >= 0; i--)        /* element 7 on the left */
        printf(" %d", v[i]);
    printf("\n");
}

int main(void) {
    static const char *name[7] = {"z = x == 0", "g = x > 4", "z | g", "!z",
                                  "vmsbf z", "vmsif z", "vmsof z"};
    signed char x[8] = {3, 8, 0, 5, 0, 6, 1, 0};
    unsigned char m[7], e[16];
    long s[3];
    int v[8];
    maskops(m, s, e, x);
    for (int i = 0; i < 8; i++) v[i] = i;
    row("element", v);
    for (int i = 0; i < 8; i++) v[i] = x[i];
    row("x", v);
    for (int r = 0; r < 7; r++) {
        for (int i = 0; i < 8; i++) v[i] = (m[r] >> i) & 1;
        row(name[r], v);
    }
    for (int i = 0; i < 8; i++) v[i] = e[i];
    row("viota z", v);
    for (int i = 0; i < 8; i++) v[i] = e[8 + i];
    row("vid", v);
    printf("vcpop z = %ld, vfirst z = %ld, vfirst of an empty mask = %ld\n",
           s[0], s[1], s[2]);
    return 0;
}
```

</details>

```text id="maskops-out"
element     7 6 5 4 3 2 1 0
x           0 1 6 0 5 0 8 3
z = x == 0  1 0 0 1 0 1 0 0
g = x > 4   0 0 1 0 1 0 1 0
z | g       1 0 1 1 1 1 1 0
!z          0 1 1 0 1 0 1 1
vmsbf z     0 0 0 0 0 0 1 1
vmsif z     0 0 0 0 0 1 1 1
vmsof z     0 0 0 0 0 1 0 0
viota z     2 2 2 1 1 0 0 0
vid         7 6 5 4 3 2 1 0
vcpop z = 3, vfirst z = 2, vfirst of an empty mask = -1
```

The zeros sit in elements 2, 4 and 7, so `vcpop.m` counts 3 and `vfirst.m` finds element 2. The prefix masks all turn on the first zero, element 2: `vmsbf` keeps elements 0 and 1, `vmsif` adds element 2, and `vmsof` keeps element 2 alone. The last two rows come from the next section.

The prefix instructions, `vcpop.m`, `vfirst.m` and `viota.m` must start at element 0: they raise an illegal-instruction exception if `vstart` is not 0, and a trap during one of them is reported with `vstart` = 0 so that it restarts from the beginning. The prefix instructions and `viota.m` also forbid a destination that overlaps the source, and when masked, one that overlaps `v0`. Each result element depends on the elements below it, so a destination that overwrote its own input part way through could not be finished correctly.

> [!DEEPER] Going deeper: old mnemonics
>
> Several mask instructions were renamed late in the extension's development, and code written earlier still uses the old names, which assemblers keep as aliases. `vpopc.m` is now `vcpop.m`, matching the scalar `cpop` of the bit-manipulation extension. `vmandnot.mm` and `vmornot.mm` are now `vmandn.mm` and `vmorn.mm`, matching the scalar `andn` and `orn`. The pseudoinstruction `vmcpy.m` is now `vmmv.m`, and the mask loads and stores `vle1.v` and `vse1.v` are now `vlm.v` and `vsm.v`.

<Quiz id="q4" />

## vid, viota and vmerge {#vid-viota-vmerge}

Three more instructions turn masks into ordinary vectors and back, and together they let a loop with a branch run without one.

**`vid.v vd`** writes each element's index into it: 0, 1, 2 and so on up to `vl` − 1, as the last row of the output shows. A vector of indices is the starting point for anything that depends on position, such as `a[i] * i`, a reversed index for reversing an array, or a lane number to compare against.

**`viota.m vd, vs2`** writes into each element the number of 1 bits of the mask `vs2` in the elements below it. It is a running count that does not include the element itself. For `z` = 1 0 0 1 0 1 0 0 (element 7 on the left) the count is 0 for elements 0 to 2, 1 for elements 3 and 4, which lie above the set bit of element 2, and 2 for elements 5 to 7, so the output row reads 2 2 2 1 1 0 0 0. The useful reading is this: for each element whose mask bit is set, `viota.m` gives its position among the selected elements. Element 2 is the first zero, element 4 the second and element 7 the third, and `viota.m` gives them 0, 1 and 2. That is exactly where each would go if the selected elements were packed together, which is the subject of [the exercise](#exercise).

Both write a result that is zero-extended to SEW, and if the value does not fit, they keep its low SEW bits. Under `e8, m8` on a machine with VLEN = 1024, VLMAX is 1024, and `vid.v` writes 300 mod 256 = 44 into element 300. Code that needs indices past 255 must use a wider SEW.

**`vmerge.vvm vd, vs2, vs1, v0`** chooses between two vectors element by element: `vd[i]` is `vs1[i]` where the mask bit is 1 and `vs2[i]` where it is 0. The forms `vmerge.vxm` and `vmerge.vim` take the "1" value from an `x` register or an immediate instead, and `vfmerge.vfm` from an `f` register. Merge is encoded as a masked instruction, yet it writes every body element. The same encoding with the mask bit off is the unmasked `vmv.v.v`, `vmv.v.x` or `vmv.v.i`, which copies its source into every element. Because the destination of a masked instruction cannot be `v0`, neither can the destination of `vmerge`.

### If-conversion {#if-conversion}

A vector unit cannot branch per element, so a loop with an `if` is vectorized by **if-conversion**: the branch becomes a mask, and the work of each arm is either masked or computed everywhere and then selected. The kernel below uses both styles on a C loop whose body has two statements. The first, `if (a[i] > 0) b[i] = a[i];`, has no `else` and becomes a masked store, which writes `b[i]` only where the mask is set and leaves the other bytes of memory alone. The second, `c[i] = a[i] > 0 ? a[i] : -a[i];`, computes both arms for every element and merges them.

```asm id="ifconv-kernel"
# void ifconv(size_t n, const int *a, int *b, int *c)
# for each i: if (a[i] > 0) b[i] = a[i];  c[i] = a[i] > 0 ? a[i] : -a[i]
        .text
        .globl  ifconv
ifconv:
        vsetvli    t0, a0, e32, m1, ta, ma
        vle32.v    v8, (a1)              # a
        vmsgt.vi   v0, v8, 0             # mask: a[i] > 0
        vse32.v    v8, (a2), v0.t        # b[i] = a[i] only where a[i] > 0
        vrsub.vi   v9, v8, 0             # the else arm, -a[i], in every element
        vmerge.vvm v10, v9, v8, v0       # c[i] = mask ? a[i] : -a[i]
        vse32.v    v10, (a3)
        slli       t1, t0, 2             # 4 * vl bytes
        add        a1, a1, t1
        add        a2, a2, t1
        add        a3, a3, t1
        sub        a0, a0, t0
        bnez       a0, ifconv
        ret
```

<details><summary>Full program</summary>

The driver runs the kernel on ten integers with `b` all zero, then runs the compaction routine of [the exercise](#exercise) on the same array.

```c title="ifconv_main.c"
#include <stddef.h>
#include <stdio.h>

void ifconv(size_t n, const int *a, int *b, int *c);
size_t compact(size_t n, const int *a, int *out);

static void show(const char *name, const int *v, size_t n) {
    printf("%s", name);
    for (size_t i = 0; i < n; i++)
        printf("%3d", v[i]);
    printf("\n");
}

int main(void) {
    enum { N = 10 };
    int a[N] = {3, -1, 4, -1, -5, 9, -2, 6, 0, -7};
    int b[N] = {0}, c[N], out[N];
    ifconv(N, a, b, c);
    show("a ", a, N);
    show("b ", b, N);
    show("c ", c, N);
    size_t k = compact(N, a, out);
    printf("compact keeps %zu:", k);
    show("", out, k);
    return 0;
}
```

</details>

On QEMU, which sets `vl` = min(AVL, VLMAX) within [the rules for vl](/rvv-vector-model#vl-rules), the loop makes strips of 4, 4 and 2 elements with VLEN = 128 (another implementation may split the last six as 3 and 3), and the arrays print in memory order:

```text id="ifconv-out"
a   3 -1  4 -1 -5  9 -2  6  0 -7
b   3  0  4  0  0  9  0  6  0  0
c   3  1  4  1  5  9  2  6  0  7
compact keeps 4:  3  4  9  6
```

`b` received the four positive values and kept its zeros elsewhere. Element 8 holds 0, which is not greater than 0, so the else arm gives $-0 = 0$ in `c`. The mask covers only the `vl` elements of each strip, so the last strip needs nothing special.

The two styles cost differently. A masked instruction does no useful work in its inactive elements, but they still occupy their slots in the vector unit, so a loop where few elements pass the test runs well below the machine's peak. Computing both arms costs the work of both on every element. When the arms are short, as here, that is cheaper than any branch, and when an arm is long and rarely taken, a scalar test with `vcpop.m` that skips it entirely may pay off.

<Quiz id="q5" />

## Fault-only-first loads {#fault-only-first}

`strlen` has no count to give `vsetvli`. The obvious vector version loads a full vector of bytes, looks for a zero among them and moves on if there is none. The trouble is the last load. The zero byte that ends the string can be the last byte of a mapped page, with nothing mapped after it. A scalar `strlen` reads one byte at a time and stops at the zero, but a vector load of 128 bytes that starts a few bytes before the end of the page also reads bytes on the next page, takes a page fault there, and the operating system kills the program. The C program never asked for those bytes, so the crash is a bug in the vector code.

The vector extension solves this with **fault-only-first** loads, `vle8ff.v`, `vle16ff.v`, `vle32ff.v` and `vle64ff.v`, and their [segment forms](/rvv-strided-indexed-and-segment-access#segment) such as `vlseg2e8ff.v`. They behave like ordinary unit-stride loads except when an element would raise a synchronous exception, such as a page fault or an access fault:

> [!DEFINITION] Fault-only-first load
> If element 0 raises an exception, the trap is taken as for an ordinary load and `vl` is left unchanged. If an element $i > 0$ would raise an exception, no trap is taken: `vl` is reduced to $i$, and the elements before $i$ are loaded normally.

The idea is that element 0 is always one the program wants, since some byte at the current position must be read to make progress, so a fault there is a real fault. Any later element may lie beyond what the program needs, so a fault there only means "stop here".

Take a page that ends at address 8191, and suppose nothing is mapped at 8192 and above. Under `e8, m1` on a machine with VLEN = 128, `vle8ff.v v8, (a0)` with `a0` = 8186 and `vl` = 16 asks for 16 bytes, from 8186 to 8201. Bytes 8186 to 8191 are elements 0 to 5. Element 6, at 8192, would fault, so the load stops there and sets `vl` = 6 (Figure 3). The program then reads `vl` with `csrr` to find out how many bytes it got.

![A row of 16 byte boxes for addresses 8186 to 8201, elements 0 to 15. A vertical line between 8191 and 8192 marks the page boundary. Elements 0 to 5, from 8186 to 8191, are on the readable page and are loaded. Elements 6 to 15, from 8192 to 8201, are on the unmapped page and are not loaded, because element 6 would fault. Below, vl goes from 16 before the load to 6 after it, without a trap.](figures/fof-trim.svg)

*Figure 3. `vle8ff.v` from 8186 with `vl` = 16. Element 6 is the first on the unmapped page, so the load sets `vl` = 6 instead of trapping.*

The specification adds four details, all of which matter in an interview.

- **The trimmed elements may still change.** Elements from the new `vl` up to the old one may have been overwritten with any values, which need not match memory. Only elements below the new `vl` are meaningful.
- **Trimming without a fault is allowed.** An implementation may load fewer elements than `vl` asks for, and reduce `vl`, even when nothing would fault; a chip might stop at a page or cache-line boundary. It must load at least one element (when `vstart` is 0 and `vl` > 0), so a loop always makes progress, but code must take its length from `vl`.
- **Interrupts are not faults.** If an interrupt arrives during the load, an implementation should record the element in [`vstart`](/rvv-vector-model#vstart) and take the interrupt, as for any vector instruction, instead of trimming `vl`. A debug watchpoint on a later element should likewise trigger the debug trap.
- **Device memory is unsafe.** The load may read elements that it then discards. That is harmless for ordinary memory and wrong for device registers, where a read has side effects, so fault-only-first loads belong on idempotent memory only.

In these runs QEMU trims exactly at the page boundary and never without a fault. On a machine with VLEN = 128, where `e8, m8` gives VLMAX = 128, a `vle8ff.v` that starts 6 bytes before an inaccessible page returns `vl` = 6, and one that starts 200 bytes before it returns the full 128, because nothing faults. With VLEN = 1024, the load from 200 bytes before returns 200: the vector now reaches the inaccessible page and is cut at its first byte.

> [!DEEPER] Going deeper: probing addresses without a trap
>
> A fault-only-first load reveals whether an address is readable without taking a trap, by looking at `vl` afterwards. The specification notes the security concern. The unit-stride forms can only probe memory right after an address the program can already read, which limits what unprivileged code learns. Code running in S-mode, however, can build arbitrary page mappings and so use these loads to probe a hypervisor's guest physical memory. Strided and indexed fault-only-first loads, which could test many scattered pages at once, are not provided, for lack of encoding space, and they would be a larger hole. The specification itself defines no mitigation.

<Quiz id="q6" />

## A vector strlen {#strlen}

With a fault-only-first load, `strlen` becomes a short loop: load as many bytes as the machine allows, compare them with zero, and stop at the first zero. This follows the specification's version. It keeps `vl` in `t0` because `a1` carries a log, finishes by stepping the pointer back instead of adding `vl` to the start, and adds two lines that record `vl` for each pass so that the driver can print them.

```asm id="strlen-kernel"
# size_t vstrlen(const char *s, long *log)
# strlen with a fault-only-first load; log[k] = vl of pass k (for the printout)
        .text
        .globl  vstrlen
vstrlen:
        mv       a3, a0                 # a3 walks the string
loop:
        vsetvli  t0, zero, e8, m8, ta, ma  # ask for VLMAX bytes
        vle8ff.v v8, (a3)               # a fault past element 0 trims vl
        csrr     t0, vl                 # bytes actually loaded
        vmseq.vi v0, v8, 0              # mask of the zero bytes
        vfirst.m a2, v0                 # first zero byte, or -1
        sd       t0, 0(a1)              # log vl (for the printout)
        addi     a1, a1, 8
        add      a3, a3, t0             # bump the pointer
        bltz     a2, loop               # no zero byte yet
        sub      a3, a3, t0             # back to the start of this pass
        add      a3, a3, a2             # the address of the zero byte
        sub      a0, a3, a0             # minus the start: the length
        ret
```

The loop works as follows.

- `vsetvli t0, zero, ...` with `rs1` = `zero` and a destination other than `zero` [requests VLMAX](/rvv-vector-model#avl-special), the most the machine allows: 128 bytes with VLEN = 128 and `m8`. The loop has no count of its own.
- `csrr t0, vl` reads back how many bytes the load delivered. The value `vsetvli` returned is only what was asked for.
- `vmseq.vi` marks the zero bytes among the `vl` loaded ones, and `vfirst.m` finds the first. Bits of `v0` beyond `vl` may be ones, since mask results are tail-agnostic and the bytes there may be stale, but `vfirst.m` looks only below `vl`.
- If no zero was found, the pointer moves on by `vl` and the loop repeats. If one was, `a3` is moved back to the start of the last pass and forward by the zero's index, which gives the address of the zero byte, and subtracting the start of the string gives the length.

Figure 4 follows one pass for a 5-byte string whose zero byte is the last readable byte before an unmapped page.

![The string h, e, l, l, o and a zero byte at addresses 8186 to 8191, followed by an unmapped page from 8192. vle8ff.v loads the six bytes into v8 and sets vl to 6. vmseq.vi compares them with zero and gives the mask 1 0 0 0 0 0 in v0, element 5 on the left. vfirst.m gives a2 = 5. The zero byte's address is 8186 + 5 = 8191, and subtracting the start, 8186, gives the length 5.](figures/strlen-pass.svg)

*Figure 4. One pass of the vector `strlen` on "hello" at the end of a page: the load stops at the page boundary, and the zero byte is element 5.*

<details><summary>Full program</summary>

The driver maps two pages, makes the second inaccessible with `mprotect`, and places each test string so that its zero byte is the last byte of the first page. It also runs the same loop with an ordinary `vle8.v` (and without `csrr`) under a `SIGSEGV` handler, and probes the trimming with single loads.

```asm title="vstrlen.S"
# size_t vstrlen(const char *s, long *log)
# strlen with a fault-only-first load; log[k] = vl of pass k (for the printout)
        .text
        .globl  vstrlen
vstrlen:
        mv       a3, a0                 # a3 walks the string
loop:
        vsetvli  t0, zero, e8, m8, ta, ma  # ask for VLMAX bytes
        vle8ff.v v8, (a3)               # a fault past element 0 trims vl
        csrr     t0, vl                 # bytes actually loaded
        vmseq.vi v0, v8, 0              # mask of the zero bytes
        vfirst.m a2, v0                 # first zero byte, or -1
        sd       t0, 0(a1)              # log vl (for the printout)
        addi     a1, a1, 8
        add      a3, a3, t0             # bump the pointer
        bltz     a2, loop               # no zero byte yet
        sub      a3, a3, t0             # back to the start of this pass
        add      a3, a3, a2             # the address of the zero byte
        sub      a0, a3, a0             # minus the start: the length
        ret

# the same loop with an ordinary load
        .globl  vstrlen_plain
vstrlen_plain:
        mv       a3, a0
1:
        vsetvli  t0, zero, e8, m8, ta, ma
        vle8.v   v8, (a3)               # all VLMAX bytes, or a trap
        vmseq.vi v0, v8, 0
        vfirst.m a2, v0
        add      a3, a3, t0
        bltz     a2, 1b
        sub      a3, a3, t0
        add      a3, a3, a2
        sub      a0, a3, a0
        ret

# long ff_probe(const char *p): vl after one vle8ff.v at p
        .globl  ff_probe
ff_probe:
        vsetvli  t0, zero, e8, m8, ta, ma
        vle8ff.v v8, (a0)
        csrr     a0, vl
        ret
```

```c title="strlen_main.c"
#define _GNU_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

size_t vstrlen(const char *s, long *log);
size_t vstrlen_plain(const char *s);
long ff_probe(const char *p);

static sigjmp_buf env;
static char *volatile fault;

static void on_segv(int sig, siginfo_t *si, void *ctx) {
    (void)sig;
    (void)ctx;
    fault = si->si_addr;
    siglongjmp(env, 1);
}

int main(void) {
    long pg = sysconf(_SC_PAGESIZE);
    char *buf = mmap(NULL, 2 * pg, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (buf == MAP_FAILED || mprotect(buf + pg, pg, PROT_NONE) != 0)
        return 1;
    char *guard = buf + pg;             /* the first byte that faults */
    memset(buf, 'a', pg);

    printf("page size %ld\n", pg);
    printf("vle8ff.v 200 bytes before the guard page: vl = %ld\n", ff_probe(guard - 200));
    printf("vle8ff.v 6 bytes before the guard page: vl = %ld\n", ff_probe(guard - 6));

    static const int lens[] = {0, 5, 100, 300};
    for (int t = 0; t < 4; t++) {
        char *s = guard - lens[t] - 1;  /* the zero byte is the last readable byte */
        s[lens[t]] = '\0';
        long log[64] = {0};
        size_t v = vstrlen(s, log);
        printf("len %3d: vector %zu, libc %zu, vl =", lens[t], v, strlen(s));
        for (int k = 0; log[k] != 0; k++)
            printf(" %ld", log[k]);
        printf("\n");
        s[lens[t]] = 'a';
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    char *s = guard - 6;
    s[5] = '\0';
    if (sigsetjmp(env, 1) == 0)
        printf("plain vle8.v: %zu\n", vstrlen_plain(s));
    else
        printf("plain vle8.v on the 5-byte string: SIGSEGV at guard + %ld\n",
               (long)(fault - guard));
    return 0;
}
```

</details>

On QEMU with VLEN = 128 the program prints:

```text id="strlen-out"
page size 4096
vle8ff.v 200 bytes before the guard page: vl = 128
vle8ff.v 6 bytes before the guard page: vl = 6
len   0: vector 0, libc 0, vl = 1
len   5: vector 5, libc 5, vl = 6
len 100: vector 100, libc 100, vl = 101
len 300: vector 300, libc 300, vl = 128 128 45
plain vle8.v on the 5-byte string: SIGSEGV at guard + 0
```

Every length agrees with the C library. A string of length $L$ that ends at the page boundary occupies $L + 1$ bytes with its zero, so the last pass is cut to whatever remains of those bytes. For 100 that is 101 bytes in one pass. For 300 it is two full passes of 128 and a last one of $301 - 256 = 45$. The empty string still costs one pass of one byte, because element 0 is always loaded. The ordinary load, given the same 5-byte string, faults on the first byte of the inaccessible page.

The same binary on a QEMU machine with VLEN = 1024, where VLMAX is 1024 bytes, finds the same four lengths, and the 300-byte string takes a single pass of 301 bytes. The loop never learns VLEN; it takes whatever `vl` the load reports.

> [!DEEPER] Going deeper: how fixed-width SIMD avoids the crash
>
> SIMD extensions without fault-only-first loads, such as x86's SSE2, use alignment instead. A page is 4096 bytes, a multiple of 16, so a 16-byte load from an address that is a multiple of 16 never crosses a page boundary. A SIMD `strlen` therefore first rounds its pointer down to a multiple of 16, loads the whole aligned block, discards the bytes before the string with a mask computed from the pointer's low bits, and only then continues with aligned loads. Each load may read bytes past the string's end, but never on a page the string does not touch. RVV can get the same guarantee without knowing VLEN: the loop asks `vsetvli` for no more than the bytes left before the next 4 KiB boundary, so `vl` never reaches the next page, at the cost of a short pass at every page crossing. The fault-only-first load makes that address arithmetic unnecessary and lets the hardware decide how far it can read.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: packing the positive values {#exercise}

**Problem.** Write a strip-mined loop `compact(n, a, out)` that copies the positive elements of the 32-bit array `a` to `out`, packed together, and returns how many it copied, without `vcompress` (which [a later chapter](/rvv-permutations-and-vector-state#compress) covers). Use `viota.m` and an [indexed store](/rvv-strided-indexed-and-segment-access#indexed). For `a` = 3, −1, 4, −1, −5, 9, −2, 6, 0, −7 at VLEN = 128 with `e32, m1`, what byte offsets does the first strip store to?

> [!SOLUTION] Show solution
>
> 1. In each strip, `vmsgt.vi v0, v8, 0` marks the positive elements. `viota.m v16, v0` gives each element the number of marked elements below it, which for a marked element is its place in the packed output. Shifting left by 2 turns places into byte offsets for 4-byte integers, and a masked unordered indexed store, `vsuxei32.v`, writes each marked element to `out` plus its offset. `vcpop.m` counts the marked elements, and `out` moves on by that many integers.
>
> 2. The first strip holds `a[0]` to `a[3]` = 3, −1, 4, −1, so the mask is 1, 0, 1, 0 for elements 0 to 3. The running counts are 0, 1, 1, 2, and for the two marked elements, 0 and 2, they are 0 and 1. The byte offsets are therefore 0 and 4: the 3 goes to `out[0]` and the 4 to `out[1]`. `vcpop.m` gives 2, so `out` advances 8 bytes.
>
> 3. On QEMU the second strip is −5, 9, −2, 6 and keeps 9 and 6, and the last strip, 0 and −7, keeps nothing; a machine that splits the last six elements as 3 and 3 packs the same values. The routine returns 4 and `out` holds 3, 4, 9, 6.
>
>    <details><summary>Full program</summary>
>
>    ```asm title="compact.S"
>    # size_t compact(size_t n, const int *a, int *out)
>    # copies the positive a[i] to out, packed; returns how many
>            .text
>            .globl  compact
>    compact:
>            li         a6, 0                 # kept so far
>    loop:
>            vsetvli    t0, a0, e32, m1, ta, ma
>            vle32.v    v8, (a1)
>            vmsgt.vi   v0, v8, 0             # which to keep
>            vcpop.m    t2, v0                # how many in this strip
>            viota.m    v16, v0               # each kept element's place
>            vsll.vi    v16, v16, 2, v0.t     # places to byte offsets
>            vsuxei32.v v8, (a2), v16, v0.t   # scatter the kept ones
>            slli       t1, t0, 2
>            add        a1, a1, t1
>            slli       t3, t2, 2
>            add        a2, a2, t3            # out moves by the kept count
>            add        a6, a6, t2
>            sub        a0, a0, t0
>            bnez       a0, loop
>            mv         a0, a6
>            ret
>    ```
>
>    </details>

The masks of this chapter come back at once in [the next chapter](/rvv-reductions-widening-and-fixed-point#reductions): a reduction such as a sum over a vector can be masked too, and then it adds only the active elements.

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, version 20250508, chapter "V" Standard Extension for Vector Operations, version 1.0: mask register layout, vector masking, integer and floating-point compares, merge, mask instructions, unit-stride fault-only-first loads, and the strlen, strcpy and conditional examples.
