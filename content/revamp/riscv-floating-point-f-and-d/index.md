---
title: "Floating Point: the F and D Extensions, fcsr and FP State"
slug: "riscv-floating-point-f-and-d"
date: "2026-12-22"
updated: "2026-12-22"
description: "How RISC-V adds IEEE 754 floating point: 32 f registers, NaN-boxing, fcsr with its rounding mode and sticky flags, conversions that saturate, fmin, fmax and fclass, fused multiply-add, and the mstatus.FS field that lets an operating system skip saving unused floating-point state."
tags: [risc-v, floating-point, ieee-754, fcsr, nan-boxing, fused-multiply-add, context-switch]
series: "riscv"
series_order: 9
teaches: [riscv-fp-register-file, nan-boxing, fcsr-frm-fflags, static-vs-dynamic-rounding, riscv-fp-conversions, fmin-fmax-and-fclass, fused-multiply-add, riscv-fp-no-traps, mstatus-fs-and-fp-state]
mentions: [ieee754-layout, rounding-modes, round-to-nearest-even, exception-flags, context-switch-steps, riscv-lp64-calling-convention]
prerequisites: [riscv-loads-stores-and-memory-ordering, floating-point-arithmetic]
merged_from: []
---

Every instruction so far has worked on integers. The F extension adds single-precision floating point (32-bit `float`) and the D extension adds double precision (64-bit `double`), both following the IEEE 754 standard. Together with M and A they make up most of the G in RV64GC. This chapter covers the registers they add, how a 32-bit value sits in a 64-bit register, the control register `fcsr` with its rounding mode and exception flags, the instructions with the edge cases interviewers ask about (NaN, signed zero, conversions out of range, fused multiply-add), the floating-point side of the calling convention, and the field in `mstatus` that tells an operating system whether a process's floating-point registers need saving.

