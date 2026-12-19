---
title: "The Vector Extension VI: Slides, Gathers, Compress and the Cost of Vector State"
slug: "rvv-permutations-and-vector-state"
date: "2026-12-22"
updated: "2026-12-22"
description: "The vector permutation instructions move elements to new positions: scalar moves, slides, register gathers, compress and whole-register moves. The chapter then follows the vector registers into the operating system, through mstatus.VS, lazy enabling and the cost of a context switch as VLEN grows."
tags: [riscv, rvv, vector-extension, permutation, vrgather, vcompress, mstatus, context-switch]
series: "riscv"
series_order: 17
teaches: [rvv-scalar-moves, rvv-slides, rvv-register-gather, rvv-compress, rvv-whole-register-moves, mstatus-vs-vector-state, vector-context-switch-cost]
mentions: [mstatus-fs-and-fp-state, context-switch-steps, rvv-whole-register-access, rvv-register-state]
prerequisites: [rvv-reductions-widening-and-fixed-point]
merged_from: []
---

Almost every vector instruction in the earlier chapters works lane by lane: element $i$ of the result comes from element $i$ of the sources, or from memory. Many algorithms need an element to change its position instead. Reversing an array, combining each sample of a signal with its neighbour, keeping only the elements that pass a test and taking one value out of a register all move data between lanes. The vector extension has a small family of **permutation instructions** for this, and the first half of the chapter goes through them from the simplest to the most general: scalar moves, slides, register gathers, compress and whole-register moves.

The second half is about a cost that every program pays indirectly. Thirty-two vector registers of VLEN bits are a lot of state, and an operating system that switches between programs must save and restore that state. A two-bit field in `mstatus`, called VS, tells the operating system when the work is needed, and Linux builds its vector policy on it.

