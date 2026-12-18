---
title: "Multiply and Divide: the M Extension"
slug: "riscv-multiply-and-divide"
date: "2026-12-22"
updated: "2026-12-22"
description: "The RISC-V M extension: mul and the three high-half multiplies, the 32-bit W forms, division that rounds toward zero, the defined results of division by zero and overflow, and how compilers divide by a constant with a multiply."
tags: [risc-v, rv64, m-extension, multiplication, division, mulh, zmmul, compilers]
series: "RISC-V"
series_order: 7
teaches: [riscv-mul-and-mulh, riscv-mulw-divw, riscv-division-semantics, riscv-divide-by-zero-and-overflow, division-by-constant-reciprocal, zmmul]
mentions: [integer-division-truncation, twos-complement, booth-recoding]
prerequisites: [riscv-registers-and-integer-instructions]
merged_from: []
---

The base instruction set RV64I can add, subtract, shift and compare, but it cannot multiply or divide. Those operations come from the M extension, which adds 13 instructions on a 64-bit machine: four multiplies, four divide and remainder instructions, and five W forms that work on 32-bit values. This chapter goes through all of them, with particular attention to the cases where the answer is not obvious: the high half of a signed product, what a 32-bit unsigned result looks like in a 64-bit register, the sign of a remainder, and what happens on division by zero, where RISC-V behaves differently from the x86-64 processors in most laptops. It ends with the trick compilers use to divide by a constant without a divide instruction.

