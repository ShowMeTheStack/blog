---
title: "Data-Level Parallelism: Vector Processors, SIMD Extensions and GPUs"
slug: "data-level-parallelism"
date: "2024-11-01T04:38:36.057Z"
updated: "2026-12-13"
description: "One instruction can work on many data elements when the elements are independent. This chapter builds vector code in RISC-V, explains chaining, strip mining, masks, strides and gathers, compares multimedia SIMD extensions, bounds performance with the roofline and maps all of it onto GPUs, warps and CUDA."
tags: [computer-architecture, parallelism, simd, vector-processing, risc-v-vector, gpu, cuda, roofline]
series: "coa"
series_order: 47
teaches: [flynn-taxonomy, vector-registers-and-vlr, vmips-daxpy, chaining-convoys-chimes, lanes-strip-mining-masks, stride-and-gather-scatter, multimedia-simd-mmx-sse-avx, roofline-model, gpu-simt-and-warps, cuda-grid-block-thread, branch-divergence, gpu-memory-hierarchy, loop-carried-dependence, auto-vectorization-real-run]
mentions: [amdahls-law, operand-forwarding, loop-unrolling, vliw-vs-superscalar, low-high-order-interleaving, bank-conflicts, multibanked-caches, latency-vs-bandwidth, spatial-locality, pcie-lanes-and-bandwidth, dma-cycle-stealing-burst, coarse-fine-smt-multithreading, cache-coherence-problem, why-virtual-memory, parallel-dot-product]
prerequisites: [the-cpu-performance-equation, towards-pipelining, delving-deeper-into-the-mips-pipeline, the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory]
merged_from: [data-level-parallelism]
---

Pipelining and [multiple issue](/superscalar-operation) run more instructions per cycle, but each instruction still does one operation. Many programs repeat the same operation over long arrays: add two vectors, scale every pixel, multiply matrices. For them one instruction can name a whole group of elements, so fetching, decoding and hazard checking happen once per group instead of once per element, and the hardware spends its energy on arithmetic.

This chapter follows that idea through vector processors, the multimedia SIMD extensions of ordinary CPUs, and GPUs. The instruction set is RISC-V, whose V extension is a modern vector architecture, with MIPS, x86 and CUDA alongside.

**Prerequisites:** [The CPU performance equation](/the-cpu-performance-equation) for Amdahl's law, [Pipelining](/towards-pipelining) and [Data dependencies](/delving-deeper-into-the-mips-pipeline) for stalls and forwarding, and [Semiconductor RAM](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory) for interleaved memory banks.

## One instruction, many data elements {#simd-idea}

In 1966 Michael Flynn classified computers by the number of instruction streams and data streams, as in Figure 1.

- **SISD**, one instruction stream on one data stream, is the processor of the earlier chapters, pipelined or not.
- **SIMD**, one instruction stream on many data streams, applies one instruction to many elements together. It is this chapter's subject.
- **MISD**, many instruction streams on one data stream, has no common commercial example. Redundant flight computers or systolic arrays are sometimes placed here, but the fit is loose.
- **MIMD**, many instruction streams on many data streams, covers multicores and clusters, the subject of [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence).

![A two by two grid. Columns: one data stream, many data streams. Rows: one instruction stream, many instruction streams. SISD is a core doing one operation at a time. SIMD covers vector units, SSE and AVX, the RISC-V V extension and GPU warps. MISD has no common commercial machine. MIMD covers multicores, clusters and the streaming multiprocessors of a GPU. A note says SPMD, one program on many processors, is a style of MIMD.](figures/flynn.svg)

*Figure 1. Flynn's classes. This chapter lives in the SIMD cell, and a GPU uses both SIMD and MIMD.*

**SPMD**, single program multiple data, means many processors running copies of one program on different parts of the data, each at its own pace. It is a way of programming MIMD machines, GPUs included.

SIMD works only when the operations done together are independent: the add for element 5 must not need the result for element 4. Such independence is called **data-level parallelism** (DLP). Three families of hardware exploit it: **vector architectures**, from the Cray-1 of 1976 to the RISC-V V extension, with long vector registers streamed through pipelined units; **multimedia SIMD extensions** such as x86 SSE and AVX or ARM NEON, short fixed-width registers in an ordinary CPU; and **GPUs**, which run thousands of threads on many SIMD processors.

## Vector registers and the vector length {#vector-registers}

A vector instruction reads **vector registers**, each holding several elements. The number of elements one instruction processes is the **vector length** $L$. A 128-bit register holds $L = 2$ elements of 64 bits, $L = 4$ of 32 bits, $L = 8$ of 16 bits or $L = 16$ of 8 bits; the instruction states the element width.

In Figure 2, v1 holds 7, 20, 300 and 4000, v2 holds 1, 2, 3 and 4, and one add produces 8, 22, 303 and 4004 in v3, the four additions in the same cycle on four ALUs.

![Registers v1 and v2 each hold four 32-bit elements, 7, 20, 300, 4000 and 1, 2, 3, 4. Each pair of elements goes into its own ALU, ALU 0 to ALU 3, and the four sums 8, 22, 303 and 4004 land in v3. Text below: one instruction does four additions in parallel; a 128-bit register holds L = 4 elements of 32 bits.](figures/vector-add.svg)

*Figure 2. One vector add with $L = 4$: four independent additions, one per ALU.*

A vector load brings $L$ consecutive elements into a register, and a vector store writes them back. With 32-bit elements and base address 0x1008, a load with $L = 4$ reads the words at 0x1008, 0x100C, 0x1010 and 0x1014, in that order. Hamacher's textbook writes `VectorLoad.S Vi, X(Rj)`, `VectorAdd.S` and `VectorStore.S`, the suffix S giving the element size; with $X = 8$ and 0x1000 in Rj its load reads the same words.

**The RISC-V V extension.** RVV has 32 vector registers, v0 to v31, each VLEN bits wide, where VLEN is chosen by the chip designer, for example 128 or 512. A program states the element width (SEW, 8 to 64 bits) and how many elements remain, and `vsetvli` answers with how many the hardware will handle now, writing it into a register and into the **vector-length register** `vl`. Later vector instructions process `vl` elements. The largest `vl`, VLMAX, is $\text{VLEN}/\text{SEW}$ with one register per operand: 4 for 32-bit elements when VLEN is 128.