**Prerequisites:** [the vector model](/rvv-vector-model) for VLEN, SEW, LMUL, VLMAX and [the tail policy](/rvv-vector-model#tail-mask), [masks](/rvv-masks-and-fault-only-first) for [compares into `v0`](/rvv-masks-and-fault-only-first#compares), [`vid.v`](/rvv-masks-and-fault-only-first#vid-viota-vmerge) and [`vcpop.m`](/rvv-masks-and-fault-only-first#mask-instructions), and [reductions](/rvv-reductions-widening-and-fixed-point#reductions), which leave their result in element 0.

The examples run on a machine with VLEN = 128 unless a section says otherwise, so `e16, m1` gives VLMAX $= 128/16 = 8$ and `e32, m1` gives VLMAX $= 128/32 = 4$.

## Scalar moves {#scalar-moves}

A reduction leaves its result in element 0 of a vector register, and a loop that needs the result as an ordinary number has to move it into an `x` or `f` register. The other direction is common too, because a reduction takes its starting value from element 0. Four instructions move one value between element 0 and a scalar register.

- `vmv.x.s rd, vs2` copies element 0 of `vs2` into the integer register `rd`.
- `vmv.s.x vd, rs1` copies the integer register `rs1` into element 0 of `vd`.
- `vfmv.f.s rd, vs2` and `vfmv.s.f vd, rs1` do the same with a floating-point register.

These instructions ignore LMUL. Element 0 always sits in the register named, whatever the size of the group.

The widths rarely match, so the rules for them matter. When SEW is smaller than XLEN = 64, `vmv.x.s` sign-extends the element. Take SEW = 8 and an element holding the byte 11111010, which is 250 read as unsigned and $250 - 256 = -6$ read as signed. `vmv.x.s` puts $-6$ into `a0`. A program that meant the unsigned value adds `andi a0, a0, 255` to get 250 back. In the other direction `vmv.s.x` keeps only the low SEW bits of the scalar, so writing 250 and reading it back at SEW = 8 gives $-6$. The program in the next section does exactly that.

Two edge cases come up in interviews. `vmv.x.s` reads element 0 even when `vl` = 0, since it writes no vector elements that could be skipped. `vmv.s.x` writes element 0 only when `vl` is at least 1, and with `vl` = 0 it changes nothing; the elements above element 0 are tail elements and follow the tail policy. Neither instruction can be masked, and their masked encodings are reserved.

<Quiz id="q1" />

## Slides {#slides}

A filter that adds each sample to the one before it needs the same data a second time, shifted by one element. A **slide** moves every element of a register group up or down by an offset.

- `vslideup.vx vd, vs2, rs1` writes $\texttt{vd}[i + \text{OFFSET}] = \texttt{vs2}[i]$, with OFFSET taken from `rs1`. The form `vslideup.vi` takes it from a 5-bit unsigned immediate, 0 to 31.
- `vslidedown.vx vd, vs2, rs1` (and `.vi`) writes $\texttt{vd}[i] = \texttt{vs2}[i + \text{OFFSET}]$.
- `vslide1up.vx vd, vs2, rs1` slides up by one element and puts the scalar `rs1` into element 0. `vslide1down.vx` slides down by one and puts the scalar into element `vl` $- 1$. The forms `vfslide1up.vf` and `vfslide1down.vf` take the scalar from an `f` register.

The interesting question is what fills the positions that the slide empties. Figure 1 shows a slide by 2 in each direction with VLMAX = 8 and `vl` = 8, the source `v16` holding 10, 20, ..., 80. Sliding up, elements 2 to 7 of the destination receive 10 to 60. The values 70 and 80 have nowhere to go, because the destination ends at element `vl` $- 1$, and elements 0 and 1 keep whatever they held before. Sliding down, elements 0 to 5 receive 30 to 80, and elements 6 and 7 would come from source elements 8 and 9. Those lie beyond VLMAX, and a slide down reads 0 for every source index at or beyond VLMAX.

![Three rows of eight 16-bit elements, element 0 on the right. The source v16 holds 10, 20, 30, 40, 50, 60, 70 and 80 in elements 0 to 7. After vslideup.vi v8, v16, 2, elements 2 to 7 of v8 hold 10 to 60 and elements 0 and 1 keep their old value, -1. After vslidedown.vi v9, v16, 2, elements 0 to 5 of v9 hold 30 to 80 and elements 6 and 7 hold 0, because they would read source elements 8 and 9, beyond VLMAX.](figures/slides.svg)

*Figure 1. A slide up and a slide down by 2 with VLMAX = 8. Shaded elements are not taken from the source.*

The kernel below tries every permutation instruction of this chapter on the same eight elements and stores one result per register. It first fills `v8` to `v15` with $-1$ by one `vmv.v.i` at LMUL = 8, so that elements an instruction leaves alone stand out. At VLEN = 128 each register holds eight 16-bit elements, so the single whole-register store `vs8r.v` writes the eight rows to memory. The last three instructions are the scalar-move test of the previous section.

```asm id="perm-kernel"
perm:                                   # a0 = out, a1 = src, a2 = idx
        vsetvli  t0, zero, e16, m8, ta, ma
        vmv.v.i  v8, -1                 # v8 to v15: every element -1
        vsetivli zero, 8, e16, m1, tu, ma   # vl = 8 = VLMAX here
        vle16.v  v16, (a1)              # 10 20 30 40 50 60 70 80
        vle16.v  v17, (a2)              # 7 6 5 4 3 2 1 9
        vslideup.vi    v8, v16, 2       # v8[i+2] = v16[i]
        vslidedown.vi  v9, v16, 2       # v9[i] = v16[i+2]
        li       t1, 5
        vslide1up.vx   v11, v16, t1     # 5, then v16[0] to v16[6]
        li       t1, 99
        vslide1down.vx v12, v16, t1     # v16[1] to v16[7], then 99
        vrgather.vv    v13, v16, v17    # v13[i] = v16[v17[i]]
        vrgather.vi    v14, v16, 3      # v16[3] in every element
        vsetivli zero, 6, e16, m1, tu, ma
        vslidedown.vi  v10, v16, 2      # vl = 6: elements 0 to 5
        vsetivli zero, 2, e16, m1, tu, ma
        vmv1r.v  v15, v16               # all of v16, whatever vl is
        vs8r.v   v8, (a0)               # store v8 to v15: 8 rows
        li       t1, 250
        vsetivli zero, 1, e8, m1, ta, ma
        vmv.s.x  v1, t1                 # element 0 = low byte of 250
        vmv.x.s  a0, v1                 # read it back, sign-extended
        ret
```

<details><summary>Full program</summary>

The C driver passes the eight source values and the index vector, then prints each row with element 0 first, the reverse of the figures.

```c title="perm_main.c"
#include <stdio.h>

long perm(short *out, const short *src, const short *idx);

static const char *name[8] = {
    "vslideup.vi 2   ", "vslidedown.vi 2 ", "slidedown, vl=6 ",
    "vslide1up.vx 5  ", "vslide1down 99  ", "vrgather.vv     ",
    "vrgather.vi 3   ", "vmv1r.v, vl=2   ",
};

int main(void) {
    short src[8] = {10, 20, 30, 40, 50, 60, 70, 80};
    short idx[8] = {7, 6, 5, 4, 3, 2, 1, 9};
    short out[8][8];
    long s = perm(&out[0][0], src, idx);
    for (int r = 0; r < 8; r++) {
        printf("%s", name[r]);
        for (int i = 0; i < 8; i++)
            printf("%4d", out[r][i]);
        printf("\n");
    }
    printf("vmv.s.x 250 at e8, then vmv.x.s: %ld\n", s);
    return 0;
}
```

</details>

Under QEMU with VLEN = 128 the program prints the rows below, element 0 on the left.

```text id="perm-out"
vslideup.vi 2     -1  -1  10  20  30  40  50  60
vslidedown.vi 2   30  40  50  60  70  80   0   0
slidedown, vl=6   30  40  50  60  70  80  -1  -1
vslide1up.vx 5     5  10  20  30  40  50  60  70
vslide1down 99    20  30  40  50  60  70  80  99
vrgather.vv       80  70  60  50  40  30  20   0
vrgather.vi 3     40  40  40  40  40  40  40  40
vmv1r.v, vl=2     10  20  30  40  50  60  70  80
vmv.s.x 250 at e8, then vmv.x.s: -6
```

The first two rows are Figure 1. The $-1$ at the start of the first row is the main point about `vslideup`: the elements below OFFSET are left unchanged. A common mistake is to assume that a slide up fills them with zeros. Code that needs zeros there writes them first, or uses `vslide1up` to insert a known value.

The third row ran with `vl` = 6 and still contains 70 and 80, which come from elements 6 and 7 of `v16`, beyond `vl`. The vector length limits which destination elements are written; a slide may read any source element below VLMAX. Elements 6 and 7 of the destination are tail elements, and under the `tu` policy they kept their $-1$.

The precise rules follow from this picture. With $\text{OFFSET}$ the slide amount, `vslideup` writes destination elements $i$ with $\text{OFFSET} \le i < \texttt{vl}$ (and $i \ge$ `vstart`), so with OFFSET $\ge$ `vl` it writes nothing. The offset in a register is a full 64-bit unsigned number and is not reduced to SEW bits. Slides can be masked, mask bit $i$ deciding whether destination element $i$ is written.

**Why `vslideup` forbids overlap.** The destination of `vslideup` and `vslide1up` must not overlap the source group, or the encoding is reserved. A slide up writes each element at a higher index than the one it reads. Done in place from element 0 upwards, `vd[2] = vs2[0]` would overwrite element 2 before element 4 reads it. The rule also lets a trapped slide restart at a nonzero `vstart`, since its source is still intact. A slide down reads ahead of where it writes, so it has no such restriction.

> [!DEEPER] Going deeper: a prefix sum with three slides
>
> A running total $s_i = x_0 + \dots + x_i$ looks sequential, but slides compute it in $\log_2 \text{vl}$ steps. In step $k$, fill a spare register with zeros, slide the current vector up by $2^k$ into it, and add it to the current vector. For $x = 1, 2, \dots, 8$ the three steps, with offsets 1, 2 and 4, give
>
> $$
> \begin{aligned}
> &1, 3, 5, 7, 9, 11, 13, 15,\\
> &1, 3, 6, 10, 14, 18, 22, 26,\\
> &1, 3, 6, 10, 15, 21, 28, 36.
> \end{aligned}
> $$
>
> The zero fill matters, and it must be repeated in every step: because `vslideup` leaves the low elements unchanged, they must hold 0 for the add to leave the first elements alone, and the previous step has written some of them. The specification notes that slides can be implemented far more cheaply than a general gather, and that some machines are faster for power-of-two offsets, which are the only ones this algorithm uses.

<Quiz id="q2" />

## Register gather {#gather}

Slides move every element by the same distance. A general permutation, such as a reversal, a table lookup inside a register or a fixed shuffle, needs each element to come from its own position. The **register gather**, the in-register counterpart of the [indexed load](/rvv-strided-indexed-and-segment-access#indexed), takes the positions from a second vector:

$$
\texttt{vd}[i] = \texttt{vs2}\big[\texttt{vs1}[i]\big]
$$

for every index $\texttt{vs1}[i]$ below VLMAX, and $\texttt{vd}[i] = 0$ when $\texttt{vs1}[i] \ge \text{VLMAX}$. This is `vrgather.vv vd, vs2, vs1`. The indices in `vs1` are unsigned and SEW bits wide. Any source element below VLMAX can be read, whatever `vl` is, and an index at or beyond VLMAX gives 0. It does not wrap around and it does not leave the element unchanged. The forms `vrgather.vx` and `vrgather.vi` use one index for every element, which copies a single element into the whole register, a **splat** or broadcast. The destination must not overlap either source.

Figure 2 follows the sixth and seventh rows of the output. The index vector holds 7, 6, 5, 4, 3, 2, 1 and 9, so elements 0 to 6 of the result are 80 down to 20. Element 7 has the index 9, which is at least VLMAX = 8, so it is 0. `vrgather.vi v14, v16, 3` puts element 3, the value 40, into all eight elements.

![Three rows of eight elements, element 0 on the right. The data register v16 holds 10 to 80 in elements 0 to 7. The index register v17 holds 7, 6, 5, 4, 3, 2, 1 and 9 in elements 0 to 7. The result v13 holds 80, 70, 60, 50, 40, 30 and 20 in elements 0 to 6 and 0 in element 7, where the index 9 is marked as at least VLMAX, giving 0.](figures/gather.svg)

*Figure 2. `vrgather.vv v13, v16, v17` with VLMAX = 8. The index 9 is out of range, so element 7 of the result is 0.*

The zero comes from VLMAX, a property of the machine, while `vl` plays no part in it. On a machine with VLEN = 256, VLMAX at `e16, m1` is $256/16 = 16$, the index 9 is in range, and the same binary reads element 9 of `v16`, a tail element whose value is whatever the register held. Code that relies on out-of-range indices giving zero must use indices that are out of range on every VLEN.

**Reversing an array.** Reversal needs the index vector $\texttt{vl}-1, \dots, 1, 0$. The instruction [`vid.v`](/rvv-masks-and-fault-only-first#vid-viota-vmerge) gives $0, 1, \dots, \texttt{vl}-1$, and the [reverse subtraction](/rvv-strip-mining-and-arithmetic#operand-forms) `vrsub.vx` computes $(\texttt{vl}-1) - i$ from it. The kernel below reverses an array of 32-bit integers strip by strip. It reads each strip from the end of the source, reverses it in a register and stores it at the front of the destination.

```asm id="reverse-loop"
# void reverse(long n, const int *src, int *dst): dst[i] = src[n-1-i]
        .text
        .globl  reverse
reverse:
        slli     t2, a0, 2
        add      a1, a1, t2             # a1 = one past the end of src
loop:
        vsetvli  t0, a0, e32, m1, ta, ma
        slli     t1, t0, 2              # 4 * vl bytes
        sub      a1, a1, t1             # back over the last vl elements
        vle32.v  v8, (a1)
        vid.v    v9                     # 0 1 2 ... vl-1
        addi     t3, t0, -1
        vrsub.vx v9, v9, t3             # vl-1 ... 2 1 0
        vrgather.vv v10, v8, v9         # the strip, reversed
        vse32.v  v10, (a2)
        add      a2, a2, t1             # dst moves forward
        sub      a0, a0, t0
        bnez     a0, loop
        ret
```

With `src` holding 1 to 10 and VLMAX = 4, the first strip reads elements 6 to 9 and stores 10, 9, 8, 7. The second reads elements 2 to 5 and stores 6, 5, 4, 3. In the third strip `vsetvli` returns 2, the index vector is 1, 0, and the strip stores 2, 1. Because the indices are built from `vl`, the short last strip needs no special code. The driver, shared with the kernel of the next section, prints `reverse: 10 9 8 7 6 5 4 3 2 1`.

**Sixteen-bit indices.** At SEW = 8 an index is a byte and reaches only elements 0 to 255, while VLMAX at SEW = 8 can be larger: at VLEN = 1024 with LMUL = 4 it is $4 \times 1024/8 = 512$. The form `vrgatherei16.vv` always uses 16-bit indices, so it reaches 65536 elements, and the index register group has EMUL $= (16/\text{SEW}) \times \text{LMUL}$. At SEW = 8 and LMUL = 4 that is 8 registers of indices. At SEW = 64 the same form needs only a quarter as many index registers as `vrgather.vv` does, which saves register space for permutations of 64-bit data.

> [!DEEPER] Going deeper: why gathers are slow
>
> In a slide, every element moves the same distance, which hardware can do with a shifter. In a gather, any destination element may need any source element, so the hardware needs a full crossbar from VLMAX inputs to VLMAX outputs, or it reads one element per cycle. With LMUL greater than 1 it gets worse: every destination register of the group may need data from every source register, so LMUL squared register pairs are involved. Implementations differ widely, and the specification makes no promise about speed. Good vector code prefers slides, splats and unit-stride memory operations, and saves `vrgather` for permutations that nothing else expresses.

<Quiz id="q3" />

## Compress {#compress}

Filtering, keeping the elements that pass a test, is a common loop: `if (a[i] > 0) out[k++] = a[i]`. A masked store could write the chosen elements, but it leaves them in their original positions with holes between them. The [exercise of the masks chapter](/rvv-masks-and-fault-only-first#exercise) closed the holes with `viota.m` and an indexed store; **compress** removes them inside a register.

`vcompress.vm vd, vs2, vs1` takes the first `vl` elements of `vs2` and packs those whose bit in the mask register `vs1` is 1 into `vd[0]`, `vd[1]`, and so on, in their original order. Figure 3 shows eight elements, as on a machine with VLEN = 256 where VLMAX at `e32, m1` is 8. The elements greater than 0 are 3, 4, 9 and 2, so they fill elements 0 to 3 of `vd`. The other elements of `vd`, from 4 upwards, are tail elements, including those below `vl`.

![The source holds 3, -1, 4, 0, -5, 9, 2 and -6 in elements 0 to 7, element 0 on the right. The mask from vmsgt.vi with 0 has ones at elements 0, 2, 5 and 6. The result holds 3, 4, 9 and 2 in elements 0 to 3; elements 4 to 7 are shaded as tail elements. vcpop.m of the mask is 4.](figures/compress.svg)

*Figure 3. `vcompress.vm` packs the elements whose mask bit is 1. `vcpop.m` counts them.*

Three rules make the instruction unusual. The mask is an ordinary operand, written `vs1`, and may be any register; because of that `vcompress` is always unmasked, and its masked encoding is reserved. The destination must not overlap the source or the mask. And it cannot resume halfway: a trap during `vcompress` is reported with `vstart` = 0, and executing it with a nonzero `vstart` raises an illegal-instruction exception, so after a trap the instruction starts again from element 0.

The filter kernel compares into `v0`, compresses, counts the packed elements with `vcpop.m`, then sets `vl` to that count so that the store writes exactly the packed elements. That `vsetvli` returns the count itself, because the count is at most VLMAX and a requested length up to VLMAX is [always granted in full](/rvv-vector-model#vl-rules).

```asm id="filter-loop"
# long filter(long n, const int *src, int *dst): copy the elements > 0
        .text
        .globl  filter
filter:
        li       a3, 0                  # elements kept so far
loop:
        vsetvli  t0, a0, e32, m1, ta, ma
        vle32.v  v8, (a1)
        vmsgt.vi v0, v8, 0              # mask: element > 0
        vcompress.vm v9, v8, v0         # pack them into v9[0], v9[1], ...
        vcpop.m  t1, v0                 # how many were packed
        vsetvli  zero, t1, e32, m1, ta, ma
        vse32.v  v9, (a2)               # store exactly t1 elements
        slli     t2, t1, 2
        add      a2, a2, t2
        add      a3, a3, t1
        slli     t2, t0, 2
        add      a1, a1, t2
        sub      a0, a0, t0
        bnez     a0, loop
        mv       a0, a3
        ret
```

<details><summary>Full program</summary>

The driver reverses 1 to 10 with the kernel of the previous section and filters ten integers with this one.

```c title="rf_main.c"
#include <stdio.h>

void reverse(long n, const int *src, int *dst);
long filter(long n, const int *src, int *dst);

static void show(const char *what, const int *a, long n) {
    printf("%s", what);
    for (long i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void) {
    int a[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    int b[10] = {3, -1, 4, 0, -5, 9, 2, -6, 5, -3};
    int r[10], f[10];
    reverse(10, a, r);
    show("reverse:", r, 10);
    long k = filter(10, b, f);
    printf("filter: kept %ld of 10:", k);
    show("", f, k);
    return 0;
}
```

</details>

At VLEN = 128 the ten inputs 3, $-1$, 4, 0, $-5$, 9, 2, $-6$, 5, $-3$ go through in strips of 4, 4 and 2. The first strip keeps 3 and 4 (0 is not greater than 0), the second keeps 9 and 2, and the third keeps 5. The program prints:

```text id="rf-out"
reverse: 10 9 8 7 6 5 4 3 2 1
filter: kept 5 of 10: 3 4 9 2 5
```

On a QEMU machine with VLEN = 512, VLMAX is 16, one strip of 10 does all the work, and the output is the same.

> [!DEEPER] Going deeper: there is no vdecompress
>
> The opposite operation, spreading packed elements back to the positions where a mask has ones, has no instruction of its own. The specification builds it from `viota.m` and a masked gather. `viota.m` gives each element the number of mask ones below it, which is exactly the index of the packed element that belongs there. For the mask 1, 0, 1, 1, 1, 0, 0, 1 (elements 0 to 7), `viota.m` gives 0, 1, 1, 2, 3, 4, 4, 4. A `vrgather.vv` under the same mask then reads packed element 0 into position 0, packed element 1 into position 2, and so on up to packed element 4 in position 7, and leaves the masked-off positions unchanged.

<Quiz id="q4" />

## Whole-register moves {#whole-register-moves}

A compiler often needs to copy a register group to another one while allocating registers, without knowing or changing the current `vl` and `vtype`. The ordinary `vmv.v.v` copies only `vl` elements and depends on SEW. The **whole-register moves** `vmv1r.v`, `vmv2r.v`, `vmv4r.v` and `vmv8r.v` copy 1, 2, 4 or 8 complete registers, all VLEN bits of each.

The eighth row of the output shows the difference. The kernel set `vl` = 2 before `vmv1r.v v15, v16`, and all eight elements were copied. Formally the instruction behaves as if EEW = SEW and EMUL = NREG, the number of registers in the mnemonic, with its own length $\text{evl} = \text{NREG} \times \text{VLEN}/\text{SEW}$ in place of `vl`. Here that is $1 \times 128/16 = 8$.

The register numbers must be aligned to the group size: even numbers for `vmv2r.v`, multiples of 4 for `vmv4r.v` and multiples of 8 for `vmv8r.v`, otherwise the encoding is reserved. So `vmv2r.v v10, v12` copies `v12` and `v13` into `v10` and `v11`, while `vmv2r.v v3, v6` is not a valid instruction. Only the counts 1, 2, 4 and 8 exist. A move with `vd` equal to `vs2` changes nothing; implementations may treat it as a hint about the element width of the next access.

The memory counterparts are the [whole-register loads and stores](/rvv-strided-indexed-and-segment-access#whole-register) such as `vl8re16.v` and `vs8r.v`, which the permutation kernel used to store its eight rows. They also ignore `vl` and `vtype`, which makes them the natural way to save and restore vector registers, as the next sections need.

<Quiz id="q5" />

## Vector state and mstatus.VS {#mstatus-vs}

The vector state of a hart is the 32 registers `v0` to `v31` and the [CSRs](/rvv-vector-model#register-state) `vstart`, `vxsat`, `vxrm`, `vcsr`, `vl`, `vtype` and `vlenb`. The last one is a constant of the machine, VLEN/8. When an operating system [switches from one process to another](/process-states-pcb-and-context-switch#context-switch-steps), the outgoing process's registers must be saved and the incoming one's restored, and the vector registers dwarf everything else in that list. Most processes never execute a vector instruction, and most time slices of those that do touch no vector register. The privileged architecture gives the operating system a field that tracks this, so it can skip the work when nothing has changed.

The field is **VS**, bits 10:9 of `mstatus`. Supervisor mode sees the same field at the same bits of `sstatus`. It works exactly like the field FS at bits 14:13, which tracks the [floating-point registers](/riscv-floating-point-f-and-d#fs), and it has the same four states:

| VS | Name | Meaning |
|---|---|---|
| 0 | Off | Any vector instruction, and any access to a vector CSR, raises an illegal-instruction exception. |
| 1 | Initial | The state holds its initial constant value. |
| 2 | Clean | The state may differ from the initial value but matches the last saved copy. |
| 3 | Dirty | The state may have changed since the last save. |

Software writes the field; the hardware updates it in one direction only. When VS is Initial or Clean, any instruction that changes vector state, including a write to a vector CSR, sets VS to Dirty. An implementation may also set Dirty more eagerly than that, even when nothing changed, so software must treat Dirty as "possibly changed". Writing VS never touches the registers themselves: turning the unit Off does not erase it, and setting Initial does not clear it.

The read-only bit **SD**, bit 63 of `mstatus`, is 1 when any of FS, VS or the field XS for other extensions is Dirty. A context-switch routine can test that one bit before looking at the individual fields. Figure 4 shows the fields and the transitions.

![Top: mstatus drawn as a bit field from bit 63 on the left. SD is bit 63, XS is bits 16:15, FS is bits 14:13, MPP is bits 12:11 and VS is bits 10:9; gaps stand for the other fields. Bottom: the four VS states as boxes, Off 0, Initial 1, Dirty 3 and Clean 2. The kernel moves Off to Initial when it enables the unit. Any change to vector state moves Initial or Clean to Dirty. Saving the state moves Dirty to Clean. The kernel can move any state back to Off.](figures/mstatus-vs.svg)

*Figure 4. The VS field of `mstatus` and its four states. Only the step to Dirty is taken by the hardware.*

**Trying it in M mode.** The program below clears VS, so the vector unit is Off, and then executes `vsetvli`. That [traps](/riscv-trap-causes#cause-codes) with `mcause` = 2, illegal instruction. The handler sets VS to Initial and returns with `mret` to the same instruction, which now runs. This is the pattern an operating system uses to enable the vector unit lazily, done here in machine mode on QEMU's virt machine without an operating system. Traps, `mcause`, `mepc` and `mret` belong to the privileged architecture, which [a later part of the series](/riscv-privilege-levels) covers in full; the program uses only as much of it as the example needs.

```asm id="vsoff-key"
        li    t0, 3 << 9
        csrc  mstatus, t0               # VS = 0: Off

        li    a0, 10                    # ask for 10 elements
probe:  vsetvli t0, a0, e32, m1, ta, ma # traps while VS is Off
        mv    s5, t0                    # vl, once it has run

        li    t0, 1 << 9
        csrc  mstatus, t0               # VS = 3 - 1 = 2: Clean
        csrr  t0, vl                    # read a vector CSR
        vadd.vv v1, v1, v1              # change a vector register

trap:                                   # every trap comes here
        csrr  s2, mcause
        csrr  s3, mepc
        li    t6, 2                     # illegal instruction?
        bne   s2, t6, bad
        addi  s4, s4, 1
        li    t6, 1 << 9
        csrs  mstatus, t6               # VS = 1: Initial
        csrr  s6, mstatus
        mret                            # run the vsetvli again
```

<details><summary>Full program</summary>

The program prints over the UART after each step. Its own small `puts` and `putd` routines write characters to the UART's transmit register.

```asm id="vsoff-full"
# M mode on QEMU's virt machine: turn the vector unit off with mstatus.VS,
# let a vsetvli trap, turn it on in the handler and retry the instruction.
        .equ UART, 0x10000000
        .section .text.init
        .globl _start
_start:
        la    sp, stack_top
        la    t0, trap
        csrw  mtvec, t0
        li    s4, 0                     # traps taken
        li    t0, 3 << 9
        csrc  mstatus, t0               # VS = 0: Off
        la    a0, s_start
        call  status

        li    a0, 10                    # ask for 10 elements
probe:  vsetvli t0, a0, e32, m1, ta, ma # traps while VS is Off
        mv    s5, t0                    # vl, once it has run

        la    a0, s_trap1
        call  puts
        mv    a0, s4
        call  putd
        la    a0, s_trap2
        call  puts
        mv    a0, s2
        call  putd
        la    a0, s_trap3
        call  puts
        la    t0, probe
        sub   a0, s3, t0
        call  putd
        call  nl
        la    a0, s_hand
        call  puts
        srli  a0, s6, 9
        andi  a0, a0, 3
        call  putd
        call  nl
        la    a0, s_vl
        call  puts
        mv    a0, s5
        call  putd
        la    a0, s_after
        call  status

        li    t0, 1 << 9
        csrc  mstatus, t0               # VS = 3 - 1 = 2: Clean
        la    a0, s_clean
        call  status
        csrr  t0, vl                    # read a vector CSR
        la    a0, s_read
        call  status
        vadd.vv v1, v1, v1              # change a vector register
        la    a0, s_add
        call  status
        j     pass

        .balign 4
trap:                                   # every trap comes here
        csrr  s2, mcause
        csrr  s3, mepc
        li    t6, 2                     # illegal instruction?
        bne   s2, t6, bad
        addi  s4, s4, 1
        li    t6, 1 << 9
        csrs  mstatus, t6               # VS = 1: Initial
        csrr  s6, mstatus
        mret                            # run the vsetvli again
bad:    li    a0, 3
        j     fail

# status(a0 = label): print the label, then mstatus.VS and mstatus.SD
status: addi  sp, sp, -16
        sd    ra, 0(sp)
        call  puts
        la    a0, s_vs
        call  puts
        csrr  a0, mstatus
        srli  a0, a0, 9
        andi  a0, a0, 3
        call  putd
        la    a0, s_sd
        call  puts
        csrr  a0, mstatus
        srli  a0, a0, 63
        call  putd
        call  nl
        ld    ra, 0(sp)
        addi  sp, sp, 16
        ret

# puts(a0 = string), nl(), putd(a0 = unsigned number)
puts:   li    t1, UART
1:      lbu   t2, 0(a0)
        beqz  t2, 2f
        sb    t2, 0(t1)
        addi  a0, a0, 1
        j     1b
2:      ret
nl:     li    t1, UART
        li    t2, 10
        sb    t2, 0(t1)
        ret
putd:   addi  sp, sp, -32
        addi  t3, sp, 31
        sb    zero, 0(t3)
        li    t4, 10
3:      remu  t2, a0, t4
        divu  a0, a0, t4
        addi  t2, t2, '0'
        addi  t3, t3, -1
        sb    t2, 0(t3)
        bnez  a0, 3b
        mv    a0, t3
        addi  sp, sp, 32
        j     puts

        .include "exit.S"

        .section .rodata
s_start: .string "start:              "
s_trap1: .string "traps taken: "
s_trap2: .string ", mcause = "
s_trap3: .string ", mepc - probe = "
s_hand:  .string "handler left mstatus.VS = "
s_vl:    .string "vsetvli ran: vl = "
s_after: .string ", then"
s_clean: .string "software sets Clean:"
s_read:  .string "after csrr t0, vl:   "
s_add:   .string "after vadd.vv:       "
s_vs:    .string " mstatus.VS = "
s_sd:    .string ", SD = "

        .section .bss
        .balign 16
        .space 1024
stack_top:
```

</details>

On QEMU with VLEN = 128 it prints:

```text id="vsoff-out"
start:               mstatus.VS = 0, SD = 0
traps taken: 1, mcause = 2, mepc - probe = 0
handler left mstatus.VS = 1
vsetvli ran: vl = 4, then mstatus.VS = 3, SD = 1
software sets Clean: mstatus.VS = 2, SD = 0
after csrr t0, vl:    mstatus.VS = 2, SD = 0
after vadd.vv:        mstatus.VS = 3, SD = 1
```

Line by line: the vector unit starts Off. The `vsetvli` trapped once with cause 2, and `mepc` pointed at the `vsetvli` itself, so `mret` ran it again instead of skipping it. The handler left VS at Initial. The retried `vsetvli` asked for 10 elements with VLMAX = 4 and got `vl` = 4, which [the specification requires](/rvv-vector-model#vl-rules) once the request is at least twice VLMAX. Writing `vl` and `vtype` changed vector state, so VS became Dirty and SD followed it. The program then did what an operating system does after saving the registers and set VS to Clean, which cleared SD. Reading `vl` left it Clean, and the `vadd.vv` made it Dirty again. Since implementations may set Dirty more often than needed, the line after `csrr` is QEMU's precise choice; another machine could report Dirty there.

With the hypervisor extension a second field, `vsstatus.VS`, plays the same role for a guest operating system, and a vector instruction in a guest traps if either field is Off. [The hypervisor part](/h-extension-modes-and-csrs#vs-csrs) covers it.

<Quiz id="q6" />

## The cost of vector state {#state-cost}

The registers alone hold $32 \times \text{VLEN}/8 = 4 \times \text{VLEN}$ bytes, plus a few CSRs. The integer registers `x1` to `x31` take $31 \times 8 = 248$ bytes, and the floating-point registers $32 \times 8 = 256$ bytes. The vector registers already take 512 bytes at the minimum VLEN of 128 for the V extension, and the specification lets VLEN grow to 65536 bits, where they would take 256 KiB.

| VLEN (bits) | `vlenb` (bytes) | `v0` to `v31` (bytes) |
|---|---|---|
| 128 | 16 | 512 |
| 256 | 32 | 1024 |
| 512 | 64 | 2048 |
| 1024 | 128 | 4096 |
| 2048 | 256 | 8192 |

The four CSRs that change, `vl`, `vtype`, `vstart` and `vcsr`, add 32 bytes when each is stored as a 64-bit word; `vlenb` is a constant and needs no saving. A program can compute the size from `vlenb`, as this one does.

<details><summary>Full program</summary>

```c title="vstate.c"
#include <stdio.h>

int main(void) {
    unsigned long vlenb;
    __asm__ volatile("csrr %0, vlenb" : "=r"(vlenb));
    unsigned long regs = 32 * vlenb;          /* v0 to v31 */
    unsigned long csrs = 4 * 8;               /* vl, vtype, vstart, vcsr */
    printf("VLEN = %lu bits, vlenb = %lu bytes\n", 8 * vlenb, vlenb);
    printf("v0-v31: 32 x %lu = %lu bytes\n", vlenb, regs);
    printf("with vl, vtype, vstart, vcsr: %lu bytes\n", regs + csrs);
    return 0;
}
```

</details>

On QEMU with VLEN = 128 it prints the following, and the same binary on a QEMU machine with VLEN = 512 prints 64, 2048 and 2080 bytes.

```text id="vstate-out"
VLEN = 128 bits, vlenb = 16 bytes
v0-v31: 32 x 16 = 512 bytes
with vl, vtype, vstart, vcsr: 544 bytes
```

![A bar chart of bytes of register state. The integer registers x1 to x31 take 248 bytes and the floating-point registers 256 bytes. The vector registers take 512 bytes at VLEN 128, 1024 at VLEN 256, 2048 at VLEN 512, 4096 at VLEN 1024 and 8192 at VLEN 2048.](figures/state-bytes.svg)

*Figure 5. Register state to save on a context switch. The vector registers grow linearly with VLEN.*

An operating system uses VS to pay this cost only when it must.

1. **Save only when Dirty.** On a switch away from a process, the kernel saves the vector state only if VS is Dirty, and then sets it to Clean. A process that used vectors long ago and not since is Clean, and its saved copy is still current.
2. **Restore only when needed.** On a switch back, a process whose VS is Off has no vector state, so nothing is loaded.
3. **Enable lazily.** Each new process starts with VS = Off. A program that never executes a vector instruction never traps and never needs a save area. The first vector instruction traps with an illegal-instruction exception. The kernel checks that the instruction really is a vector instruction, allocates a save area of $32 \times \texttt{vlenb}$ bytes, sets VS to Initial and returns to the same instruction, exactly as the M-mode program above did.

Linux follows this scheme. A program started with `exec` begins with the vector unit off, and the kernel enables it on the first-use trap. A process may also be refused the vector unit: a `prctl` call, `PR_RISCV_V_SET_CONTROL`, sets whether a thread and the programs it later starts may use it, and the administrator sets a system-wide default. A thread that is not allowed vector instructions is terminated when it executes one. The kernel documentation gives the reason for the control: signal frames. When Linux delivers a signal, it saves the interrupted registers on the user stack, vector registers included, so a signal frame grows with VLEN, and a program that sized its signal stack for a machine without vectors may find it too small.

**System calls.** The calling convention makes `v0` to `v31`, `vl` and `vtype` caller-saved, and it makes them, together with `vstart`, unspecified after a system call. The Linux documentation states the same thing: vector registers are clobbered by system calls. The kernel may therefore use or overwrite them during the call without preserving the program's values, and a program must not keep a live vector value across an `ecall`. The fixed-point fields `vxrm` and `vxsat` are different. Linux leaves `vcsr` alone on a system call, so they survive an `ecall`. Across an ordinary function call the psABI makes them unspecified, like `vl` and `vtype`.

> [!DEEPER] Going deeper: what Linux does with the registers
>
> Clobbered is a promise about what a program may assume, and the kernel chooses what actually happens. Current Linux kernels fill `v0` to `v31` with all ones and set `vtype` to the illegal value (`vill` set) on every system call, so a program that wrongly relies on its vector registers fails the same way every time instead of passing by luck. The discard also marks VS Dirty, so if the process is switched out during the call, the kernel still saves all $32 \times \texttt{vlenb}$ bytes. The clobber only makes the contents predictable, and the switch costs as much as before. To restore a saved context, the kernel cannot write `vtype` with a CSR instruction, since `vtype` is read-only; it executes `vsetvl` with the saved `vl` as the requested length and the saved `vtype`. A saved `vl` never exceeds VLMAX, so `vsetvl` grants exactly that length. The registers themselves are saved and restored before that, with byte loads and stores at `e8, m8`, four instructions that each cover a group of eight registers.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: differences across strips {#exercise}

Write a strip-mined loop for $d_i = x_i - x_{i-1}$, with $x_{-1} = 0$, so that $d_0 = x_0$. Inside a strip a slide supplies the previous element, but element 0 of a strip needs the last element of the previous strip. Use `vslide1up.vx` and the scalar moves, and trace the loop for $x = 1, 4, 9, \dots, 100$ (the squares of 1 to 10) at VLMAX = 4.

> [!SOLUTION] Show solution
>
> 1. Keep the last element of the previous strip in a scalar register, say `t4`, which starts at 0 for $x_{-1}$.
> 2. In each strip, after `vsetvli` and `vle32.v v8`, the instruction `vslide1up.vx v9, v8, t4` makes `v9` hold $x_{-1}$ of this strip (the value in `t4`) in element 0 and $x_0, x_1, \dots$ of the strip above it. Then `vsub.vv v10, v8, v9` gives the differences, which are stored.
> 3. Before the next strip, move the last element into `t4`: `vslidedown.vx v11, v8, t5` with `t5` $=$ `vl` $- 1$ brings it to element 0, and `vmv.x.s t4, v11` copies it out. `v9` must be a register other than `v8`, because `vslide1up` may not overlap its source.
> 4. Trace at VLMAX = 4. Strip 1 holds 1, 4, 9, 16 and `t4` = 0, so
>
>    $$
>    \begin{aligned}
>    d &= (1-0,\ 4-1,\ 9-4,\ 16-9)\\
>      &= (1, 3, 5, 7),
>    \end{aligned}
>    $$
>
>    and `t4` becomes 16. Strip 2 holds 25, 36, 49, 64, and `v9` holds 16, 25, 36, 49, so $d = (9, 11, 13, 15)$ and `t4` becomes 64. Strip 3 has `vl` = 2 and holds 81, 100, so `v9` holds 64, 81 and $d = (17, 19)$.
> 5. The result is the odd numbers 1 to 19, as $i^2 - (i-1)^2 = 2i - 1$ predicts. Since every quantity comes from `vl`, the loop is right for any split that `vsetvli` chooses.

The permutation instructions finish the instruction set of the vector extension. [The next chapter](/rvv-interview-questions) uses the whole of it, from `vsetvli` to the context-switch cost, in interview questions.

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, version 20250508, chapter "V" Standard Extension for Vector Operations, version 1.0 (vector permutation instructions, vector context status), and its appendix on the calling convention for vector state.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, version 20250508 (the `mstatus` register, the FS, VS and XS fields, and the exception codes in `mcause`).
- RISC-V ELF psABI, calling convention, vector register convention.
- Linux kernel documentation, "Vector Extension Support for RISC-V Linux", and the kernel's RISC-V vector code.