**Prerequisites:** [RV64I registers and integer instructions](/riscv-registers-and-integer-instructions#word-ops), in particular the 64-bit registers and the W instructions that sign-extend a 32-bit result. Two's complement and its wrap-around modulo $2^{n}$ are in [Numbers in a computer](/numbers-in-a-computer#mod-circle).

## Why multiply and divide are an extension {#why-extension}

A hardware multiplier for 64-bit operands is a large circuit, and a divider is another one. On a small microcontroller that reads a sensor and toggles a pin, the two could take a noticeable share of the chip and be used rarely. The RISC-V specification gives this as the reason: multiply and divide are kept out of the base so that low-end implementations stay simple, and so that designs where these operations are rare, or better done by an attached accelerator, do not pay for them.

A program built for a core without M still multiplies and divides. The compiler calls helper functions from its support library, which compute the result with shifts, adds and subtractions in a loop, as the [sequential multiplier](/multiplication-and-booth#sequential) and [restoring division](/integer-division#restoring) do in hardware. A loop of this kind needs one pass per bit, so it is much slower than one instruction. The opposite mismatch is worse: a binary built for a core with M contains `mul` and `div` instructions, and a core without M treats them as illegal instructions and raises an exception, as [the chapter on trap causes](/riscv-trap-causes#cause-codes) describes.

Between the two sits **Zmmul**, a smaller extension with only the multiplies of M (`mul`, `mulh`, `mulhu`, `mulhsu` and, on RV64, `mulw`), encoded exactly as in M. The specification's motivation is that many microcontroller programs multiply often but divide rarely, and that many FPGAs have hard-wired multiplier blocks but would have to build a divider from general logic. M includes Zmmul, so a program that uses only multiplies runs on either. The `G` in RV64GC, the usual target for Linux systems, includes M. [The section on ISA strings](/riscv-csrs-fence-i-and-the-extension-landscape#isa-strings) in a later chapter explains how names such as Zmmul and G are formed.

The `-march` option of the compiler, introduced in [the setup chapter](/riscv-toolchain-and-qemu-setup#march-mabi), chooses among the three. The file below has a 64-bit multiply, a 64-bit divide and a 32-bit multiply, and the loop compiles it three times and keeps only the lines that multiply, divide or call a helper:

```console id="march-out"
$ cat md.c
long prod(long a, long b) { return a * b; }
long quot(long a, long b) { return a / b; }
int iprod(int a, int b) { return a * b; }
$ for m in rv64i rv64i_zmmul rv64im; do
>   echo "$m:"
>   riscv64-linux-gnu-gcc -O2 -S -march=$m -mabi=lp64 -o - md.c | grep -E '^\s(mul|div|call)'
> done
rv64i:
	call	__muldi3@plt
	call	__divdi3@plt
	call	__muldi3@plt
rv64i_zmmul:
	mul	a0,a0,a1
	call	__divdi3@plt
	mulw	a0,a0,a1
rv64im:
	mul	a0,a0,a1
	div	a0,a0,a1
	mulw	a0,a0,a1
```

Without M, every operation becomes a call to the helper `__muldi3` or `__divdi3`; the `@plt` suffix is part of how a Linux program calls library code and does not matter here. With Zmmul the multiplies become instructions and the divide stays a call. With full M all three are single instructions, and the `int` multiply uses `mulw`, the 32-bit form described [below](#w-forms).

**Encoding.** All M instructions are R-type: two source registers, one destination and no immediate. They sit in the same two major opcodes as `add` and `addw`, OP for full-width operations and OP-32 for the W forms, and are told apart from the base instructions by the value 0000001 in the funct7 field. The 3-bit funct3 field then selects one of eight operations, and the same funct3 value is used for corresponding full-width and W instructions (Figure 1). The three high-half multiplies have no W form, so OP-32 holds five M instructions: `mulw` and the four W divisions.

![The 32-bit R-type layout with fields from bit 31 down to bit 0: funct7 in bits 31 to 25, always 0000001 for M; rs2 in bits 24 to 20; rs1 in bits 19 to 15; funct3 in bits 14 to 12; rd in bits 11 to 7; opcode in bits 6 to 0, 0110011 for OP or 0111011 for OP-32. Below, a table of the eight funct3 values: 000 mul and mulw, 001 mulh, 010 mulhsu, 011 mulhu, 100 div and divw, 101 divu and divuw, 110 rem and remw, 111 remu and remuw.](figures/m-encoding.svg)

*Figure 1. The M instructions are R-type with funct7 = 0000001. Funct3 selects the operation; the opcode selects 64-bit (OP) or 32-bit W (OP-32) operation.*

<Quiz id="q1" />

## mul and the three high halves {#mul-mulh}

When two 64-bit numbers are multiplied, the exact product can need 128 bits, twice the width of a register. RISC-V gives the two halves through different instructions:

- `mul rd, rs1, rs2` writes the low 64 bits of the product.
- `mulh rd, rs1, rs2` writes the high 64 bits, treating both operands as signed.
- `mulhu rd, rs1, rs2` writes the high 64 bits, treating both operands as unsigned.
- `mulhsu rd, rs1, rs2` writes the high 64 bits, treating `rs1` as signed and `rs2` as unsigned.

There is one low-half instruction but three high-half ones, because the low half does not depend on how the bits are interpreted. A 64-bit pattern read as signed differs from the same pattern read as unsigned by $2^{64}$ or by 0. If $a_u = a_s + 2^{64}$, then

$$
\begin{aligned}
a_u \, b &= a_s \, b + 2^{64} \, b,
\end{aligned}
$$

and the extra term $2^{64} b$ is a multiple of $2^{64}$, which changes only bits 64 and above. The low 64 bits of the two products are therefore the same, and one `mul` serves `int64_t` and `uint64_t` alike. The [chapter on Booth recoding](/multiplication-and-booth#signed) makes the same argument for the hardware.

The high half is where the interpretation matters. Take the bit pattern of all ones times 2. Read as signed, it is $-1 \times 2 = -2$, and in 128 bits $-2$ is all ones except the last bit, so the high half is all ones, the value $-1$. Read as unsigned, it is

$$
\begin{aligned}
(2^{64} - 1) \times 2 &= 2^{65} - 2\\
&= 1 \cdot 2^{64} + (2^{64} - 2),
\end{aligned}
$$

so the high half is 1. The low half is $2^{64} - 2$ in both cases, the bit pattern of $-2$. Figure 2 draws both products and one more, $10^{10} \times 10^{10}$, which does not fit in 64 bits either.

![A 128-bit product drawn as two boxes of 64 bits each: bits 127 to 64 on the left, labelled the high half and read by mulh, mulhu or mulhsu; bits 63 to 0 on the right, labelled the low half and read by mul. Three rows of examples. Ten to the tenth squared is ten to the twentieth, which is 5 times 2 to the 64 plus 7766279631452241920: high half 5, low half 7766279631452241920. All ones times 2 read as signed is minus 2: high half minus 1, low half minus 2. All ones times 2 read as unsigned is 2 to the 65 minus 2: high half 1, low half the same bit pattern as minus 2.](figures/product-halves.svg)

*Figure 2. The low half of a product is the same for signed and unsigned operands; the high half is not.*

The program below runs each of the four instructions on the same pairs of registers. The macro `RV` wraps one instruction in inline assembly, so that the C compiler runs exactly that instruction and cannot replace it with arithmetic of its own.

```c title="mulhi.c"
#include <stdio.h>

/* Run one M-extension instruction on two registers and return rd. */
#define RV(op, a, b) ({ long r_;                                 \
    __asm__(op " %0, %1, %2" : "=r"(r_) : "r"(a), "r"(b)); r_; })

static void show(long a, long b) {
    printf("a = %ld, b = %ld\n", a, b);
    printf("  mul    %ld\n", RV("mul", a, b));
    printf("  mulh   %ld\n", RV("mulh", a, b));
    printf("  mulhu  %ld\n", RV("mulhu", a, b));
    printf("  mulhsu %ld\n", RV("mulhsu", a, b));
}

int main(void) {
    show(-1, 2);
    show(2, -1);
    show(-9223372036854775807 - 1, 4);   /* the bit pattern of 2^63 */
    return 0;
}
```

Built with the Linux cross compiler and run under `qemu-riscv64`, it prints every result as a signed number:

```text output-of="mulhi"
a = -1, b = 2
  mul    -2
  mulh   -1
  mulhu  1
  mulhsu -1
a = 2, b = -1
  mul    -2
  mulh   -1
  mulhu  1
  mulhsu 1
a = -9223372036854775808, b = 4
  mul    0
  mulh   -2
  mulhu  2
  mulhsu -2
```

The first two pairs show that `mulhsu` is not symmetric. With $a = -1$ in `rs1`, the signed operand really is $-1$, so the product is $-2$ and the high half is $-1$. With the operands swapped, the all-ones pattern is in `rs2`, which `mulhsu` reads as the unsigned number $2^{64} - 1$, so the result equals the `mulhu` result, 1. No `mulhus` instruction exists because none is needed: since multiplication commutes, a signed `rs2` times an unsigned `rs1` is `mulhsu` with the registers exchanged.

The third pair is the bit pattern with only bit 63 set. Unsigned it is $2^{63}$, and $2^{63} \times 4 = 2^{65} = 2 \cdot 2^{64}$, so `mulhu` gives 2 and the low half is 0. Signed it is $-2^{63}$, and the product $-2^{65}$ has high half $-2$.

<Quiz id="q2" />

## The full 128-bit product in two instructions {#full-product}

Code that needs both halves, for instance arithmetic on numbers longer than 64 bits, issues a high-half multiply and a `mul` on the same operands. The two could run as two separate multiplications, but the specification recommends one particular order so that a processor can recognise the pair and perform a single multiplication:

- first `mulh`, `mulhu` or `mulhsu` into a register `rdh`,
- then `mul rdl` with the same source registers in the same order,
- and `rdh` must differ from both source registers.

The last condition is what makes the pair safe to fuse. If the high-half instruction overwrote one of its sources, the `mul` after it would multiply a different value, and the two results would no longer be halves of one product. The specification allows such fusion and recommends this sequence for it, without requiring any core to do it.

Here is the sequence for an unsigned product, written as a function that returns the 128-bit result in `a0` (low half) and `a1` (high half), which is where [the calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention) returns a 128-bit value:

```asm id="mul128"
        .text
        .globl  mul128u
# The unsigned 128-bit product of a0 and a1:
# the low half is returned in a0, the high half in a1.
mul128u:
        mulhu   t0, a0, a1      # high half first, into a register
                                # that is neither source
        mul     a0, a0, a1      # low half: same sources, same order
        mv      a1, t0
        ret
```

The tempting shortcut `mulhu a1, a0, a1` would write the high half straight into `a1`, but `a1` is a source, so the following `mul` would see the high half in place of the second operand. The `mv` costs one instruction and keeps the pair in the recommended form. A C driver (below) calls `mul128u` with $10^{10}$ for both arguments and compares the result with the product C computes in its 128-bit type. It prints the high half 5 and the low half 7766279631452241920, the values of Figure 2, and reports that they equal the C product.

<details><summary>Full program: the C driver</summary>

```c title="mul128main.c"
#include <stdio.h>

unsigned __int128 mul128u(unsigned long a, unsigned long b);

int main(void) {
    unsigned long a = 10000000000;      /* 10^10 */
    unsigned __int128 p = mul128u(a, a);
    unsigned __int128 c = (unsigned __int128)a * a;
    printf("high %lu, low %lu\n", (unsigned long)(p >> 64), (unsigned long)p);
    printf("%s\n", p == c ? "same as the C product" : "differs from the C product");
    return 0;
}
```

</details>

Splitting the product over two instructions keeps a rule that the base instruction set follows everywhere: an instruction writes at most one integer register. A register file with one write port per instruction is simpler to build and to pipeline. Classic MIPS took the other route and wrote both halves into the special registers [HI and LO](/multiplication-and-booth#real-products).

> [!DEEPER] Going deeper: what mulhsu is for
>
> The specification names the use of `mulhsu`: multiplying numbers that span several 64-bit words. In a signed multi-word number only the most significant word carries the sign, and every lower word is an unsigned digit. When the top word of one operand meets a lower word of the other, the product is signed times unsigned, and its high half is exactly what `mulhsu` computes. Without it, the high half can still be obtained from `mulhu` with a correction, which [the last exercise](#last-exercise) derives.

<Quiz id="q3" />

## The W forms: 32-bit results in 64-bit registers {#w-forms}

On RV64 a C `int` is 32 bits wide, but registers have 64. As [the integer chapter](/riscv-registers-and-integer-instructions#word-ops) explains for `addw`, RV64 keeps every 32-bit value in a register sign-extended to 64 bits, and the W instructions produce results in that form. The M extension has five of them:

- `mulw` multiplies the low 32 bits of the two sources and writes the low 32 bits of the product, sign-extended to 64 bits.
- `divw` and `divuw` divide the low 32 bits of `rs1` by the low 32 bits of `rs2`, as signed and as unsigned numbers, and write the 32-bit quotient sign-extended to 64 bits.
- `remw` and `remuw` give the corresponding remainders, also sign-extended, including on division by zero.

Two consequences surprise people. First, the upper 32 bits of the sources are ignored, so a W instruction can give a different answer from its full-width twin on the same registers. Second, the unsigned forms `divuw` and `remuw` sign-extend their results too. An unsigned 32-bit quotient with bit 31 set, such as 4294967295, arrives in the register as a 64-bit $-1$. That is the representation RV64 uses for every 32-bit value, signed or not, and code that wants the value as a 64-bit unsigned number clears the upper half itself.

The program in the box below runs each case once and prints the 64-bit register as a signed number:

```text output-of="wforms"
mul   65536 * 32768 = 2147483648
mulw  65536 * 32768 = -2147483648
divw  4294967306 / 2 = 5
divuw 4294967295 / 1 = -1
divuw 7 / 0 = -1
remuw 2147483648 / 0 = -2147483648
divw  -2147483648 / -1 = -2147483648
remw  -2147483648 / -1 = 0
```

<details><summary>Full program</summary>

```c title="wforms.c"
#include <stdio.h>

/* Run one M-extension instruction on two registers and return rd. */
#define RV(op, a, b) ({ long r_;                                 \
    __asm__(op " %0, %1, %2" : "=r"(r_) : "r"(a), "r"(b)); r_; })

int main(void) {
    printf("mul   65536 * 32768 = %ld\n", RV("mul", 65536L, 32768L));
    printf("mulw  65536 * 32768 = %ld\n", RV("mulw", 65536L, 32768L));
    printf("divw  4294967306 / 2 = %ld\n", RV("divw", 4294967306L, 2L));
    printf("divuw 4294967295 / 1 = %ld\n", RV("divuw", 4294967295L, 1L));
    printf("divuw 7 / 0 = %ld\n", RV("divuw", 7L, 0L));
    printf("remuw 2147483648 / 0 = %ld\n", RV("remuw", 2147483648L, 0L));
    printf("divw  -2147483648 / -1 = %ld\n", RV("divw", -2147483648L, -1L));
    printf("remw  -2147483648 / -1 = %ld\n", RV("remw", -2147483648L, -1L));
    return 0;
}
```

</details>

Line by line:

- $65536 \times 32768 = 2^{31}$. `mul` keeps it as the positive 64-bit number 2147483648. `mulw` keeps the low 32 bits, whose top bit is set, and sign-extends them, which gives $-2^{31}$.
- 4294967306 is $2^{32} + 10$. `divw` sees only the low 32 bits, the number 10, and divides it by 2.
- `divuw` divides 4294967295 by 1 as unsigned numbers, and the quotient 4294967295 has bit 31 set, so the register holds $-1$.
- Division by zero follows the general rule of [a later section](#no-traps), applied to 32-bit values: the quotient of `divuw` has all 32 bits set and becomes $-1$ in 64 bits, and the remainder of `remuw` is the 32-bit dividend $2^{31}$, sign-extended to $-2^{31}$.
- The 32-bit signed overflow, $-2^{31}$ divided by $-1$, gives the dividend back with remainder 0, again as in the 64-bit case.

> [!DEEPER] Going deeper: a 64-bit product of two 32-bit numbers
>
> The full 64-bit product of two 32-bit numbers needs no high-half instruction on RV64: one `mul` on the 64-bit registers computes it exactly. The specification adds the condition that makes this work. Signed operands must be proper sign-extended 32-bit values, and unsigned operands must have their upper 32 bits clear, which for a 32-bit unsigned value held in the usual sign-extended form means clearing them first. When the upper bits are unknown, the alternative it gives is to shift both operands left by 32 bits and use `mulh`, `mulhu` or `mulhsu`: the product of the shifted values is $2^{64}$ times the 32-bit product, so its high half is exactly that product.

<Quiz id="q4" />

## Division rounds toward zero {#truncation}

`div` and `divu` divide `rs1` by `rs2` as signed and unsigned 64-bit numbers, and `rem` and `remu` return the matching remainder. The quotient is the exact quotient with its fractional part discarded, which is **truncation toward zero**, the rule C has used since its 1999 standard and which the [chapter on C operators](/what-handles-operations-in-c#integer-division) explains. The remainder is then fixed by the identity

$$
\text{dividend} = \text{divisor} \times \text{quotient} + \text{remainder},
$$

which holds for every division except the overflow case of the next section. Two rules follow from it: a nonzero remainder has the sign of the dividend, and its magnitude is less than that of the divisor.

Take $-7 \div 2$. The exact quotient is $-3.5$, truncation gives $-3$, and the identity gives the remainder:

$$
\begin{aligned}
-7 &= 2 \times (-3) + r,\\
r &= -7 + 6 = -1.
\end{aligned}
$$

For $7 \div (-2)$ the quotient is again $-3$, and $7 = (-2)(-3) + 1$ gives remainder 1, positive like the dividend. Figure 3 places these on a number line. Rounding down instead, as Python's `//` operator does, would give $-4$ for $-7 \div 2$ and a remainder of 1. Code ported between the two conventions changes its answers for negative operands only.

![A number line from minus 5 to 1. The exact quotient of minus 7 divided by 2, minus 3.5, is marked in red. A solid arrow toward zero ends at minus 3 and is labelled div gives minus 3; a dashed arrow downward ends at minus 4 and is labelled floor. Under the line, the two identities: minus 7 equals 2 times minus 3 plus minus 1, and 7 equals minus 2 times minus 3 plus 1, so the remainder takes the sign of the dividend.](figures/truncation.svg)

*Figure 3. div truncates the exact quotient toward zero, and rem makes the identity exact, so the remainder has the sign of the dividend.*

A program often wants both the quotient and the remainder of the same division, as `a / b` and `a % b`. A divider computes both at once anyway, so the specification recommends the pair `div rdq, rs1, rs2` followed by `rem rdr, rs1, rs2` (or `divu` and `remu`), with `rdq` different from both sources, so that a processor can fuse them into one division. Here the quotient comes first, and, as in the multiply pair, the first destination must not overwrite a source.

<Quiz id="q5" />

## Division by zero and overflow give defined results {#no-traps}

On x86-64, dividing by zero stops the program with a hardware exception, and the C chapter shows [the crash it causes](/what-handles-operations-in-c#int-min-overflow). RISC-V division instructions never raise an exception. The two problem cases have defined results instead (Figure 4):

- **Division by zero.** The quotient has all bits set, which is $-1$ for `div` and $2^{64} - 1$ for `divu`, and the remainder equals the dividend.
- **Signed overflow.** Only one signed division has a quotient that does not fit: the most negative number divided by $-1$. On RV64 that is $-2^{63} \div (-1) = 2^{63}$, one more than the largest signed 64-bit value. `div` returns the dividend, $-2^{63}$, and `rem` returns 0.

Unsigned division cannot overflow, and the W forms follow the same rules with 32 in place of 64, as [their program](#w-forms) showed.

![A table with columns divu, remu, div and rem. Row one, division by zero, x divided by 0: divu gives 2 to the 64 minus 1, remu gives x, div gives minus 1, rem gives x. Row two, signed overflow, minus 2 to the 63 divided by minus 1: divu and remu do not apply, div gives minus 2 to the 63, rem gives 0. Notes below: both quotients of a division by zero are all ones; nothing traps; for divw, divuw, remw and remuw use 32 in place of 64 and sign-extend the result.](figures/edge-cases.svg)

*Figure 4. The defined results of division by zero and of signed overflow. Neither case traps.*

Both results keep the identity of the previous section. With divisor 0, $0 \times q + x = x$ for any $q$, so a remainder equal to the dividend is the only one that fits. In the overflow case, the true quotient $2^{63}$ wraps modulo $2^{64}$ to $-2^{63}$, which is exactly the dividend, and $(-1)(-2^{63}) + 0 = 2^{63}$ equals the dividend modulo $2^{64}$. `div` returns the quotient that two's-complement arithmetic produces when it wraps.

The program below checks the rules and, for comparison, three ordinary divisions:

```c title="divedge.c"
#include <stdio.h>

/* Run one M-extension instruction on two registers and return rd. */
#define RV(op, a, b) ({ long r_;                                 \
    __asm__(op " %0, %1, %2" : "=r"(r_) : "r"(a), "r"(b)); r_; })

static void sdiv(long a, long b) {
    printf("%ld / %ld: quotient %ld, remainder %ld\n",
           a, b, RV("div", a, b), RV("rem", a, b));
}

int main(void) {
    sdiv(-7, 2);
    sdiv(7, -2);
    sdiv(-7, -2);
    sdiv(42, 0);
    sdiv(-42, 0);
    sdiv(-9223372036854775807 - 1, -1);
    unsigned long q = (unsigned long)RV("divu", 42L, 0L);
    printf("unsigned 42 / 0: quotient %lu, remainder %ld\n",
           q, RV("remu", 42L, 0L));
    return 0;
}
```

```text output-of="divedge"
-7 / 2: quotient -3, remainder -1
7 / -2: quotient -3, remainder 1
-7 / -2: quotient 3, remainder -1
42 / 0: quotient -1, remainder 42
-42 / 0: quotient -1, remainder -42
-9223372036854775808 / -1: quotient -9223372036854775808, remainder 0
unsigned 42 / 0: quotient 18446744073709551615, remainder 42
```

The program finishes normally. The divisions by zero return $-1$ whatever the sign of the dividend, and the unsigned one returns 18446744073709551615, which is $2^{64} - 1$.

**Why no trap.** The specification explains the choice in a note. A trap on division by zero would be the only arithmetic trap in the standard instruction set; floating-point errors only set flags and return default values, as [the floating-point chapter](/riscv-floating-point-f-and-d#fcsr) shows. Every language implementation would then have to deal with the operating system's trap handling for this one case. A language that requires an error, such as Java, which throws an `ArithmeticException` on integer division by zero, needs only one branch per division to get it. The branch can even come after the divide, for example `div a0, a0, a1` followed by `beqz a1, divzero`, where it is almost never taken and therefore predicted correctly almost always, so it costs little.

The all-ones quotient was chosen to keep the hardware simple. For unsigned division it is the natural answer: it is the largest unsigned number, and a simple shift-and-subtract divider produces it by itself, because when the divisor is 0 every trial subtraction succeeds and every quotient bit comes out 1. Signed division is often built around an unsigned divider, and giving it the same all-ones result for a zero divisor avoids a special case.

**What this means for C.** In C, division by zero and `INT64_MIN / -1` are undefined behaviour, so the C standard makes no promise and RISC-V's defined results do not make such code correct. A compiler may assume that a divisor is never zero and optimise on that assumption. The practical difference from x86-64 is how a mistake shows up: on RISC-V a division by zero does not crash the program, it produces a wrong value and the program keeps running. Code that takes divisors from input must test them first, as the C chapter's `can_divide` function does.

> [!DEEPER] Going deeper: other processors
>
> Processors disagree here, which is why the question comes up in interviews. On x86-64, `div` and `idiv` raise a divide-error exception both for a zero divisor and for a quotient that does not fit, which includes the most negative number divided by $-1$; Linux delivers it to the program as the signal SIGFPE. On 64-bit Arm, `sdiv` and `udiv` never trap: a zero divisor gives the result 0, and the most negative number divided by $-1$ gives the most negative number, as on RISC-V. Classic MIPS `div` never raises an arithmetic exception either, but its result for a zero divisor is unpredictable, so the GNU compiler for MIPS places a conditional trap instruction after each division by default to report the error.

<Quiz id="q6" />

<Quiz id="q7" />

## Dividing by a constant with a multiply {#reciprocal}

On typical cores a multiply is much faster than a divide. A multiplier is built as a tree of adders that can be pipelined, as [the chapter on fast multiplication](/fast-multiplication#multiply-instruction) shows, while a divider produces a few quotient bits per step, so a 64-bit division takes many steps and its time may depend on the operands. Compilers therefore avoid division when the divisor is a constant.

Powers of two are the easy case. For an unsigned $x$, $x / 8$ is a right shift by 3 (`srli`) and $x \bmod 8$ keeps the low three bits (`andi` with 7). For a signed $x$ the shift rounds down, while division must round toward zero, so the compiler adds $7$ to negative values before shifting.

For other constants, the compiler multiplies by a scaled reciprocal. To divide by 10, it computes $x \times m$ with $m \approx 2^{35} / 10$ and shifts the product right by 35, which divides by $2^{35}$. Here is what `gcc -O2` produces for two functions that divide by 10:

```console id="div10-out"
$ cat div10.c
unsigned div10(unsigned x) { return x / 10; }
int sdiv10(int x) { return x / 10; }
$ riscv64-linux-gnu-gcc -O2 -march=rv64gc -S -o - div10.c | grep -v '^\s*\.'
div10:
	li	a5,839680
	addi	a5,a5,-819
	slli	a0,a0,32
	slli	a5,a5,12
	addi	a5,a5,-819
	srli	a0,a0,32
	mul	a0,a0,a5
	srli	a0,a0,35
	ret
sdiv10:
	li	a5,1717985280
	addi	a5,a5,1639
	mul	a5,a0,a5
	sraiw	a0,a0,31
	srai	a5,a5,34
	subw	a0,a5,a0
	ret
```

The `grep` drops the assembler directives, and `-march=rv64gc` selects the classic RV64GC target, which has no bit-manipulation instructions, so the output uses only RV64I and M instructions (the Ubuntu cross compiler otherwise targets [a newer profile](/riscv-toolchain-and-qemu-setup#march-mabi) that has them). Neither function contains a `divu` or `div`. Most of the lines build constants: `li`, `addi` and `slli` assemble the multiplier piece by piece, as in [the section on building constants](/riscv-registers-and-integer-instructions#lui-auipc), since an instruction carries at most a 20-bit or 12-bit immediate.

**Why the 32-bit version is exact.** In `div10` the multiplier is $m = \lceil 2^{35}/10 \rceil = 3435973837$, whose hexadecimal digits are CCCCCCCD. Three of the instructions build it: $839680 - 819 = 838861$, shifted left by 12 bits this is 3435974656, and subtracting 819 once more gives $m$. The `slli` and `srli` by 32 clear the upper half of $x$, because a 32-bit unsigned argument arrives sign-extended, as [the W forms](#w-forms) showed. Both $x$ and $m$ are below $2^{32}$, so their product fits in 64 bits and one `mul` computes it exactly, and `srli` by 35 divides it by $2^{35}$. The rounding up makes $m$ slightly too large:

$$
10\,m = 2^{35} + 2.
$$

Dividing by $10 \cdot 2^{35}$ shows how far $x m / 2^{35}$ lies from $x / 10$:

$$
\begin{aligned}
\frac{x\,m}{2^{35}} &= \frac{x}{10} + \frac{2x}{10 \cdot 2^{35}}\\
&< \frac{x}{10} + \frac{1}{40}.
\end{aligned}
$$

The bound uses $x < 2^{32}$, so $2x / (10 \cdot 2^{35}) < 2^{33} / (10 \cdot 2^{35}) = 1/40$. Now write $x = 10q + r$ with remainder $0 \le r \le 9$. Then $x/10 = q + r/10 \le q + 9/10$, and adding less than $1/40$ stays below $q + 1$. Rounding down therefore gives exactly $q$, for every 32-bit $x$. For $x = 1234$, for instance, $1234 \times 3435973837 / 2^{35}$ is about 123.4, which rounds down to 123.

The same division for a 64-bit `unsigned long` uses $m = \lceil 2^{67}/10 \rceil$, whose hexadecimal digits are fifteen C's and a final D, with the same error of 2 in $10\,m = 2^{67} + 2$. Now the product needs 128 bits, so the compiler takes its high half with `mulhu`, which divides by $2^{64}$, and a `srli` by 3 completes the division by $2^{67}$.

<details><summary>Full output: the 64-bit version</summary>

```console id="div10l-out"
$ cat div10l.c
unsigned long div10l(unsigned long x) { return x / 10; }
$ riscv64-linux-gnu-gcc -O2 -march=rv64gc -S -o - div10l.c | grep -v '^\s*\.'
div10l:
	li	a5,-858992640
	addi	a5,a5,-819
	slli	a4,a5,32
	add	a4,a4,a5
	mulhu	a0,a0,a4
	srli	a0,a0,3
	ret
```

The first two instructions make CCCCCCCD sign-extended to 64 bits, and adding a copy shifted left by 32 produces the full 64-bit multiplier.

</details>

The signed function needs one more step, because a shift rounds down and C division rounds toward zero. Its multiplier is $m = \lceil 2^{34}/10 \rceil = 1717986919$, again slightly too large, with $10\,m = 2^{34} + 6$. `mul` forms the full product of the sign-extended $x$, and `srai` by 34 rounds $x m / 2^{34}$ down. For $x \ge 0$ the excess pushes the value up by less than a tenth, so the shift gives the quotient, as in the unsigned case. For $x < 0$ the excess pushes it down by less than a tenth, just below $x/10$ even when $x$ is a multiple of 10, so the shift gives one less than the quotient C wants. `sraiw a0, a0, 31` is $-1$ for negative $x$ and 0 otherwise, and subtracting it adds the missing 1 exactly when $x$ is negative. For $x = -7$, $x m / 2^{34}$ is just below $-0.7$, the shift gives $-1$, and the correction gives 0, which is $-7 / 10$ in C.

This method, multiplication by an invariant reciprocal followed by a shift, was published by Granlund and Montgomery in 1994 and is what gcc and other compilers use for division by a constant that is not a power of two. A remainder by a constant follows from it with one multiply and one subtraction: $x \bmod 10 = x - 10 \lfloor x/10 \rfloor$.

> [!DEEPER] Going deeper: when the multiplier needs one more bit
>
> For some divisors no multiplier that fits in the register is accurate enough for every input. Write $e = d\,m - 2^{s}$ for the rounding error of $m = \lceil 2^{s}/d \rceil$. The argument above works whenever $x\,e < 2^{s}$ for every input $x$, so for 32-bit inputs the error must be small compared with $2^{s} / 2^{32}$. For $d = 10$ and $s = 35$ the error is 2, which is small enough. For $d = 7$ no shift gives a multiplier that both fits in 32 bits and divides every 32-bit input correctly; the smallest suitable one, $\lceil 2^{35}/7 \rceil$, needs 33 bits. Compilers then multiply by the low 32 bits of that $m$ and add the missing $2^{32} x$ back in a short add-and-shift sequence arranged so that no intermediate value overflows.

<Quiz id="q8" />

## A last exercise: mulh from mulhu {#last-exercise}

**Problem.** A core has `mul` and `mulhu` but you want the signed high half that `mulh` gives. Express `mulh(a, b)` using `mulhu(a, b)` and a correction, and check the formula on $a = -1$, $b = 2$, where the program in the [first multiply section](#mul-mulh) printed `mulhu` 1 and `mulh` $-1$.

> [!SOLUTION] Show solution
>
> 1. Let $a_u$ and $b_u$ be the unsigned readings of the two registers and $a_s$, $b_s$ the signed ones. A register with its top bit set has $a_u = a_s + 2^{64}$, so with the indicator $[a < 0]$, which is 1 when the top bit of $a$ is set and 0 otherwise,
>
>    $$
>    \begin{aligned}
>    a_u &= a_s + 2^{64} [a < 0],\\
>    b_u &= b_s + 2^{64} [b < 0].
>    \end{aligned}
>    $$
>
> 2. Multiply them out:
>
>    $$
>    \begin{aligned}
>    a_u b_u = {} & a_s b_s\\
>    & + 2^{64} [a<0]\, b_s\\
>    & + 2^{64} [b<0]\, a_s\\
>    & + 2^{128} [a<0][b<0].
>    \end{aligned}
>    $$
>
> 3. The high half is the product divided by $2^{64}$ and rounded down, taken modulo $2^{64}$. Dividing by $2^{64}$, the last term changes the high half by a multiple of $2^{64}$, which disappears modulo $2^{64}$, and the two middle terms add exactly $[a<0]\, b_s + [b<0]\, a_s$. So, modulo $2^{64}$,
>
>    $$
>    \begin{aligned}
>    \text{mulhu}(a, b) = {} & \text{mulh}(a, b)\\
>    & + [a<0]\, b\\
>    & + [b<0]\, a,
>    \end{aligned}
>    $$
>
>    where $b$ and $a$ in the correction can be taken as the register bit patterns, since the result is modulo $2^{64}$ anyway. Rearranged:
>
>    $$
>    \begin{aligned}
>    \text{mulh}(a, b) = {} & \text{mulhu}(a, b)\\
>    & - [a<0]\, b\\
>    & - [b<0]\, a.
>    \end{aligned}
>    $$
>
> 4. Check with $a = -1$, $b = 2$: $a$ is negative and $b$ is not, so $\text{mulh} = 1 - 2 - 0 = -1$, as the program printed.
>
> 5. The same reasoning with only $a$ signed gives $\text{mulhsu}(a, b) = \text{mulhu}(a, b) - [a<0]\, b$. In assembly each correction is an arithmetic shift right by 63 (all ones if negative, 0 if not), an `and` with the other operand and a subtraction, three instructions that `mulh` and `mulhsu` fold into one.

The next chapter, [Atomics](/riscv-atomics-lr-sc-and-amos), adds the A extension, whose instructions read, modify and write memory in one indivisible step.