The same machine code thus runs on narrow and wide chips; it is **vector-length agnostic**. Hennessy and Patterson's textbook machine VMIPS, modelled on the Cray-1, fixes the length instead: 8 vector registers of 64 elements of 64 bits, a vector-length register VLR and a mask register VM, with MIPS-style names such as `ADDVV.D` (vector plus vector) and `ADDVS.D` (vector plus scalar).

<Quiz id="q1" />

## A loop with and without vector instructions {#vector-loop}

Take the loop `Y[i] = Y[i] + X[i]` over $N = 1024$ 32-bit integers. In RISC-V, with a0 pointing into Y, a1 into X and a2 counting the elements left, the scalar loop is:

```asm title="vadd_scalar.s"
loop: lw    t0, 0(a0)       # y[i]
      lw    t1, 0(a1)       # x[i]
      add   t0, t0, t1
      sw    t0, 0(a0)       # back into y[i]
      addi  a0, a0, 4       # next y
      addi  a1, a1, 4       # next x
      addi  a2, a2, -1      # one element done
      bnez  a2, loop
```

The body of 8 instructions runs $N$ times: $8N = 8192$ instructions. With a fixed $L$, the loads, add and store become vector instructions, the pointers advance by $4L$ bytes and the counter drops by $L$. The body still has 8 instructions but runs only $N/L$ times; with $L = 4$, 256 passes and $8N/L = 2048$ instructions, four times fewer.

RVV asks for the length on every pass, which costs two more instructions, `vsetvli` and a shift that turns elements into bytes:

```asm title="vadd_rvv.s"
loop: vsetvli t0, a2, e32, m1, ta, ma   # t0 = vl = elements this pass
      vle32.v v0, (a0)      # vl elements of y
      vle32.v v1, (a1)      # vl elements of x
      vadd.vv v0, v0, v1    # vl additions
      vse32.v v0, (a0)      # back into y
      slli  t1, t0, 2       # 4 * vl bytes
      add   a0, a0, t1
      add   a1, a1, t1
      sub   a2, a2, t0      # vl elements done
      bnez  a2, loop
```

Here `e32` asks for 32-bit elements, `m1` for one register per operand, and `ta, ma` let the hardware overwrite elements an instruction does not use. With VLEN = 128 each pass handles 4 elements: 256 passes, $10 \times 256 = 2560$ instructions, 3.2 times fewer than the scalar loop. With VLEN = 256 the same code makes 128 passes.

## Which loops can be vectorized {#loop-carried}

Vector code is correct only if doing the passes together gives the same result as doing them in order. In `Y[i] = Y[i] + X[i]`, pass $i$ touches only `Y[i]` and `X[i]`, so passes can run together.

In `Y[i] = Y[i-1] + X[i]`, pass $i$ needs the value pass $i-1$ has just written. This is a **loop-carried dependence**, a dependence between iterations, here read after write. A vector add over passes 1 to 4 would read the old `Y[0]` to `Y[3]`, so the loop cannot be vectorized as written. Dependences inside one iteration do no harm, since the vector instructions keep their order.

Direction matters. In `A[i] = A[i+1] + B[i]`, pass $i$ reads an element that pass $i+1$ overwrites later. A vector load reads all the old values before the store writes any, so this anti-dependence does not block vectorization; gcc's vectorizer accepts this loop and refuses the `A[i-1]` one.

