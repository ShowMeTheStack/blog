---
title: "The Vector Extension II: Strip-Mining, Unit-Stride Memory and Arithmetic (memcpy and SAXPY)"
slug: "rvv-strip-mining-and-arithmetic"
date: "2026-12-22"
updated: "2026-12-22"
description: "Unit-stride vector loads and stores, the element width a load carries in its opcode, the strip-mining loop and the operand forms of vector arithmetic, put to work in a vector memcpy and SAXPY that run unchanged on any vector length, in assembly, with C intrinsics and from the compiler."
tags: [riscv, rvv, vector-extension, strip-mining, simd, memcpy, saxpy, intrinsics, autovectorization]
series: "riscv"
series_order: 13
teaches: [rvv-unit-stride-access, rvv-eew-and-emul, rvv-strip-mining-loop, rvv-operand-forms, rvv-vector-memcpy, rvv-saxpy, rvv-c-intrinsics, rvv-vector-length-agnostic]
mentions: [vmips-daxpy, auto-vectorization-real-run, loop-carried-dependence, lanes-strip-mining-masks, rvv-vsetvli-and-avl]
prerequisites: [rvv-vector-model]
merged_from: []
---

[The previous chapter](/rvv-vector-model) set up the vector unit: 32 registers of VLEN bits each, the `vtype` register with its element width SEW and grouping LMUL, and `vsetvli`, which turns a requested element count (the AVL) into a vector length `vl`. Nothing there moves data or computes anything. This chapter adds the instructions that do. Unit-stride loads and stores bring consecutive elements into registers and back, arithmetic instructions combine vectors with vectors or with scalars, and a short loop, the strip-mining loop, applies them to an array of any length.

Two classic kernels come out of these pieces: a byte copy, the heart of `memcpy`, and SAXPY, $y = a x + y$ in single precision. Both run unchanged on machines with different VLEN. The chapter then writes SAXPY again with C intrinsics and looks at the loop gcc produces from plain C.

