---
title: "The Vector Extension III: Strided, Indexed and Segment Loads and Stores"
slug: "rvv-strided-indexed-and-segment-access"
date: "2026-12-22"
updated: "2026-12-22"
description: "The vector loads and stores for data that is not laid out in one consecutive run: strided access for matrix columns, indexed gathers and scatters with their ordered and unordered forms, segment access for arrays of structures, whole-register moves for saving registers, and how vstart lets a vector access resume after a page fault."
tags: [riscv, rvv, vector-extension, strided-load, gather-scatter, segment-load, vstart, page-fault]
series: "riscv"
series_order: 14
teaches: [rvv-strided-access, rvv-indexed-access, rvv-ordered-vs-unordered-indexed, rvv-segment-access, rvv-whole-register-access, rvv-memory-traps-and-vstart]
mentions: [stride-and-gather-scatter, rvv-unit-stride-access, rvv-eew-and-emul, rvv-vstart]
prerequisites: [rvv-strip-mining-and-arithmetic]
merged_from: []
---

[The previous chapter](/rvv-strip-mining-and-arithmetic) moved data with unit-stride loads and stores, which read and write consecutive elements from a base address. Many loops walk memory differently. The elements of a matrix column lie one row apart, a table lookup reads wherever an index array points, and an image stored as red, green and blue bytes interleaves three arrays that a loop would rather have in three separate registers. The vector extension has an addressing mode for each case: strided, indexed and segment access.

This chapter teaches the three modes, then the whole-register loads and stores that save vector registers without looking at `vl` or `vtype`, and finally what happens when one of these instructions, which may touch many pages, takes a page fault halfway through its elements. The examples run on a machine with VLEN = 128.