**Prerequisites:** the IEEE 754 format, special values and flags from [floating-point arithmetic](/floating-point-arithmetic#format) (and [know your floats better](/know-your-floats-better#special-values) for NaN and signed zero), loads and stores from [the chapter on loads, stores and alignment](/riscv-loads-stores-and-memory-ordering#widths), and the integer [calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention).

## Thirty-two more registers {#register-file}

F adds 32 registers, `f0` to `f31`, separate from the integer registers `x0` to `x31`. Their width is called FLEN: 32 bits with F alone, 64 bits once D is present, which is always the case on RV64GC. Unlike `x0`, the register `f0` is an ordinary register and is not wired to zero. The 32 registers hold $32 \times 8 = 256$ bytes, plus the 32-bit `fcsr` described below, which is what an operating system must save for a process that uses floating point.

Most floating-point instructions read and write only `f` registers. The exceptions are the ones that cross over: comparisons and `fclass` write their result to an integer register, conversions go between the two files, and loads and stores take their address from an integer register. The specification explains the split: a 5-bit register field can name 32 integer registers and 32 floating-point registers, the two files can have their own read ports in a wide processor, and the hardware can track whether the floating-point file was used at all, which pays off at a context switch.

The calling convention gives the registers names, just as it does for `a0` or `s1`:

| Registers | ABI names | Use | Preserved across calls |
|---|---|---|---|
| `f0`-`f7` | `ft0`-`ft7` | temporaries | no |
| `f8`-`f9` | `fs0`-`fs1` | saved registers | yes |
| `f10`-`f11` | `fa0`-`fa1` | arguments, return values | no |
| `f12`-`f17` | `fa2`-`fa7` | arguments | no |
| `f18`-`f27` | `fs2`-`fs11` | saved registers | yes |
| `f28`-`f31` | `ft8`-`ft11` | temporaries | no |

Under the LP64D ABI, which Linux on RV64GC uses, floating-point arguments go in `fa0` to `fa7` and a floating-point result comes back in `fa0`. The integer and floating-point argument registers are counted separately: for `double scale(int n, double x)`, `n` arrives in `a0` and `x` in `fa0`. When the eight `fa` registers are used up, further floating-point arguments take the next free integer registers and then the stack, and the variable arguments of a function such as `printf` travel in integer registers, as the [calling-convention chapter](/riscv-branches-jumps-and-calling-convention#calling-convention) explains.

**Loads, stores and moves.** `flw` and `fsw` load and store a 32-bit value, `fld` and `fsd` a 64-bit one, with the same base-plus-12-bit-offset addressing as `lw` and `sw`. They copy bits unchanged, NaN payloads included. Four move instructions copy a bit pattern between an integer and a floating-point register without interpreting it: `fmv.x.w` and `fmv.w.x` for 32 bits, `fmv.x.d` and `fmv.d.x` for 64 bits. Converting a value is a different operation, done by `fcvt`. If `a0` holds 42, `fcvt.s.w ft0, a0` produces the float 42.0, while `fmv.w.x ft0, a0` produces the float whose bit pattern is 42, a subnormal number near $5.9 \times 10^{-44}$.

## NaN-boxing: a float in a 64-bit register {#nan-boxing}

With D present, every `f` register is 64 bits wide, but a single-precision instruction uses only 32 of them. Software that saves a register, such as a function saving `fs0` or a kernel saving all 32, uses `fsd` and `fld` without knowing whether the register holds a float or a double, so the specification has to say what the upper half contains. Its answer is **NaN-boxing**: a valid 32-bit value sits in the low 32 bits and the upper 32 bits are all ones.

![A 64-bit f register drawn as two halves. The upper half, bits 63 to 32, is all ones, shown as 0xffffffff. The lower half, bits 31 to 0, holds the float 1.0, shown as 0x3f800000. Below, the same 64 bits read by a double instruction: sign bit 63 is 1, exponent bits 62 to 52 are all ones, and the fraction is bits 51 to 0. Its top bit, bit 51, lies in the all-ones upper half, so it is 1, which makes the double a negative quiet NaN. A dashed line inside the fraction marks where the boxed float 0x3f800000 begins. A note says that a single-precision instruction that finds anything other than all ones in the upper half uses the canonical NaN 0x7fc00000 instead.](figures/nan-boxing.svg)

*Figure 1. The float 1.0 NaN-boxed in a 64-bit register.*

The rule has three parts.

- An instruction that writes a 32-bit result to an `f` register sets the upper 32 bits to ones. This includes arithmetic, `flw` and `fmv.w.x`.
- An instruction that moves 32 bits out (`fsw`, `fmv.x.w`) takes the low 32 bits and ignores the upper half.
- Every other single-precision instruction checks its inputs. If the upper 32 bits are all ones, it uses the low 32 bits. Otherwise it uses the **canonical NaN**, `0x7fc00000`, as the input value.

The name comes from what the upper bits look like to a double instruction: sign 1, exponent all ones and the top fraction bit 1, which is a negative quiet NaN. A program that mistakenly passes a float to a double instruction therefore gets a NaN, which propagates and shows up, instead of a plausible wrong number.

The program below checks each part on QEMU. After `flw` of 1.0f the whole register reads `ffffffff3f800000`. `fadd.s` of the boxed 1.0f with itself gives `40000000`, which is 2.0, and the same addition on a register whose upper half is zero gives `7fc00000`, the canonical NaN, because the input was not a valid box. Read by `fclass.d`, the boxed value is a quiet NaN.

<details><summary>Full program</summary>

```c title="nanbox.c"
#include <stdio.h>

int main(void) {
    float one = 1.0f, neg = -12.375f;
    unsigned long reg, sx, d;
    unsigned w;
    long cls;

    /* flw writes a NaN-boxed single: look at all 64 bits of the register */
    __asm__ volatile("flw ft0, 0(%1)\n\tfmv.x.d %0, ft0" : "=r"(reg) : "r"(&one) : "ft0");
    printf("flw 1.0f, all 64 bits:      %016lx\n", reg);

    /* fadd.s on 1.0f with and without the box */
    unsigned long boxed = 0xffffffff3f800000, unboxed = 0x3f800000;
    __asm__ volatile("fmv.d.x ft0, %1\n\tfadd.s ft1, ft0, ft0\n\tfmv.x.w %0, ft1"
                     : "=r"(w) : "r"(boxed) : "ft0", "ft1");
    printf("fadd.s 1.0f + 1.0f, boxed:   %08x\n", w);
    __asm__ volatile("fmv.d.x ft0, %1\n\tfadd.s ft1, ft0, ft0\n\tfmv.x.w %0, ft1"
                     : "=r"(w) : "r"(unboxed) : "ft0", "ft1");
    printf("fadd.s 1.0f + 1.0f, unboxed: %08x\n", w);

    /* the boxed single read by a double instruction */
    __asm__ volatile("fmv.d.x ft0, %2\n\tfclass.d %0, ft0\n\tfadd.d ft1, ft0, ft0\n\tfmv.x.d %1, ft1"
                     : "=r"(cls), "=r"(d) : "r"(boxed) : "ft0", "ft1");
    printf("fclass.d of the boxed value: 0x%03lx, fadd.d gives %016lx\n", cls, d);

    /* fmv.x.w copies bit 31 into the upper half of the integer register */
    __asm__ volatile("flw ft0, 0(%1)\n\tfmv.x.w %0, ft0" : "=r"(sx) : "r"(&neg) : "ft0");
    printf("fmv.x.w of -12.375f:        %016lx\n", sx);

    /* moving bits is not converting */
    float moved, converted;
    __asm__ volatile("fmv.w.x %0, %2\n\tfcvt.s.w %1, %2" : "=&f"(moved), "=f"(converted) : "r"(42L));
    printf("42 by fmv.w.x: %g, by fcvt.s.w: %g\n", moved, converted);
}
```

```text id="nanbox-out"
flw 1.0f, all 64 bits:      ffffffff3f800000
fadd.s 1.0f + 1.0f, boxed:   40000000
fadd.s 1.0f + 1.0f, unboxed: 7fc00000
fclass.d of the boxed value: 0x200, fadd.d gives 7ff8000000000000
fmv.x.w of -12.375f:        ffffffffc1460000
42 by fmv.w.x: 5.88545e-44, by fcvt.s.w: 42
```

</details>

One detail of `fmv.x.w` matters on RV64: the integer register is 64 bits wide, so the instruction fills the upper 32 bits with copies of the float's sign bit, the same sign extension that `lw` performs. For a negative float, the upper half of the integer register is therefore all ones; the exercise at the end of the chapter works through one.

<Quiz id="q1" />

## fcsr: the rounding mode and the sticky flags {#fcsr}

The floating-point control and status register `fcsr` is a 32-bit CSR with two fields. Bits 7 to 5 hold `frm`, the dynamic rounding mode, and bits 4 to 0 hold `fflags`, the five accrued exception flags of IEEE 754. Bits 31 to 8 are reserved and read as zero.

![The 32-bit fcsr register as a row of fields. Bits 31 to 8: reserved, 24 bits. Bits 7 to 5: frm, 3 bits. Bits 4 to 0: the five flags NV in bit 4, DZ in bit 3, OF in bit 2, UF in bit 1 and NX in bit 0. Below the row: fflags is also CSR 0x001, frm is CSR 0x002, and the whole register is CSR 0x003.](figures/fcsr.svg)

*Figure 2. The fields of fcsr and the three CSR numbers that reach them.*

Each field also has its own CSR number, so software can read or replace one field without touching the other: `fflags` is CSR `0x001`, `frm` is `0x002` and `fcsr` is `0x003`. The assembler provides pseudo-instructions for them, built on the CSR instructions of [a later chapter](/riscv-csrs-fence-i-and-the-extension-landscape#csr-instructions): `frflags` and `fsflags` read and write the flags, `frrm` and `fsrm` the rounding mode, and `frcsr` and `fscsr` the whole register. The write forms swap, returning the old value in a register.

The five flags, from bit 4 down, are NV (invalid operation, such as $0/0$, $\infty - \infty$, the square root of a negative number, or an arithmetic operation, comparison or conversion that reads a signaling NaN), DZ (a finite nonzero number divided by zero), OF (overflow), UF (underflow) and NX (inexact, the result was rounded). Their meaning is the standard's, recapped in [the flags section of floating-point arithmetic](/floating-point-arithmetic#flags). RISC-V detects tininess for UF after rounding, one of the two choices the standard allows.

**The flags are sticky, and they never trap.** An instruction can set flags but never clears them, so after a long computation `fflags` holds the union of everything that happened since software last wrote zero to it. Nothing else happens: the base ISA has no way to make a flag raise an exception, and the instruction always writes the standard's default result ($\infty$ for $1/0$, NaN for $0/0$). IEEE 754 allows this, and integer division by zero does not trap either, as [the M chapter](/riscv-multiply-and-divide#no-traps) showed. A program that cares clears the flags, computes, and reads them, which is what C's `feclearexcept` and `fetestexcept` do on RISC-V.

```c title="flags.c"
#define _GNU_SOURCE
#include <fenv.h>
#include <stdio.h>

/* q = a / b with fdiv.d, then read fflags. With clear = 0 the old flags stay. */
static unsigned divide(double a, double b, double *q, int clear) {
    unsigned f;
    if (clear)
        __asm__ volatile("fsflags zero");
    __asm__ volatile("fdiv.d %0, %2, %3\n\tfrflags %1"
                     : "=&f"(*q), "=r"(f) : "f"(a), "f"(b));
    return f;
}

int main(void) {
    double a[] = {1, 0, 1, 1e300, 1e-300, 6}, b[] = {0, 0, 3, 1e-300, 1e300, 3}, q;
    for (int i = 0; i < 6; i++) {
        unsigned f = divide(a[i], b[i], &q, 1);
        printf("%-6g / %-6g = %-8g fflags %2u\n", a[i], b[i], q, f);
    }
    for (int i = 0; i < 6; i++)               /* the same six, never cleared */
        divide(a[i], b[i], &q, 0);
    printf("all six without clearing: fflags %u\n", divide(6, 3, &q, 0));
    printf("feenableexcept(FE_DIVBYZERO) = %d\n", feenableexcept(FE_DIVBYZERO));
}
```

```text id="flags-out"
1      / 0      = inf      fflags  8
0      / 0      = nan      fflags 16
1      / 3      = 0.333333 fflags  1
1e+300 / 1e-300 = inf      fflags  5
1e-300 / 1e+300 = 0        fflags  3
6      / 3      = 2        fflags  0
all six without clearing: fflags 31
feenableexcept(FE_DIVBYZERO) = -1
```

Read each value as five bits NV DZ OF UF NX. Dividing 1 by 0 sets only DZ, bit 3, which is 8. Dividing 0 by 0 is invalid and sets NV, which is 16. One third cannot be represented exactly, so NX is set, which is 1. $10^{300} / 10^{-300}$ overflows to infinity and sets OF and NX, $4 + 1 = 5$, and $10^{-300}/10^{300}$ underflows to zero and sets UF and NX, $2 + 1 = 3$. Six divided by three is exact and sets nothing. Run all six without clearing and the flags accumulate to $16 + 8 + 4 + 2 + 1 = 31$, even though the last division was exact. The program kept running through every one of these cases. glibc's `feenableexcept`, which on other processors turns a flag into a trap, returns $-1$ on RISC-V because there is nothing to enable, and the linker even warns that the function is not implemented.

<Quiz id="q2" />

<Quiz id="q3" />

## Static and dynamic rounding {#rounding}

Every instruction that can round has a 3-bit `rm` field in its encoding. Values 0 to 4 name a rounding mode directly, a **static** rounding mode. The value 7, written `dyn`, tells the instruction to use the **dynamic** mode in `frm` instead.

| Value | Name | Rounds |
|---|---|---|
| 000 | RNE | to nearest, ties to even (the default) |
| 001 | RTZ | toward zero |
| 010 | RDN | down, toward $-\infty$ |
| 011 | RUP | up, toward $+\infty$ |
| 100 | RMM | to nearest, ties away from zero |
| 101, 110 | | reserved |
| 111 | DYN | in an instruction: use `frm`; in `frm`: reserved |

In assembly the mode is an optional last operand, as in `fadd.d ft0, ft1, ft2, rtz`; without it the assembler writes `dyn`. Compilers almost always emit `dyn` and leave `frm` at 0 (RNE), the value a program starts with. If `frm` holds a reserved value (5, 6 or 7), a `dyn` instruction has reserved behaviour. The first ratified F extension required an illegal-instruction exception there, and an implementation may still raise one.

The five modes differ only for values that are not representable. Converting a few numbers to an integer with `fcvt.w.d` and each static mode shows how:

| $x$ | RNE | RTZ | RDN | RUP | RMM |
|---|---|---|---|---|---|
| 2.5 | 2 | 2 | 2 | 3 | 3 |
| 3.5 | 4 | 3 | 3 | 4 | 4 |
| −2.5 | −2 | −2 | −3 | −2 | −3 |
| 2.7 | 3 | 2 | 2 | 3 | 3 |

RNE sends the tie 2.5 to the even neighbour 2 and the tie 3.5 to 4, while RMM sends both ties away from zero. RTZ simply drops the fraction, RDN always goes down and RUP always goes up, so for $-2.5$ "down" means $-3$.

The two mechanisms serve different code. A static mode costs nothing at run time, so code that needs a particular mode for one instruction uses it without touching `frm`. Interval arithmetic, which computes a lower bound with RDN and an upper bound with RUP for every operation, is the classic user. Writing `frm` can be slow, since a processor may have to drain instructions already in flight that read the old mode. The dynamic mode exists because C requires it: `fesetround` from `<fenv.h>` changes the mode for all later arithmetic, which on RISC-V means writing `frm`.

C's integer casts are a special case. `(int)x` must truncate whatever the current mode is, so compilers emit `fcvt.w.d` with a static `rtz`, and `fesetround` cannot change the result of a cast. Functions such as `lrint` and `rint` round in the current mode and use `dyn`. With `frm` set to RUP, `(int)2.5` is still 2 while `lrint(2.5)` is 3, and even a plain addition changes: $2.5 + 2^{-60}$ rounds up to the next double above 2.5, while under RNE the sum is 2.5.

<details><summary>Full program</summary>

```c title="round.c"
#include <fenv.h>
#include <math.h>
#include <stdio.h>

/* fcvt.w.d with a static rounding mode written in the instruction */
#define R(mode, x)                                                    \
    ({ long r_; double v_ = (x);                                      \
       __asm__ volatile("fcvt.w.d %0, %1, " mode : "=r"(r_) : "f"(v_)); \
       r_; })

int main(void) {
    double in[] = {2.5, 3.5, -2.5, 2.7};
    printf("    x  rne rtz rdn rup rmm\n");
    for (int i = 0; i < 4; i++)
        printf("%5.1f  %3ld %3ld %3ld %3ld %3ld\n", in[i], R("rne", in[i]),
               R("rtz", in[i]), R("rdn", in[i]), R("rup", in[i]), R("rmm", in[i]));

    fesetround(FE_UPWARD);                    /* writes frm */
    unsigned frm;
    __asm__ volatile("frrm %0" : "=r"(frm));
    double x = 2.5;
    printf("frm = %u: (int)x = %d, lrint(x) = %ld, x + 0x1p-60 > x: %d\n",
           frm, (int)x, lrint(x), x + 0x1p-60 > x);
    fesetround(FE_TONEAREST);
    printf("frm = 0 again:  x + 0x1p-60 > x: %d\n", x + 0x1p-60 > x);
}
```

```text id="round-out"
    x  rne rtz rdn rup rmm
  2.5    2   2   2   3   3
  3.5    4   3   3   4   4
 -2.5   -2  -2  -3  -2  -3
  2.7    3   2   2   3   3
frm = 3: (int)x = 2, lrint(x) = 3, x + 0x1p-60 > x: 1
frm = 0 again:  x + 0x1p-60 > x: 0
```

</details>

<Quiz id="q4" />

## Arithmetic, sign injection and comparisons {#arithmetic}

The arithmetic instructions are `fadd`, `fsub`, `fmul`, `fdiv` and `fsqrt`, each with a `.s` and a `.d` form, for example `fdiv.d fa0, fa1, fa2`. They round according to `rm` and set flags as IEEE 754 prescribes. D also adds `fcvt.s.d`, which rounds a double to a float, and `fcvt.d.s`, which widens a float exactly.

**One NaN for every result.** Whenever an operation produces a NaN, RISC-V produces the canonical NaN: sign 0, exponent all ones, and only the top fraction bit set, `0x7fc00000` for single and `7ff8000000000000` in hexadecimal for double. NaN payloads are not propagated. On QEMU, `fadd.d` of a negative NaN carrying the payload `0x123` and 1.0 returns `7ff8000000000000`. Loads, stores, moves and sign injection still copy NaN bits unchanged, because they do not compute.

**Sign injection.** `fsgnj`, `fsgnjn` and `fsgnjx` take every bit except the sign from `rs1`. The sign comes from `rs2` (`fsgnj`), from the opposite of `rs2`'s sign (`fsgnjn`), or from the exclusive OR of the two signs (`fsgnjx`). With both sources equal they give three pseudo-instructions: `fmv.d rd, rs` is `fsgnj.d rd, rs, rs`, `fneg.d` is `fsgnjn.d` and `fabs.d` is `fsgnjx.d`, since a sign XOR itself is 0. With different sources, `fsgnj` is C's `copysign`. Sign injection sets no flags and leaves NaNs alone, so `fneg` of a NaN flips only its sign bit.

**Comparisons write an integer register.** `feq`, `flt` and `fle` write 1 or 0 to an integer register, ready for `beqz` or `bnez`; RISC-V has no floating-point condition codes. There is no greater-than, greater-or-equal or not-equal instruction. The assembler's `fgt.d rd, a, b` is `flt.d rd, b, a` with the operands swapped, and not-equal is `feq` followed by `xori rd, rd, 1`.

If either operand is NaN, all three comparisons return 0. That gives the classic test for NaN: `feq.d t0, fa0, fa0` writes 0 only when `fa0` is a NaN, because NaN is the one value not equal to itself. The comparisons differ in the flags they set. `feq` is a **quiet** comparison and sets NV only for a signaling NaN. `flt` and `fle` are **signaling** comparisons and set NV for any NaN, because an ordering question about a NaN usually means something went wrong. Swapping operands therefore also makes `fgt` signaling, while the `xori` trick keeps not-equal quiet, as IEEE 754 wants.

## fmin, fmax and fclass {#fmin-fmax}

`fmin` and `fmax` write the smaller or larger operand, with two rules for the cases where "smaller" is unclear.

- If exactly one operand is a NaN, the result is the other operand. If both are NaNs, the result is the canonical NaN. A signaling NaN input sets NV even when the result is a number.
- For these instructions only, $-0.0$ counts as smaller than $+0.0$, so `fmin.d` of $-0.0$ and $+0.0$ is $-0.0$. The comparison instructions treat the two zeros as equal.

These are the minimumNumber and maximumNumber operations of IEEE 754-2019. Before version 2.2 of the F extension, the instructions followed the older minNum and maxNum of IEEE 754-2008, which return a NaN when an input is a signaling NaN. C's `fmin` and `fmax` also ignore a single NaN, so a compiler can implement them with one instruction.

`fclass.s` and `fclass.d` write a 10-bit mask to an integer register with exactly one bit set, saying which kind of value the operand is. They set no flags, even for a signaling NaN.

| Bit | Class | Bit | Class |
|---|---|---|---|
| 0 | $-\infty$ | 5 | positive subnormal |
| 1 | negative normal | 6 | positive normal |
| 2 | negative subnormal | 7 | $+\infty$ |
| 3 | $-0$ | 8 | signaling NaN |
| 4 | $+0$ | 9 | quiet NaN |

A single `fclass` followed by `andi` answers questions such as "is this a NaN of either kind" (mask `0x300`) or "is this infinite" (mask `0x081`), which `isnan` and `isinf` in a math library need. The program below runs all of these cases.

<details><summary>Full program</summary>

```c title="nan.c"
#include <math.h>
#include <stdio.h>
#include <string.h>

static unsigned long bits(double d) { unsigned long u; memcpy(&u, &d, 8); return u; }
static double from(unsigned long u) { double d; memcpy(&d, &u, 8); return d; }

/* a two-operand instruction with an f result: print its bits and fflags */
#define OP(op, a, b)                                                          \
    do {                                                                      \
        double a_ = (a), b_ = (b), r_;                                        \
        unsigned f_;                                                          \
        __asm__ volatile("fsflags zero\n\t" op " %0, %2, %3\n\tfrflags %1"    \
                         : "=&f"(r_), "=r"(f_) : "f"(a_), "f"(b_));           \
        printf("%-6s %4g, %g -> %016lx  fflags %2u\n", op, a_, b_, bits(r_), f_); \
    } while (0)

/* a comparison: the result goes to an integer register */
#define CMP(op, a, b)                                                         \
    do {                                                                      \
        double a_ = (a), b_ = (b);                                            \
        long r_;                                                              \
        unsigned f_;                                                          \
        __asm__ volatile("fsflags zero\n\t" op " %0, %2, %3\n\tfrflags %1"    \
                         : "=r"(r_), "=r"(f_) : "f"(a_), "f"(b_));            \
        printf("%-6s %4g, %g -> %ld  fflags %2u\n", op, a_, b_, r_, f_);      \
    } while (0)

int main(void) {
    double qnan = NAN, snan = from(0x7ff4UL << 48), mnan = from(0xfff8UL << 48 | 0x123);
    OP("fmin.d", qnan, 1.0);
    OP("fmin.d", snan, 1.0);
    OP("fmax.d", qnan, qnan);
    OP("fmin.d", -0.0, 0.0);
    OP("fadd.d", mnan, 1.0);
    CMP("feq.d", qnan, qnan);
    CMP("feq.d", snan, 1.0);
    CMP("flt.d", qnan, 1.0);
    CMP("fle.d", 1.0, 1.0);

    const char *name[] = {"-inf", "-1", "-tiny", "-0", "+0", "+tiny", "+1", "+inf", "sNaN", "qNaN"};
    double v[] = {-INFINITY, -1, -0x1p-1070, -0.0, 0.0, 0x1p-1070, 1, INFINITY, snan, qnan};
    for (int i = 0; i < 10; i++) {
        long c;
        __asm__ volatile("fclass.d %0, %1" : "=r"(c) : "f"(v[i]));
        printf("fclass.d %-5s -> 0x%03lx\n", name[i], c);
    }
}
```

```text id="nan-out"
fmin.d  nan, 1 -> 3ff0000000000000  fflags  0
fmin.d  nan, 1 -> 3ff0000000000000  fflags 16
fmax.d  nan, nan -> 7ff8000000000000  fflags  0
fmin.d   -0, 0 -> 8000000000000000  fflags  0
fadd.d -nan, 1 -> 7ff8000000000000  fflags  0
feq.d   nan, nan -> 0  fflags  0
feq.d   nan, 1 -> 0  fflags 16
flt.d   nan, 1 -> 0  fflags 16
fle.d     1, 1 -> 1  fflags  0
fclass.d -inf  -> 0x001
fclass.d -1    -> 0x002
fclass.d -tiny -> 0x004
fclass.d -0    -> 0x008
fclass.d +0    -> 0x010
fclass.d +tiny -> 0x020
fclass.d +1    -> 0x040
fclass.d +inf  -> 0x080
fclass.d sNaN  -> 0x100
fclass.d qNaN  -> 0x200
```

</details>

In its output, the first two lines are `fmin.d` of a quiet and of a signaling NaN with 1.0: both return 1.0 (`3ff0000000000000`), and only the signaling one sets NV. `feq.d` of a quiet NaN with itself returns 0 and sets no flag, while `flt.d` of the same NaN and 1.0 returns 0 and sets NV.

<Quiz id="q5" />

## Conversions and their edge cases {#conversions}

`fcvt.w.d` converts a double to a signed 32-bit integer, `fcvt.wu.d` to an unsigned one, and `fcvt.l.d` and `fcvt.lu.d` to 64-bit integers; the `.s` forms start from a float. The reverse direction is `fcvt.d.w`, `fcvt.d.l` and so on. All of them round according to `rm`. A 32-bit result is sign-extended to 64 bits in the destination register, even for the unsigned `wu` forms, just as `divuw` does in [the M chapter](/riscv-multiply-and-divide#w-forms).

Not every conversion is exact. Every 32-bit integer fits exactly in a double, but a float has only 24 significant bits, so `fcvt.s.w` of $2^{24} + 1 = 16\,777\,217$ rounds to $16\,777\,216$ and sets NX. In the other direction, a double such as 3.7 has a fraction to remove, and a double such as $10^{20}$ or a NaN has no integer value at all.

**Out of range saturates.** If the rounded value does not fit the destination, the result is clipped to the nearest representable integer and NV is set. Infinities clip the same way, and a NaN gives the largest positive value.

![A table with four columns, one per conversion: fcvt.w, fcvt.wu, fcvt.l and fcvt.lu. Rows: too low or minus infinity gives −2³¹, 0, −2⁶³ and 0. Too high or plus infinity gives 2³¹ − 1, 2³² − 1, 2⁶³ − 1 and 2⁶⁴ − 1. NaN gives the same values as too high. Every row sets the NV flag. A note: an in-range value that is not an integer sets NX instead.](figures/fcvt-saturation.svg)

*Figure 3. What a float-to-integer conversion returns when the value does not fit.*

```c title="convert.c"
#include <math.h>
#include <stdio.h>

/* Convert x with instruction op, rounding toward zero; print the result and fflags. */
#define CVT(op, x)                                                          \
    do {                                                                    \
        double v_ = (x);                                                    \
        long r_;                                                            \
        unsigned f_;                                                        \
        __asm__ volatile("fsflags zero\n\t" op " %0, %2, rtz\n\tfrflags %1" \
                         : "=r"(r_), "=r"(f_) : "f"(v_));                   \
        printf("%-9s %6g -> %20ld  fflags %2u\n", op, v_, r_, f_);          \
    } while (0)

int main(void) {
    CVT("fcvt.w.d", 3.7);
    CVT("fcvt.w.d", -3.7);
    CVT("fcvt.w.d", 1e20);
    CVT("fcvt.w.d", -1e20);
    CVT("fcvt.w.d", NAN);
    CVT("fcvt.l.d", NAN);
    CVT("fcvt.l.d", -INFINITY);
    CVT("fcvt.wu.d", -1.0);
    CVT("fcvt.wu.d", -0.5);
}
```

```text id="convert-out"
fcvt.w.d     3.7 ->                    3  fflags  1
fcvt.w.d    -3.7 ->                   -3  fflags  1
fcvt.w.d   1e+20 ->           2147483647  fflags 16
fcvt.w.d  -1e+20 ->          -2147483648  fflags 16
fcvt.w.d     nan ->           2147483647  fflags 16
fcvt.l.d     nan ->  9223372036854775807  fflags 16
fcvt.l.d    -inf -> -9223372036854775808  fflags 16
fcvt.wu.d     -1 ->                    0  fflags 16
fcvt.wu.d   -0.5 ->                    0  fflags  1
```

With RTZ, 3.7 becomes 3 and $-3.7$ becomes $-3$, each with NX (1). $10^{20}$ is far beyond $2^{31} - 1 = 2\,147\,483\,647$, so `fcvt.w.d` returns that maximum and sets NV (16); $-10^{20}$ gives $-2^{31}$. The NaN goes to the largest positive value in both widths, $2^{31} - 1$ and $2^{63} - 1 = 9\,223\,372\,036\,854\,775\,807$, which surprises people who expect 0 or the most negative value. The last two lines are a favourite interview question. $-1.0$ is out of range for an unsigned result, so it saturates to 0 with NV. $-0.5$ rounds toward zero to $-0$, which is the valid unsigned value 0, so the result is the same 0 but the flag is only NX.

In C, converting a floating-point value that does not fit the integer type is undefined behaviour, so the program above uses the instructions directly. Processors also disagree: for NaN or an out-of-range value, x86's `cvttsd2si` returns the "integer indefinite" `0x80000000`, the most negative 32-bit value. Portable code checks the range before it casts.

<Quiz id="q6" />

## Fused multiply-add {#fma}

A fused multiply-add computes $a \times b + c$ with a single rounding at the end: the product is kept exact inside the unit and only the sum is rounded. RISC-V has four forms, in a format of their own (R4) with three source registers:

| Instruction | Computes |
|---|---|
| `fmadd.d rd, a, b, c` | $(a \times b) + c$ |
| `fmsub.d rd, a, b, c` | $(a \times b) - c$ |
| `fnmsub.d rd, a, b, c` | $-(a \times b) + c$ |
| `fnmadd.d rd, a, b, c` | $-(a \times b) - c$ |

The names of the last two trip people up: `fnmadd` subtracts `c` and `fnmsub` adds it. The way to remember them is that `fnmadd` is the negation of `fmadd`, and `fnmsub` the negation of `fmsub`. The names come from MIPS-IV, which negated the whole sum.

One rounding instead of two can change the answer. Take $x = 1 + 2^{-27}$ and $c = 1 + 2^{-26}$. The exact square is

$$
\begin{aligned}
x^2 &= 1 + 2 \cdot 2^{-27} + 2^{-54}\\
    &= 1 + 2^{-26} + 2^{-54}.
\end{aligned}
$$

A double has 52 fraction bits, so the doubles near 1 are $2^{-52}$ apart. The last term, $2^{-54}$, is a quarter of that gap, and rounding the product drops it. `fmul.d` followed by `fsub.d` therefore computes $c - c = 0$. `fmsub.d x, x, c` subtracts $c$ from the exact square and gets $2^{-54}$, which is exactly representable.

```c title="fma.c"
#include <math.h>
#include <stdio.h>

int main(void) {
    double x = 1 + 0x1p-27;            /* x * x = 1 + 2^-26 + 2^-54 exactly */
    double c = 1 + 0x1p-26;
    volatile double p = x * x;         /* fmul.d rounds: 2^-54 is lost */
    double separate = p - c;           /* fsub.d */
    double fused;
    __asm__ volatile("fmsub.d %0, %1, %1, %2" : "=f"(fused) : "f"(x), "f"(c));
    printf("x * x, rounded     = %a\n", p);
    printf("fmul.d then fsub.d = %a\n", separate);
    printf("fmsub.d            = %a\n", fused);
    printf("fma(x, x, -c)      = %a\n", fma(x, x, -c));
}
```

```text id="fma-out"
x * x, rounded     = 0x1.0000004p+0
fmul.d then fsub.d = 0x0p+0
fmsub.d            = 0x1p-54
fma(x, x, -c)      = 0x1p-54
```

The `%a` format prints the bits in hexadecimal: `0x1.0000004p+0` is $1 + 2^{-26}$. This example is the basis of a useful trick: when $p$ is the rounded product $a \times b$, `fmsub.d e, a, b, p` gives the exact rounding error $e$, so $a \times b = p + e$ exactly. Library code uses it for accurate dot products and for the Newton steps that refine division and square root. In a dot product, `fmadd.d fa0, ft0, ft1, fa0` adds each product to the running sum with one rounding per step instead of two, in one instruction.

Whether a compiler turns `a * b + c` into `fmadd.d` is a language question, because the result can differ. C's `fma()` always fuses. For an ordinary expression, gcc fuses by default in its GNU dialect and does not fuse when asked for strict ISO C (`-std=c17`) or `-ffp-contract=off`.

> [!REALRUN] On a real machine
>
> The riscv64 Linux cross gcc, at `-O2`, compiles `(int)x`, `a * b + c` and `fmin(a, b)` for doubles like this in its default GNU mode and in ISO C17 mode:
>
> ```text id="asm-out"
> -O2 -std=gnu17:
> to_int:
>     fcvt.w.d a0,fa0,rtz
>     ret
> mac:
>     fmadd.d fa0,fa0,fa1,fa2
>     ret
> lo:
>     fmin.d fa0,fa0,fa1
>     ret
> -O2 -std=c17:
> to_int:
>     fcvt.w.d a0,fa0,rtz
>     ret
> mac:
>     fmul.d fa0,fa0,fa1
>     fadd.d fa0,fa0,fa2
>     ret
> lo:
>     fmin.d fa0,fa0,fa1
>     ret
> ```
>
> The cast uses a static `rtz`, as C requires, `fmin` becomes one `fmin.d` in both modes, and only the contraction of `a * b + c` depends on the mode. The arguments arrive in `fa0` to `fa2` and the result leaves in `fa0`.

<Quiz id="q7" />

## Hard-float and soft-float ABIs {#abi}

Two compiler flags describe floating point, as [the setup chapter](/riscv-toolchain-and-qemu-setup#march-mabi) introduced. `-march` says which instructions the processor has, and `-mabi` says how functions pass floating-point values. LP64D passes `float` and `double` in `fa` registers, LP64F passes only `float` there, and LP64 passes all of them in integer registers, as if there were no floating-point registers. A processor without F and D uses something like `-march=rv64imac -mabi=lp64`, and the compiler then calls library routines (soft float) for every operation. A program built with `-march=rv64gc -mabi=lp64` uses the floating-point instructions inside functions but passes values the soft-float way, so it can be linked with soft-float libraries.

If the two conventions were mixed in one program, the caller would put a double in `fa0` while the callee reads `a0`, and the value would be wrong without any error. The GNU tools prevent it. Each object file records its floating-point ABI in the flags of its ELF header, and the linker refuses to combine objects that disagree.

> [!REALRUN] On a real machine
>
> `twice.c` (one function, `double twice(double)`) is compiled with `-mabi=lp64` and `main.c`, which calls it, with `-mabi=lp64d`, both by the bare-metal cross gcc; then the two are linked:
>
> ```text id="abi-out"
> File: twice.o
>   Flags:                             0x1, RVC, soft-float ABI
> File: main.o
>   Flags:                             0x5, RVC, double-float ABI
> ld: twice.o: can't link soft-float modules with double-float modules
> ld: failed to merge target specific data of file twice.o
> collect2: error: ld returned 1 exit status
> link exit status: 1
> ```

A binary built for RV64GC that lands on a processor without floating-point hardware takes an illegal-instruction exception at its first floating-point instruction. The operating system can emulate the instruction in its trap handler, which works but is far slower than hardware, or refuse to run the program. The privileged specification allows a processor that has supervisor mode but no F to keep a writable `mstatus.FS` field, the subject of the next section, precisely so that machine-mode software can emulate F invisibly.

## Floating-point state and mstatus.FS {#fs}

An operating system switches between processes many times a second. If it saved and restored all 32 `f` registers and `fcsr` every time, it would move 260 bytes each way for every process, including the many that never use floating point. RISC-V therefore tracks the state of the floating-point unit in hardware, in the 2-bit field **FS** at bits 14 and 13 of `mstatus`. The supervisor's view, `sstatus`, shows the same field at the same bits; [the privilege-levels chapter](/riscv-privilege-levels#mstatus) introduces `mstatus` as a whole.

![A state diagram of the four FS values. Off (0): any floating-point instruction raises an illegal-instruction exception, cause 2. Initial (1): the registers hold their starting values. Clean (2): the registers equal the last saved copy. Dirty (3): an instruction has changed them since. Arrows: the kernel writes 1 to turn Off into Initial; an instruction that changes an f register or fcsr moves Initial or Clean to Dirty; the kernel saves the registers and writes 2 to move Dirty to Clean. Below, mstatus: bit 63 is SD, bits 14 and 13 are FS; SD is 1 when FS, VS or XS is Dirty.](figures/fs-states.svg)

*Figure 4. The four values of mstatus.FS and who moves between them.*

The four values are Off (0), Initial (1), Clean (2) and Dirty (3). The state they describe is `f0` to `f31` together with `fcsr`, `frm` and `fflags`.

- **Off.** Every instruction that reads or writes floating-point state raises an [illegal-instruction exception](/riscv-trap-causes#cause-codes) (cause 2). That includes arithmetic, `fld`, `fmv` and reading `fflags`.
- **Initial.** The state holds its initial values, so nothing needs saving.
- **Clean.** The state may differ from the initial values but equals the copy saved at the last context switch.
- **Dirty.** The state may have changed since the last save. Any instruction that writes an `f` register or `fcsr` sets FS to Dirty in hardware.

Bit 63 of `mstatus`, **SD**, is a read-only summary that is 1 when FS, the vector field VS or the field XS for other extensions is Dirty, so one test of the sign bit tells a kernel whether any extension state needs saving. Writing FS does not change the registers themselves: setting it to Off hides them without destroying them.

The bare-metal program below shows each transition on QEMU, in machine mode right after reset. Its trap handler records `mcause` and skips the instruction that trapped.

```asm id="fs-key"
        fadd.d  ft0, ft1, ft2           # FS = 0 (Off)
        la      a0, s_fadd
        call    show_trap
        frflags t1                      # fflags is floating-point state too
        la      a0, s_frflags
        call    show_trap

        li      t0, 1 << 13
        csrs    mstatus, t0             # FS = 1 (Initial)
        la      a0, s_csrs
        call    show_fs
        fadd.d  ft0, ft1, ft2           # allowed now
        la      a0, s_fadd
        call    show_trap
        la      a0, s_after
        call    show_fs                 # the hardware set FS to 3 (Dirty)

        li      t0, 1 << 13
        csrc    mstatus, t0             # after saving: FS = 2 (Clean)
        la      a0, s_csrc
        call    show_fs
        fmv.x.d t1, ft0                 # reads an f register, writes none
        la      a0, s_fmv
        call    show_fs
        j       pass
```

```text id="fs-out"
after reset:      FS 0 (Off), SD 0
fadd.d:  trap, mcause 2
frflags: trap, mcause 2
after csrs:       FS 1 (Initial), SD 0
fadd.d:  no trap
after fadd.d:     FS 3 (Dirty), SD 1
after csrc:       FS 2 (Clean), SD 0
after fmv.x.d:    FS 2 (Clean), SD 0
```

QEMU starts with FS at 0, so both the `fadd.d` and the read of `fflags` trap with cause 2. Setting bit 13 makes FS Initial, the same `fadd.d` runs, and the hardware moves FS to Dirty, which also sets SD. Clearing bit 13 turns 3 into 2, as a kernel does after saving, and `fmv.x.d`, which only reads an `f` register, leaves FS Clean. The specification lets an implementation track this less precisely, reporting Dirty when nothing changed or, with no tracking at all, offering only Off and Dirty, so the last line is QEMU's choice.

<details><summary>Full program</summary>

```asm title="fs.S"
# mstatus.FS on hart 0 of the QEMU virt board, in M-mode after reset.
        .equ    UART, 0x10000000

        .section .text.init
        .globl  _start
_start:
        la      t0, trap
        csrw    mtvec, t0               # traps go to trap: below
        li      s11, 0                  # s11 = mcause of the last trap, 0 = none
        la      a0, s_reset
        call    show_fs

        fadd.d  ft0, ft1, ft2           # FS = 0 (Off)
        la      a0, s_fadd
        call    show_trap
        frflags t1                      # fflags is floating-point state too
        la      a0, s_frflags
        call    show_trap

        li      t0, 1 << 13
        csrs    mstatus, t0             # FS = 1 (Initial)
        la      a0, s_csrs
        call    show_fs
        fadd.d  ft0, ft1, ft2           # allowed now
        la      a0, s_fadd
        call    show_trap
        la      a0, s_after
        call    show_fs                 # the hardware set FS to 3 (Dirty)

        li      t0, 1 << 13
        csrc    mstatus, t0             # after saving: FS = 2 (Clean)
        la      a0, s_csrc
        call    show_fs
        fmv.x.d t1, ft0                 # reads an f register, writes none
        la      a0, s_fmv
        call    show_fs
        j       pass

# trap: remember mcause and skip the 4-byte instruction that trapped
        .balign 4
trap:   csrr    s11, mcause
        csrr    t6, mepc
        addi    t6, t6, 4
        csrw    mepc, t6
        mret

# show_fs: label at a0, then "FS n (Name), SD b" from mstatus
show_fs:
        mv      s10, ra
        call    puts
        csrr    s1, mstatus
        srli    s2, s1, 13
        andi    s2, s2, 3               # FS = bits 14:13
        addi    a0, s2, '0'
        call    putc
        la      a0, s_open
        call    puts
        la      t0, fs_names
        slli    t1, s2, 3
        add     t0, t0, t1
        ld      a0, 0(t0)
        call    puts
        la      a0, s_sd
        call    puts
        srli    a0, s1, 63              # SD = bit 63
        addi    a0, a0, '0'
        call    putc
        li      a0, '\n'
        call    putc
        mv      ra, s10
        ret

# show_trap: label at a0, then "trap, mcause n" or "no trap"
show_trap:
        mv      s10, ra
        call    puts
        la      a0, s_none
        beqz    s11, 1f
        la      a0, s_trap
        call    puts
        addi    a0, s11, '0'            # the causes here are single digits
        call    putc
        li      s11, 0
        la      a0, s_nl
1:      call    puts
        mv      ra, s10
        ret

putc:   li      t0, UART
        sb      a0, 0(t0)
        ret

puts:   li      t0, UART
1:      lbu     t1, 0(a0)
        beqz    t1, 2f
        sb      t1, 0(t0)
        addi    a0, a0, 1
        j       1b
2:      ret

        .include "exit.S"

        .section .rodata
s_reset:   .string "after reset:      FS "
s_csrs:    .string "after csrs:       FS "
s_after:   .string "after fadd.d:     FS "
s_csrc:    .string "after csrc:       FS "
s_fmv:     .string "after fmv.x.d:    FS "
s_fadd:    .string "fadd.d:  "
s_frflags: .string "frflags: "
s_trap:    .string "trap, mcause "
s_none:    .string "no trap\n"
s_nl:      .string "\n"
s_open:    .string " ("
s_sd:      .string "), SD "
s_off:     .string "Off"
s_init:    .string "Initial"
s_clean:   .string "Clean"
s_dirty:   .string "Dirty"
        .balign 8
fs_names:  .dword s_off, s_init, s_clean, s_dirty
```

</details>

**Lazy saving.** A kernel uses FS at every context switch. When it switches a process out, it saves the floating-point state only if FS is Dirty, and then writes Clean. When it switches a process in, it loads the saved state if FS is Clean; if FS is Initial, it sets the registers to a constant such as zero without reading memory. That last step is a security rule: the registers still hold the previous process's values, and a process must never see another's data. A process that never touches floating point costs nothing, and one that used it long ago costs a restore but no save.

A kernel can go one step further and start every process with FS Off. Its first floating-point instruction then traps, which tells the kernel that this process uses floating point at all; the handler sets FS to Initial and returns to the same instruction. The [trap-causes chapter](/riscv-trap-causes#mtval) covers how a handler tells this illegal-instruction exception apart from a genuinely bad instruction.

> [!DEEPER] Going deeper
> **How Linux and xv6 use FS.** Linux on RISC-V starts each new program with FS set to Initial, saves the `f` registers at a context switch only when FS is Dirty, and restores them when the incoming task's FS is not Off; it does not wait for a first-use trap. On entry to the kernel it clears FS in `sstatus`, so kernel code that touched a floating-point register by accident would trap instead of corrupting a user's values. The teaching kernel xv6 never turns FS on at all, so every floating-point instruction traps and its context switch saves no `f` registers.
>
> **The same idea for vectors.** The vector extension's registers, 32 registers of VLEN bits each, are tracked the same way by the VS field at bits 10 and 9, and [the chapter on vector state](/rvv-permutations-and-vector-state#mstatus-vs) shows why lazy saving matters even more there.

<Quiz id="q8" />

## Exercise: −12.375 in a register {#exercise}

**Problem.** What 32-bit pattern does $-12.375$ have as a float? `flw` loads it into `ft0` and `fmv.x.w a0, ft0` copies it to `a0`. What 64-bit value does `a0` then hold, and what does `ft0` hold?

> [!SOLUTION] Show solution
>
> 1. Write the magnitude in binary: $12 = 1100_2$ and $0.375 = 0.011_2$, so $12.375 = 1100.011_2$.
> 2. Normalize: $1100.011_2 = 1.100011_2 \times 2^3$.
> 3. The sign bit is 1. The exponent field is $3 + 127 = 130 = 10000010_2$. The fraction field is $100011$ followed by 17 zeros.
> 4. Put the fields together: the 32 bits are `1 10000010 10001100000000000000000`. Grouped by four they are `1100 0001 0100 0110 0000 0000 0000 0000`, which is `C1460000` in hexadecimal.
> 5. `flw` NaN-boxes the value, so `ft0` holds `ffffffffc1460000`.
> 6. `fmv.x.w` copies the low 32 bits and fills bits 63 to 32 of `a0` with the sign bit, which is 1, so `a0` also holds `ffffffffc1460000`, the 64-bit integer $-1\,052\,377\,088$. For a positive float such as 1.0 the two would differ: `ft0` would still hold ones in the upper half, while `a0` would hold `000000003f800000`.

The next chapter, on [compressed instructions](/riscv-compressed-instructions#formats), returns to the integer side and shows how RISC-V fits the most common instructions, `fld` and `fsd` among them, into 16 bits.
