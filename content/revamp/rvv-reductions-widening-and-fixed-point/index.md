---
title: "The Vector Extension V: Reductions, Widening, Narrowing and Fixed Point (dot product)"
slug: "rvv-reductions-widening-and-fixed-point"
date: "2026-12-22"
updated: "2026-12-22"
description: "Reductions that turn a vector into one number, ordered and unordered floating-point sums, widening, narrowing and extension between element widths, and the fixed-point rounding modes and saturation of RVV, put together in an int8 and a float dot product."
tags: [riscv, rvv, vector-extension, reductions, widening, narrowing, fixed-point, saturation, dot-product]
series: "riscv"
series_order: 16
teaches: [rvv-reductions, rvv-ordered-fp-reduction, rvv-widening-ops, rvv-narrowing-ops, rvv-integer-extension, rvv-fixed-point-vxrm-vxsat, rvv-dot-product]
mentions: [rvv-strip-mining-loop, rvv-lmul-register-groups, round-to-nearest-even, exception-flags]
prerequisites: [rvv-masks-and-fault-only-first]
merged_from: []
---

Every vector instruction so far has worked element by element. Element $i$ of the result came from element $i$ of the sources, and every operand had the same element width. Many real loops need more than that. A sum, a maximum or a dot product combines all the elements into one number. A product of two 8-bit pixels needs 16 bits, and a sum of many such products needs 32. Audio and image code works in narrow formats and wants results that stop at the largest value instead of wrapping around.

This chapter covers the instructions for these jobs: reductions, which combine the elements of a vector into element 0; widening and narrowing instructions, whose results are twice or half as wide as their sources; integer extension; and fixed-point arithmetic with its rounding modes and saturation flag. The last section puts them together in a dot product, first of 8-bit integers and then of floats.

