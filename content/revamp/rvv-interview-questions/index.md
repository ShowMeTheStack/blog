---
title: "The Vector Extension in Interview Questions"
slug: "rvv-interview-questions"
date: "2026-12-22"
updated: "2026-12-22"
description: "Eighteen interview questions on the RISC-V vector extension with full answers: VLMAX and the vl rules, register groups and element widths, memory access patterns, reductions and widening, permutations, the cost of vector state, vector-length agnostic code and RVA23, and three kernels to write on a whiteboard."
tags: [riscv, rvv, vector-extension, interview, practice, simd, strlen, memcpy, saxpy]
series: "riscv"
series_order: 18
teaches: [rvv-question-bank]
mentions: [rvv-vlmax, rvv-vsetvli-and-avl, rvv-fault-only-first, rvv-segment-access, rvv-ordered-fp-reduction, vector-context-switch-cost, multimedia-simd-mmx-sse-avx]
prerequisites: [rvv-permutations-and-vector-state]
merged_from: []
---

This chapter closes the vector part of the series with questions of the kind asked in interviews for processor design, compiler and performance roles. They follow the order of the six vector chapters, from configuring the vector unit to the cost of its state, and end with three kernels to write on a whiteboard. Each answer is folded under its question. Work out your own answer on paper first, then open the solution and compare.

A good spoken answer states the rule, says why the specification chose it, and gives one concrete case. Several questions here have more than one correct answer, because the vector specification leaves some choices to the implementation. The model answers then give the whole range the specification allows and name the value QEMU produces as one allowed choice. An interviewer who knows the specification will often ask exactly that: is your answer the only possible one?

**Prerequisites:** the six vector chapters, from [the vector model](/rvv-vector-model) to [permutations and vector state](/rvv-permutations-and-vector-state). All examples assume RV64 with the full V extension, so ELEN is 64 bits and VLEN is at least 128 bits.

## Configuring the vector unit {#configuration}