**Reductions.** A dot product, `sum = sum + x[i] * y[i]`, carries `sum` between iterations, yet it parallelizes in two steps. The products go into an array, `prod[i] = x[i] * y[i]`, a parallel loop (**scalar expansion**). Then they are [added as a tree](/parallel-programs-and-speedup#dot-product), pairs, then pairs of pairs: 1024 values need 10 parallel steps instead of 1023 dependent additions. The tree reorders the additions, which is harmless for integers, but [floating-point addition is not associative](/floating-point-arithmetic#order): in single precision $(10^8 + 1) - 10^8 = 0$ while $(10^8 - 10^8) + 1 = 1$. A compiler reorders a floating-point sum only when allowed, for example by gcc's `-ffast-math`.

**Pointers.** In `void f(int *y, const int *x, int n)` the compiler cannot see whether `y` and `x` overlap; if `y` were `x + 1`, the loop would carry a dependence. It must prove there is no overlap, test it at run time, or give up. C's `restrict` is the programmer's promise of no overlap.

> [!DEEPER] Going deeper: testing array indices with the GCD test
>
> When the indices are affine, of the form $a \cdot i + b$, a compiler can sometimes prove independence cheaply. Suppose a loop writes $X[a i + b]$ and reads $X[c i + d]$. A dependence needs integers $j$ and $k$ with $a j + b = c k + d$, that is $a j - c k = d - b$. Such integers exist only if $\gcd(a, c)$ divides $d - b$.
>
> For `X[2*i+3] = X[2*i] * 5.0`, $a = 2$, $b = 3$, $c = 2$, $d = 0$. $\gcd(2, 2) = 2$ does not divide $-3$, so no iteration ever reads an element another writes: the loop writes odd elements and reads even ones. When the GCD does divide, the test is inconclusive, because the solutions may fall outside the loop bounds; compilers then use more exact tests or a run-time check.

<Quiz id="q2" />

## The compiler vectorizes: a real run {#real-run}

The program below puts the loop over 1024 unsigned integers in a function and times a million calls of it:

```c id="vadd-core"
__attribute__((noinline)) void vadd(void) {
    for (int i = 0; i < N; i++)
        Y[i] = Y[i] + X[i];
}
```

The `noinline` attribute keeps `vadd` a separate function, so its instructions can be counted, and an empty `asm` statement after each call tells the compiler that memory may have changed, so it cannot skip calls.

<details><summary>Full program</summary>

```c title="vadd.c"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 1024
unsigned X[N], Y[N];

__attribute__((noinline)) void vadd(void) {
    for (int i = 0; i < N; i++)
        Y[i] = Y[i] + X[i];
}

static double now(void) {
    struct timespec t;
    timespec_get(&t, TIME_UTC);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv) {
    long reps = argc > 1 ? atol(argv[1]) : 1000000;
    for (int i = 0; i < N; i++) { X[i] = i; Y[i] = 3 * i; }
    double t0 = now();
    for (long r = 0; r < reps; r++) {
        vadd();
        __asm__ volatile("" ::: "memory");
    }
    printf("%ld calls x %d: %.3f s, Y[5] = %u\n", reps, N, now() - t0, Y[5]);
    return 0;
}
```

</details>

Recent gcc releases vectorize this loop at `-O2` (older ones only at `-O3` or with `-ftree-vectorize`); the flag `-fno-tree-vectorize` turns the vectorizer off. Compiled for RISC-V with the V extension, `vadd` becomes the [strip-mined](#strip-mining) loop of [an earlier section](#vector-loop), with the instructions in a different order and a separate pointer for the store (addresses replaced by a label):

```asm
vadd: ...                          # a0, a4 point into Y; a1 into X; a3 = 1024
loop: vsetvli a5, a3, e32, m1, ta, ma
      vle32.v v2, (a0)
      vle32.v v1, (a1)
      slli    a2, a5, 0x2
      sub     a3, a3, a5
      add     a0, a0, a2
      add     a1, a1, a2
      vadd.vv v1, v1, v2
      vse32.v v1, (a4)
      add     a4, a4, a2
      bnez    a3, loop
```

The same experiment on an x86-64 machine shows the speed.

> [!REALRUN] On a real machine
> One performance core of an Intel Core i9-13900K, the program built with gcc at `-O2`. The loop of `vadd` without the vectorizer, then with it:
>
> ```text
>     1300:	mov    ecx,DWORD PTR [rdx]
>     1302:	add    DWORD PTR [rax],ecx
>     1304:	add    rax,0x4
>     1308:	add    rdx,0x4
>     130c:	cmp    rax,rsi
>     130f:	jne    1300 <vadd+0x20>
>
>     1340:	movdqa xmm0,XMMWORD PTR [rax]
>     1344:	paddd  xmm0,XMMWORD PTR [rdx]
>     1348:	add    rax,0x10
>     134c:	add    rdx,0x10
>     1350:	movaps XMMWORD PTR [rax-0x10],xmm0
>     1354:	cmp    rax,rcx
>     1357:	jne    1340 <vadd+0x20>
> ```
>
> `movdqa` loads four ints into the 128-bit register xmm0, `paddd` performs four packed 32-bit additions, and `movaps` stores the four sums; the pointers advance by 0x10 = 16 bytes, so $L = 4$. Counting the instructions executed inside `vadd` over 1000 calls with valgrind's callgrind gives 6,150,000 without vectors and 1,798,000 with them. Per call that is $6150 = 6 \times 1024 + 6$ and $1798 = 7 \times 256 + 6$: 6 instructions per element against 7 per 4 elements, 3.42 times fewer, plus 6 outside the loop. The timed runs, a million calls each, took 0.192 s without vectors and 0.052 s with them, the same in three runs: 3.7 times faster, close to the instruction ratio and limited by $L = 4$.

## How much faster: Amdahl's law for vectors {#vector-amdahl}

Vector instructions speed up only the vectorizable part of a program. Suppose a program takes 100 s, of which 70 s are spent in loops that vectorize with $L = 4$ and run 4 times faster. By [Amdahl's law](/the-cpu-performance-equation#amdahl) the new time is

$$
\begin{aligned}
T &= 30 + \frac{70}{4} = 30 + 17.5\\
&= 47.5 \text{ s},
\end{aligned}
$$

a speedup of $100 / 47.5 = 2.11$. With $L = 8$, $T = 30 + 8.75 = 38.75$ s and the speedup is 2.58. However large $L$ becomes, the time never drops below the 30 s that does not vectorize, so the speedup stays below $100/30 = 3.33$. Reading "$L = 4$" as "four times faster" is the classic mistake; it holds only for a program that vectorizes completely.

**Problem.** Hamacher's figure 12.1 loop computes `A[i] = B[i] + C[i]` with one `Move` before the loop and 9 instructions per pass. Every instruction takes one time unit and $N = 64$. (a) How many instructions run for the scalar loop and for vector lengths $L = 4$, 16 and 64? Give the speedup and the efficiency, speedup divided by $L$. (b) A program spends 60% of its time in such loops, which run 16 times faster with $L = 16$. What is the speedup of the program, and its limit? (c) What share of the time must the loops have for a program speedup of 4 with $L = 16$?

> [!SOLUTION] Show solution
>
> 1. Scalar: 64 passes, so $1 + 9 \times 64 = 577$ instructions.
> 2. Vectorized, the loop runs $64/L$ passes of the same 9 instructions:
>
>    | $L$ | passes | instructions | speedup | efficiency |
>    |--:|--:|--:|--:|--:|
>    | 4 | 16 | $1 + 9 \times 16 = 145$ | $577/145 = 3.98$ | 0.995 |
>    | 16 | 4 | $1 + 9 \times 4 = 37$ | $577/37 = 15.59$ | 0.975 |
>    | 64 | 1 | $1 + 9 \times 1 = 10$ | $577/10 = 57.7$ | 0.902 |
>
>    The efficiency falls because the single `Move` stays while the loop shrinks: Amdahl's law in miniature. Forgetting the `Move` gives exactly 64 and an efficiency of 1, which hides the point.
> 3. (b) With 40% unenhanced and 60% sped up 16 times:
>
>    $$
>    \begin{aligned}
>    S &= \frac{1}{0.4 + 0.6/16}\\
>    &= \frac{1}{0.4375} = 2.29.
>    \end{aligned}
>    $$
>
>    The limit, as $L$ grows without bound, is $1/0.4 = 2.5$. The loops run 16 times faster, the program only 2.29 times.
> 4. (c) Let $u$ be the share that is not in the loops. Then $u + (1-u)/16 = 1/4$; multiplying by 16 gives $15u + 1 = 4$, so $u = 0.2$ and 80% of the time must be in the loops. Check: $0.2 + 0.8/16 = 0.25$.

<Quiz id="q3" />

## A vector processor at work: DAXPY {#daxpy}

The standard example for vector machines is **DAXPY**, double-precision $a \times X$ plus $Y$: `y[i] = a * x[i] + y[i]`, the inner loop of the Linpack benchmark. With 64 elements, `a` in fa0, x in a0 and y in a1, the scalar RISC-V loop is:

```asm title="daxpy64.s"
      addi   t2, a0, 512    # end of x: 64 x 8 bytes
loop: fld    ft0, 0(a0)     # x[i]
      fmul.d ft0, ft0, fa0  # a * x[i]
      fld    ft1, 0(a1)     # y[i]
      fadd.d ft1, ft1, ft0  # a * x[i] + y[i]
      fsd    ft1, 0(a1)     # store y[i]
      addi   a0, a0, 8      # next x
      addi   a1, a1, 8      # next y
      bne    a0, t2, loop   # until the end of x
```

It executes $1 + 8 \times 64 = 513$ instructions. Hennessy and Patterson's MIPS version needs $2 + 9 \times 64 = 578$, because it computes the distance to the end with `DSUBU` and tests it with `BNEZ` each iteration, where one RISC-V `bne` compares the pointers. In both, every `fadd.d` waits for its `fmul.d`, once per element. The RVV version turns the five operations into vector instructions:

```asm title="daxpy_rvv.s"
loop: vsetvli  t0, a0, e64, m1, ta, ma  # a0 = n; vl = min(n, VLMAX)
      vle64.v  v1, (a1)       # x
      vfmul.vf v2, v1, fa0    # a * x, vector times scalar
      vle64.v  v3, (a2)       # y
      vfadd.vv v4, v2, v3     # a * x + y
      vse64.v  v4, (a2)       # store y
      slli     t1, t0, 3      # 8 * vl bytes
      add      a1, a1, t1
      add      a2, a2, t1
      sub      a0, a0, t0
      bnez     a0, loop
```

VMIPS, whose registers hold 64 elements, needs no loop for $n = 64$: `L.D` loads a, then `LV`, `MULVS.D`, `LV`, `ADDVV.D` and `SV`, 6 instructions against 578. RVV can also fuse multiply and add into `vfmacc.vf`. The RVV loop, run on a simulated RISC-V machine, matches the scalar results. This translation is **vectorization**, and it also changes the stalls: the dependent add now waits once per vector instead of once per element.

### Convoys, chaining and chimes {#chimes}

A vector unit is a pipeline that accepts one element per cycle, so an instruction on 64 elements occupies its unit for about 64 cycles.

**Chaining** is [forwarding](/delving-deeper-into-the-mips-pipeline#forwarding) applied to vectors. Without it, `vfmul.vf` waits until the load has delivered all 64 elements of v1. With chaining, element 0 enters the multiplier as soon as it arrives, element 1 a cycle later, and the multiply runs a few cycles behind the load. The Cray-1 chained this way.

A **convoy** is a set of vector instructions that can execute together: no structural hazard between them and, with chaining, dependences allowed. A **chime** is the time of one convoy, about one vector length of cycles, so $m$ convoys on vectors of length $n$ take about $m \times n$ cycles.

With one memory pipeline DAXPY forms three convoys: the first load with the multiply, the second load with the add, and the store. That is 3 chimes, $3 \times 64 = 192$ cycles. Figure 3 shows the timing with memory latency 12, multiply 7 and add 6: the last result appears after 204 cycles, the extra 12 being the store's start-up latency, which chimes ignore.

![A timeline from cycle 0 to about 210 for the five vector instructions of DAXPY on 64 elements, one lane and one memory pipeline with chaining. Bands mark chime 1 (0 to 64), chime 2 (64 to 128) and chime 3 (128 to 192). The first load starts at 0 with results from 12 to 75; the multiply starts at 12 with results 19 to 82; the second load starts at 64 with results 76 to 139; the add starts at 76 with results 82 to 145; the store starts at 128 with results 140 to 203. Each bar is white for the start-up latency and blue while one element finishes per cycle. All done after 204 cycles.](figures/convoys.svg)

*Figure 3. DAXPY on 64 elements with chaining: three convoys, three chimes, 204 cycles in all.*

<ArkitekReplay input="verify/arkitek/daxpy-chain.json" label="Replay DAXPY with chaining in Arkitek" />

Without chaining the same program needs 4 convoys and 296 cycles in the same model.

**Lanes.** A vector unit with four **lanes** splits every functional unit and the register file four ways: lane 0 holds elements 0, 4, 8, lane 1 holds 1, 5, 9, and each lane has its own pipeline. A chime then takes $64/4 = 16$ cycles, and DAXPY about 48 cycles plus start-up, with the same machine code. Element $i$ meets only element $i$ of other registers, so lanes need almost no wires between them; memory, however, must deliver four elements per cycle.

<Quiz id="q4" />

## Vector length, strip mining and masks {#strip-mining}

**Strip mining.** When $n$ exceeds the maximum vector length (MVL, VLMAX in RVV), the loop is cut into strips of at most MVL elements. VMIPS sets its VLR per strip; in Hennessy and Patterson's version the first strip takes the odd piece, $n \bmod \text{MVL}$, and the rest are full. For $n = 100$ and MVL 64 the strips are 36 and 64. RVV does this in `vsetvli`: on a simulated RISC-V machine with VLEN = 128, 10 elements of 32 bits make strips of 4, 4 and 2, and the same binary with VLEN = 256 makes 8 and 2.

> [!DEEPER] Going deeper: what vsetvli may return
>
> The RVV specification gives the hardware some freedom. If the requested count $n$ is at most VLMAX, then $\text{vl} = n$. If $n \ge 2\,\text{VLMAX}$, then $\text{vl} = \text{VLMAX}$. In between, vl may be anything from $\lceil n/2 \rceil$ to VLMAX, so a chip may split 100 elements with a VLMAX of 64 as 64 + 36 or as 50 + 50, which balances the two strips. Code must therefore use the value `vsetvli` returns, never compute the split itself.

**Masks.** A loop whose body is `if (X[i] != 0) X[i] = X[i] - Y[i]` can still be vectorized with a **mask**: a vector of bits, one per element, that enables or disables each element of an instruction. A vector compare sets the mask, and the subtract runs only on the elements whose bit is 1. VMIPS keeps the mask in its VM register; RVV uses v0. With x in v1, y in v2 and 0.0 in ft0, `vmfne.vf v0, v1, ft0` sets bit $i$ when $x_i \ne 0$, and `vfsub.vv v1, v1, v2, v0.t` subtracts only where the bit is 1.

For x = 1, 0, 3, 0, 5, 6 and y = 10 everywhere, the result is −9, 0, −7, 0, −5, −4. Disabled elements still cost their cycles, so a loop where few elements pass the test runs well below peak, yet masks beat branches, which a vector unit cannot take per element.

<Quiz id="q5" />

> [!ARKITEK] Practice in Arkitek
> - [A vector unit](arkitek:lesson/par19-vector) steps a strip-mined DAXPY through chaining, convoys and strips, with predictions along the way.
> - [A vector unit: lanes, chaining and strip-mining](arkitek:topic/vector-unit) lets you change the element count, vector length, lanes and chaining and watch the timeline.
> - [Convoys of daxpy](arkitek:exercise/par19-x-chimes) gives the latencies of a short strip-mined DAXPY and asks for the number of convoys and the cycle in which the last element is done.
> - [Strip-mining](arkitek:exercise/par19-x-strip) asks how many elements the odd-sized first strip of a long loop handles.

## Memory for vectors: banks, strides and gathers {#memory-banks}

A vector load delivering one element per cycle needs memory that accepts an access every cycle, although each access keeps its bank busy for several. Vector machines use many **memory banks**, the [interleaving](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#interleaving) of the memory chapter: consecutive words in consecutive banks.

**Stride.** In a row-major matrix of 100 doubles per row, a column's elements lie 800 bytes apart. This distance is the **stride**, and strided loads and stores (`LVWS` in VMIPS, `vlse64.v` in RVV) bring such a column into a register. With $B$ banks, a stride of $s$ words visits only $B/\gcd(s, B)$ banks, and a bank requested again within its busy time stalls the load: a **[bank conflict](/the-complete-memory-hierarchy-from-semiconductor-ram-to-virtual-memory#bank-conflicts)**.

**Problem.** A machine has 8 banks, a bank busy time of 6 cycles and a memory latency of 12 cycles. How long does a 64-element vector load take with a stride of 1, and with a stride of 32 elements?

> [!SOLUTION] Show solution
>
> 1. Stride 1: consecutive elements go to banks 0, 1, ..., 7, 0, ... A bank is reused only every 8 cycles, after its 6 busy cycles, so one element is issued per cycle. The last is issued in cycle 63 and arrives 12 cycles later:
>
>    $$
>    12 + 64 = 76 \text{ cycles},
>    $$
>
>    about 1.2 cycles per element.
> 2. Stride 32: $8 / \gcd(32, 8) = 1$, so every element lands in the same bank, which accepts one access every 6 cycles. After the first element, each of the other 63 waits for the bank:
>
>    $$
>    12 + 1 + 6 \times 63 = 391 \text{ cycles},
>    $$
>
>    about 6.1 cycles per element, five times slower.
> 3. Any odd stride would visit all 8 banks. Compilers and programmers pad array rows, for example from 32 to 33 elements, to make such strides odd.

<ArkitekReplay input="verify/arkitek/bank-stride.json" label="Replay the stride-32 load in Arkitek" />

**Gather and scatter.** Sparse matrices keep only nonzero elements plus index arrays, as in `A[K[i]] = A[K[i]] + C[M[i]]`. A **gather** loads the elements at base + index for each element of an index register into a dense vector register; a **scatter** stores them back the same way. RVV's `vluxei64.v` and `vsuxei64.v` take byte offsets: offsets 24, 0, 56 and 40 into an array holding 0, 11, ..., 77 gather 33, 0, 77 and 55. Gathers are slower than unit-stride loads, since any bank may be hit in any order, but they keep the arithmetic in vector mode.

## Multimedia SIMD extensions {#multimedia-simd}

Pixels, audio samples and colour channels are 8 or 16 bits wide, while processors worked on 32 or 64 bits. Cutting the carry chain of a 64-bit adder at byte boundaries lets it add eight bytes at once. This **subword parallelism** needs only a modest change to an existing datapath.

On x86 it grew in steps. MMX, announced in 1996 and shipped in January 1997, did integer operations on 64 bits in the floating-point registers. SSE (1999) added 128-bit XMM registers, SSE2 (2000) doubles and integers in them, AVX (2011, Sandy Bridge) 256-bit registers, AVX2 (2013, Haswell) 256-bit integers and gathers, and AVX-512 (2016) 512-bit registers, scatters and mask registers k0 to k7. ARM's NEON uses 128-bit registers. Compared with vector architectures these were cheap additions:

- **The length is in the opcode.** `paddd` always works on four 32-bit elements, so each new width needs new instructions and recompiled code. RVV uses a vector-length register and ARM's SVE uses per-element predicates instead; in both, one binary runs on any register width.
- **Addressing was simple.** Early extensions had no strides, gathers or masks; AVX2 and AVX-512 have since closed most of that gap.
- **The state is small**, a few kilobytes inside the core.

Optimizing compilers vectorize for these extensions routinely, as the `paddd` run showed; hand-written intrinsics remain common only in hot library code such as codecs.

> [!DEEPER] Going deeper: SIMD in MIPS, and why SIMD avoided virtual-memory trouble
>
> Hennessy and Patterson extend MIPS with 256-bit SIMD instructions that work on four doubles (`L.4D`, `MUL.4D`, `ADD.4D`, `S.4D`). DAXPY on 64 elements then needs 5 set-up instructions, which load a, copy it into three more registers and compute the end address, plus 16 iterations of 9 instructions: $5 + 9 \times 16 = 149$ instructions instead of 578. The VMIPS version needs 6, because its registers hold 64 elements and it has a vector-scalar multiply.
>
> A classic vector load touches many pages, and a page fault in the middle of it must be restartable, which needs extra hardware. A 128-bit SIMD access that is aligned touches one cache line and one page, so it faults like an ordinary load. With gathers this advantage shrinks again, which is why AVX2 and AVX-512 gathers record their progress in the mask register so that a faulting gather can resume.

> [!ARKITEK] Practice in Arkitek
> - [Classes of machines, and packed SIMD](arkitek:lesson/par19-simd) goes from Flynn's classes to packed adds on byte lanes, wrapping or saturating.
> - [Subword parallelism: packed lanes](arkitek:topic/simd-subword) cuts a register into lanes and steps through each lane's add.
> - [How many packed adds?](arkitek:exercise/par19-x-simd-count) asks how many packed adds a loop over short integers needs on a wide register.

## The roofline model {#roofline}

A vector unit computes only on data that memory delivers. The **roofline model** of Williams, Waterman and Patterson bounds a loop's floating-point performance by two limits.

The **arithmetic intensity** $I$ is the number of floating-point operations per byte of memory traffic. DAXPY does 2 operations per element and moves 24 bytes, reading x[i] and y[i] and writing y[i], so $I = 2/24 = 1/12 \approx 0.083$ FLOP per byte. A dense matrix multiply reuses each element many times, so its intensity grows with the matrix size.

For a machine with peak rate $P$ (FLOP/s) and memory bandwidth $B$ (bytes per second),

$$
\text{attainable} = \min(P,\; B \times I).
$$

On log-log axes $B \times I$ is a slanted line and $P$ a flat one, forming a roof. Low-intensity kernels sit under the slant and are **memory-bound**; high-intensity kernels reach the flat part and are **compute-bound**. The parts meet at the **ridge point**, $I = P/B$.

In Figure 4 both machines peak at 64 GFLOP/s. Machine A has 16 GB/s, so its ridge point is at $64/16 = 4$ FLOP per byte and DAXPY reaches only $16 \times 1/12 = 1.33$ GFLOP/s, 2% of peak. Machine B has 64 GB/s, a ridge point at 1, and DAXPY reaches 5.33 GFLOP/s. A matrix multiply at intensity 8 runs at 64 on both.

![A log-log plot of attainable GFLOP/s against arithmetic intensity in FLOP per byte, from 1/16 to 32. Both machines peak at 64 GFLOP/s. Machine A, dashed blue, has 16 GB/s and its ridge point is at 4. Machine B, solid orange, has 64 GB/s and its ridge point is at 1, further left. DAXPY at 1/12 reaches 1.33 GFLOP/s on A and 5.33 on B. A matrix multiply at 8 reaches 64 GFLOP/s on both.](figures/roofline.svg)

*Figure 4. More bandwidth moves the ridge point to the left, so more kernels can reach the peak.*

More bandwidth moves the ridge point left, so a machine reaches its peak even on kernels with little reuse. Hennessy and Patterson compare the NEC SX-9 vector computer, 102.4 GFLOP/s and 162 GB/s with its ridge point near 0.63, against a Core i7 920, 42.66 GFLOP/s and 16.4 GB/s with its ridge point near 2.6. Below the ridge point, more arithmetic units do not help; the cure is less memory traffic, for example by [blocking](/advanced-cache-optimizations#loop-interchange-blocking).

<Quiz id="q6" />

## GPUs: a coprocessor on the other side of a bus {#gpu-offload}

GPUs were built for 3D graphics, where millions of pixels and vertices need the same, mostly independent, floating-point work. A GPU chip with thousands of simple floating-point units and its own high-bandwidth memory sits on a card, connected to the host over [PCI Express](/interconnection-standards#pcie). A host program uses it in four steps.

1. Copy the input data from main memory to the GPU's memory.
2. Start the GPU program, called a **kernel**.
3. Many GPU cores run the same kernel on different data elements.
4. Copy the results back to main memory.

An honest comparison counts the copies. Suppose copying in takes 8 ms and copying back 4 ms. A large job of 40 ms on the host and 2 ms on the GPU costs $8 + 2 + 4 = 14$ ms on the GPU path, 2.86 times faster. A small job of 6 ms on the host and 0.5 ms on the GPU costs $8 + 0.5 + 4 = 12.5$ ms and loses. The GPU pays off when each copied byte brings much independent work, or when data stays on the GPU across many kernels.

## CUDA: grids, blocks, threads and warps {#cuda}

NVIDIA's GPUs are programmed in **CUDA**, C and C++ with a few extensions; OpenCL is a vendor-neutral standard with the same ideas. The programmer writes the work for one element as a function marked `__global__`, and launches it over a grid of threads:

```cuda title="daxpy.cu"
__global__ void daxpy(int n, double a, const double *x, double *y) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < n) y[i] = a * x[i] + y[i];
}

// on the host: 256 threads per block, enough blocks to cover n
int blocks = (n + 255) / 256;
daxpy<<<blocks, 256>>>(n, 2.0, dx, dy);
```

Each **CUDA thread** handles one element. Threads are grouped into **thread blocks**, here of 256, and the blocks form a **grid**. A thread finds its element from its block number and its position in the block: thread 3 of block 2 handles element $2 \times 256 + 3 = 515$. The `if` protects the last block when $n$ is not a multiple of 256. For $n = 2^{24}$ the grid has 65,536 blocks.

**From threads to SIMD.** A GPU consists of many **streaming multiprocessors** (SMs), each a multithreaded SIMD processor, and the block scheduler gives each SM whole blocks. An SM groups a block's threads into **warps** of 32 consecutive threads, 8 warps for a block of 256. One instruction is fetched and issued for the whole warp and executed by 32 SIMD lanes in lockstep, which NVIDIA calls **SIMT**, single instruction multiple threads: a warp behaves like a vector instruction of length 32.

**Hiding latency with warps.** An SM keeps the registers of dozens of warps on chip. When a warp waits hundreds of cycles for memory, the scheduler issues from another ready warp at no switching cost, a form of the hardware multithreading treated in [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence#hardware-multithreading). A vector processor hides latency by pipelining one long vector; a GPU keeps many warps in flight, so it needs thousands of threads.

| Hennessy and Patterson | CUDA name | Closest vector-machine idea |
|:--|:--|:--|
| Vectorizable loop | Grid | the whole loop |
| Body of the vectorized loop | Thread block | a group of strips on one processor |
| Sequence of SIMD lane operations | CUDA thread | one element, one lane |
| Thread of SIMD instructions | Warp | a vector instruction stream |
| Multithreaded SIMD processor | Streaming multiprocessor | a vector processor |

> [!REALRUN] On a real machine
> DAXPY on $n = 2^{24}$ doubles (128 MiB per array) on an NVIDIA RTX 3080 with 70 SMs and a warp size of 32, compared with a plain host loop on one core of the i9-13900K. First of three runs, which agreed within 7%:
>
> | Step | Time |
> |:--|--:|
> | copy x and y to the GPU | 22.95 ms |
> | one kernel | 0.489 ms |
> | copy y back | 10.38 ms |
> | host loop, once | 10.69 ms |
> | 100 kernels on data already on the GPU | 52.77 ms |
> | 100 host loops | 960.9 ms |
>
> The kernel alone is 22 times faster than the host loop and moves data at 824 GB/s, which is 68.7 GFLOP/s at DAXPY's intensity of 1/12: the GPU is on the slanted part of its roof. For one DAXPY, though, the copies dominate, and the GPU path takes $22.95 + 0.489 + 10.38 = 33.8$ ms, 3.2 times slower than staying on the host. When the data stays on the GPU for 100 DAXPYs, the GPU path takes $22.95 + 52.77 + 10.38 = 86.1$ ms against 960.9 ms, 11.2 times faster. The GPU and host results agreed exactly.

<details><summary>Full program</summary>

```cuda title="daxpy-full.cu"
// DAXPY on the GPU: copy x and y in, one kernel, copy y out; then the same work on the host.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

__global__ void daxpy(int n, double a, const double *x, double *y) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < n) y[i] = a * x[i] + y[i];
}

static void host_daxpy(int n, double a, const double *x, double *y) {
    for (int i = 0; i < n; i++) y[i] = a * x[i] + y[i];
}

static double ms_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

#define CHECK(call) do { cudaError_t err_ = (call); if (err_ != cudaSuccess) { \
    printf("CUDA error %s at line %d\n", cudaGetErrorString(err_), __LINE__); return 1; } } while (0)

int main() {
    const int n = 1 << 24, reps = 100, threads = 256;
    const int blocks = (n + threads - 1) / threads;
    const size_t bytes = (size_t)n * sizeof(double);
    double *x = (double *)malloc(bytes), *y = (double *)malloc(bytes), *h = (double *)malloc(bytes);
    for (int i = 0; i < n; i++) { x[i] = i % 1000; y[i] = 1.0; h[i] = 1.0; }

    cudaDeviceProp p;
    CHECK(cudaGetDeviceProperties(&p, 0));
    printf("%s: %d SMs, warp size %d\n", p.name, p.multiProcessorCount, p.warpSize);
    double *dx, *dy;
    CHECK(cudaMalloc(&dx, bytes));
    CHECK(cudaMalloc(&dy, bytes));
    CHECK(cudaMemset(dx, 0, bytes));
    CHECK(cudaMemset(dy, 0, bytes));
    daxpy<<<blocks, threads>>>(n, 2.0, dx, dy);          // warm-up: loads the kernel
    CHECK(cudaDeviceSynchronize());

    cudaEvent_t e[6];
    for (auto &ev : e) CHECK(cudaEventCreate(&ev));
    CHECK(cudaEventRecord(e[0]));
    CHECK(cudaMemcpy(dx, x, bytes, cudaMemcpyHostToDevice));
    CHECK(cudaMemcpy(dy, y, bytes, cudaMemcpyHostToDevice));
    CHECK(cudaEventRecord(e[1]));
    daxpy<<<blocks, threads>>>(n, 2.0, dx, dy);
    CHECK(cudaEventRecord(e[2]));
    CHECK(cudaMemcpy(y, dy, bytes, cudaMemcpyDeviceToHost));
    CHECK(cudaEventRecord(e[3]));
    for (int r = 0; r < reps; r++) daxpy<<<blocks, threads>>>(n, 2.0, dx, dy);
    CHECK(cudaEventRecord(e[4]));
    CHECK(cudaEventSynchronize(e[4]));
    CHECK(cudaGetLastError());

    float tin, tk, tout, tr;
    cudaEventElapsedTime(&tin, e[0], e[1]);
    cudaEventElapsedTime(&tk, e[1], e[2]);
    cudaEventElapsedTime(&tout, e[2], e[3]);
    cudaEventElapsedTime(&tr, e[3], e[4]);

    auto t0 = std::chrono::steady_clock::now();
    host_daxpy(n, 2.0, x, h);
    double th = ms_since(t0);
    double err = 0;
    for (int i = 0; i < n; i++) err = fmax(err, fabs(y[i] - h[i]));
    t0 = std::chrono::steady_clock::now();
    for (int r = 0; r < reps; r++) host_daxpy(n, 2.0, x, h);
    double thr = ms_since(t0);

    printf("n = %d doubles, %d blocks of %d threads\n", n, blocks, threads);
    printf("copy x, y in : %8.2f ms\n", tin);
    printf("kernel       : %8.3f ms  (%.0f GB/s, %.1f GFLOP/s)\n", tk, 24.0 * n / tk / 1e6, 2.0 * n / tk / 1e6);
    printf("copy y out   : %8.2f ms\n", tout);
    printf("host loop    : %8.2f ms\n", th);
    printf("%d kernels  : %8.2f ms\n", reps, tr);
    printf("%d host loops: %8.1f ms\n", reps, thr);
    printf("max difference GPU - host: %g, h[%d] = %g\n", err, n - 1, h[n - 1]);
    return 0;
}
```

</details>

### Branch divergence {#divergence}

When threads of one warp take different paths, the warp has **diverged**. With one instruction stream it runs both paths in turn, each with a mask disabling the lanes that went the other way: the vector mask again, managed by hardware, which older NVIDIA GPUs kept on a reconvergence stack. A path that no lane takes is skipped.

Figure 5 follows one warp of 8 lanes through an `if` on the lane number: even lanes add 100, odd lanes double. Seven instructions are issued and 44 of the 56 lane-slots work, 79%. A long `if`-`else` with equal halves split evenly drops to half efficiency.

![A grid with one row per issued instruction and one column per lane, 0 to 7. v = lane * 5 and the if run on all 8 lanes. v = v + 100 runs on the even lanes only, and so does the jump at the else, which takes those lanes past the else part. v = v * 2 runs on the odd lanes only. out[tid] = v and the exit run on all lanes. 44 of 56 lane-slots are busy, 79 percent.](figures/divergence.svg)

*Figure 5. Divergence in one warp: each side of the branch runs with half the lanes masked off.*

<ArkitekReplay input="verify/arkitek/divergence.json" label="Replay this warp in Arkitek" />

Divergence costs time only inside a warp; different warps have their own instruction streams, so a branch on the block number costs nothing extra. Since the Volta generation (2017) each thread has its own program counter, so threads of a warp can wait for each other without deadlock, but a diverged warp still runs its paths one at a time.

<Quiz id="q7" />

### The GPU memory hierarchy {#gpu-memory}

A GPU has several memories, and their names differ between textbooks and CUDA. This table is the one to remember for interviews.

| CUDA name | Where | Shared by | Hennessy and Patterson |
|:--|:--|:--|:--|
| registers | on chip, per SM | one thread | registers of a SIMD lane |
| local memory | off-chip DRAM, cached | one thread | private memory |
| shared memory | on chip, per SM | one thread block | local memory |
| global memory | off-chip DRAM, cached in L2 | all threads, and the host by copies | GPU memory |

Local memory in CUDA is the per-thread spill area for registers and stack frames, and it is slow; the fast on-chip store that the threads of a block share is shared memory. The SM's register file is very large, tens of thousands of registers, because every resident warp keeps its registers there.

**Coalescing.** When the 32 threads of a warp load 32 consecutive 4-byte words, the hardware merges the requests into one 128-byte transaction. If each thread instead reads every second word, the same 32 words are spread over 256 bytes, two transactions are needed, and half the bytes moved are wasted.

<ArkitekReplay input="verify/arkitek/coalesce-stride2.json" label="Replay the stride-2 warp load in Arkitek" />

This is the GPU's form of a unit-stride vector load. A vector machine names the stride in the instruction; a GPU sees only 32 separate addresses and discovers the pattern at run time in its address-coalescing unit. Arranging data so that neighbouring threads touch neighbouring addresses is the first rule of GPU performance.

Early GPUs had no data caches and relied on multithreading alone to hide DRAM latency. NVIDIA's Fermi generation (2010) added an L1 cache per SM, sharing its storage with shared memory, and an L2 cache shared by all SMs. These caches are small for the number of threads they serve. The L1 caches of different SMs are not kept coherent by hardware the way [CPU caches are](/thread-level-parallelism-a-focus-on-cache-coherence#coherence-problem); the shared L2 is where all SMs see the same data. The Pascal generation (2016) added page faulting on unified memory, so a kernel may touch managed (unified) memory, allocated once for both host and GPU, whose pages migrate on demand, though explicit copies as in DAXPY remain the faster way to move large arrays.

<Quiz id="q8" />

> [!ARKITEK] Practice in Arkitek
> - [Grids, blocks and threads](arkitek:lesson/gpu20-model) works out which array element each thread of a small two-dimensional grid owns and how its block splits into warps.
> - [One branch](arkitek:exercise/gpu20-x-mask-if) gives a small warp and an `if`, and asks for the active mask, the instructions issued and the busy lane-slots.
> - [Coalescing a warp's memory accesses](arkitek:topic/gpu-coalescing) lets you change the access pattern and segment size and count the transactions.

## Vector processors, SIMD extensions and GPUs compared {#comparison}

The three families exploit the same parallelism with different trade-offs.

| | Vector processor | Multimedia SIMD | GPU |
|:--|:--|:--|:--|
| Elements per instruction | set by `vl`, up to MVL | fixed by the opcode | 32 per warp |
| Hides memory latency by | pipelining one long vector | caches and out-of-order execution | many warps in flight |
| Conditionals | mask registers, set by the compiler | masks in AVX-512 and SVE | masks managed by hardware |
| Strides and gathers | strided and indexed loads | gathers in AVX2, scatters in AVX-512 | any address per thread, coalesced |
| Scalar work | a scalar unit on the same chip | the CPU core itself | the host, across PCI Express |

A GPU with $k$ SMs is MIMD at the top, $k$ independent instruction streams, and SIMD inside each SM, which is why Figure 1 lists it in two cells. The lines between the families are fading: RVV's vector-length register and SVE's predicates bring vector-length-agnostic code to general-purpose CPUs, AVX-512 brought masks and scatters, and GPUs gained caches, unified addressing and per-thread program counters.

Data-level parallelism needs no coordination between processors, because a single instruction stream controls everything. When the work is not a long array of identical operations, the parallelism must come from independent threads, each with its own instruction stream, sharing memory. Keeping their caches consistent is the subject of [thread-level parallelism](/thread-level-parallelism-a-focus-on-cache-coherence).

## Sources {#sources}

- The vector-length, vector-loop, Amdahl and GPU-offload examples follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, sections 12.2 (with its subsection on GPUs) and 12.7 and its figure 12.1.
- VMIPS, DAXPY, convoys and chimes, the bank-conflict example, the GPU terminology and the SX-9 and Core i7 roofline figures are from J. L. Hennessy and D. A. Patterson, Computer Architecture: A Quantitative Approach, 5th edition, chapter 4.
- The roofline model is from S. Williams, A. Waterman and D. Patterson, "Roofline: An Insightful Visual Performance Model for Multicore Architectures", Communications of the ACM 52(4), 2009.
- M. J. Flynn, "Very High-Speed Computing Systems", Proceedings of the IEEE 54(12), 1966.
- The RISC-V "V" Vector Extension, version 1.0, RISC-V International, 2021.