**Prerequisites:** [the vector model](/rvv-vector-model) for VLEN, SEW, LMUL, VLMAX, `vl` and the AVL rules of `vsetvli`, and [strip mining and masks in general](/data-level-parallelism#strip-mining) from the architecture series.

## Unit-stride loads and stores {#unit-stride}

Arithmetic works on registers, while the data lives in memory, and the most common layout by far is an array whose elements sit next to each other. A **unit-stride** access reads or writes such consecutive elements.

The load `vle32.v v1, (a1)` reads `vl` elements of 32 bits from consecutive addresses starting at the address in `a1`, and element $i$ comes from address $\texttt{a1} + 4i$. The store `vse32.v v3, (a3)` writes `vl` elements back the same way. There is one load and one store per element width: `vle8.v`, `vle16.v`, `vle32.v` and `vle64.v`, and `vse8.v` to `vse64.v`.

The address is a register in parentheses with nothing in front of it. A scalar load such as `lw t0, 8(a1)` has a 12-bit offset field, but vector loads and stores have no offset field, so a loop moves its pointer with an `add` before the next access.

Take `vtype` set to SEW = 32 and LMUL = 1 on a machine with VLEN = 128, so that VLMAX is $128/32 = 4$, and suppose `vl` = 4 and `a1` = 1000. The load reads the 16 bytes from 1000 to 1015 as four integers. The integer at 1000 becomes element 0, which sits in the lowest-numbered bits of the register, and the one at 1012 becomes element 3. Figure 1 draws the register the way the specification does, with element 0 on the right.

![Four 32-bit integers in memory at addresses 1000, 1004, 1008 and 1012 hold 1, 2, 3 and 4. Arrows take them into register v1, whose 128 bits are split into four elements: element 0 on the right holds 1 from address 1000, element 1 holds 2, element 2 holds 3 and element 3 on the left holds 4 from address 1012.](figures/unit-stride.svg)

*Figure 1. `vle32.v v1, (a1)` with `a1` = 1000 and `vl` = 4. Element $i$ comes from address $1000 + 4i$.*

Three rules make the instruction precise.

- **Only elements below `vl` are accessed.** With `vl` = 2 the same load reads bytes 1000 to 1007 and nothing beyond (nor anything below `vstart`, which is 0 in ordinary code), and the elements of `v1` from `vl` upwards are tail elements, handled by the [tail policy](/rvv-vector-model): with `ta`, as in all the code here, they may keep their old values or be filled with all ones. A load at the very end of an array therefore never touches memory past it, which matters in the last pass of a loop.
- **Alignment.** If an element is not naturally aligned, as a 32-bit element at address 1002 would be, the hardware either transfers it or raises an address-misaligned exception on that element. Whether vector accesses may be misaligned is independent of what scalar loads allow.
- **Masking.** Every vector load and store can take a mask, written `v0.t` at the end, so that only elements whose mask bit is 1 are accessed. Masks are the subject of [a later chapter](/rvv-masks-and-fault-only-first); all code here is unmasked.

> [!DEEPER] Going deeper: where vector loads live in the encoding
>
> Vector loads and stores reuse the major opcodes of the scalar floating-point loads and stores, LOAD-FP and STORE-FP. The 3-bit width field tells them apart: `flh`, `flw`, `fld` and `flq` use the codes 001, 010, 011 and 100, and the vector loads take the remaining four, 000 for 8-bit elements, 101 for 16, 110 for 32 and 111 for 64. The bits that hold the scalar instruction's 12-bit offset carry vector fields instead: the mask bit `vm`, the addressing mode (unit-stride, strided or indexed) and a field for segment loads. That is the reason vector loads have no room for an offset.
>
> Two more unit-stride instructions, `vlm.v` and `vsm.v`, load and store a mask register as $\lceil \text{vl}/8 \rceil$ bytes. They belong with masks and come back in that chapter.

<Quiz id="q1" />

## EEW and EMUL: the width is in the opcode {#eew-emul}

A loop often reads data of one width and computes at another. Pixels are 8-bit, audio samples 16-bit, and a sum of them may need 32 bits. A copy routine wants bytes whatever `vtype` currently says. For this reason the width of a vector load or store is written in the instruction itself.

The specification calls the width an instruction uses its **effective element width**, EEW. For most arithmetic instructions EEW is simply SEW. For a load or store, EEW is the number in the mnemonic: `vle16.v` has EEW = 16 whatever SEW is. The number of elements does not change: it is still `vl`. Elements of a different width need a different number of registers, and the **effective LMUL**, EMUL, is

$$
\text{EMUL} = \frac{\text{EEW}}{\text{SEW}} \times \text{LMUL}.
$$

Take `vtype` with SEW = 16 and LMUL = 2 at VLEN = 128. VLMAX is $2 \times 128/16 = 16$, so suppose `vl` = 16, and load into `v8` with each of the four widths:

- `vle8.v`: EMUL $= \frac{8}{16} \times 2 = 1$. Sixteen bytes are 128 bits, one register, `v8`.
- `vle16.v`: EMUL = 2, the same as LMUL. 256 bits fill `v8` and `v9`.
- `vle32.v`: EMUL = 4. 512 bits fill `v8` to `v11`.
- `vle64.v`: EMUL = 8. 1024 bits fill `v8` to `v15`.

![Four rows for a vtype of SEW 16 and LMUL 2 at VLEN 128 with vl equal to 16. vle8.v with EEW 8 has EMUL 1 and fills one register, v8. vle16.v with EEW 16 has EMUL 2 and fills v8 and v9. vle32.v with EEW 32 has EMUL 4 and fills v8 to v11. vle64.v with EEW 64 has EMUL 8 and fills v8 to v15. Each row holds the same 16 elements.](figures/eew-emul.svg)

*Figure 2. The same 16 elements at four widths. EMUL grows with EEW, so every operand holds `vl` elements.*

The ratio rule keeps every operand the same length in elements. VLMAX is $\text{LMUL} \times \text{VLEN}/\text{SEW}$, and because EEW/EMUL equals SEW/LMUL, a group of EMUL registers holds exactly VLMAX elements of EEW bits. The specification attaches three conditions.

- EMUL must lie between 1/8 and 8. Under `e8, m8`, a `vle64.v` would need EMUL = 64, and its encoding is reserved.
- The register number must suit EMUL: with EMUL = 4 it must be a multiple of 4 (`v8` works, `v6` does not), exactly as for [register groups](/rvv-vector-model) under LMUL.
- EEW must be a supported element width. A load of 64-bit elements on a machine whose largest element is 32 bits, such as a small embedded core with the Zve32x subset, raises an illegal-instruction exception.

The specification's own mixed-width example shows why this is useful. It sets `e16, m4`, loads 16-bit values with `vle16.v`, multiplies them into 32-bit products (a widening instruction, taught in [the chapter on widening operations](/rvv-reductions-widening-and-fixed-point)), and switches to `e32, m8` with `vsetvli x0, x0, e32, m8, ta, ma`. That form keeps `vl`, which is allowed because VLMAX is the same for both settings, $4 \times \text{VLEN}/16 = 8 \times \text{VLEN}/32$.

<Quiz id="q2" />

## The strip-mining loop {#strip-mining-loop}

An array rarely has exactly VLMAX elements, and its length is usually known only at run time. The [architecture chapter](/data-level-parallelism#strip-mining) cut such a loop into strips of at most the maximum vector length. In RVV the strips come from `vsetvli` itself, so the loop needs no arithmetic to plan them.

The pattern has five steps. Set `vl` from the number of elements left, load, compute, store, then advance every pointer by `vl` elements and subtract `vl` from the count, and repeat while elements remain. Here it is for `z[i] = x[i] + y[i]` on 32-bit integers, with `n` in `a0` and the three array pointers in `a1`, `a2` and `a3`. The lines that use `a4` and `a5` log `vl` and count the strips; they are there only so that the driver can print them.

```asm id="vadd-loop"
# long vadd(size_t n, const int *x, const int *y, int *z, long *log)
# z[i] = x[i] + y[i] for i < n; log[k] = vl of strip k; returns the strips
        .text
        .globl  vadd
vadd:
        li       a5, 0                  # strips so far
loop:
        vsetvli  t0, a0, e32, m1, ta, ma   # t0 = vl for this strip
        vle32.v  v1, (a1)               # vl elements of x
        vle32.v  v2, (a2)               # vl elements of y
        vadd.vv  v3, v1, v2             # vl sums
        vse32.v  v3, (a3)               # into z
        slli     t1, t0, 2              # 4 * vl bytes
        add      a1, a1, t1             # bump the three pointers
        add      a2, a2, t1
        add      a3, a3, t1
        sub      a0, a0, t0             # vl elements done
        sd       t0, 0(a4)              # log vl (for the printout)
        addi     a4, a4, 8
        addi     a5, a5, 1
        bnez     a0, loop               # more elements?
        mv       a0, a5
        ret
```

<details><summary>Full program</summary>

The C driver fills `x` with 1 to 10 and `y` with 10 to 100 and prints what the kernel returns.

```c title="vadd_main.c"
#include <stddef.h>
#include <stdio.h>

long vadd(size_t n, const int *x, const int *y, int *z, long *log);

int main(void) {
    enum { N = 10 };
    int x[N], y[N], z[N];
    long log[N];
    for (int i = 0; i < N; i++) {
        x[i] = i + 1;
        y[i] = 10 * (i + 1);
    }
    long strips = vadd(N, x, y, z, log);
    printf("n = %d, strips = %ld, vl =", N, strips);
    for (long k = 0; k < strips; k++)
        printf(" %ld", log[k]);
    printf("\nz =");
    for (int i = 0; i < N; i++)
        printf(" %d", z[i]);
    printf("\n");
    return 0;
}
```

</details>

Follow it for $n = 10$ on a machine with VLEN = 128, where `e32, m1` gives VLMAX = 4, and with `x` at address 1000 (Figure 3). In the first pass `a0` is 10, `vsetvli` returns 4, the loop handles elements 0 to 3, the pointer moves $4 \times 4 = 16$ bytes to 1016, and 6 elements remain. The second pass is the same and leaves 2 at address 1032. In the third pass `vsetvli` returns 2, the loads and stores touch only elements 8 and 9, the pointer moves 8 bytes to 1040, and `a0` reaches 0.

![An array of ten 32-bit elements, numbered 0 to 9, starting at address 1000. Three brackets mark the strips. Strip 1 covers elements 0 to 3 with a0 equal to 10 and vl equal to 4, and the pointer moves from 1000 to 1016. Strip 2 covers elements 4 to 7 with a0 equal to 6 and vl equal to 4, and the pointer moves to 1032. Strip 3 covers elements 8 and 9 with a0 equal to 2 and vl equal to 2, and the pointer moves to 1040, where a0 is 0 and the loop ends.](figures/strips.svg)

*Figure 3. Ten elements at VLMAX = 4: strips of 4, 4 and 2. The pointer advances by `vl` × 4 bytes each pass.*

Run under QEMU with VLEN = 128, the program prints:

```text id="vadd-out"
n = 10, strips = 3, vl = 4 4 2
z = 11 22 33 44 55 66 77 88 99 110
```

The same binary on a QEMU machine with VLEN = 256 prints 2 strips, with vl = 8 and then 2, and the same ten sums. Four points about this loop come up again and again.

**No remainder loop.** Fixed-width SIMD code processes full vectors and then finishes the last few elements in a separate scalar loop. Here the last `vsetvli` simply returns the 2 elements that are left, and the same instructions handle them.

**`vsetvli` runs in every pass.** The length changes in the last strips, and the new `vl` is what the loads, the stores and the pointer arithmetic must use. Code that sets the length once before the loop and reuses it would read and write past the end of the arrays in the last pass.

**Use the `vl` that comes back.** For an AVL between VLMAX and twice VLMAX, the specification allows any `vl` from $\lceil \text{AVL}/2 \rceil$ up to VLMAX. With 6 elements left and VLMAX = 4, QEMU returns 4 and then 2, and another implementation may return 3 and 3 to balance the last two strips. A loop that passes the remaining count to `vsetvli` but steps its pointers by a split it worked out itself, full strips of VLMAX and then the remainder, is wrong on the second machine, while the loop above is right on both.

**Zero elements is safe.** With $n = 0$, `vsetvli` returns `vl` = 0. A vector instruction with `vl` = 0 updates no element and accesses no memory, `sub` leaves `a0` at 0, and the loop exits after one harmless pass, so the kernel needs no test before the loop.

The loop also assumes the passes are independent: strip 2 must not need a result that strip 1 has just stored. That is the [loop-carried dependence](/data-level-parallelism#loop-carried) question from the architecture series, and the programmer or the compiler answers it before vectorizing.

> [!DEEPER] Going deeper: the number of strips is fixed even where vl is not
>
> Although implementations may split the last two strips differently, every one of them needs exactly $\lceil n/\text{VLMAX} \rceil$ strips. While at least $2\,\text{VLMAX}$ elements remain, `vl` must equal VLMAX. Once the count AVL is below $2\,\text{VLMAX}$, either AVL $\le$ VLMAX and one strip finishes, or AVL lies strictly between VLMAX and $2\,\text{VLMAX}$: then `vl` $\le$ VLMAX $<$ AVL leaves something, and `vl` $\ge \lceil \text{AVL}/2 \rceil$ leaves at most VLMAX, so exactly two strips finish. In both cases the total equals the count of a split into full strips plus one partial strip. For $n = 10$ and VLMAX = 4 that is $\lceil 10/4 \rceil = 3$, whether the strips are 4, 4, 2 or 4, 3, 3.

<Quiz id="q3" />

<Quiz id="q4" />

## Operand forms: .vv, .vx, .vi and .vf {#operand-forms}

Real loops mix vectors with scalars: they add a constant, scale by a factor, subtract a threshold. Instead of copying the scalar into every element of a register first, each arithmetic instruction names the kind of its second source in a suffix.

| Suffix | Second source | Example | Element $i$ of the result |
|---|---|---|---|
| `.vv` | a vector register | `vadd.vv v3, v2, v1` | `v2[i] + v1[i]` |
| `.vx` | an integer register | `vadd.vx v4, v1, t0` | `v1[i] + t0` |
| `.vi` | a 5-bit immediate | `vadd.vi v5, v1, -5` | `v1[i] - 5` |
| `.vf` | a floating-point register | `vfadd.vf v4, v1, fa0` | `v1[i] + fa0` |

The assembly order puts the vector source first: `vop.vv vd, vs2, vs1` computes `vs2[i] op vs1[i]`, and `vsub.vx vd, vs2, rs1` computes `vs2[i] - rs1`. The kernel below tries the common integer forms on `v1` = 1, 2, 3, 4 and `v2` = 10, 20, 30, 40, with 100 in `t0` and 3 in `t1`. It uses `vsetivli`, the immediate form of `vsetvli`, to ask for 4 elements, which every machine with the V extension provides because VLEN is at least 128.

```asm id="vforms-ops"
# void vforms(int *out, const int *a, const int *b): eight results of 4 ints
        .text
        .globl  vforms
vforms:
        vsetivli zero, 4, e32, m1, ta, ma  # vl = 4 on any VLEN
        vle32.v  v1, (a1)               # v1 = 1 2 3 4
        vle32.v  v2, (a2)               # v2 = 10 20 30 40
        li       t0, 100
        li       t1, 3
        vadd.vv  v3, v2, v1             # v2[i] + v1[i]
        vadd.vx  v4, v1, t0             # v1[i] + 100
        vadd.vi  v5, v1, -5             # v1[i] + (-5)
        vsub.vv  v6, v2, v1             # v2[i] - v1[i]
        vrsub.vi v7, v1, 10             # 10 - v1[i]
        vneg.v   v8, v1                 # 0 - v1[i]
        vmul.vx  v9, v2, t1             # v2[i] * 3
        vmacc.vx v2, t1, v1             # v2[i] = 3 * v1[i] + v2[i]
```

<details><summary>Full program</summary>

The kernel goes on to store the eight results with `vse32.v`, one `addi` of 16 bytes between stores, and the driver prints them.

```asm title="vforms.S"
# void vforms(int *out, const int *a, const int *b): eight results of 4 ints
        .text
        .globl  vforms
vforms:
        vsetivli zero, 4, e32, m1, ta, ma  # vl = 4 on any VLEN
        vle32.v  v1, (a1)               # v1 = 1 2 3 4
        vle32.v  v2, (a2)               # v2 = 10 20 30 40
        li       t0, 100
        li       t1, 3
        vadd.vv  v3, v2, v1             # v2[i] + v1[i]
        vadd.vx  v4, v1, t0             # v1[i] + 100
        vadd.vi  v5, v1, -5             # v1[i] + (-5)
        vsub.vv  v6, v2, v1             # v2[i] - v1[i]
        vrsub.vi v7, v1, 10             # 10 - v1[i]
        vneg.v   v8, v1                 # 0 - v1[i]
        vmul.vx  v9, v2, t1             # v2[i] * 3
        vmacc.vx v2, t1, v1             # v2[i] = 3 * v1[i] + v2[i]
        vse32.v  v3, (a0)               # one row of 4 results each
        addi     a0, a0, 16
        vse32.v  v4, (a0)
        addi     a0, a0, 16
        vse32.v  v5, (a0)
        addi     a0, a0, 16
        vse32.v  v6, (a0)
        addi     a0, a0, 16
        vse32.v  v7, (a0)
        addi     a0, a0, 16
        vse32.v  v8, (a0)
        addi     a0, a0, 16
        vse32.v  v9, (a0)
        addi     a0, a0, 16
        vse32.v  v2, (a0)
        ret
```

```c title="vforms_main.c"
#include <stdio.h>

void vforms(int *out, const int *a, const int *b);

int main(void) {
    static const char *name[8] = {
        "vadd.vv  v2 + v1", "vadd.vx  v1 + 100", "vadd.vi  v1 + (-5)",
        "vsub.vv  v2 - v1", "vrsub.vi 10 - v1", "vneg.v   -v1",
        "vmul.vx  v2 * 3", "vmacc.vx 3 * v1 + v2",
    };
    int a[4] = {1, 2, 3, 4}, b[4] = {10, 20, 30, 40}, out[8][4];
    vforms(&out[0][0], a, b);
    for (int r = 0; r < 8; r++) {
        printf("%-22s", name[r]);
        for (int i = 0; i < 4; i++)
            printf("%5d", out[r][i]);
        printf("\n");
    }
    return 0;
}
```

</details>

```text id="vforms-out"
vadd.vv  v2 + v1         11   22   33   44
vadd.vx  v1 + 100       101  102  103  104
vadd.vi  v1 + (-5)       -4   -3   -2   -1
vsub.vv  v2 - v1          9   18   27   36
vrsub.vi 10 - v1          9    8    7    6
vneg.v   -v1             -1   -2   -3   -4
vmul.vx  v2 * 3          30   60   90  120
vmacc.vx 3 * v1 + v2     13   26   39   52
```

The rows show the rules that are easy to get wrong.

- **The immediate** is 5 bits, sign-extended to SEW, so `.vi` covers $-16$ to $15$. A few instructions, such as the shifts, treat it as unsigned and call it `uimm`.
- **The `x` register** of a `.vx` form gives its low SEW bits when SEW is smaller than 64, so `t0` = 100 adds 100 to each 32-bit element.
- **Reverse subtract.** `vsub` has `.vv` and `.vx` forms but no `.vi` form, because `vadd.vi` with a negative immediate does that job. For scalar minus vector there is `vrsub.vx` and `vrsub.vi`, and `vneg.v vd, vs` is an assembler shorthand for `vrsub.vx vd, vs, x0`.
- **Overflow wraps.** Integer vector arithmetic wraps around like scalar `add`, without a trap or a flag.
- **Multiplication.** `vmul` keeps the low SEW bits of each product, and `vmulh`, `vmulhu` and `vmulhsu` return the high half (signed, unsigned, and signed times unsigned).

**Multiply-add** needs three sources and has only three register fields, so one source is also the destination. `vmacc.vx vd, rs1, vs2` computes `vd[i] = rs1 * vs2[i] + vd[i]` and overwrites the addend, which is what an accumulating loop wants. `vmadd.vx vd, rs1, vs2` computes `vd[i] = rs1 * vd[i] + vs2[i]` and overwrites a multiplicand. Both are written destination, scalar, vector (`vd, rs1, vs2`), and in both the two multiplicands sit next to each other. In `vmacc` the two sources after the destination are the two multiplicands, `rs1` and `vs2`; in `vmadd` they are the other multiplicand and the addend, and the multiplicands are `vd` and `rs1`. The last row of the output is $3 \times (1, 2, 3, 4) + (10, 20, 30, 40) = (13, 26, 39, 52)$.

**Floating point** has the same shapes with an `f` in front and `.vf` for a scalar in an `f` register: `vfadd`, `vfsub`, `vfrsub.vf`, `vfmul`, `vfdiv`, `vfrdiv.vf`, and the fused multiply-adds `vfmacc` and `vfmadd` with the same roles as their integer cousins. "Fused" means one rounding: $a \times x + y$ is computed exactly and rounded once, as with the scalar [`fmadd.s`](/riscv-floating-point-f-and-d). Vector floating-point arithmetic such as `vfadd`, `vfmul` and `vfmacc` rounds according to the dynamic rounding mode in `frm` and sets the exception flags in `fflags` for active elements, using the same CSRs as the scalar F and D instructions.

> [!DEEPER] Going deeper: how the forms are encoded
>
> All vector arithmetic shares one major opcode, OP-V (1010111), and the 3-bit `funct3` field selects the operand kind: OPIVV (000), OPFVV (001) and OPMVV (010) take two vectors; OPIVI (011) an immediate; OPIVX (100) and OPMVX (110) an `x` register; OPFVF (101) an `f` register; and OPCFG (111) is `vsetvli` and its relatives. The scalar or immediate always travels in the `rs1` field, which is why the vector source `vs2` comes first in the assembly of two-operand instructions.
>
> A `.vf` operand obeys NaN-boxing. With SEW = 32 on a machine whose `f` registers are 64 bits wide, the upper 32 bits of the `f` register must be all ones, as `flw` and single-precision arithmetic leave them; otherwise the instruction uses the canonical NaN in place of the scalar. Moving a float into an `f` register with `fmv.d.x` from raw bits that are not boxed is the classic way to trip over this.

<Quiz id="q5" />

## A vector memcpy {#memcpy}

Copying bytes is the simplest strip-mined loop, and `memcpy` runs so often in real programs that its speed shows up everywhere. The vector version needs only a load and a store per strip.

```asm id="memcpy-loop"
# long vmemcpy(void *dst, const void *src, size_t n)
# copies n bytes and returns the number of strips it used
        .text
        .globl  vmemcpy
vmemcpy:
        li       a3, 0                  # strips so far
1:
        vsetvli  t0, a2, e8, m8, ta, ma # vl bytes, up to 8 registers
        vle8.v   v0, (a1)               # load vl bytes into v0..v7
        vse8.v   v0, (a0)               # store them
        add      a1, a1, t0             # one byte per element
        add      a0, a0, t0
        sub      a2, a2, t0
        addi     a3, a3, 1
        bnez     a2, 1b
        mv       a0, a3
        ret
```

The choices follow from the job.

- **SEW = 8** makes one element one byte, so the pointers advance by `vl` itself, with no shift. Alignment never matters, because a byte is always naturally aligned.
- **LMUL = 8** groups eight registers, so one strip moves $\text{VLMAX} = 8 \times \text{VLEN}/8 = \text{VLEN}$ bytes: 128 at VLEN = 128, 512 at VLEN = 512. Fewer, longer strips mean fewer trips through the loop's scalar bookkeeping.
- **The register** must be a multiple of 8, so only `v0`, `v8`, `v16` and `v24` can name the group. `v0` is also the mask register, but this code uses no masks, so it is free.
- **The return value** of a library `memcpy` is `dst`; the specification's version saves `a0` in another register for that. This one returns the number of strips instead, so that the driver can print it.

For 1000 bytes at VLEN = 128 the loop makes $\lceil 1000/128 \rceil = 8$ passes; on QEMU, which returns min(AVL, VLMAX), they are seven full strips of 128 bytes and one of 104 (another implementation may end with 116 and 116).

> [!DEEPER] Going deeper: memcpy, memmove and overlap
>
> C leaves `memcpy` undefined when the source and destination overlap, and the vector loop shows why the rule is useful. Copy with `dst = src + 1` and a byte loop smears: each byte it writes is read again in the next iteration, so the first byte fills the whole buffer. The vector loop loads a whole strip before it stores any of it, so within a strip it shifts the data by one place, and the result depends on where the strips happen to fall, that is, on VLEN. This is a [loop-carried dependence](/data-level-parallelism#loop-carried) through memory. `memmove` must give the overlap-free answer, so a vector `memmove` copies backwards, last strip first, whenever the destination starts above the source.

## SAXPY with a fused multiply-add {#saxpy}

SAXPY, "single-precision $a$ times $x$ plus $y$", computes `y[i] = a * x[i] + y[i]`. It is one of the basic vector routines of the BLAS library and the single-precision twin of the [DAXPY loop](/data-level-parallelism#daxpy) that the architecture series used to compare scalar, vector and VMIPS code. In RVV one fused multiply-add does the arithmetic of a whole strip.

```asm id="saxpy-loop"
# long vsaxpy(size_t n, float a, const float *x, float *y)
# y[i] = a * x[i] + y[i]; returns the number of strips
        .text
        .globl  vsaxpy
vsaxpy:
        li        a3, 0                 # strips so far
1:
        vsetvli   t0, a0, e32, m8, ta, ma
        vle32.v   v0, (a1)              # x into v0..v7
        vle32.v   v8, (a2)              # y into v8..v15
        vfmacc.vf v8, fa0, v0           # y = a * x + y, one rounding
        vse32.v   v8, (a2)
        slli      t1, t0, 2             # 4 * vl bytes
        add       a1, a1, t1
        add       a2, a2, t1
        sub       a0, a0, t0
        addi      a3, a3, 1
        bnez      a0, 1b
        mv        a0, a3
        ret
```

The calling convention passes the float `a` in `fa0` and the integer and pointer arguments in `a0`, `a1` and `a2`. `vfmacc.vf v8, fa0, v0` computes `v8[i] = fa0 * v0[i] + v8[i]`: the loaded `y` is the addend and is overwritten with the result, which is then stored back over `y`. With LMUL = 8 the two operands occupy `v0`–`v7` and `v8`–`v15`, both legal group bases.

Figure 4 follows one strip of 4 elements with the driver's data, $a = 2$, $x_i = i$ and every $y_i = 1$, so the result is $y_i = 2i + 1$.

![One strip of SAXPY with vl equal to 4. Register v0 holds x, 0, 1, 2 and 3 from element 0 on the right. The scalar fa0 holds 2. Register v8 holds y, 1, 1, 1 and 1. vfmacc.vf multiplies each element of v0 by 2 and adds the element of v8, giving 1, 3, 5 and 7 in v8, which vse32.v stores back over y.](figures/saxpy-strip.svg)

*Figure 4. One strip of SAXPY. `vfmacc.vf` reads `x` from `v0`, the scalar from `fa0` and `y` from `v8`, and writes $a x + y$ into `v8`.*

The destination is the addend in `vfmacc` and a multiplicand in `vfmadd`, and mixing them up gives a program that runs and computes something else. `vfmadd.vf v8, fa0, v0` computes `fa0 * v8[i] + v0[i]`, which is $a y + x$. With $a = 2$, $x = 3$ and $y = 1$, `vfmacc` gives 7 and `vfmadd` gives 5.

Because the multiply-add is fused, each $a x_i + y_i$ is rounded once, where a scalar loop of `fmul.s` followed by `fadd.s` rounds twice. The two can differ in the last bit for general data. With the small integers used here every product and sum is exact, so both give the same answers.

<Quiz id="q6" />

## One binary on any VLEN {#vla}

A single C driver calls both kernels: it copies 1000 bytes, whose values are $7i \bmod 256$, checks the copy against the source, and runs SAXPY on 1000 floats. It prints the vector length it finds in the `vlenb` CSR (bytes, multiplied by 8 for bits). At VLEN = 128 the output is:

```text id="kern-out"
VLEN = 128 bits
memcpy: 1000 bytes in 8 strips, checksum 126516, copy matches
saxpy: 1000 floats in 32 strips, y[1] = 3, y[999] = 1999, sum = 1000000
```

<details><summary>Full program</summary>

```c title="kmain.c"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

long vmemcpy(void *dst, const void *src, size_t n);
long vsaxpy(size_t n, float a, const float *x, float *y);

enum { NB = 1000, NF = 1000 };
static unsigned char src[NB], dst[NB];
static float x[NF], y[NF];

int main(void) {
    unsigned long vlenb;
    __asm__ volatile("csrr %0, vlenb" : "=r"(vlenb));
    printf("VLEN = %lu bits\n", 8 * vlenb);

    for (int i = 0; i < NB; i++)
        src[i] = (unsigned char)(7 * i);
    long s1 = vmemcpy(dst, src, NB);
    unsigned long check = 0;
    for (int i = 0; i < NB; i++)
        check += dst[i];
    printf("memcpy: %d bytes in %ld strips, checksum %lu, %s\n", NB, s1,
           check, memcmp(dst, src, NB) == 0 ? "copy matches" : "MISMATCH");

    for (int i = 0; i < NF; i++) {
        x[i] = (float)i;
        y[i] = 1.0f;
    }
    long s2 = vsaxpy(NF, 2.0f, x, y);
    double sum = 0;
    for (int i = 0; i < NF; i++)
        sum += y[i];
    printf("saxpy: %d floats in %ld strips, y[1] = %.0f, y[999] = %.0f, sum = %.0f\n",
           NF, s2, y[1], y[NF - 1], sum);
    return 0;
}
```

</details>

The same executable, run on a QEMU machine with VLEN = 512, prints `VLEN = 512 bits`, copies the bytes in 2 strips and runs SAXPY in 8, with the same checksum and the same sums. Nothing in the code mentions the register width: `vsetvli` learns VLMAX from the hardware on every pass. Code written this way is **vector-length agnostic** (VLA).

The strip counts follow from $\lceil n/\text{VLMAX} \rceil$ with VLMAX $= 8 \times \text{VLEN}/32$ for SAXPY's `e32, m8`. The specification's SAXPY loop, which has no strip counter, executes 10 instructions per strip, so the dynamic instruction count shrinks as VLEN grows. The scalar loop gcc writes for SAXPY when its vectorizer is off, shown at the end of the chapter, executes 7 instructions per element (two `flw`, two `addi`, `fmadd.s`, `fsw` and a branch), $7 \times 1000 = 7000$ in all.

| VLEN | VLMAX (`e32, m8`) | Strips for 1000 floats | Instructions |
|---|---|---|---|
| 128 | 32 | 32 | 320 |
| 256 | 64 | 16 | 160 |
| 512 | 128 | 8 | 80 |

Fixed-width SIMD works differently. In x86's [AVX](/data-level-parallelism#multimedia-simd), `vaddps` on a `ymm` register always adds 8 floats, because the register is 256 bits wide and that width is part of the instruction. Using the 512-bit registers of AVX-512 takes different instructions and a recompiled program, and a loop whose length is not a multiple of 8 needs a scalar remainder loop or explicit masks for the tail. ARM's SVE, like RVV, keeps the width out of the instruction and runs one binary on several register widths.

VLA code has its own discipline. It must never assume a register width: a buffer that holds one vector register is sized from `vlenb` at run time, and pointer steps come from `vl`, never from a constant 16. The `vforms` kernel may ask for exactly 4 elements only because every V implementation has VLEN of at least 128. In return, element-wise results are bit-for-bit the same on every VLEN, as the two runs show. Only computations that combine elements across a vector, such as a floating-point sum, can depend on how the elements were grouped; [reductions](/rvv-reductions-widening-and-fixed-point) come later in this part.

<Quiz id="q7" />

<Quiz id="q8" />

## SAXPY in C: intrinsics and the compiler {#intrinsics}

Writing every kernel in assembly is slow, and register allocation is exactly the job a compiler does well. The RISC-V vector C intrinsics give each vector instruction as a C function with typed vector values, and the compiler chooses the registers and inserts the `vsetvli` instructions.

```c id="saxpy-intr"
#include <riscv_vector.h>
#include <stdio.h>

enum { N = 1000 };
static float X[N], Y[N];

static long saxpy(size_t n, float a, const float *x, float *y) {
    long strips = 0;
    for (size_t vl; n > 0; n -= vl, x += vl, y += vl, strips++) {
        vl = __riscv_vsetvl_e32m1(n);
        vfloat32m1_t vx = __riscv_vle32_v_f32m1(x, vl);
        vfloat32m1_t vy = __riscv_vle32_v_f32m1(y, vl);
        vy = __riscv_vfmacc_vf_f32m1(vy, a, vx, vl);
        __riscv_vse32_v_f32m1(y, vy, vl);
    }
    return strips;
}

int main(void) {
    for (int i = 0; i < N; i++) { X[i] = (float)i; Y[i] = 1.0f; }
    long strips = saxpy(N, 2.0f, X, Y);
    double sum = 0;
    for (int i = 0; i < N; i++) sum += Y[i];
    printf("saxpy: %d floats in %ld strips, y[999] = %.0f, sum = %.0f\n",
           N, strips, Y[N - 1], sum);
    return 0;
}
```

The names follow a fixed scheme.

- Every intrinsic starts with `__riscv_`, followed by the instruction (`vle32`, `vfmacc`) and the operand form (`_v`, `_vf`).
- The suffix `f32m1` names the result type, 32-bit floats at LMUL = 1, and the type itself is `vfloat32m1_t`. Integer types look like `vint32m2_t` and `vuint8m8_t`.
- `__riscv_vsetvl_e32m1(n)` plays the role of `vsetvli` and returns `vl`, and every other intrinsic takes `vl` as its last argument.
- `__riscv_vfmacc_vf_f32m1(vy, a, vx, vl)` keeps the assembly order: the accumulator, then the two multiplicands.
- Intrinsics without a policy suffix are tail-agnostic and mask-agnostic; variants ending in `_tu` and similar ask for undisturbed elements.

The program is built with `-march=rv64gcv` and `#include <riscv_vector.h>`. On QEMU with VLEN = 256, where `e32, m1` gives VLMAX = 8, it reports 1000 floats done in 125 strips, with y[999] = 1999 and a sum of 1000000: the same results as the assembly version, in more strips because LMUL is 1.

Earlier drafts of the intrinsics used names without the prefix, such as `vle32_v_f32m1`, and code written for them still circulates on the web. The current specification defines only the `__riscv_` names, and those are what current compilers provide.

Often no intrinsics are needed at all. Given the plain C loop and the V extension in `-march`, gcc at `-O3` vectorizes the loop itself and produces the strip-mined loop of this chapter.

> [!REALRUN] On a real machine
> The Ubuntu cross compiler, gcc 15, on this function:
>
> ```c id="saxpy-plain"
> void saxpy(long n, float a, const float *restrict x, float *restrict y)
> {
>     for (long i = 0; i < n; i++)
>         y[i] = a * x[i] + y[i];
> }
> ```
>
> With `-O3 -march=rv64gcv -mabi=lp64d -S`, and assembler directives removed, the output is:
>
> ```asm id="autovec-out"
> saxpy:
> 	ble	a0,zero,.L5
> 	vsetvli	a5,zero,e32,m1,ta,ma
> 	vfmv.v.f	v3,fa0
> 	mv	a4,a2
> .L3:
> 	vsetvli	a5,a0,e32,m1,ta,ma
> 	vle32.v	v2,0(a1)
> 	vle32.v	v1,0(a2)
> 	slli	a3,a5,2
> 	sub	a0,a0,a5
> 	add	a1,a1,a3
> 	add	a2,a2,a3
> 	vfmacc.vv	v1,v3,v2
> 	vse32.v	v1,0(a4)
> 	add	a4,a4,a3
> 	bne	a0,zero,.L3
> .L5:
> 	ret
> ```
>
> The loop at `.L3` is the hand-written one: `vsetvli` from the remaining count, two loads, a fused multiply-add, a store, pointer bumps by `vl` × 4 and a count-down. gcc picked LMUL = 1, its default, and copied `a` into every element of `v3` once before the loop, so it uses `vfmacc.vv`.
>
> Three variations of the same compile show what the compiler is allowed to do. With `-std=c17` it keeps the multiply and the add apart: in its strict ISO modes gcc does not fuse them, although the C standard leaves that choice to the implementation, while gcc's default GNU mode does fuse them. With `-fno-tree-vectorize` it writes the scalar loop. Without the `restrict` qualifiers, which promise that `x` and `y` do not overlap, it emits both a vector loop and a scalar loop and picks one at run time from the distance between the pointers:
>
> ```text id="autovec-more"
> == -std=c17: vector floating-point instructions
> vfmul.vf
> vfadd.vv
> == -fno-tree-vectorize: the scalar loop
> .L3:
> 	flw	fa4,0(a2)
> 	flw	fa5,0(a1)
> 	addi	a2,a2,4
> 	addi	a1,a1,4
> 	fmadd.s	fa5,fa5,fa0,fa4
> 	fsw	fa5,-4(a2)
> 	bne	a0,a2,.L3
> == without restrict: loads in the vector loop and in the fallback loop
> vle32.v: 2, flw: 2
> ```

The [architecture chapter's real run](/data-level-parallelism#real-run) showed the same vectorizer producing a fixed-width SSE loop on x86-64; on RISC-V it produces a VLA loop instead, so a single binary serves every VLEN.

## Exercise: a scaled difference {#exercise}

**Problem.** A loop computes `z[i] = 5 * x[i] - y[i]` for 1000 32-bit integers, with `n` in `a0` and the arrays `x`, `y` and `z` in `a1`, `a2` and `a3`, on a machine with VLEN = 256, using `e32, m2`. Can one integer multiply-add instruction do the arithmetic? Write the strip-mined loop and say how many strips it makes.

> [!SOLUTION] Show solution
>
> 1. The four integer multiply-adds compute a product plus or minus, then add the third operand: `vmacc` gives $+p + d$, `vnmsac` gives $-p + d$, and `vmadd` and `vnmsub` the same with the roles of the operands swapped. Each adds the non-product operand, and $5x_i - y_i$ subtracts it. Negating the constant gives $-5x_i + y_i$, the wrong sign. So no single integer instruction fits; floating point has `vfmsac`, $+p - d$, but the integer set has no such form.
>
> 2. Two instructions do it. `vmul.vx v2, v2, t2`, with 5 in `t2`, forms $5x_i$ in place of `vadd.vv` in the vector-add loop, and `vsub.vv v6, v2, v4` subtracts $y_i$. The product must be the first source, because `vsub.vv vd, vs2, vs1` computes `vs2 - vs1`. With LMUL = 2 every register name must be even, as `v2`, `v4` and `v6` are. Loads go to `v2` (x) and `v4` (y), the result is stored from `v6`, and 5 is loaded into `t2` once before the loop.
>
>    <details><summary>Full program</summary>
>
>    ```asm id="ex-loop"
>    scaled_diff:
>            li      t2, 5
>    loop:   vsetvli t0, a0, e32, m2, ta, ma
>            vle32.v v2, (a1)         # x
>            vle32.v v4, (a2)         # y
>            vmul.vx v2, v2, t2       # 5x
>            vsub.vv v6, v2, v4       # 5x - y
>            vse32.v v6, (a3)
>            slli    t1, t0, 2
>            add     a1, a1, t1
>            add     a2, a2, t1
>            add     a3, a3, t1
>            sub     a0, a0, t0
>            bnez    a0, loop
>            ret
>    ```
>
>    </details>
>
> 3. VLMAX for `e32, m2` at VLEN = 256 is
>
>    $$
>    \frac{2 \times 256}{32} = 16,
>    $$
>
>    so the loop makes $\lceil 1000/16 \rceil = 63$ strips, on QEMU 62 of 16 elements and one of 8. Run with $x_i = i$ and $y_i = 3i + 7$, it gives $z_{999} = 5 \times 999 - 3004 = 1991$ and agrees with a scalar loop on all 1000 elements.

The loops in this chapter all touch memory in one simple way, consecutive elements from a base address. A column of a matrix, a table lookup through an index array and the red, green and blue bytes of an image need strided, indexed and segment accesses, which are the subject of [the next chapter](/rvv-strided-indexed-and-segment-access).

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, version 20250508, chapter "V" Standard Extension for Vector Operations, version 1.0, and its vector examples appendix (memcpy and SAXPY).
- RISC-V Vector C Intrinsic Specification, riscv-non-isa/rvv-intrinsic-doc.