**Prerequisites:** [unit-stride loads and the EEW and EMUL rule](/rvv-strip-mining-and-arithmetic#eew-emul) and [the strip-mining loop](/rvv-strip-mining-and-arithmetic#strip-mining-loop) from the previous chapter, [`vstart`](/rvv-vector-model#vstart) and [the tail policy](/rvv-vector-model#tail-mask) from the vector model, and [strides, memory banks and gathers in general](/data-level-parallelism#memory-banks) from the architecture series.

## Strided loads and stores {#strided}

C stores a two-dimensional array row by row. In `int m[4][4]` at address 1000, the element `m[r][c]` sits at $1000 + 16r + 4c$, because a row holds four integers of 4 bytes each. A row is consecutive, so a unit-stride load reads it. A column is spread out: `m[0][2]`, `m[1][2]`, `m[2][2]` and `m[3][2]` sit at 1008, 1024, 1040 and 1056, each 16 bytes after the one before. That fixed distance is the **stride**.

A strided load takes the stride from a second `x` register. In `vlse32.v vd, (rs1), rs2`, element $i$ comes from address $\texttt{rs1} + i \times \texttt{rs2}$. With 1008 in `rs1` and 16 in `rs2`, the load reads column 2 into four elements of `vd` (Figure 1). The strided store `vsse32.v vs3, (rs1), rs2` writes elements to the same addresses. As for unit-stride accesses, there is one load and one store per element width, `vlse8.v` to `vlse64.v` and `vsse8.v` to `vsse64.v`, the width comes from the opcode, and only elements below `vl` are accessed.

![A 4 by 4 matrix of 32-bit integers stored row by row from address 1000. Row 0 starts at 1000, row 1 at 1016, row 2 at 1032 and row 3 at 1048. The column-2 elements at 1008, 1024, 1040 and 1056 are highlighted, with an arrow of 16 bytes between each pair. Below, register v2 holds them as elements 0 to 3, element 0 on the right.](figures/strided.svg)

*Figure 1. `vlse32.v v2, (t1), t0` with `t1` = 1008 and `t0` = 16 reads column 2 of the matrix. Element $i$ comes from $1008 + 16i$.*

The stride is a number of bytes, whatever the element width. Treating it as a number of elements is the most common mistake with these instructions. A stride of 4 with `vlse32.v` reads four consecutive integers, which is the unit-stride pattern, and stepping by four integers needs a stride of 16.

The stride is the full 64-bit value of the register, so it can be negative or zero. A negative stride walks backwards: starting at `m[0][3]` with a stride of $-4$, the load reads row 0 from its last element to its first. A stride of zero reads the same address for every element, which copies one value into the whole register.

The kernel below does all four on a matrix with `m[r][c]` = $10(r+1) + (c+1)$, so that the tens digit of each value names its row and the units digit its column. It asks for 4 elements with `vsetivli`, which every implementation of the V extension grants, since VLEN is at least 128.

```asm id="strided-k"
# void strided(int out[4][4], const int m[4][4])
# four strided loads from the 4x4 matrix m, stored as the rows of out
        .text
        .globl  strided
strided:
        vsetivli zero, 4, e32, m1, ta, ma  # vl = 4 on any VLEN
        li       t0, 16                 # stride: one row is 16 bytes
        vlse32.v v1, (a1), t0           # column 0
        addi     t1, a1, 8              # &m[0][2]
        vlse32.v v2, (t1), t0           # column 2
        addi     t1, a1, 12             # &m[0][3]
        li       t2, -4
        vlse32.v v3, (t1), t2           # row 0, last element first
        addi     t1, a1, 20             # &m[1][1]
        vlse32.v v4, (t1), zero         # stride x0: one element, 4 times
        vse32.v  v1, (a0)
        addi     a0, a0, 16
        vse32.v  v2, (a0)
        addi     a0, a0, 16
        vse32.v  v3, (a0)
        addi     a0, a0, 16
        vse32.v  v4, (a0)
        ret
```

<details><summary>Full program</summary>

The C driver fills the matrix and prints the four rows that the kernel stores.

```c title="strided_main.c"
#include <stdio.h>

void strided(int out[4][4], const int m[4][4]);

int main(void) {
    static const char *name[4] = {
        "column 0", "column 2", "row 0 reversed", "m[1][1], stride 0",
    };
    int m[4][4], out[4][4];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            m[r][c] = 10 * (r + 1) + (c + 1);
    strided(out, m);
    for (int r = 0; r < 4; r++) {
        printf("%-18s", name[r]);
        for (int i = 0; i < 4; i++)
            printf("%4d", out[r][i]);
        printf("\n");
    }
    return 0;
}
```

</details>

```text id="strided-out"
column 0            11  21  31  41
column 2            13  23  33  43
row 0 reversed      14  13  12  11
m[1][1], stride 0   22  22  22  22
```

**Stride zero and devices.** The last load names `zero`, the assembler name of `x0`, as its stride register. With `x0`, an implementation may perform fewer memory accesses than there are active elements, for example one read whose value fills all four elements, and it may perform a different number of accesses each time the instruction runs. With any other register, even one that holds 0, it must perform one access per active element. Ordinary memory returns the same value either way. A device register may not: each read of a receive FIFO's data register removes one byte from the FIFO. Code that needs every access must keep the zero stride in a register other than `x0`, and a compiler must not replace such a register with `x0` on its own.

**No order among elements.** The element accesses of a strided load or store happen in no particular order relative to each other, and the same holds for unit-stride accesses. For elements at different addresses in ordinary memory, the order makes no difference to the result. A strided store with a stride of zero writes every element to the same address, and which element's value remains there is unspecified. The [ordering section](#ordering) shows the instruction to use when the order matters.

**Speed.** A unit-stride load of 4 integers touches one 16-byte block of memory. A strided load whose stride is at least the size of a cache line touches a different cache line for every element, and a large power-of-two stride sends every element to the same memory bank, the [bank conflict](/data-level-parallelism#memory-banks) of the architecture series. The instruction is correct for any stride, while its speed depends on the memory system.

<Quiz id="q1" />

<Quiz id="q2" />

## Indexed loads and stores: gather and scatter {#indexed}

A table lookup `out[i] = tab[idx[i]]` reads addresses that no single stride describes. An **indexed** load, also called a **gather**, takes one offset per element from a vector register. In `vluxei32.v vd, (rs1), vs2`, element $i$ comes from address $\texttt{rs1} + \texttt{vs2}[i]$. The indexed store, a **scatter**, is `vsuxei32.v vs3, (rs1), vs2`, which writes element $i$ of `vs3` to the same address. Three rules make these instructions precise.

**The offsets are bytes.** The index register holds byte offsets, as the stride register does. For a table of 32-bit integers, element index 3 must become offset 12, so a lookup shifts the indices left by 2 before it gathers. The specification chose bytes on purpose. If `vs2` holds pointers to objects and `rs1` holds the offset of a field inside each object, the same instruction loads that field from every object, and scaling by the element size would make this use impossible.

**Two widths.** The number in the mnemonic is the width of the offsets, and the data elements have width SEW from `vtype`. That is why the name says `ei32`, "element index 32", instead of `e32`. The data group has EMUL = LMUL, and the offset group has its own EMUL from the [rule of the previous chapter](/rvv-strip-mining-and-arithmetic#eew-emul), $(\text{EEW}/\text{SEW}) \times \text{LMUL}$ with the offset width as EEW. With SEW = 8 and LMUL = 1, `vluxei32.v` gathers bytes through 32-bit offsets, which fill $(32/8) \times 1 = 4$ registers. With SEW = 64 and LMUL = 4, `vluxei16.v` gathers 64-bit values through 16-bit offsets, which fit in $(16/64) \times 4 = 1$ register.

**Narrow offsets are zero-extended.** An offset narrower than 64 bits is zero-extended before the addition, so it never points below `rs1`. A 16-bit offset reaches at most 65535 bytes past the base and an 8-bit offset at most 255. A table of 32-bit integers larger than 64 KiB therefore needs 32-bit or 64-bit offsets. An offset width that the implementation does not support raises an illegal-instruction exception.

The lookup below uses a table of squares, `tab[i]` = $i^2$ for $i$ from 0 to 7, at address 2000 in the figure, and the indices 3, 0, 7, 3, 5 and 1. With `e32, m1` at VLEN = 128 a strip holds 4 elements, so the six lookups take two strips. Figure 2 follows the first one.

![A table of eight 32-bit squares in memory from address 2000: 0, 1, 4, 9, 16, 25, 36 and 49. The index register v1 holds 3, 0, 7 and 3. After a shift left by 2, v2 holds the byte offsets 12, 0, 28 and 12. Arrows go from each offset to the table entry at 2000 plus that offset: 2012 holds 9, 2000 holds 0, 2028 holds 49 and 2012 again holds 9. Register v3 receives 9, 0, 49 and 9, element 0 on the right.](figures/gather.svg)

*Figure 2. The first strip of the lookup. Indices become byte offsets, and `vluxei32.v v3, (a2), v2` reads the table at $2000 + \texttt{v2}[i]$. Two elements read the same entry.*

```asm id="lookup-k"
# void lookup(int *out, const int *idx, const int *tab, size_t n)
# out[i] = tab[idx[i]]: a gather through byte offsets
        .text
        .globl  lookup
lookup:
1:
        vsetvli    t0, a3, e32, m1, ta, ma
        vle32.v    v1, (a1)             # element indices
        vsll.vi    v2, v1, 2            # times 4: byte offsets
        vluxei32.v v3, (a2), v2         # v3[i] = tab at a2 + v2[i]
        vse32.v    v3, (a0)
        slli       t1, t0, 2            # 4 * vl bytes
        add        a1, a1, t1
        add        a0, a0, t1
        sub        a3, a3, t0
        bnez       a3, 1b
        ret
```

`vsll.vi v2, v1, 2` shifts every element of `v1` left by 2 bits, which multiplies it by 4. The gather itself is one instruction, and the rest is the [strip-mining loop](/rvv-strip-mining-and-arithmetic#strip-mining-loop) of the previous chapter. The output, shown after the next section, gives 9, 0, 49, 9, 25 and 1.

A gather is usually much slower than a unit-stride load of the same length. Every element has its own address, which may lie in a different cache line or a different page, so the hardware has to translate and fetch each one separately. Gathers earn their place by keeping the rest of a loop in vector form: the arithmetic on the gathered values still runs on whole registers.

<Quiz id="q3" />

## Ordered and unordered indexed access {#ordering}

The `u` in `vluxei32.v` stands for *unordered*. Each indexed instruction also has an ordered form, with `o` in its name: `vloxei8.v` to `vloxei64.v` for loads and `vsoxei8.v` to `vsoxei64.v` for stores. The two forms compute the same addresses and differ only in the order of the memory accesses.

- In an **unordered** indexed access, as in every unit-stride and strided access, the elements may be read or written in any order.
- In an **ordered** indexed access, the elements are accessed in element order: element 0 first, then element 1, and so on.

Between instructions the usual rules apply: vector loads and stores appear to execute in program order on their own hart and follow the [RISC-V memory model](/riscv-loads-stores-and-memory-ordering#rvwmo) as whole instructions, like scalar ones. A load after a store to the same address sees the stored value. The ordering question arises only inside one instruction, and in two situations.

**A scatter with repeated offsets.** If two elements of a scatter write the same address, the last write wins, and the order decides which write is last. With `vsoxei32.v` the higher-numbered element writes later, so its value remains. With `vsuxei32.v` the specification does not say which value remains, and either may.

The scatter in the program below writes 10, 20, 30, 40, 50 and 60 to `dst[idx[i]]` with the same indices as the lookup. Elements 0 and 3 both have index 3, so `dst[3]` is written twice in one instruction.

```text id="gather-out"
idx     = 3 0 7 3 5 1
gather  = 9 0 49 9 25 1
scatter = 20 60 0 40 0 50 0 30
```

<details><summary>Full program</summary>

The scatter kernel is the lookup loop with a second unit-stride load for the values and `vsoxei32.v` in place of the gather and the store. The driver prints the indices, the gathered values and the eight entries of `dst`, which start at zero.

```asm title="gather.S"
# void lookup(int *out, const int *idx, const int *tab, size_t n)
# out[i] = tab[idx[i]]: a gather through byte offsets
        .text
        .globl  lookup
lookup:
1:
        vsetvli    t0, a3, e32, m1, ta, ma
        vle32.v    v1, (a1)             # element indices
        vsll.vi    v2, v1, 2            # times 4: byte offsets
        vluxei32.v v3, (a2), v2         # v3[i] = tab at a2 + v2[i]
        vse32.v    v3, (a0)
        slli       t1, t0, 2            # 4 * vl bytes
        add        a1, a1, t1
        add        a0, a0, t1
        sub        a3, a3, t0
        bnez       a3, 1b
        ret

# void scatter(int *dst, const int *idx, const int *val, size_t n)
# dst[idx[i]] = val[i], in element order
        .globl  scatter
scatter:
1:
        vsetvli    t0, a3, e32, m1, ta, ma
        vle32.v    v1, (a1)             # element indices
        vsll.vi    v1, v1, 2            # byte offsets
        vle32.v    v2, (a2)             # values
        vsoxei32.v v2, (a0), v1         # ordered: a later element wins
        slli       t1, t0, 2
        add        a1, a1, t1
        add        a2, a2, t1
        sub        a3, a3, t0
        bnez       a3, 1b
        ret
```

```c title="gather_main.c"
#include <stddef.h>
#include <stdio.h>

void lookup(int *out, const int *idx, const int *tab, size_t n);
void scatter(int *dst, const int *idx, const int *val, size_t n);

static void show(const char *name, const int *a, int n) {
    printf("%-8s=", name);
    for (int i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void) {
    enum { N = 6, T = 8 };
    int tab[T], idx[N] = {3, 0, 7, 3, 5, 1}, out[N];
    int val[N] = {10, 20, 30, 40, 50, 60}, dst[T] = {0};
    for (int i = 0; i < T; i++)
        tab[i] = i * i;
    lookup(out, idx, tab, N);
    scatter(dst, idx, val, N);
    show("idx", idx, N);
    show("gather", out, N);
    show("scatter", dst, T);
    return 0;
}
```

</details>

`dst[3]` holds 40, the value of element 3, as the ordered store guarantees. Entries 2, 4 and 6 keep their 0 because no index points at them. Strip boundaries do not change the result: the two strips are two instructions, and instructions are ordered anyway.

**Device memory.** Device registers live in regions that the platform marks as strongly ordered I/O, where each access may have a side effect and the order of accesses is part of the protocol. In such a region an unordered instruction may start its element accesses in any order. Code that drives a device with vector accesses uses the ordered indexed forms, which access the elements in element order.

For a gather from ordinary memory that no other hart is writing, the order of the reads cannot change the values, and the unordered form gives the same result with more freedom for the hardware. Unordered is therefore the default choice, and ordered is for repeated store addresses and for devices.

> [!DEEPER] Going deeper: why the ordered form is spelled with an o
>
> In drafts of the vector extension before version 1.0, the indexed store was spelled `vsxei` and it was ordered. The ratified extension added the `u` and `o` letters. The old spelling names the encoding that is now `vsoxei`, and the specification allows tools to keep it as an alias during the transition, so a bare `vsxei` in old code means the ordered store.

<Quiz id="q4" />

## Segment loads and stores {#segment}

Programs often store records one after another, an *array of structures*. An RGB image is an array of 3-byte pixels: red, green, blue, red, green, blue, and so on. A vector loop wants the opposite layout, a *structure of arrays*, with all the reds in one register, all the greens in another and all the blues in a third. A **segment** load does that conversion while it loads.

In `vlseg3e8.v v8, (a0)`, memory is a sequence of segments of 3 fields of 8 bits each, and segment $i$ starts at $\texttt{a0} + 3i$. Field 0 of segment $i$ goes to element $i$ of `v8`, field 1 to element $i$ of `v9`, and field 2 to element $i$ of `v10`. The fields go to consecutively numbered registers, or register groups when EMUL is greater than 1, starting with the one named in the instruction. Figure 3 shows the first 4 pixels.

![Twelve bytes of memory hold four RGB pixels, R0 G0 B0 R1 G1 B1 R2 G2 B2 R3 G3 B3, from address a0. Arrows take every red byte into register v8, every green byte into v9 and every blue byte into v10. Each register holds pixels 0 to 3 as elements 0 to 3, element 0 on the right.](figures/segment.svg)

*Figure 3. `vlseg3e8.v v8, (a0)` with `vl` = 4. Four segments of three bytes become one register per field.*

The general forms are `vlseg<nf>e<eew>.v` for loads and `vsseg<nf>e<eew>.v` for stores, with the number of fields from 2 to 8 and the field width as EEW. `vl` counts segments: with `vl` = 4, the load above moves 4 pixels, 12 bytes. A segment store does the reverse and interleaves registers into memory. Masking also works per segment: a masked-off segment has none of its fields accessed.

The kernel below converts 12 pixels. It loads them with `vlseg3e8.v`, computes a grey level $R/4 + G/2 + B/4$ with right shifts and adds, and writes the grey bytes with a unit-stride store. It then copies blue, green and red into `v16`, `v17` and `v18` and stores them with `vsseg3e8.v`, which turns RGB into BGR, the byte order some image formats use. `vmv.v.v` copies a vector register element by element. The grey level cannot overflow 8 bits, because the three terms are at most 63, 127 and 63, and their sum is at most 253.

```asm id="rgb-k"
# void rgb(uint8_t *grey, uint8_t *bgr, const uint8_t *px, size_t n)
        .text
        .globl  rgb
rgb:
        vsetvli    t0, a3, e8, m1, ta, ma  # vl pixels
        vlseg3e8.v v8, (a2)             # v8 = R, v9 = G, v10 = B
        vsrl.vi    v12, v8, 2           # R/4
        vsrl.vi    v13, v9, 1           # G/2
        vsrl.vi    v14, v10, 2          # B/4
        vadd.vv    v12, v12, v13
        vadd.vv    v12, v12, v14        # grey = R/4 + G/2 + B/4
        vse8.v     v12, (a0)
        vmv.v.v    v16, v10             # B, G, R into v16, v17, v18
        vmv.v.v    v17, v9
        vmv.v.v    v18, v8
        vsseg3e8.v v16, (a1)            # stored as B G R B G R ...
        add        a0, a0, t0           # 1 byte per grey pixel
        slli       t1, t0, 1
        add        t1, t1, t0           # 3 bytes per colour pixel
        add        a1, a1, t1
        add        a2, a2, t1
        sub        a3, a3, t0
        bnez       a3, rgb
        ret
```

<details><summary>Full program</summary>

The pixels are pure red, green, blue, white, black and mid grey, followed by six mixed colours. The driver compares every grey value and every BGR pixel with a scalar computation.

```c title="rgb_main.c"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

void rgb(uint8_t *grey, uint8_t *bgr, const uint8_t *px, size_t n);

enum { N = 12 };
static const uint8_t px[3 * N] = {
    255, 0, 0,     0, 255, 0,     0, 0, 255,     255, 255, 255,
    0, 0, 0,       128, 128, 128, 200, 100, 40,  40, 100, 200,
    12, 34, 56,    90, 180, 60,   250, 200, 150, 16, 32, 64,
};

int main(void) {
    uint8_t grey[N], bgr[3 * N];
    int same = 0;
    rgb(grey, bgr, px, N);
    for (int i = 0; i < N; i++) {
        const uint8_t *p = &px[3 * i], *q = &bgr[3 * i];
        same += grey[i] == p[0] / 4 + p[1] / 2 + p[2] / 4 &&
                q[0] == p[2] && q[1] == p[1] && q[2] == p[0];
    }
    printf("grey =");
    for (int i = 0; i < N; i++)
        printf(" %d", grey[i]);
    printf("\nbgr  = (%d,%d,%d) (%d,%d,%d) (%d,%d,%d) ...\n", bgr[0], bgr[1],
           bgr[2], bgr[3], bgr[4], bgr[5], bgr[6], bgr[7], bgr[8]);
    printf("%d of %d pixels agree with a scalar loop\n", same, N);
    return 0;
}
```

</details>

```text id="rgb-out"
grey = 63 127 63 253 0 128 110 110 34 127 199 36
bgr  = (0,0,255) (0,255,0) (255,0,0) ...
12 of 12 pixels agree with a scalar loop
```

At VLEN = 128, `e8, m1` gives VLMAX = 16, so all 12 pixels fit in one strip. The pointer to the colour pixels advances by $3 \times \texttt{vl}$ bytes per strip, because `vl` counts pixels.

Three rules limit the register numbers.

- **At most 8 registers.** The number of fields times EMUL must be at most 8, otherwise the encoding is reserved. Here $3 \times 1 = 3$. Under `e32, m2`, `vlseg4e32.v` uses $4 \times 2 = 8$ registers and is legal, while `vlseg3e32.v` under `e32, m4` would need 12 and is reserved. Eight registers are a quarter of the register file, the same as one group at LMUL = 8.
- **Aligned fields.** Each field is a register group with the usual alignment for its EMUL. With EMUL = 2 and four fields, each field starts at an even register, for example `v8`, `v10`, `v12` and `v14`.
- **Not past v31.** If the fields would run past `v31`, the encoding is reserved. `vlseg4e8.v v30, (a0)` under `e8, m1` would need `v30` to `v33`.

**Strided and indexed segments.** A segment does not have to follow the previous one directly. `vlsseg2e32.v v4, (a0), a1` loads two 32-bit fields from each segment at $\texttt{a0} + i \times \texttt{a1}$, for example the `x` and `y` members at the start of 16-byte records, with 16 in `a1`. `vluxseg2ei32.v v4, (a0), v2` loads segment $i$ from $\texttt{a0} + \texttt{v2}[i]$, which picks key and value pairs out of a hash table through a vector of offsets. The ordered form `vloxseg` accesses the segments in element order, but even there the fields within one segment are accessed in no particular order. For an indexed segment load, the destination registers must not overlap the offset register group; otherwise the encoding is reserved.

The segment load gives the same register contents as three strided loads with a stride of 3 bytes, starting at `a0`, `a0` + 1 and `a0` + 2. The single instruction tells the hardware that whole segments are wanted, so it can fetch each 3-byte segment once and split it, instead of walking memory three times.

<Quiz id="q5" />

## Whole-register loads and stores {#whole-register}

Every vector load and store so far depends on `vl` and `vtype`. Some code has to save and restore vector registers without knowing either: a compiler that runs out of registers and spills one to the stack, a function that receives a vector argument, an interrupt handler, and an operating system that switches between threads. For them the extension has instructions that move whole registers.

`vl1re32.v v2, (a0)` loads all of `v2`, VLEN bits, from the address in `a0`, whatever `vl` and `vtype` say. The count in the mnemonic can be 1, 2, 4 or 8: `vl4re32.v v4, (a0)` loads `v4` to `v7`, $4 \times \text{VLEN}$ bits. The stores are `vs1r.v`, `vs2r.v`, `vs4r.v` and `vs8r.v`. Like register groups, the register number must be a multiple of the count, so `vl4re32.v v4` is legal and `vl4re32.v v6` is reserved, and a count of 3 does not exist. The lowest-numbered register goes to the lowest addresses.

The specification describes these instructions as unit-stride accesses with an effective vector length
$$
\text{evl} = \frac{\text{count} \times \text{VLEN}}{\text{EEW}}.
$$
At VLEN = 128, `vl1re32.v` moves 4 elements of 32 bits and `vl2re8.v` moves 32 bytes. The EEW in a load's name changes nothing about which bytes arrive, because a register holds its bytes in the same order as memory. It is a hint that the register will next be used with that element width, which helps hardware that stores data internally by width. `vl1r.v` is accepted as another name for `vl1re8.v`, and the stores carry no EEW at all.

Two practical details follow. A buffer for one register must be `vlenb` bytes, read from the CSR at run time, because the code may run on any VLEN. And an implementation may raise an address-misaligned exception if the address is not a multiple of the EEW in bytes, so spill slots are aligned. A context switch saves all 32 registers with four `vs8r.v` instructions; [the chapter on vector state](/rvv-permutations-and-vector-state#state-cost) counts what that costs.

<Quiz id="q6" />

## Traps in the middle of a vector access {#traps}

A strided load with a stride of 4096 bytes touches a different 4 KiB page with every element, and a gather may touch as many pages as it has elements. Under demand paging any of those pages may be absent, and the operating system learns that only when an access to it faults. If a vector instruction could only complete or fail as a whole, the system would have to make all of its pages present at the same time before it could finish, which is hard to guarantee. The vector extension instead lets an instruction stop at an element and resume there later. The [`vstart` CSR](/rvv-vector-model#vstart) holds the place.

**On a trap.** When a vector instruction takes a trap, the exception program counter (`sepc` when the trap goes to supervisor mode) points at the vector instruction itself, and `vstart` holds the index of the element on which the trap was taken. The trap handler deals with the cause and returns to the same instruction.

**On every execution.** Every vector instruction starts at element `vstart`. Elements below it are [*prestart* elements](/rvv-vector-model#tail-mask): they raise no exceptions and are not updated. When the instruction completes, it sets `vstart` back to 0. In ordinary code `vstart` is 0, so the instruction starts at element 0.

Take `vle32.v v2, (a1)` under `e32, m2`, so the destination is the group `v2`–`v3`, with `vl` = 8 and `a1` = 4076, near the end of a mapped 4 KiB page that ends at byte 4095. Elements 0 to 4 occupy bytes 4076 to 4095. Element 5 starts at 4096, on the next page, which is not mapped yet (Figure 4).

1. Elements 0 to 4 load. Element 5 causes a load page fault, [exception code 13](/riscv-trap-causes#cause-codes), with the faulting address 4096 in `stval`. The trap writes the address of the `vle32.v` to `sepc` and 5 to `vstart`.
2. The [page-fault handler](/riscv-satp-tlb-and-page-faults#page-faults) maps the page and returns with `sret`.
3. The `vle32.v` runs again. Elements 0 to 4 are prestart elements, so the instruction leaves them alone and does not access their addresses. It loads elements 5, 6 and 7 and resets `vstart` to 0.

![A row of eight 32-bit elements, 0 to 7, of a load starting at address 4076. Elements 0 to 4 lie on a mapped page that ends at byte 4095; elements 5 to 7 lie on the next page, starting at 4096, which is not mapped. Three steps run left to right below. Step 1: elements 0 to 4 are loaded and element 5 faults, so sepc points at the vle32.v and vstart is 5. Step 2: the handler maps the page and executes sret. Step 3: the vle32.v runs again from element 5, loads elements 5 to 7, and vstart returns to 0.](figures/vstart.svg)

*Figure 4. A page fault at element 5 of an 8-element load. `vstart` records the element, and the second execution starts there.*

**Precise traps.** The V extension requires precise traps. At the trap, every older instruction has completed, no newer instruction has changed any state, and every element below `vstart` has its final result. For elements at or above `vstart` the specification allows one relaxation: they may already have been updated, provided that running the instruction again from `vstart` overwrites them with the correct values. A load may therefore have written elements 6 and 7 of a register before it reports a fault on element 5, if they were available, and the restart writes them again.

**Stores.** Stores follow the same rule with one exception. In ordinary memory, where writing the same value twice is harmless, a store may have written elements past the faulting one. In device memory, where each write can have an effect, it must not have written the faulting element or any later one. This holds even for unordered indexed stores, whose elements may be written in any order: the trap still reports one element in `vstart`, and every element below it has been written.

**Segments.** For segment instructions `vstart` counts whole segments. If a trap hits in the middle of a segment, the implementation may already have accessed some of that segment's fields, and the restart repeats the segment. This is why an indexed segment load may not overwrite its own offsets: the restart must find them intact.

**Whole-register instructions.** They write no element if `vstart` is at least their evl, where other instructions use `vl`.

### Watching vstart from user code {#vstart-demo}

`vstart` is a CSR that unprivileged code can read and write, so a program can set it by hand and watch an instruction begin in the middle, as `policy.c` did for an add in the [vector model](/rvv-vector-model#vstart). The program below first runs the whole-register instructions of the previous section under `vl` = 2, then writes 2 to `vstart` and runs an ordinary `vle32.v` with `vl` = 4. It sets `tu, mu`, the undisturbed policies, so that nothing outside the accessed elements may change.

```asm id="vstate-k"
# long vstate(int *out, const int *a, const int *b)
# whole-register store and load under vl = 2, then a load from vstart = 2
        .text
        .globl  vstate
vstate:
        vsetivli  zero, 4, e32, m1, tu, mu  # vl = 4
        vle32.v   v1, (a1)              # v1 = a[0..3]
        vsetivli  zero, 2, e32, m1, tu, mu  # vl = 2 from here on
        vs1r.v    v1, (a0)              # stores all of v1 anyway
        vl1re32.v v2, (a2)              # loads all of v2: b[0..3]
        addi      a0, a0, 16
        vs1r.v    v2, (a0)
        vsetivli  zero, 4, e32, m1, tu, mu  # vl = 4, vstart = 0
        li        t0, 2
        csrw      vstart, t0            # begin at element 2
        vle32.v   v2, (a1)              # elements 2 and 3 only
        csrr      t1, vstart            # reset to 0 by the load
        addi      a0, a0, 16
        vse32.v   v2, (a0)
        mv        a0, t1
        ret
```

<details><summary>Full program</summary>

The driver passes `a` = 1, 2, 3, 4 and `b` = 50, 60, 70, 80 and prints the three 4-element results the kernel stores, after reading `vlenb`.

```c title="vstate_main.c"
#include <stdio.h>

long vstate(int *out, const int *a, const int *b);

static void show(const char *what, const int *v) {
    printf("%-26s %d %d %d %d\n", what, v[0], v[1], v[2], v[3]);
}

int main(void) {
    unsigned long vlenb;
    __asm__ volatile("csrr %0, vlenb" : "=r"(vlenb));
    int a[4] = {1, 2, 3, 4}, b[4] = {50, 60, 70, 80}, out[12];
    long vs = vstate(out, a, b);
    printf("vlenb = %lu bytes\n", vlenb);
    show("vs1r.v v1, vl = 2:", out);
    show("vl1re32.v v2, vl = 2:", out + 4);
    show("vle32.v v2 from vstart 2:", out + 8);
    printf("vstart afterwards = %ld\n", vs);
    return 0;
}
```

</details>

```text id="vstate-out"
vlenb = 16 bytes
vs1r.v v1, vl = 2:         1 2 3 4
vl1re32.v v2, vl = 2:      50 60 70 80
vle32.v v2 from vstart 2:  50 60 3 4
vstart afterwards = 0
```

With `vl` = 2, the whole-register store still writes all 16 bytes of `v1` and the whole-register load still fills all of `v2`. The `vle32.v` that starts at element 2 keeps 50 and 60 from the earlier load in elements 0 and 1, loads 3 and 4 into elements 2 and 3, and leaves `vstart` at 0.

The [vector model chapter](/rvv-vector-model#vstart) explained why `vstart` is writable from user code and why application code leaves it alone: a non-zero `vstart` may make an instruction much slower, and an implementation may raise an illegal-instruction exception for a `vstart` value that it would never produce itself for that instruction. QEMU accepts it for loads, as the run shows. `vstart` also has only as many writable bits as the largest element index needs. That index is VLEN − 1, reached with SEW = 8 and LMUL = 8, so at VLEN = 128 `vstart` holds the indices 0 to 127 in 7 bits.

> [!DEEPER] Going deeper: other ways to restart a long instruction
>
> The specification credits the idea of a start-index register to the IBM 3090 vector facility. Without one, an implementation would have to guarantee that an entire vector instruction completes without a trap, which is very hard for gathers and strided accesses under demand paging. x86 took a different route for its AVX2 gathers: as elements arrive, the instruction clears their bits in the mask register, so a gather that faults can be executed again and fetches only the elements whose bits are still set, as the [architecture chapter](/data-level-parallelism#multimedia-simd) describes. RISC-V keeps the progress in one CSR shared by all vector instructions, which works for unmasked instructions too and costs no register.
>
> The specification also defines imprecise traps, for embedded cores that only need to report a fatal error, and mentions selectable and swappable trap modes. None of these exists in the current standard extensions; the V extension and all the embedded Zve subsets have precise traps.

<Quiz id="q7" />

## Exercise: a transpose with strided stores {#exercise}

**Problem.** Write a kernel that transposes the 4 × 4 integer matrix `m` into `t`, so that `t[c][r]` = `m[r][c]`, using unit-stride loads and strided stores. What stride does the store need, and how far does each pointer move per row? With `m[r][c]` = $10(r+1) + (c+1)$ as before, what is row 0 of `t`?

> [!SOLUTION] Show solution
>
> 1. Row $r$ of `m` is consecutive, so `vle32.v` loads it with `vl` = 4. It must become column $r$ of `t`, whose elements lie one row of `t` apart, 16 bytes, so the store is `vsse32.v` with 16 in the stride register.
>
> 2. After each row, the source pointer moves 16 bytes to the next row of `m`, and the destination pointer moves 4 bytes to the next column of `t`. The loop runs 4 times.
>
>    <details><summary>Full program</summary>
>
>    ```asm id="ex-k"
>    # void transpose(int t[4][4], const int m[4][4])
>    # row r of m becomes column r of t
>            .text
>            .globl  transpose
>    transpose:
>            vsetivli zero, 4, e32, m1, ta, ma  # 4 ints per row
>            li       t0, 16                 # stride: one row of t
>            li       t2, 4                  # rows left
>    1:
>            vle32.v  v1, (a1)               # row r of m
>            vsse32.v v1, (a0), t0           # column r of t
>            addi     a1, a1, 16             # next row of m
>            addi     a0, a0, 4              # next column of t
>            addi     t2, t2, -1
>            bnez     t2, 1b
>            ret
>    ```
>
>    </details>
>
> 3. Row 0 of `t` is column 0 of `m`: 11, 21, 31 and 41, the same values the strided load gave at the start of the chapter. Run against a scalar transpose, the kernel agrees on all 16 elements.
>
> The kernel could instead load columns with `vlse32.v` and store rows with `vse32.v`. Both versions make 4 strided accesses, so neither saves work on this matrix.

Not every vector loop knows in advance how far it may read. A loop that scans a string up to its terminating zero cannot know where the string ends, and a load past the end could fault on a page the string never touches. [The next chapter](/rvv-masks-and-fault-only-first) adds masks and a load that shortens `vl` at a fault instead of trapping.

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, version 20250508, chapter "V" Standard Extension for Vector Operations, version 1.0: vector loads and stores, the memory consistency model for vector instructions, and exception handling.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, version 20250508, for the exception codes.