Every vector loop starts with `vsetvli`, so interviews usually start here too. These four questions check that you can compute [VLMAX](/rvv-vector-model#vlmax), predict [`vl`](/rvv-vector-model#vl-rules), and use the [special forms of `vsetvli`](/rvv-vector-model#avl-special) correctly.

**Question 1.** A machine has VLEN = 256. What is VLMAX for each of these settings: SEW = 32 with LMUL = 1 (`e32, m1`), `e16, m4`, `e8, m8`, and `e64, mf2`?

> [!SOLUTION] Show solution
>
> 1. VLMAX is the number of SEW-bit elements that fit in a group of LMUL registers of VLEN bits each:
>
>    $$
>    \text{VLMAX} = \frac{\text{LMUL} \times \text{VLEN}}{\text{SEW}}.
>    $$
>
> 2. The first three settings follow directly:
>
>    $$
>    \begin{aligned}
>    \text{e32, m1:}&\quad 1 \times 256 / 32 = 8,\\
>    \text{e16, m4:}&\quad 4 \times 256 / 16 = 64,\\
>    \text{e8, m8:}&\quad 8 \times 256 / 8 = 256.
>    \end{aligned}
>    $$
>
> 3. The fourth is the trap. The formula gives $\frac{1}{2} \times 256 / 64 = 2$, but the setting does not have to exist. For a [fractional LMUL](/rvv-vector-model#fractional-lmul) the specification only requires SEW values from 8 up to LMUL × ELEN, which is $\frac{1}{2} \times 64 = 32$ here. An implementation that does not support `e64, mf2` sets the `vill` bit of `vtype` and makes `vl` zero, and the next vector instruction that depends on `vtype` raises an illegal-instruction exception. QEMU happens to support the setting and returns 2, as the run below shows, but other machines may refuse it. The complete answer is "2 where the setting is supported, and portable code should not rely on it".
>
> 4. The program below checks all four settings. It uses `vsetvl`, the form that takes `vtype` from a register, with an AVL of all ones, which always yields VLMAX. Reading `vtype` back as a signed number shows `vill`, which is bit 63.
>
> ```c title="vconf.c"
> #include <stdio.h>
>
> static long setvl(long avl, long vtype) {   /* vsetvl: vtype comes from a register */
>     long vl;
>     __asm__ volatile("vsetvl %0, %1, %2" : "=r"(vl) : "r"(avl), "r"(vtype));
>     return vl;
> }
>
> int main(void) {
>     long vlenb, vtype;
>     __asm__ volatile("csrr %0, vlenb" : "=r"(vlenb));
>     printf("VLEN = %ld bits\n", 8 * vlenb);
>     const char *name[] = {"e32 m1", "e16 m4", "e8 m8", "e64 mf2"};
>     long code[] = {0xD0, 0xCA, 0xC3, 0xDF};  /* ta, ma | vsew << 3 | vlmul */
>     for (int i = 0; i < 4; i++) {
>         long vl = setvl(-1, code[i]);     /* AVL = all ones: vl = VLMAX */
>         __asm__ volatile("csrr %0, vtype" : "=r"(vtype));
>         printf("%-8s vl = %3ld  vill = %d\n", name[i], vl, vtype < 0);
>     }
>     printf("AVL 10 at e32 m1: vl =");
>     for (long n = 10, vl; n > 0; n -= vl) {
>         vl = setvl(n, code[0]);
>         printf(" %ld", vl);
>     }
>     printf("\n");
>     return 0;
> }
> ```
>
> Under QEMU with VLEN = 256 it prints:
>
> ```text id="vconf-256"
> VLEN = 256 bits
> e32 m1   vl =   8  vill = 0
> e16 m4   vl =  64  vill = 0
> e8 m8    vl = 256  vill = 0
> e64 mf2  vl =   2  vill = 0
> AVL 10 at e32 m1: vl = 8 2
> ```

<Quiz id="q1" />

**Question 2.** On a machine with VLEN = 128, a strip-mined loop processes n = 10 32-bit integers and executes `vsetvli t0, a0, e32, m1, ta, ma` at the top of every pass, with the remaining count in `a0`. Which sequences of `vl` values may the loop see? Does the number of passes depend on which one the hardware picks?

> [!SOLUTION] Show solution
>
> 1. VLMAX is $1 \times 128 / 32 = 4$.
>
> 2. The specification sets `vl` from the requested count by three rules. Writing $A$ for AVL and $V$ for VLMAX:
>
>    $$
>    \begin{aligned}
>    A \le V&:\ \text{vl} = A,\\
>    A < 2V&:\ \lceil A/2 \rceil \le \text{vl} \le V,\\
>    A \ge 2V&:\ \text{vl} = V.
>    \end{aligned}
>    $$
>
>    The choice must be deterministic: the same AVL and VLMAX always give the same `vl` on a given machine.
>
> 3. First pass: AVL = 10 is at least 8, so `vl` = 4 and 6 elements remain. Second pass: AVL = 6 lies between 4 and 8, so `vl` may be 3 or 4. If it is 4, the third pass gets AVL = 2 and takes 2. If it is 3, the third pass gets AVL = 3 and takes 3.
>
> 4. The allowed sequences are therefore 4, 4, 2 and 4, 3, 3. QEMU sets `vl` to the smaller of AVL and VLMAX and produces 4, 4, 2, as the same program shows at VLEN = 128 in its last line. The other sequence is the one the specification has in mind when it allows the range: it spreads the last two strips evenly.
>
> ```text id="vconf-128"
> VLEN = 128 bits
> e32 m1   vl =   4  vill = 0
> e16 m4   vl =  32  vill = 0
> e8 m8    vl = 128  vill = 0
> e64 mf2  vl =   1  vill = 0
> AVL 10 at e32 m1: vl = 4 4 2
> ```
>
> 5. The loop takes 3 passes either way, which is $\lceil 10/4 \rceil$. The middle rule never lets a pass take fewer than half of what remains, and [the strip-mining chapter](/rvv-strip-mining-and-arithmetic#strip-mining-loop) shows that this fixes the number of passes at $\lceil n/\text{VLMAX} \rceil$. The same rule also guarantees that the first pass has the largest `vl` of the loop, which matters in reductions (Question 10).
>
> A complete answer names both sequences. Saying "`vl` is always the smaller of AVL and VLMAX" describes QEMU and many simple implementations, but it is not the rule.

![A plot of vl against AVL for VLMAX 4 and AVL from 0 to 12. Up to AVL 4 the only allowed vl is AVL itself. At AVL 5 and 6 a bar marks the allowed range from 3 to 4, and from AVL 7 on only 4 is allowed. Dots mark QEMU's choice, the smaller of AVL and VLMAX.](figures/vl-band.svg)

*Figure 1. The vl that vsetvli may return when VLMAX is 4. The specification allows a range only between VLMAX and 2 × VLMAX.*

**Question 3.** Why does `vsetvli` write the new `vl` into a general register as well as into the `vl` register, and why does a loop written around it need no separate scalar loop for the leftover elements?

> [!SOLUTION] Show solution
>
> 1. The hardware chooses `vl`, within the rules of Question 2. Software cannot compute it in advance, because it depends on VLEN and, in the middle range, on the implementation. The loop needs the value at once to advance its pointers and reduce the remaining count, so `vsetvli` hands it back in `rd` and saves a separate read of the `vl` register.
>
> 2. On the last pass AVL is smaller than VLMAX, and then `vl` equals AVL exactly. Loads, stores and arithmetic touch only elements 0 to `vl` − 1, so the final strip handles exactly the leftover elements and reads or writes nothing past the end of the arrays. A fixed-width SIMD loop that handles 8 elements per instruction needs either a scalar loop for the last n mod 8 elements or a mask computed for the final iteration.
>
> 3. Because `vl` never exceeds AVL, the same loop is correct for any n, including n = 0, where `vl` is 0 and no element is touched, and for any VLEN.

**Question 4.** A program has just executed `vsetvli t0, a0, e32, m1, ta, ma` with `a0` = 3 on a machine with VLEN = 128, so `vl` is 3. It now wants to work on 16-bit elements without changing `vl`. For each of the following, say whether it is allowed and what it does:

- (a) `vsetvli x0, x0, e16, mf2, ta, ma`
- (b) `vsetvli x0, x0, e16, m1, ta, ma`
- (c) `vsetvli t1, x0, e16, m1, ta, ma`

> [!SOLUTION] Show solution
>
> 1. With `rd` = `x0` and `rs1` = `x0`, the instruction keeps the current `vl` as the AVL and writes no general register. The specification allows this form only when VLMAX does not change; a setting that would change VLMAX is reserved, and an implementation may set `vill`. With `rd` ≠ `x0` and `rs1` = `x0`, the AVL is the largest unsigned value, so `vl` becomes the new VLMAX.
>
> 2. For a fixed VLEN, VLMAX depends only on the ratio SEW/LMUL. Before the change the ratio is $32/1 = 32$ and VLMAX is 4.
>
> 3. (a) The ratio is $16/\frac{1}{2} = 32$, so VLMAX stays $\frac{1}{2} \times 128 / 16 = 4$. The form is allowed and `vl` stays 3.
>
> 4. (b) The ratio is $16/1 = 16$, so VLMAX would become 8. The form is reserved; it must not be used.
>
> 5. (c) This form is allowed, but it sets `vl` to VLMAX = 8 and writes 8 into `t1`. It does the opposite of what the program wanted.
>
> This is why loops that mix widths pair the settings by ratio: 16-bit data with `mf2` next to 32-bit data with `m1`, or `e16, m4` next to `e32, m8`. With equal ratios the element counts line up and one `vl` serves every width.

## Register groups and element widths {#register-groups}

[LMUL](/rvv-vector-model#lmul) and the [element width carried by loads and stores](/rvv-strip-mining-and-arithmetic#eew-emul) decide which register numbers an instruction may name. Interviewers like these questions because the arithmetic is quick and the traps are real.

**Question 5.** What do you gain and what do you lose by raising LMUL? A loop body keeps five vector values live at the same time and also needs a mask in `v0`. What is the largest LMUL at which everything fits in the register file without spilling?

> [!SOLUTION] Show solution
>
> 1. The gain is length. VLMAX grows in proportion to LMUL, so the loop runs fewer strips and executes fewer `vsetvli`, pointer updates and branches per element. A machine that processes a group register by register also gets more independent work per instruction to hide latency.
>
> 2. The loss is names. A group must start at a register number that is a multiple of LMUL, so there are $32/\text{LMUL}$ groups: 16 at LMUL = 2, 8 at LMUL = 4 and 4 at LMUL = 8 (`v0`, `v8`, `v16`, `v24`).
>
> 3. A masked instruction always reads its mask from `v0`. A one-register mask in `v0` therefore blocks the whole group that starts at `v0`.
>
> 4. At LMUL = 8 that leaves $4 - 1 = 3$ groups for five values, so the loop spills. At LMUL = 4 it leaves $8 - 1 = 7$ groups, enough for five values. The answer is LMUL = 4.
>
> 5. Two further points make a strong answer. Widening instructions need a destination of twice the LMUL, so a loop that widens cannot run at LMUL = 8 at all (Question 11). Fractional LMUL works in the other direction: narrow values occupy part of one register, so all 32 register names stay available in loops that mix widths.

**Question 6.** `vtype` holds SEW = 8 and LMUL = 2. For each load, give EMUL and say whether the encoding is legal: `vle32.v v4, (a0)`, `vle32.v v8, (a0)`, `vle64.v v8, (a0)`, `vle16.v v2, (a0)`.

> [!SOLUTION] Show solution
>
> 1. A load or store carries its element width EEW in the opcode. It moves `vl` elements whatever EEW is, so the register group must grow with EEW:
>
>    $$
>    \text{EMUL} = \frac{\text{EEW}}{\text{SEW}} \times \text{LMUL}.
>    $$
>
>    EMUL must lie between 1/8 and 8, and when EMUL is greater than 1 the register number must be a multiple of EMUL. Otherwise the encoding is reserved.
>
> 2. `vle32.v v4`: EMUL = $32/8 \times 2 = 8$. The group would be `v4` to `v11`, but 4 is not a multiple of 8, so the encoding is reserved.
>
> 3. `vle32.v v8`: EMUL = 8 and 8 is a multiple of 8. Legal; the elements fill `v8` to `v15`.
>
> 4. `vle64.v v8`: EMUL = $64/8 \times 2 = 16$, more than 8. Reserved for every register number.
>
> 5. `vle16.v v2`: EMUL = $16/8 \times 2 = 4$, and 2 is not a multiple of 4. Reserved.
>
> Only `vle32.v v8, (a0)` is legal. The full rules are in [the strip-mining chapter](/rvv-strip-mining-and-arithmetic#eew-emul).

<Quiz id="q2" />

## Memory access patterns {#memory-access}

These questions are about choosing among [unit-stride](/rvv-strip-mining-and-arithmetic#unit-stride), [strided](/rvv-strided-indexed-and-segment-access#strided), [indexed](/rvv-strided-indexed-and-segment-access#indexed) and [segment](/rvv-strided-indexed-and-segment-access#segment) accesses. The instruction rules are short. The interesting part is what each pattern costs in the memory system.

**Question 7.** An image stores its pixels as three bytes each, R, G and B, one pixel after another. How do you load the three colour channels of a strip of pixels into three separate vectors with one instruction? What is the largest LMUL you can use for it?

> [!SOLUTION] Show solution
>
> 1. Use a segment load with three fields, `vlseg3e8.v v8, (a0)`, with SEW = 8. Segment i is the three bytes of pixel i. Field 0, the red bytes, goes to the first register group, field 1 to the next and field 2 to the one after. One instruction converts the array of structures in memory into a structure of arrays in registers, and `vsseg3e8.v` converts it back.
>
> 2. The specification limits a segment access to EMUL × NFIELDS ≤ 8, a quarter of the register file, the same as one group at LMUL = 8. The register numbers must also stay below 32. Here EEW equals SEW, so EMUL equals LMUL:
>
>    $$
>    \begin{aligned}
>    \text{LMUL} = 2:&\quad 2 \times 3 = 6 \le 8,\\
>    \text{LMUL} = 4:&\quad 4 \times 3 = 12 > 8.
>    \end{aligned}
>    $$
>
>    The largest LMUL is 2. The three fields then sit in `v8`-`v9`, `v10`-`v11` and `v12`-`v13`, each group starting at an even register as LMUL = 2 requires.
>
> 3. At VLEN = 128 a strip then holds $2 \times 128 / 8 = 32$ pixels, which is $3 \times 32 = 96$ bytes of image.
>
> 4. The alternative is three strided loads with a stride of 3 bytes, one per channel. That takes three instructions, and each of them touches the same cache lines again. The segment load can bring each line in once.

**Question 8.** You need the sum of each column of a 64 × 64 matrix of `float` stored row by row. Compare three ways to read the data: a strided load down each column, an indexed load down each column, and unit-stride loads along the rows. Assume 64-byte cache lines and strips of 16 elements, as at VLEN = 128 with `e32, m4`.

> [!SOLUTION] Show solution
>
> 1. A row holds $64 \times 4 = 256$ bytes, so walking down a column is a strided load with a stride of 256 bytes: `vlse32.v v8, (a0), t2` with `t2` = 256. The stride counts bytes, and each element here is 4 bytes wide.
>
> 2. Each element of the column lies in a different cache line, because 256 is larger than 64. A strip of 16 elements touches 16 lines and uses 4 bytes of each:
>
>    $$
>    \begin{aligned}
>    \text{moved} &= 16 \times 64 = 1024 \text{ bytes},\\
>    \text{used} &= 16 \times 4 = 64 \text{ bytes}.
>    \end{aligned}
>    $$
>
> 3. An indexed load, `vluxei32.v`, can follow the same addresses with an index vector of byte offsets 0, 256, 512 and so on. It touches the same 16 lines and also needs the index vector, which occupies a register group and must be built or loaded first. The hardware also learns nothing from the pattern: every element's address comes from its own index, and each may need its own translation. A strided load gives one base and one stride, which is simpler to generate addresses for. For a regular pattern the strided load is the better choice. Indexed loads are for addresses with no pattern, such as table lookups and sparse data.
>
> 4. The best choice changes the loop. Keep a vector of 16 column sums and add the matrix one row at a time with unit-stride `vle32.v` and `vfadd.vv`. Each strip of 16 floats is 64 bytes, a single cache line when the rows are line-aligned, so the same work moves $1024 / 64 = 16$ times less data. Interviewers want to hear this answer: change the access pattern before choosing the instruction.

**Question 9.** A loop computes `hist[idx[i]] += 1`. A colleague vectorizes it with an indexed load of the counts, a vector add of 1 and an unordered indexed store `vsuxei32.v`. What happens when two indices in the same strip are equal, say the strip holds the indices 3, 5, 3, 7 and `hist[3]` is 0? Would the [ordered store](/rvv-strided-indexed-and-segment-access#ordering) `vsoxei32.v` fix it?

> [!SOLUTION] Show solution
>
> 1. An unordered indexed store may perform its element writes in any order. When two elements write the same address, the specification does not say which value remains.
>
> 2. Here the problem is earlier. Elements 0 and 2 both load `hist[3]` = 0, both compute 1, and both store 1. After the strip `hist[3]` is 1, although it should be 2.
>
> 3. The ordered store `vsoxei32.v` writes in element order, so element 2's value wins and the result is deterministic, but it is still 1. Ordering fixes which write survives. It cannot restore an increment that was computed from a stale count, because the read, the add and the write of each element are separate vector steps.
>
> 4. Correct versions give each lane its own copy of the histogram and add the copies at the end, or detect equal indices within a strip and handle those elements one at a time. Ordered indexed accesses exist for cases where order is the whole requirement, such as writes to device registers.

<Quiz id="q3" />

## Reductions and widening {#reductions-widening}

Reductions and widening operations are where vector code most easily gives an answer that differs from the scalar loop, either in [floating-point rounding](/rvv-reductions-widening-and-fixed-point#fp-reductions) or through an [illegal register choice](/rvv-reductions-widening-and-fixed-point#widening).

**Question 10.** A loop sums an array of `float`. Version A ends every strip with `vfredosum.vs`, carrying a running total in element 0. Version B adds each strip into a vector accumulator with `vfadd.vv` and combines the accumulator with a single `vfredusum.vs` after the loop. Which version gives the same result as the scalar C loop, which one is faster, and does either give the same result on machines with different VLEN?

> [!SOLUTION] Show solution
>
> 1. `vfredosum` adds the elements in element order, starting from the scalar in element 0 of `vs1`, and each addition rounds exactly like a scalar floating-point add. Version A carries the total from strip to strip, so it performs the same additions in the same order as `s += x[i]` and gives a bit-identical result on every VLEN. The price is a chain of dependent additions as long as the array.
>
> 2. In version B, lane j of the accumulator sums x[j], x[j + VLMAX], x[j + 2 VLMAX] and so on, and the final reduction adds the lanes in a tree. The lanes are independent, so the machine can overlap them, and only one reduction runs. This is the fast version. It needs one policy change: the accumulator add must use tail-undisturbed (`tu`), because the last strip runs with a smaller `vl` and with `ta` the lanes past it may be overwritten with all ones, which destroys their partial sums. The final reduction then runs with the `vl` of the first pass, the largest of the loop by the rule of Question 2. Its grouping of the additions depends on VLMAX, so machines with different VLEN round differently and may print different sums. The tree inside `vfredusum` is also left to the implementation; the specification only requires it to be the same for the same `vtype` and `vl` on one machine.
>
> 3. A small case shows the effect. Take four floats 16777216, 1, 1 and 1, where 16777216 is $2^{24}$. In order, $16777216 + 1 = 16777217$ is not representable in single precision; it lies halfway between 16777216 and 16777218 and rounds to the even one, 16777216. The same happens for each 1, and the ordered sum is 16777216. As a tree, $(16777216 + 1) + (1 + 1)$ gives $16777216 + 2 = 16777218$. The exact sum, 16777219, is not representable either.
>
> 4. Testing on one machine or an emulator can hide part of this. The specification allows `vfredusum` to add in element order. An implementation that does so gives the ordered result whenever the data fit in one strip, so a short test of version B can match version A. With longer arrays the lanes of the accumulator still group the additions by VLMAX. Tests of version B should therefore use arrays longer than VLMAX, compare with a tolerance and run on more than one VLEN.

**Question 11.** Why is `vwmul.vv` reserved at LMUL = 8, and why is it unavailable with SEW = 64 on a machine with ELEN = 64? With SEW = 16 and LMUL = 4, which destination registers are allowed, and is `vwmul.vv v8, v12, v4` legal?

> [!SOLUTION] Show solution
>
> 1. A widening instruction writes elements of width 2 × SEW, and it writes as many of them as there are sources, so the destination group has EMUL = 2 × LMUL. At LMUL = 8 that would be a group of 16 registers, more than the limit of 8, so the encoding is reserved. Widening code runs at LMUL = 4 or less.
>
> 2. ELEN is the widest element any operation can produce. With SEW = 64 the products would be 128 bits wide, so no widening multiply exists there. The full product of two 64-bit elements takes two instructions, `vmul.vv` for the low half and `vmulh.vv` for the high half.
>
> 3. With SEW = 16 and LMUL = 4 the destination has EEW = 32 and EMUL = 8, so it must be `v0`, `v8`, `v16` or `v24`. In a masked instruction `v0` is out as well, because it holds the mask.
>
> 4. A destination with a larger EEW may overlap a source only in the highest-numbered part of the destination group, and only if the source EMUL is at least 1. In `vwmul.vv v8, v12, v4` the destination is `v8` to `v15` and the source `v12` to `v15` is its upper half, so the instruction is legal. `vwmul.vv v8, v8, v4` overlaps the lower half and is reserved. The rule lets a machine without register renaming restart the instruction after a trap without having overwritten sources it still needs.
>
> The same constraints shape the int8 dot product in [the reductions chapter](/rvv-reductions-widening-and-fixed-point#int8-dot): products are widened to 16 bits and summed into 32 bits with a widening reduction, so the source LMUL stays at 4 or less.

<Quiz id="q4" />

## Permutations and vector state {#permutations-state}

Permutation instructions differ widely in cost from one implementation to another, and the [size of the vector state](/rvv-permutations-and-vector-state#state-cost) affects the operating system. Both come up when an interview turns to performance.

**Question 12.** A stencil needs, for each i, both `x[i]` and `x[i+1]`. One version loads a strip once and builds the shifted copy with [`vslide1down.vx`](/rvv-permutations-and-vector-state#slides), inserting the next element from a scalar register. Another builds the index vector 1, 2, 3 and so on and uses [`vrgather.vv`](/rvv-permutations-and-vector-state#gather). Which is cheaper, and what does `vrgather.vv` produce for an index that is too large?

> [!SOLUTION] Show solution
>
> 1. A slide moves every element by the same distance, so hardware can build it from a fixed shifting network. The specification itself notes that slides can be much cheaper than a general gather and that some offsets, such as powers of 2, may be faster still.
>
> 2. In a gather any destination element may take any source element, which needs a full crossbar across VLMAX elements. At LMUL = 8 each of the 8 destination registers may need data from all 8 source registers, $8 \times 8 = 64$ register pairs, and a simple implementation may process the gather one element at a time. The index vector also costs a register group and the instructions that build it.
>
> 3. The slide is the cheaper choice. Often a second unit-stride load from `x + 1` is cheaper still: it reads the same cache lines as the first load and needs no permutation at all.
>
> 4. For an index at or above VLMAX, `vrgather.vv` writes 0. With VLMAX = 8, a source holding 10, 20, 30, 40, 50, 60, 70, 80 and the indices 3, 2, 9, 0, the result is 40, 30, 0, 10. The index 9 neither wraps around nor raises an exception.

**Question 13.** How many bytes of vector register state does an operating system save for a thread at VLEN = 128, and at VLEN = 1024? How does the `VS` field of `mstatus` let it avoid most of that work, and what may a program assume about its vector registers after a system call?

> [!SOLUTION] Show solution
>
> 1. There are 32 vector registers of VLEN/8 bytes each. A register holds 16 bytes at VLEN = 128 and 128 bytes at VLEN = 1024, so the register file holds
>
>    $$
>    \begin{aligned}
>    32 \times 16 &= 512 \text{ bytes},\\
>    32 \times 128 &= 4096 \text{ bytes}.
>    \end{aligned}
>    $$
>
>    Four more registers travel with them: `vl`, `vtype`, `vstart` and `vcsr`. For comparison, the 31 integer registers of RV64 take $31 \times 8 = 248$ bytes.
>
> 2. `mstatus.VS`, bits 10:9 (also visible as `sstatus.VS`), tracks the vector state as Off (0), Initial (1), Clean (2) or Dirty (3). Any instruction that changes vector state moves Initial or Clean to Dirty. The kernel saves the registers on a switch only when the field says Dirty, and marks them Clean after a save or restore, so switching away from a thread that has not touched its vectors since it last ran costs no save. Its registers must still be loaded again before it next runs in user mode, because another thread may have used the vector unit in between; Linux defers that restore until the return to user mode.
>
> 3. With `VS` = Off, every vector instruction and every access to a vector CSR such as `vl`, `vtype` or `vlenb` raises an illegal-instruction exception. A kernel can leave vectors off for a new thread and turn them on in the handler of the first such exception, allocating the save area only for threads that use vectors.
>
> 4. The vector calling convention makes all vector registers, `vl` and `vtype` caller-saved, and a system call leaves `v0`-`v31`, `vl`, `vtype` and `vstart` unspecified. Linux documents the same rule: vector registers are clobbered by system calls. A program must not keep live vector values across a system call, and the kernel need not save them on that path. Linux can also turn vectors off for a thread through `prctl`, after which a vector instruction ends the thread.
>
> [The vector-state chapter](/rvv-permutations-and-vector-state#mstatus-vs) draws the `VS` state machine.

<Quiz id="q5" />

## Vector-length agnostic code and RVA23 {#portability}

The last group of conceptual questions compares [vector-length agnostic](/rvv-strip-mining-and-arithmetic#vla) RVV with fixed-width SIMD and asks what a profile promises to a binary.

**Question 14.** Compare RVV with a fixed-width SIMD extension such as AVX-512. How does each handle the last few elements of a loop, how does each express masks, and what happens to an existing binary when a new processor has wider vector registers?

> [!SOLUTION] Show solution
>
> 1. In AVX-512 the width is part of the instruction: a `zmm` register holds 512 bits, so one `vaddps` adds 16 floats. A loop handles the last n mod 16 elements with a scalar loop or with a mask computed for the final iteration. Masks live in eight dedicated mask registers, `k0` to `k7`; `k1` to `k7` can control an instruction, and naming `k0` in the mask field means no masking.
>
> 2. RVV keeps the width out of the instruction. `vsetvli` asks the hardware how many elements it can take, and the last strip simply gets a smaller `vl`, so no mask is needed for the tail. Masks are ordinary vector registers holding one bit per element; any register can receive a compare result, but a masked instruction always reads its mask from `v0`.
>
> 3. Each wider x86 generation added new instructions: SSE works on 128 bits, AVX on 256 and AVX-512 on 512. A binary compiled for 256-bit AVX uses only 256 bits on a 512-bit machine, and a binary that uses AVX-512 fails with an invalid-opcode exception on a machine without it, so libraries dispatch at run time. An RVV binary written in vector-length agnostic style runs unchanged on any VLEN from 128 up and uses the full width of each machine.
>
> 4. The agnostic style has costs a good answer names. Code may not assume VLEN: stack space for spilled vector registers is sized from `vlenb` at run time, the C vector types are sizeless and cannot be members of structures or arrays, and a permutation with a fixed pattern must compute its indices from `vl`.
>
> The [data-level parallelism chapter](/data-level-parallelism#multimedia-simd) traces the x86 extensions in more detail.

**Question 15.** What does it mean for a Linux distribution to be built for the RVA23 profile, and how does it change the answer to "may my library use vector instructions"?

> [!SOLUTION] Show solution
>
> 1. A profile fixes a set of mandatory extensions, so that a software ecosystem can rely on all of them being present. RVA23U64 makes V mandatory; in RVA22U64 it was optional. RVA23U64 also requires the vector extensions Zvfhmin, Zvbb and Zvkt.
>
> 2. A binary built for RVA23U64 may therefore use vector instructions anywhere, for example inside the C library's `memcpy` and `strlen`, without checking first. On a machine without V such a program stops with an illegal-instruction exception, often before `main` is reached. Before RVA23, a library that wanted vectors had to ask the kernel which extensions were present and choose a code path at run time.
>
> 3. The profile fixes which instructions exist. It does not fix how wide the registers are: V only requires VLEN to be a power of two of at least 128, up to 65536. Code for RVA23 must still be vector-length agnostic, which is the point of Question 14.
>
> [The extension landscape chapter](/riscv-csrs-fence-i-and-the-extension-landscape#profiles) explains profiles and extension discovery.

<Quiz id="q6" />

## Whiteboard kernels {#whiteboard}

Three requests come up again and again: write [`memcpy`](/rvv-strip-mining-and-arithmetic#memcpy), [SAXPY](/rvv-strip-mining-and-arithmetic#saxpy) and [`strlen`](/rvv-masks-and-fault-only-first#strlen) in RVV assembly. Write each one before opening the answer. The three answers below were assembled together with a small C driver and run under QEMU at VLEN = 128 and at VLEN = 512, with identical output.

**Question 16.** Write `memcpy` in RVV assembly. It takes `dst` in `a0`, `src` in `a1` and the byte count in `a2`, and returns `dst`.

> [!SOLUTION] Show solution
>
> ```asm id="vmemcpy"
> # void *vmemcpy(void *dst, const void *src, size_t n)
>         .text
>         .globl  vmemcpy
> vmemcpy:
>         mv        a3, a0                  # a0 is returned unchanged
> 1:
>         vsetvli   t0, a2, e8, m8, ta, ma  # t0 = vl bytes in this strip
>         vle8.v    v0, (a1)                # load them into v0..v7
>         vse8.v    v0, (a3)                # store them
>         add       a1, a1, t0              # bump both pointers by vl
>         add       a3, a3, t0
>         sub       a2, a2, t0              # vl bytes fewer to go
>         bnez      a2, 1b
>         ret
> ```
>
> 1. Bytes with LMUL = 8 give the longest strips: VLMAX = $8 \times \text{VLEN} / 8$ bytes, 128 bytes at VLEN = 128. Byte elements also have no alignment requirement and no remainder.
>
> 2. With n = 0 the loop body runs once with `vl` = 0, which loads and stores nothing, and the branch falls through. No special case is needed.
>
> 3. `v0` holds data here. That is fine because no instruction in the loop is masked.
>
> 4. Interviewers often follow up with `memmove`. When the regions overlap and `dst` is above `src`, copying forward overwrites bytes before they are read, so `memmove` must copy those cases from the end backwards.

**Question 17.** Write SAXPY, $y_i = a x_i + y_i$ for `float` arrays, with n in `a0`, a in `fa0`, x in `a1` and y in `a2`.

> [!SOLUTION] Show solution
>
> ```asm id="vsaxpy"
> # void vsaxpy(size_t n, float a, const float *x, float *y)
>         .text
>         .globl  vsaxpy
> vsaxpy:
> 1:
>         vsetvli   t0, a0, e32, m8, ta, ma # t0 = vl floats in this strip
>         vle32.v   v0, (a1)                # x into v0..v7
>         vle32.v   v8, (a2)                # y into v8..v15
>         vfmacc.vf v8, fa0, v0             # y = a * x + y, one rounding
>         vse32.v   v8, (a2)
>         slli      t1, t0, 2               # 4 bytes per float
>         add       a1, a1, t1
>         add       a2, a2, t1
>         sub       a0, a0, t0
>         bnez      a0, 1b
>         ret
> ```
>
> 1. `vfmacc.vf vd, rs1, vs2` computes $vd = f[rs1] \times vs2 + vd$ with a single rounding, which is exactly SAXPY with y in `vd`. Mixing it up with `vfmadd.vf`, which overwrites the multiplicand instead, is a classic slip.
>
> 2. The scalar a stays in `fa0` for the whole loop; the `.vf` form reads it directly, so no broadcast is needed.
>
> 3. The pointers advance by 4 × `vl` bytes, computed with a shift by 2. Using `vl` unscaled is the most common bug in whiteboard answers.
>
> 4. Two groups of LMUL = 8 are in use, `v0` and `v8`, out of the 4 that exist, so the loop does not spill.

**Question 18.** Write `strlen`. Explain why it must use the [fault-only-first load](/rvv-masks-and-fault-only-first#fault-only-first) `vle8ff.v`, and why RVV provides fault-only-first loads only in unit-stride form.

> [!SOLUTION] Show solution
>
> ```asm id="vstrlen"
> # size_t vstrlen(const char *s)
>         .text
>         .globl  vstrlen
> vstrlen:
>         mv        a1, a0                  # p = s
> 1:
>         vsetvli   t0, x0, e8, m8, ta, ma  # ask for VLMAX bytes
>         vle8ff.v  v8, (a1)                # a fault past byte 0 trims vl
>         csrr      t0, vl                  # bytes actually loaded
>         vmseq.vi  v0, v8, 0               # v0[i] = (byte i == 0)
>         vfirst.m  t1, v0                  # index of the first zero, or -1
>         bgez      t1, 2f                  # found the terminator
>         add       a1, a1, t0              # p += vl
>         j         1b
> 2:
>         add       a1, a1, t1              # p += index of the zero
>         sub       a0, a1, a0              # length = p - s
>         ret
> ```
>
> 1. The length is unknown, so the loop asks for VLMAX bytes each time. An ordinary `vle8.v` would read bytes past the terminator. If the string ends near the end of a page and the next page is not mapped, those bytes raise a page fault, and the program dies although the C code it replaces never touched that page.
>
> 2. A fault-only-first load takes a trap only for element 0. If a later element would fault, the load takes no trap and sets `vl` to that element's index instead. Figure 2 shows a smaller setting, `e8, m1` at VLEN = 128: 16 bytes are requested from address 8186, and element 6, at address 8192, lies on an unmapped page, so `vl` becomes 6. The bytes that were loaded include the terminator at element 5, so the string has length 5.
>
> 3. An implementation may also shorten `vl` when nothing would fault, as long as it loads at least one element. The code must therefore read `vl` back with `csrr` after the load and advance by that amount, as this version does. Using the `vl` returned by `vsetvli` is a bug. Elements past the new `vl` may have been overwritten, so the compare must not look at them; it does not, because it runs with the trimmed `vl`.
>
> 4. If element 0 itself faults, the trap is taken normally. That is correct, because the C `strlen` would fault on that byte too.
>
> 5. Only unit-stride loads have fault-only-first forms, for two reasons the specification gives. There is no encoding space for strided and indexed versions. They would also be a larger security hole: a fault-only-first load lets a program test whether addresses are accessible without taking a trap. A unit-stride version can only probe the bytes directly after a region the program already knows, while a strided or indexed version could test many random pages with one instruction.
>
> The driver places strings of several lengths so that each ends on the last byte of a page whose next page is unmapped, and compares with the C library. It prints the same three lines at VLEN = 128 and 512:
>
> ```text id="kern-out"
> strlen at a page end: 0 1 5 15 16 17 100 1000, all equal to strlen
> memcpy of 1000 bytes and of 0 bytes: copies match
> saxpy with a = 2: 12 24 36 48 60 72 84 96 108 120
> ```

<details><summary>Full program</summary>

```c title="kmain.c"
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

size_t vstrlen(const char *s);
void *vmemcpy(void *dst, const void *src, size_t n);
void vsaxpy(size_t n, float a, const float *x, float *y);

int main(void) {
    /* strlen: every string ends on the last byte of a page, and the next page is unmapped */
    long pg = sysconf(_SC_PAGESIZE);
    char *m = mmap(NULL, 2 * pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m == MAP_FAILED || mprotect(m + pg, pg, PROT_NONE) != 0)
        return 1;
    size_t lens[] = {0, 1, 5, 15, 16, 17, 100, 1000};
    int bad = 0;
    printf("strlen at a page end:");
    for (int i = 0; i < 8; i++) {
        char *s = m + pg - lens[i] - 1;
        memset(s, 'a', lens[i]);
        s[lens[i]] = '\0';
        size_t v = vstrlen(s);
        printf(" %zu", v);
        bad += v != strlen(s);
    }
    printf(bad ? ", MISMATCH\n" : ", all equal to strlen\n");

    static unsigned char src[1000], dst[1000];
    for (int i = 0; i < 1000; i++)
        src[i] = (unsigned char)(7 * i);
    int ok = vmemcpy(dst, src, 1000) == dst && memcmp(dst, src, 1000) == 0;
    ok = ok && vmemcpy(dst, src, 0) == dst;
    printf("memcpy of 1000 bytes and of 0 bytes: %s\n", ok ? "copies match" : "MISMATCH");

    float x[10], y[10];
    for (int i = 0; i < 10; i++) {
        x[i] = (float)(i + 1);
        y[i] = (float)(10 * (i + 1));
    }
    vsaxpy(10, 2.0f, x, y);
    printf("saxpy with a = 2:");
    for (int i = 0; i < 10; i++)
        printf(" %g", y[i]);
    printf("\n");
    return 0;
}
```

</details>

![Sixteen byte elements starting at address 8186. Elements 0 to 4 hold h, e, l, l, o and element 5 holds the terminating zero, all on a mapped page that ends just before address 8192. Elements 6 to 15 fall on the next page, which is not mapped. The fault-only-first load takes no trap and trims vl from 16 to 6, and vfirst.m finds the zero at element 5.](figures/ff-page.svg)

*Figure 2. A fault-only-first load that runs into an unmapped page. The load stops short instead of trapping, and the string's length comes from the bytes it did load.*

<Quiz id="q7" />

<Quiz id="q8" />

The next part of the series leaves user mode for the privileged architecture. It starts with [privilege levels and machine mode](/riscv-privilege-levels), where [`mstatus`](/riscv-privilege-levels#mstatus) appears in full and the `VS` field of Question 13 takes its place beside the other status fields.

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture*, version 20250508, chapter on the "V" standard extension for vector operations, version 1.0, and its appendices on vector examples and the vector calling convention.
- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, version 20250508, for `mstatus.VS`.
- *RISC-V ELF psABI Specification*, version 1.0, for the vector registers in the calling convention.
- *RVA23 Profiles*, RISC-V International, for the mandatory extensions of RVA23U64.
- Linux kernel documentation, *Vector Extension Support for RISC-V Linux*.
- *Intel 64 and IA-32 Architectures Software Developer's Manual*, Volume 1, for AVX and AVX-512.