**Prerequisites:** the [strip-mining loop](/rvv-strip-mining-and-arithmetic#strip-mining-loop) and the [operand forms](/rvv-strip-mining-and-arithmetic#operand-forms) of vector arithmetic, [masks and comparisons](/rvv-masks-and-fault-only-first#masked-execution), and [register groups](/rvv-vector-model#lmul) and [the tail policy](/rvv-vector-model#tail-mask).

## Reductions: a vector in, one number out {#reductions}

Suppose a loop must add up an array. The element-wise instructions can add two arrays, but they cannot add the elements of one register to each other. A **reduction** does exactly that: it takes a vector register group and a scalar, combines all the active elements with the scalar, and leaves the result in element 0 of a vector register.

The integer sum is written `vredsum.vs vd, vs2, vs1`. The vector operand is `vs2`, the scalar comes from element 0 of `vs1`, and the result goes to element 0 of `vd`:

$$
\texttt{vd}[0] = \texttt{vs1}[0] + \sum_{i \text{ active}} \texttt{vs2}[i].
$$

The suffix `.vs` names the two sources: a vector and a scalar held in a vector register. The scalar is a **seed**. Pass 0 for a plain sum, or pass the running total of earlier strips to continue a sum.

The same pattern gives a family of reductions: `vredsum`, `vredmax` and `vredmin` for signed numbers, `vredmaxu` and `vredminu` for unsigned numbers, and the bitwise `vredand`, `vredor` and `vredxor`. All of them read and write SEW-bit elements, and a sum that overflows wraps around without a trap or a flag.

The kernel below runs several reductions on eight 32-bit integers, 3, −1, 4, 1, −5, 9, 2 and −6, with the seed 10. With `e32, m2` the eight elements fit in the register group `v2`–`v3` on any machine, because VLEN is at least 128; at VLEN = 128, the machine in Figure 1, they fill it exactly.

```asm id="reduce-kernel"
# void reduce(long *out, const int *x, long seed): reductions of 8 ints
        .text
        .globl  reduce
reduce:
        vsetivli    zero, 8, e32, m2, ta, ma  # vl = 8 on any VLEN
        vle32.v     v2, (a1)            # v2..v3 = x[0..7]
        vmv.s.x     v1, a2              # v1[0] = seed
        vredsum.vs  v4, v2, v1          # v4[0] = seed + x[0] + ... + x[7]
        vredmax.vs  v5, v2, v2          # largest, with x[0] as the seed
        vredmin.vs  v6, v2, v2          # smallest
        vredmaxu.vs v7, v2, v2          # largest as unsigned numbers
        vmsgt.vi    v0, v2, 0           # mask: x[i] > 0
        vredsum.vs  v8, v2, v1, v0.t    # seed + the positive x[i] only
        li          t0, 77
        vmv.s.x     v9, t0              # v9[0] = 77
        vsetivli    zero, 0, e32, m2, ta, ma  # vl = 0
        vredsum.vs  v9, v2, v1          # does nothing at all
```

`vmv.s.x` copies an `x` register into element 0 of a vector register, and `vmv.x.s` (used after the shown part to read each result) copies element 0 back. Both belong to the scalar moves of [the next chapter](/rvv-permutations-and-vector-state#scalar-moves). Run under QEMU, the driver prints:

```text id="reduce-out"
x = 3 -1 4 1 -5 9 2 -6, seed = 10
vredsum           17
vredmax           9
vredmin           -6
vredmaxu          4294967295
vredsum, x > 0    29
vredsum, vl = 0   77
```

<details><summary>Full program</summary>

The kernel goes on to copy element 0 of `v4` to `v9` into `out` with `vmv.x.s` and `sd`.

```asm title="reduce.S"
# void reduce(long *out, const int *x, long seed): reductions of 8 ints
        .text
        .globl  reduce
reduce:
        vsetivli    zero, 8, e32, m2, ta, ma  # vl = 8 on any VLEN
        vle32.v     v2, (a1)            # v2..v3 = x[0..7]
        vmv.s.x     v1, a2              # v1[0] = seed
        vredsum.vs  v4, v2, v1          # v4[0] = seed + x[0] + ... + x[7]
        vredmax.vs  v5, v2, v2          # largest, with x[0] as the seed
        vredmin.vs  v6, v2, v2          # smallest
        vredmaxu.vs v7, v2, v2          # largest as unsigned numbers
        vmsgt.vi    v0, v2, 0           # mask: x[i] > 0
        vredsum.vs  v8, v2, v1, v0.t    # seed + the positive x[i] only
        li          t0, 77
        vmv.s.x     v9, t0              # v9[0] = 77
        vsetivli    zero, 0, e32, m2, ta, ma  # vl = 0
        vredsum.vs  v9, v2, v1          # does nothing at all
        vmv.x.s     t0, v4              # copy each element 0 out
        sd          t0, 0(a0)
        vmv.x.s     t0, v5
        sd          t0, 8(a0)
        vmv.x.s     t0, v6
        sd          t0, 16(a0)
        vmv.x.s     t0, v7
        sd          t0, 24(a0)
        vmv.x.s     t0, v8
        sd          t0, 32(a0)
        vmv.x.s     t0, v9
        sd          t0, 40(a0)
        ret
```

```c title="reduce_main.c"
#include <stdio.h>

void reduce(long *out, const int *x, long seed);

int main(void) {
    static const int x[8] = {3, -1, 4, 1, -5, 9, 2, -6};
    long r[6];
    reduce(r, x, 10);
    printf("x = 3 -1 4 1 -5 9 2 -6, seed = 10\n");
    printf("vredsum           %ld\n", r[0]);
    printf("vredmax           %ld\n", r[1]);
    printf("vredmin           %ld\n", r[2]);
    printf("vredmaxu          %lu\n", (unsigned long)(unsigned int)r[3]);
    printf("vredsum, x > 0    %ld\n", r[4]);
    printf("vredsum, vl = 0   %ld\n", r[5]);
    return 0;
}
```

</details>

Figure 1 follows the sum. The eight elements add up to 7, and the seed brings the result to 17 in element 0 of `v4`. The other elements of `v4` are tail elements, which the tail policy handles; with `ta` they may keep their old values or become all ones.

![Register v1 holds the seed 10 in element 0; its other elements are ignored. The register group v2 and v3 holds eight 32-bit elements, element 0 on the right of v2: 3, -1, 4, 1 in v2 and -5, 9, 2, -6 in v3. A bracket under the group and a line from the seed lead to an adder showing 10 + 7 = 17, which is written into element 0 of v4. Elements 1 to 3 of v4 are marked tail.](figures/reduce.svg)

*Figure 1. `vredsum.vs v4, v2, v1` with `vl` = 8. Only element 0 of `v1` is read and only element 0 of `v4` is written.*

The output illustrates five rules that matter in practice and come up often in interviews.

- **The scalar operands are single registers.** `vs1` and `vd` hold one element each, so they ignore LMUL. With LMUL = 2 a vector operand must start at an even register, yet `v5`, `v7` and `v9` are legal destinations here.
- **The seed is any value you choose.** `vredmax.vs v5, v2, v2` uses element 0 of `v2`, which is $x_0$ = 3, as its own seed. For a maximum that is harmless, since counting $x_0$ twice does not change the answer. For a sum it would be wrong, and the seed must be 0 or a running total.
- **Signed and unsigned differ.** As an unsigned number, −1 is the bit pattern 0xFFFFFFFF, which is $2^{32} - 1 = 4294967295$, the largest 32-bit value. So `vredmaxu` returns −1 where `vredmax` returns 9.
- **Masks exclude elements, never the seed.** The masked sum adds only the positive elements, $3 + 4 + 1 + 9 + 2 = 19$, and still includes the seed: 29.
- **With `vl` = 0 nothing happens.** The destination keeps its old value, 77. The seed 10 is not copied into `vd`, even though `vd` and `vs1` are different registers. A loop that may meet `vl` = 0 should use the same register for `vs1` and `vd`, as running totals do anyway.

> [!DEEPER] Going deeper: why the result stays in a vector register
>
> A reduction could have written an `x` register directly. The specification keeps the scalar in element 0 of a vector register to preserve decoupling: in a design where the vector unit runs behind the scalar unit, connected by queues, writing an `x` register at every reduction would make the two wait for each other. A program moves the result out once, after the loop.
>
> Reductions also cannot restart in the middle. They raise an illegal-instruction exception if `vstart` is not 0, and a trap during a reduction is always reported with `vstart` = 0, so the instruction is simply executed again from the start.

<Quiz id="q1" />

<Quiz id="q2" />

## Floating-point sums: ordered and unordered {#fp-reductions}

Integer addition is associative, so the order in which a reduction adds the elements cannot change an integer result. Floating-point addition rounds after each step, and the [order of the additions changes the answer](/floating-point-arithmetic#order). For this reason RVV has two floating-point sum reductions.

- `vfredosum.vs` is the **ordered** sum. It must add in element order, starting with the seed, $(((s + x_0) + x_1) + \dots) + x_{vl-1}$, and each addition behaves exactly like the scalar `fadd`, with the same rounding and the same exception flags. Its result is bit for bit the result of a scalar loop.
- `vfredusum.vs` is the **unordered** sum. The hardware may add the elements and the seed in any binary tree it likes, and may keep intermediate sums with more range and precision than SEW. The tree must be the same every time for a given `vtype` and `vl`, so a program gives the same answer when run twice on one machine. A different machine, or a different VLEN, may give a different answer.

Four single-precision numbers show how far apart the results can be: $10^8$, 1, $-10^8$ and 1, with the seed 0. A float has 24 significant bits, so near $10^8$ consecutive floats are 8 apart, and $10^8 + 1$ rounds back to $10^8$.

- In element order, $0 + 10^8 = 10^8$, then $10^8 + 1$ rounds to $10^8$, then adding $-10^8$ gives 0, and the last 1 gives 1.
- In a pairwise tree, $10^8 + 1$ rounds to $10^8$ and $-10^8 + 1$ rounds to $-10^8$, and their sum is 0.
- The exact sum is 2.

![Two ways to add 1e8, 1, -1e8 and 1 with seed 0. Left, the ordered chain: 0 plus 1e8 gives 1e8, plus 1 gives 1e8 after rounding, plus -1e8 gives 0, plus 1 gives 1. Right, a pairwise tree: 1e8 plus 1 gives 1e8, -1e8 plus 1 gives -1e8, their sum is 0, and adding the seed 0 gives 0. The exact sum is 2.](figures/fp-order.svg)

*Figure 2. The same four floats summed in element order and in a tree. Each box rounds its result to single precision.*

A kernel runs both reductions on these numbers, and the driver adds them in C as well:

```text id="fpsum-out"
x = 1e8 1 -1e8 1
vfredosum      1
vfredusum      1
scalar loop    1
pairwise tree  0
exact sum      2
```

<details><summary>Full program</summary>

```asm title="fpsum.S"
# void fpsum(float *out, const float *x, long n): ordered and unordered sums, seed +0.0
        .text
        .globl  fpsum
fpsum:
        vsetvli      zero, a2, e32, m1, ta, ma
        vle32.v      v2, (a1)
        vmv.s.x      v1, zero           # v1[0] = +0.0
        vfredosum.vs v3, v2, v1         # (((0 + x0) + x1) + x2) + x3
        vfredusum.vs v4, v2, v1         # any tree the hardware likes
        vfmv.f.s     fa5, v3
        fsw          fa5, 0(a0)
        vfmv.f.s     fa5, v4
        fsw          fa5, 4(a0)
        ret
```

```c title="fpsum_main.c"
#include <stdio.h>

void fpsum(float *out, const float *x, long n);

int main(void) {
    static const float x[4] = {1e8f, 1.0f, -1e8f, 1.0f};
    float r[2];
    fpsum(r, x, 4);
    float s = 0.0f;
    for (int i = 0; i < 4; i++)
        s += x[i];                       /* the scalar loop, in order */
    float pair = (x[0] + x[1]) + (x[2] + x[3]);
    double exact = (double)x[0] + x[1] + x[2] + x[3];
    printf("x = 1e8 1 -1e8 1\n");
    printf("vfredosum      %g\n", r[0]);
    printf("vfredusum      %g\n", r[1]);
    printf("scalar loop    %g\n", s);
    printf("pairwise tree  %g\n", pair);
    printf("exact sum      %g\n", exact);
    return 0;
}
```

</details>

QEMU gives 1 for both reductions. Its unordered sum adds the elements in element order, as its ordered sum does, which the specification allows: an ordered sum is one valid tree. A run on QEMU therefore cannot show the two reductions disagreeing. On hardware that adds in a tree, the unordered result for these numbers could be 0, and code that needs the scalar loop's answer must use `vfredosum`.

The freedom is there for speed. In the ordered sum every addition needs the result of the one before, so with `vl` = 8 the hardware performs 8 additions one after another, the first of them adding $x_0$ to the seed. A tree adds pairs in parallel: 8 elements need 3 levels, and the seed one more, 4 additions in sequence. The gap grows with VLEN, since the chain grows with `vl` and the tree only with $\log_2 \texttt{vl}$.

`vfredmax.vs` and `vfredmin.vs` have no such problem, because a maximum does not round. Their result and flags are the same in any order. Like the scalar `fmax` and `fmin`, they ignore a quiet NaN when the other operand is a number.

> [!DEEPER] Going deeper: seeds, empty vectors and wide sums
>
> An unordered tree may treat masked-off elements and elements past `vl` as the additive identity, which is −0.0 in every rounding mode except rounding down, where it is +0.0. The identity matters for signs: in round-to-nearest, $-0.0 + (-0.0)$ is −0.0, while $+0.0 + (-0.0)$ is +0.0. When no element is active, `vfredosum` copies the seed to `vd` unchanged, even a signalling NaN, without raising a flag, while `vfredusum` may instead turn a NaN seed into the canonical NaN, raising the invalid flag if the NaN was signalling.
>
> The widening forms `vfwredosum.vs` and `vfwredusum.vs` read SEW-bit elements and add them into a 2×SEW-bit sum, for example single-precision data into a double-precision total. Like all vector floating-point instructions, the reductions round according to `frm` and set the flags in `fflags`, the CSRs of the [scalar F and D extensions](/riscv-floating-point-f-and-d#fcsr).

<Quiz id="q3" />

## Widening: results twice as wide {#widening}

Two 8-bit numbers can have a 16-bit product: $100 \times 3 = 300$ does not fit in a signed byte. A plain `vmul` keeps only the low SEW bits of each product, so the answer wraps around. A **widening** instruction writes results that are twice as wide as its sources.

Widening instructions start with `vw` (`vfw` for floating point). Their destination has [element width](/rvv-strip-mining-and-arithmetic#eew-emul) EEW = 2×SEW, and since it holds the same `vl` elements, it needs twice as many registers: EMUL = 2×LMUL. Each instruction comes in up to four forms.

| Form | Sources | Example | Element $i$ of the result |
|---|---|---|---|
| `.vv` | two narrow vectors | `vwadd.vv vd, vs2, vs1` | `vs2[i] + vs1[i]`, 2×SEW bits |
| `.vx` | narrow vector, scalar | `vwadd.vx vd, vs2, rs1` | `vs2[i] + x[rs1]` |
| `.wv` | wide vector, narrow vector | `vwadd.wv vd, vs2, vs1` | `vs2[i] + vs1[i]`, `vs2` already 2×SEW |
| `.wx` | wide vector, scalar | `vwadd.wx vd, vs2, rs1` | `vs2[i] + x[rs1]` |

The integer set has signed and unsigned versions: `vwadd`/`vwaddu` and `vwsub`/`vwsubu`, `vwmul`, `vwmulu` and `vwmulsu` (signed times unsigned), and the multiply-adds `vwmacc`, `vwmaccu`, `vwmaccsu` and `vwmaccus`, which add a full 2×SEW-bit product into a 2×SEW-bit accumulator. The signed versions sign-extend the narrow operands before they compute, the unsigned versions zero-extend them. The assembler also accepts `vwcvt.x.x.v vd, vs`, which is `vwadd.vx` with `x0`: a pure widening copy. Floating point has `vfwadd`, `vfwsub`, `vfwmul`, `vfwmacc` and its negated forms, and conversions such as `vfwcvt.f.f.v` from single to double precision.

Take SEW = 8 and LMUL = 1 on a machine with VLEN = 128, so that a register holds 16 bytes. `vwmul.vv v2, v8, v9` multiplies the 16 bytes of `v8` by those of `v9`, and the 16 products of 16 bits each fill 256 bits, the two registers `v2` and `v3` (Figure 3).

![Top: registers v8 and v9 each hold 16 elements of 8 bits at SEW 8 and LMUL 1, element 0 on the right. Bottom: the destination of vwmul.vv v2, v8, v9 holds the same 16 elements at 16 bits each, so it fills two registers: elements 0 to 7 in v2 and elements 8 to 15 in v3. Labels give EEW 8 and EMUL 1 for the sources and EEW 16 and EMUL 2 for the destination.](figures/widen.svg)

*Figure 3. A widening multiply at SEW = 8, LMUL = 1: the destination group is twice as large as each source.*

The kernel below multiplies four signed bytes both ways and also tries the extension and narrowing instructions of the next two sections.

```asm id="widths-kernel"
# void widths(struct widths *out, const signed char *a, const signed char *b)
        .text
        .globl  widths
widths:
        vsetivli  zero, 4, e8, m1, ta, ma  # 4 int8 elements
        vle8.v    v8, (a1)              # a
        vle8.v    v9, (a2)              # b
        vmul.vv   v10, v8, v9           # int8 products, low 8 bits only
        vwmul.vv  v2, v8, v9            # int16 products in v2..v3
        vncvt.x.x.w v11, v2             # back to int8: keep the low byte
        csrwi     vxsat, 0
        vnclip.wi v12, v2, 0            # back to int8: saturate
        csrr      t0, vxsat             # 1 if any element saturated
        vsetivli  zero, 4, e32, m1, ta, ma # SEW = 32 for the extensions
        vsext.vf4 v4, v8                # int8 -> int32, sign-extend
        vzext.vf4 v5, v8                # int8 -> int32, zero-extend
```

```text id="widths-out"
a              100  -100    50  -128
b                3     3     3    -1
vmul.vv         44   -44  -106  -128
vwmul.vv       300  -300   150   128
vncvt.x.x.w     44   -44  -106  -128
vnclip.wi      127  -128   127   127
vsext.vf4      100  -100    50  -128
vzext.vf4      100   156    50   128
vxsat after vnclip = 1
vwadd.vv at e8, m4: runs
vwadd.vv at e8, m8: illegal instruction (SIGILL)
vwadd.vv at e64, m1: illegal instruction (SIGILL)
```

<details><summary>Full program</summary>

After the shown part, the kernel stores every result for the driver. Three tiny functions run `vwadd.vv` under three settings of `vtype`, and the driver catches the illegal-instruction signal.

```asm title="widths.S"
# void widths(struct widths *out, const signed char *a, const signed char *b)
        .text
        .globl  widths
widths:
        vsetivli  zero, 4, e8, m1, ta, ma  # 4 int8 elements
        vle8.v    v8, (a1)              # a
        vle8.v    v9, (a2)              # b
        vmul.vv   v10, v8, v9           # int8 products, low 8 bits only
        vwmul.vv  v2, v8, v9            # int16 products in v2..v3
        vncvt.x.x.w v11, v2             # back to int8: keep the low byte
        csrwi     vxsat, 0
        vnclip.wi v12, v2, 0            # back to int8: saturate
        csrr      t0, vxsat             # 1 if any element saturated
        vsetivli  zero, 4, e32, m1, ta, ma # SEW = 32 for the extensions
        vsext.vf4 v4, v8                # int8 -> int32, sign-extend
        vzext.vf4 v5, v8                # int8 -> int32, zero-extend
        vse8.v    v10, (a0)             # store everything for printing
        addi      a1, a0, 8
        vse16.v   v2, (a1)
        addi      a1, a0, 16
        vse8.v    v11, (a1)
        addi      a1, a0, 20
        vse8.v    v12, (a1)
        addi      a1, a0, 24
        vse32.v   v4, (a1)
        addi      a1, a0, 40
        vse32.v   v5, (a1)
        sd        t0, 56(a0)
        ret

# Three widening adds, to see which vtype settings allow them
        .globl  wide_e8m4
wide_e8m4:
        vsetvli   t0, zero, e8, m4, ta, ma
        vwadd.vv  v8, v0, v4            # destination v8..v15, EMUL = 8
        ret
        .globl  wide_e8m8
wide_e8m8:
        vsetvli   t0, zero, e8, m8, ta, ma
        vwadd.vv  v16, v0, v8           # would need EMUL = 16
        ret
        .globl  wide_e64m1
wide_e64m1:
        vsetvli   t0, zero, e64, m1, ta, ma
        vwadd.vv  v2, v4, v5            # would need 128-bit elements
        ret
```

```c title="widths_main.c"
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>

struct widths {
    signed char mul[4], pad[4];
    short wmul[4];
    signed char ncvt[4], clip[4];
    int sext[4], zext[4];
    long vxsat;
};
_Static_assert(offsetof(struct widths, wmul) == 8, "layout");
_Static_assert(offsetof(struct widths, sext) == 24, "layout");
_Static_assert(offsetof(struct widths, vxsat) == 56, "layout");

void widths(struct widths *out, const signed char *a, const signed char *b);
void wide_e8m4(void), wide_e8m8(void), wide_e64m1(void);

static sigjmp_buf env;
static void on_sigill(int sig) { siglongjmp(env, sig); }

static void row(const char *name, const int *v) {
    printf("%-12s", name);
    for (int i = 0; i < 4; i++)
        printf("%6d", v[i]);
    printf("\n");
}

static void try(const char *name, void (*f)(void)) {
    if (sigsetjmp(env, 1) == 0) {
        f();
        printf("%s: runs\n", name);
    } else {
        printf("%s: illegal instruction (SIGILL)\n", name);
    }
}

int main(void) {
    static const signed char a[4] = {100, -100, 50, -128}, b[4] = {3, 3, 3, -1};
    struct widths w;
    int v[4];
    widths(&w, a, b);
    for (int i = 0; i < 4; i++) v[i] = a[i];
    row("a", v);
    for (int i = 0; i < 4; i++) v[i] = b[i];
    row("b", v);
    for (int i = 0; i < 4; i++) v[i] = w.mul[i];
    row("vmul.vv", v);
    for (int i = 0; i < 4; i++) v[i] = w.wmul[i];
    row("vwmul.vv", v);
    for (int i = 0; i < 4; i++) v[i] = w.ncvt[i];
    row("vncvt.x.x.w", v);
    for (int i = 0; i < 4; i++) v[i] = w.clip[i];
    row("vnclip.wi", v);
    row("vsext.vf4", w.sext);
    row("vzext.vf4", w.zext);
    printf("vxsat after vnclip = %ld\n", w.vxsat);

    struct sigaction sa = {0};
    sa.sa_handler = on_sigill;
    sigaction(SIGILL, &sa, NULL);
    try("vwadd.vv at e8, m4", wide_e8m4);
    try("vwadd.vv at e8, m8", wide_e8m8);
    try("vwadd.vv at e64, m1", wide_e64m1);
    return 0;
}
```

</details>

The `vmul.vv` row keeps only the low byte of each product: 300 becomes $300 - 256 = 44$, and $(-128) \times (-1) = 128$ becomes −128. The `vwmul.vv` row has the true products. Four rules govern every widening instruction.

1. **LMUL is at most 4.** A [register group](/rvv-vector-model#lmul) holds at most 8 registers, so EMUL = 2×LMUL must not exceed 8. Widening at LMUL = 8 would need 16 registers and is a reserved encoding; QEMU raises an illegal-instruction exception, which Linux delivers to the program as the signal SIGILL.
2. **The doubled width must exist.** [ELEN](/rvv-vector-model#vlen-elen), the widest element any instruction can produce, is 64 bits in the V extension, so widening starts from at most 32-bit elements. At SEW = 64, QEMU again raises an illegal-instruction exception.
3. **The destination is a group of EMUL registers.** Its number must be a multiple of 2×LMUL: at LMUL = 1, `v2` works and `v3` does not.
4. **Overlap is restricted.** A destination may overlap a narrow source only in the highest-numbered part of the destination group, and only when the source fills at least one whole register. At LMUL = 1, `vwadd.vv v2, v3, v4` is legal, because `v3` is the upper half of `v2`–`v3`, while `vwadd.vv v2, v2, v4` is reserved. A wide source of a `.wv` form has the same width as the destination and may be the destination itself, so `vwadd.wv v2, v2, v4` is the way to accumulate.

The overlap rules exist so that a machine without register renaming can stop in the middle of the instruction for a trap and [resume it later](/rvv-strided-indexed-and-segment-access#traps): the elements a resumed instruction still needs must not have been overwritten.

<Quiz id="q4" />

## Integer extension {#extension}

Scalar code has `lb` and `lbu`, which load a byte and sign- or zero-extend it to 64 bits. Vector loads have no such variants: `vle8.v` loads bytes into 8-bit elements. To compute with bytes in 32-bit elements, a program loads them as bytes and then extends them.

`vsext.vf2`, `vsext.vf4` and `vsext.vf8` sign-extend a source whose elements are SEW/2, SEW/4 or SEW/8 bits wide to SEW bits, and `vzext.vf2` to `vzext.vf8` zero-extend. The source has EEW = SEW/$f$ and EMUL = LMUL/$f$, and the destination has the current SEW and LMUL. In the kernel, `vsext.vf4 v4, v8` under SEW = 32 reads four bytes from `v8` and writes four 32-bit integers to `v4`. The byte −100 has the bit pattern 0x9C, which is 156 as an unsigned number, so the two extensions give −100 and 156, exactly as [sign extension and zero extension](/numbers-in-a-computer#extension) do for scalars.

The source must be a supported width, and its EMUL must not fall below 1/8. `vzext.vf8` therefore needs SEW = 64, since at SEW = 32 its source would have 4-bit elements. A widening instruction is usually better than a separate extension when one fits, because it extends and computes in one step; the extensions are for factors of 4 and 8 and for operations that have no widening form.

## Narrowing: back to the narrow width {#narrowing}

Results often have to go back to the narrow format: a filtered image is stored as bytes again. **Narrowing** instructions start with `vn` (`vfn` for floating point). Their source `vs2` is a wide group with EEW = 2×SEW and EMUL = 2×LMUL, and their destination has the current SEW. The `.w` in `vnsrl.wv`, `vnsrl.wx` and `vnsrl.wi` marks the wide source.

The integer narrowing instructions are the shifts `vnsrl` (logical) and `vnsra` (arithmetic): shift each wide element right, then keep the low SEW bits. Only the low $\log_2(2 \times \text{SEW})$ bits of the shift amount are used, 4 bits when narrowing 16-bit elements to 8. The assembler writes `vnsrl.wx vd, vs2, x0`, a shift by zero, as `vncvt.x.x.w vd, vs2`, a plain narrowing copy. It keeps the low byte of each 16-bit product, so it gives the same results as the wrapped `vmul.vv`. Floating point has `vfncvt.f.f.w` from double to single precision and conversions between floats and narrower integers.

Narrowing has its own overlap rule: the destination may overlap the source group only in its lowest-numbered part, so an overlapping destination must start at the same register as the source. At LMUL = 1, `vnsrl.wi v2, v2, 3` is legal, and the same instruction with destination `v3` is reserved.

The integer narrowing shifts do not check whether the value fits. (The floating-point conversions follow the scalar rules: they round, and a value out of range becomes infinity or the nearest end of the representable range and raises a flag.) A narrowing shift wraps around silently, as `vadd` and `vmul` do when they overflow. Figure 4 compares this with `vnclip`, which the next section explains.

![A number line with the int8 range from -128 to 127 shaded. The four int16 products 300, -300, 150 and 128 are marked; all four lie outside the range, 128 just past its upper end. A table below gives the results: vnclip.wi with shift 0 moves each value to the nearest end of the range, 127, -128, 127 and 127, and sets vxsat; vncvt.x.x.w keeps the low byte, giving 44, -44, -106 and -128, without a flag.](figures/narrow.svg)

*Figure 4. Narrowing the four int16 products to int8. `vnclip` saturates at the ends of the range, `vncvt` wraps around.*

## Fixed point: rounding and saturation {#fixed-point}

Digital signal processing, audio codecs and image filters often compute with **fixed-point** numbers: integers with an implied scale. In the common Q15 format a 16-bit integer $n$ stands for $n/2^{15}$, so 16384 means 0.5 and −32768 means −1. Such code needs two things that plain integer arithmetic lacks. When it shifts right to rescale, it wants to round instead of chopping off the fraction. When a result is too large, it wants the largest value of the format, because a loud sample that wraps around to a large negative value is a click in the audio.

RVV adds two CSRs for this. `vxrm` holds a 2-bit **rounding mode**, and `vxsat` is the **saturation flag**. Both also appear as fields of `vcsr`: `vxrm` in bits 2:1 and `vxsat` in bit 0. They are separate from `frm` and `fflags`, which govern floating point.

### The four rounding modes {#vxrm}

When an instruction shifts a value $v$ right by $d$ bits, it returns $(v \gg d) + r$, where $v \gg d$ is the plain shift, which rounds down, and the increment $r$ (0 or 1) depends on `vxrm`.

| `vxrm` | Name | Rule | $r$ |
|---|---|---|---|
| 0 | rnu | round to nearest, ties up | the highest bit shifted out |
| 1 | rne | round to nearest, ties to even | as rnu, but a tie rounds to an even result |
| 2 | rdn | round down (truncate) | 0 |
| 3 | rod | round to odd | 1 if bits were lost and the result is even |

The scaling shift `vssra.vi v4, v2, 2` divides by 4 with this rounding. A program sets the mode with `csrwi vxrm, 2` or `csrw vxrm, a2` and then shifts six values whose quarters are 1.25, 1.5, 2.5, 1.75, −1.5 and −2.5:

| $x$ | $x/4$ | rnu | rne | rdn | rod |
|---|---|---|---|---|---|
| 5 | 1.25 | 1 | 1 | 1 | 1 |
| 6 | 1.5 | 2 | 2 | 1 | 1 |
| 10 | 2.5 | 3 | 2 | 2 | 3 |
| 7 | 1.75 | 2 | 2 | 1 | 1 |
| −6 | −1.5 | −1 | −2 | −2 | −1 |
| −10 | −2.5 | −2 | −2 | −3 | −3 |

The ties tell the modes apart. For 2.5, rnu goes up to 3 and rne goes to the even neighbour 2, the [round-to-nearest-even rule](/floating-point-arithmetic#grs-rule) of IEEE 754. For −1.5, "up" means towards $+\infty$, so rnu gives −1 while rne gives −2. Rounding down truncates towards $-\infty$: −1.5 becomes −2, unlike C's integer division, which would give −1. Round to odd sets the lowest bit whenever bits were lost, so every inexact result is odd, and a later rounding to fewer bits can still tell that the value was not exact.

<details><summary>Full program</summary>

```asm title="fixed.S"
# Fixed-point kernels: rounding by vxrm, saturating adds, vxsat, Q15 multiply
        .text
# void fx_round(int *out, const int *x, long mode): out[i] = x[i] / 4, rounded by mode
        .globl  fx_round
fx_round:
        csrw      vxrm, a2              # 0 rnu, 1 rne, 2 rdn, 3 rod
        vsetivli  zero, 6, e32, m2, ta, ma
        vle32.v   v2, (a1)
        vssra.vi  v4, v2, 2             # shift right by 2, rounded
        vse32.v   v4, (a0)
        ret

# long fx_add(signed char *sat, signed char *wrap, const signed char *a,
#             const signed char *b): a + b both ways, returns vxsat
        .globl  fx_add
fx_add:
        vsetivli  zero, 4, e8, m1, ta, ma
        vle8.v    v1, (a2)
        vle8.v    v2, (a3)
        vsadd.vv  v3, v1, v2            # saturating
        vadd.vv   v4, v1, v2            # wrapping
        vse8.v    v3, (a0)
        vse8.v    v4, (a1)
        csrr      a0, vxsat
        ret

# void fx_clear(void): clear the sticky saturation flag
        .globl  fx_clear
fx_clear:
        csrwi     vxsat, 0
        ret

# long fx_smul(short *out, const short *a, const short *b): Q15 products, returns vxsat
        .globl  fx_smul
fx_smul:
        csrwi     vxrm, 0               # rnu
        vsetivli  zero, 2, e16, m1, ta, ma
        vle16.v   v1, (a1)
        vle16.v   v2, (a2)
        vsmul.vv  v3, v1, v2            # (a * b) >> 15, rounded and saturated
        vse16.v   v3, (a0)
        csrr      a0, vxsat
        ret
```

```c title="fixed_main.c"
#include <stdio.h>

void fx_round(int *out, const int *x, long mode);
long fx_add(signed char *sat, signed char *wrap, const signed char *a, const signed char *b);
void fx_clear(void);
long fx_smul(short *out, const short *a, const short *b);

static void bytes(const char *name, const signed char *v) {
    printf("%-10s", name);
    for (int i = 0; i < 4; i++)
        printf("%6d", v[i]);
    printf("\n");
}

int main(void) {
    static const char *mode[4] = {"rnu", "rne", "rdn", "rod"};
    static const int x[6] = {5, 6, 10, 7, -6, -10};
    int q[6];
    printf("x           5   6  10   7  -6 -10   (x/4 = 1.25 1.5 2.5 1.75 -1.5 -2.5)\n");
    for (long m = 0; m < 4; m++) {
        fx_round(q, x, m);
        printf("vxrm=%ld %s ", m, mode[m]);
        for (int i = 0; i < 6; i++)
            printf("%4d", q[i]);
        printf("\n");
    }

    static const signed char a[4] = {100, -100, 60, 120}, b[4] = {50, -50, 50, 7};
    static const signed char c[4] = {1, 2, 3, 4}, d[4] = {1, 1, 1, 1};
    signed char sat[4], wrap[4];
    fx_clear();
    long s0 = fx_add(sat, wrap, c, d);
    long s1 = fx_add(sat, wrap, a, b);
    bytes("vsadd.vv", sat);
    bytes("vadd.vv", wrap);
    long s2 = fx_add(sat, wrap, c, d);
    printf("vxsat: %ld after 1+1 ..., %ld after 100+50 ..., %ld after 1+1 ... again\n", s0, s1, s2);

    static const short qa[2] = {16384, -32768}, qb[2] = {16384, -32768};
    short qp[2];
    fx_clear();
    long s3 = fx_smul(qp, qa, qb);
    printf("vsmul Q15: 0.5 * 0.5 -> %d, -1 * -1 -> %d, vxsat = %ld\n", qp[0], qp[1], s3);
    return 0;
}
```

</details>

The specification leaves `vxrm` and `vxsat` with arbitrary values at reset, so code that rounds should set `vxrm` itself before it relies on a mode.

### Saturation and the sticky flag {#saturation}

A **saturating** instruction replaces a result that does not fit with the nearest value that does, and sets `vxsat` to 1. `vsadd` and `vssub` saturate to the signed range, `vsaddu` and `vssubu` to the unsigned range. For four pairs of signed bytes the program prints:

| $a + b$ | `vadd.vv` | `vsadd.vv` |
|---|---|---|
| 100 + 50 | −106 | 127 |
| −100 + (−50) | 106 | −128 |
| 60 + 50 | 110 | 110 |
| 120 + 7 | 127 | 127 |

The sums 150 and −150 do not fit in a byte; `vadd` wraps them around and `vsadd` stops at 127 and −128. The other two fit, so both instructions agree.

`vxsat` is **sticky**: instructions only ever set it, and only software clears it. In the run, the flag is 0 after an add that does not saturate, becomes 1 after the add above, and is still 1 after a further add that does not saturate. A filter can therefore run over a whole buffer and check once at the end whether anything clipped.

`vnclip.wi` and `vnclipu.wi` (and their `.wv` and `.wx` forms) combine everything in one narrowing step: shift the wide value right, round by `vxrm`, then saturate to the narrow signed or unsigned range and set `vxsat` if any element saturated. Rounding happens before saturation. In the widening kernel, `vnclip.wi v12, v2, 0` narrows the products 300, −300, 150 and 128 to 127, −128, 127 and 127 and sets `vxsat` to 1, while `vncvt.x.x.w` wraps them (Figure 4). The shift amount is the scaling: a Q15 product in 32 bits is narrowed back to Q15 with a shift of 15.

> [!DEEPER] Going deeper: the other fixed-point instructions
>
> `vaadd`, `vaaddu`, `vasub` and `vasubu` are **averaging** adds: they compute $(a + b)$ in full precision and shift it right by one bit, rounded by `vxrm`, so the average of two bytes never overflows. `vssrl` and `vssra` are the scaling shifts used above.
>
> `vsmul` is the **fractional multiply** for Q formats. It forms the 2×SEW-bit product, shifts it right by SEW − 1 bits with rounding, and saturates. In Q15, $0.5 \times 0.5$ is $16384 \times 16384 = 2^{28}$, and $2^{28} \gg 15 = 8192$, which is 0.25. The one product that cannot fit is $(-1) \times (-1)$: $2^{30} \gg 15 = 32768$ is one more than the largest int16, so the result saturates to 32767 and `vxsat` is set. The program prints 8192, 32767 and a set flag.
>
> No single instruction saturates a signed wide value into an unsigned narrow one. The specification suggests `vmax.vx` with 0 to remove negative values, then a `vsetvli` to the narrow SEW and `vnclipu`; that sequence does not set `vxsat` for the negative values.

<Quiz id="q5" />

<Quiz id="q6" />

## A dot product {#dot-product}

The dot product $\sum_i a_i b_i$ is the inner loop of matrix multiplication, of filters and of neural-network inference, where 8-bit integer weights are common. It needs every idea of this chapter: element-wise products, wider results, and a reduction.

### Int8: widen, multiply, reduce {#int8-dot}

The product of two signed bytes lies between $-128 \times 127 = -16256$ and $(-128) \times (-128) = 16384$, so it always fits in 16 bits. A sum of many products does not: 1000 products of 16384 add up to 16384000, far beyond the 16-bit limit of 32767, so the sum needs 32 bits. The kernel below multiplies with `vwmul.vv` into 16-bit products and adds them with the widening reduction `vwredsum.vs`, which sign-extends each 16-bit element and adds it into a 32-bit sum in element 0.

```asm id="dot8-kernel"
# long dot8(const signed char *a, const signed char *b, long n)
        .text
        .globl  dot8
dot8:
        vsetivli    zero, 1, e32, m1, ta, ma
        vmv.s.x     v8, zero            # v8[0] = 0, a 32-bit running sum
1:
        vsetvli     t0, a2, e8, m1, ta, ma  # vl bytes in this strip
        vle8.v      v1, (a0)
        vle8.v      v2, (a1)
        vwmul.vv    v4, v1, v2          # int16 products in v4..v5
        vsetvli     zero, t0, e16, m2, ta, ma  # same vl, SEW = 16
        vwredsum.vs v8, v4, v8          # v8[0] += sum of products, int32
        add         a0, a0, t0
        add         a1, a1, t0
        sub         a2, a2, t0
        bnez        a2, 1b
        vsetivli    zero, 1, e32, m1, ta, ma  # read v8[0] as 32 bits
        vmv.x.s     a0, v8
        ret
```

Three details make it correct.

- **Two `vsetvli` per strip.** The products have SEW = 16, so the reduction runs under `e16`. Switching from `e8, m1` to `e16, m2` keeps the ratio SEW/LMUL, and with it VLMAX, so passing the old `vl` in `t0` gives the same `vl` back ([the rules for vl](/rvv-vector-model#vl-rules)).
- **The running sum is `v8[0]`.** It is both the seed `vs1` and the destination `vd`, so every strip adds to it, and a strip with `vl` = 0 leaves it alone.
- **Reading the result needs SEW = 32.** `vmv.x.s` reads an element of SEW bits. Under the loop's last setting, `e16`, it would return only the low 16 bits of the sum, so the kernel sets `e32` before it reads.

This kernel reduces once per strip, and each reduction must wait for the previous one, because all of them add into `v8[0]`. A faster version keeps 32-bit partial sums in a vector instead: widen the products with `vwmul.vv`, add them into a 32-bit accumulator group with `vwadd.wv`, and run one `vredsum.vs` after the loop. gcc writes exactly that loop from plain C, as the box at the end of this section shows.

### Float: accumulate, then reduce once {#float-dot}

For floats the same idea is the standard pattern: keep VLMAX partial sums in an accumulator register, add one strip's products into it with `vfmacc.vv` (the multiply-add of [SAXPY](/rvv-strip-mining-and-arithmetic#saxpy)), and reduce once at the end.

```asm id="fdot-kernel"
# float fdot(const float *x, const float *y, long n)
        .globl  fdot
fdot:
        vsetvli     t0, zero, e32, m1, ta, ma  # vl = VLMAX
        vmv.v.i     v8, 0               # VLMAX partial sums, all 0.0
1:
        vsetvli     t0, a2, e32, m1, tu, ma  # tu: lanes past vl keep their sums
        vle32.v     v1, (a0)
        vle32.v     v2, (a1)
        vfmacc.vv   v8, v1, v2          # v8[i] += x[i] * y[i]
        slli        t1, t0, 2
        add         a0, a0, t1
        add         a1, a1, t1
        sub         a2, a2, t0
        bnez        a2, 1b
        vsetvli     t0, zero, e32, m1, ta, ma  # all VLMAX lanes again
        vmv.s.x     v9, zero            # v9[0] = +0.0
        vfredusum.vs v9, v8, v9         # one reduction at the very end
        vfmv.f.s    fa0, v9
        ret
```

The **[tail policy](/rvv-vector-model#tail-mask)** matters here for the first time in a strip-mined loop. In the last strip `vl` may be smaller than VLMAX, and the accumulator elements from `vl` upwards are tail elements that still hold partial sums. With `tu` (tail undisturbed) they keep their values. With `ta` the hardware may fill them with all ones, which as a float is a NaN, and the final sum is lost. Figure 5 follows $n = 10$ at VLMAX = 4: in the last strip only lanes 0 and 1 are added to, and lanes 2 and 3 must survive until the reduction.

![The accumulator v8 has four lanes, numbered 3 to 0 from left to right, and p sub i stands for x sub i times y sub i. Strip 1 adds p0 to p3 into the four lanes and strip 2 adds p4 to p7. Strip 3, with vl equal to 2, adds p8 to lane 0 and p9 to lane 1, while lanes 2 and 3 are marked kept by tu. After the loop the lanes hold p3+p7, p2+p6, p1+p5+p9 and p0+p4+p8, and vfredusum adds the seed 0 and the four lanes into element 0 of v9.](figures/dot-strips.svg)

*Figure 5. Ten products at VLMAX = 4. Each lane collects every fourth product, and one reduction adds the lanes after the loop.*

The driver runs both kernels and compares them with scalar loops in C, at VLEN = 128:

```text id="dot-out"
VLEN = 128
int8, all -128:  vector 16384000, scalar 16384000
int8, mixed:     vector 188728, scalar 188728
float, 1001 x 0.1: vector 100.1002, scalar 100.0990
float, ta instead of tu: 100.1002
```

<details><summary>Full program</summary>

`dot.S` holds `dot8`, `fdot` and `fdot_ta`, a copy of `fdot` whose loop uses `ta`.

```asm title="dot.S"
# long dot8(const signed char *a, const signed char *b, long n)
        .text
        .globl  dot8
dot8:
        vsetivli    zero, 1, e32, m1, ta, ma
        vmv.s.x     v8, zero            # v8[0] = 0, a 32-bit running sum
1:
        vsetvli     t0, a2, e8, m1, ta, ma  # vl bytes in this strip
        vle8.v      v1, (a0)
        vle8.v      v2, (a1)
        vwmul.vv    v4, v1, v2          # int16 products in v4..v5
        vsetvli     zero, t0, e16, m2, ta, ma  # same vl, SEW = 16
        vwredsum.vs v8, v4, v8          # v8[0] += sum of products, int32
        add         a0, a0, t0
        add         a1, a1, t0
        sub         a2, a2, t0
        bnez        a2, 1b
        vsetivli    zero, 1, e32, m1, ta, ma  # read v8[0] as 32 bits
        vmv.x.s     a0, v8
        ret

# float fdot(const float *x, const float *y, long n)
        .globl  fdot
fdot:
        vsetvli     t0, zero, e32, m1, ta, ma  # vl = VLMAX
        vmv.v.i     v8, 0               # VLMAX partial sums, all 0.0
1:
        vsetvli     t0, a2, e32, m1, tu, ma  # tu: lanes past vl keep their sums
        vle32.v     v1, (a0)
        vle32.v     v2, (a1)
        vfmacc.vv   v8, v1, v2          # v8[i] += x[i] * y[i]
        slli        t1, t0, 2
        add         a0, a0, t1
        add         a1, a1, t1
        sub         a2, a2, t0
        bnez        a2, 1b
        vsetvli     t0, zero, e32, m1, ta, ma  # all VLMAX lanes again
        vmv.s.x     v9, zero            # v9[0] = +0.0
        vfredusum.vs v9, v8, v9         # one reduction at the very end
        vfmv.f.s    fa0, v9
        ret

# float fdot_ta(const float *x, const float *y, long n): the same loop with ta (wrong)
        .globl  fdot_ta
fdot_ta:
        vsetvli     t0, zero, e32, m1, ta, ma
        vmv.v.i     v8, 0
1:
        vsetvli     t0, a2, e32, m1, ta, ma  # ta: lanes past vl may become all ones
        vle32.v     v1, (a0)
        vle32.v     v2, (a1)
        vfmacc.vv   v8, v1, v2
        slli        t1, t0, 2
        add         a0, a0, t1
        add         a1, a1, t1
        sub         a2, a2, t0
        bnez        a2, 1b
        vsetvli     t0, zero, e32, m1, ta, ma
        vmv.s.x     v9, zero
        vfredusum.vs v9, v8, v9
        vfmv.f.s    fa0, v9
        ret
```

```c title="dot_main.c"
#include <stdio.h>

long dot8(const signed char *a, const signed char *b, long n);
float fdot(const float *x, const float *y, long n);
float fdot_ta(const float *x, const float *y, long n);

enum { N8 = 1000, NF = 1001 };
static signed char a[N8], b[N8];
static float x[NF], y[NF];

static long dot8_scalar(long n) {
    long s = 0;
    for (long i = 0; i < n; i++)
        s += a[i] * b[i];
    return s;
}

int main(void) {
    unsigned long vlenb;
    __asm__ volatile("csrr %0, vlenb" : "=r"(vlenb));
    printf("VLEN = %lu\n", 8 * vlenb);

    for (int i = 0; i < N8; i++)
        a[i] = b[i] = -128;
    printf("int8, all -128:  vector %ld, scalar %ld\n", dot8(a, b, N8), dot8_scalar(N8));
    for (int i = 0; i < N8; i++) {
        a[i] = (signed char)(7 * i);
        b[i] = (signed char)(13 * i + 5);
    }
    printf("int8, mixed:     vector %ld, scalar %ld\n", dot8(a, b, N8), dot8_scalar(N8));

    float s = 0.0f;
    for (int i = 0; i < NF; i++) {
        x[i] = 0.1f;
        y[i] = 1.0f;
        s += x[i] * y[i];
    }
    printf("float, 1001 x 0.1: vector %.4f, scalar %.4f\n", fdot(x, y, NF), s);
    printf("float, ta instead of tu: %.4f\n", fdot_ta(x, y, NF));
    return 0;
}
```

</details>

The integer results agree with the scalar loop, for the worst case of 1000 products of 16384 and for bytes $a_i = 7i$ and $b_i = 13i + 5$ wrapped to signed bytes. The float results do not, and both are reasonable. The data are 1001 copies of `0.1f`, whose exact sum is about 100.1000. The scalar loop adds each 0.1 to a single total that grows to 100, and the larger the total, the more each addition rounds away; it ends at 100.0990. The vector loop keeps four partial sums near 25, so each step loses less, and ends at 100.1002. The same binary on a machine with VLEN = 256 keeps eight partial sums and prints 100.1001. A [vector-length agnostic](/rvv-strip-mining-and-arithmetic#vla) program gives the same result on every VLEN only when its arithmetic is exact or element-wise; floating-point reductions depend on how the elements were grouped.

The line for `ta` shows the same value as `tu`, because QEMU leaves tail elements undisturbed by default, which `ta` allows. QEMU has an option to fill agnostic tail elements with ones instead ([used in the vector model](/rvv-vector-model#tail-mask)), and with it the `ta` version prints `nan` while `fdot` still prints 100.1002. A loop that happens to work on one implementation can therefore fail on another, and testing with that option is a cheap way to find such bugs.

> [!REALRUN] On a real machine
> The Ubuntu cross compiler, gcc 15, vectorizes a float sum and an int8 dot product written as plain C loops. Compiled with `-O3 -march=rv64gcv`, the vector instructions it emits are, in order:
>
> ```c id="autovec-src"
> float sum(const float *x, long n)
> {
>     float s = 0;
>     for (long i = 0; i < n; i++)
>         s += x[i];
>     return s;
> }
> ```
>
> ```text id="autovec-out"
> == sum, -O3
> vsetvli vle32.v vsetivli vfmv.s.f vsetvli vfredosum.vs vfmv.f.s
> == sum, -O3 -ffast-math
> vsetvli vmv.v.i vsetvli vle32.v vfadd.vv vsetvli vmv.s.x vfredusum.vs vfmv.f.s
> == dot, -O3
> vsetvli vmv.v.i vsetvli vle8.v vle8.v vwmul.vv vmv1r.v vsetvli vwadd.wv vsetvli vmv.s.x vredsum.vs vmv.x.s
> ```
>
> Without permission to reorder, gcc must reproduce the scalar loop's rounding, so it calls `vfredosum` on every strip. With `-ffast-math`, which allows reassociation, it accumulates with `vfadd.vv` and calls `vfredusum` once after the loop, the pattern of `fdot`. For the int8 dot product (`s += a[i] * b[i]` with an `int` sum) it widens twice, `vwmul.vv` and then `vwadd.wv` into 32-bit partial sums, and reduces once with `vredsum.vs`.

<Quiz id="q7" />

<Quiz id="q8" />

## Exercise: summing bytes {#exercise}

**Problem.** A program sums 1000 pixel values, each an unsigned byte from 0 to 255. A first attempt loads strips with `vle8.v` under `e8, m1` and accumulates with `vwredsumu.vs` into `v8[0]`, as `dot8` does. Is the result always right? If not, after how many bytes of value 255 does it go wrong, and how should the loop change?

> [!SOLUTION] Show solution
>
> 1. At SEW = 8, `vwredsumu.vs` zero-extends the bytes and adds them into a scalar of $2 \times 8 = 16$ bits. The running sum in `v8[0]` is therefore a 16-bit number, whose largest value is $2^{16} - 1 = 65535$.
> 2. The largest possible total is
>
>    $$
>    255 \times 1000 = 255000,
>    $$
>
>    which needs 18 bits. A 16-bit running sum wraps around without a flag.
> 3. With every byte 255, the sum is still exact after 257 bytes, $257 \times 255 = 65535$, and wraps at byte 258, since $258 \times 255 = 65790$ exceeds 65535.
> 4. Make the accumulator 32 bits wide. Load the bytes under `e8, m1`, switch to `e16, m2` with the same `vl`, zero-extend with `vzext.vf2 v4, v1`, and add with `vwredsumu.vs v8, v4, v8`, which now adds 16-bit elements into a 32-bit sum. A 32-bit sum holds up to $2^{32} - 1 = 4294967295$, enough for more than 16 million bytes of 255. Read the result under `e32` before `vmv.x.s`.

The reductions here all ended in element 0, and the kernels used `vmv.s.x` and `vmv.x.s` to move values between that element and an `x` register. [The next chapter](/rvv-permutations-and-vector-state) treats these scalar moves together with the instructions that move elements across a register: slides, gathers and compress.

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, version 20250508, chapter "V" Standard Extension for Vector Operations, version 1.0: vector operands, widening and narrowing arithmetic, integer extension, fixed-point arithmetic and the `vxrm`, `vxsat` and `vcsr` registers, and vector reduction operations.
- IEEE 754-2019, Standard for Floating-Point Arithmetic, for single precision and the maximumNumber operation.
