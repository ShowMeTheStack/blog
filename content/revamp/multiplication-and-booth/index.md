---
title: "Multiplication: Array and Sequential Multipliers and the Booth Algorithm"
slug: "multiplication-and-booth"
date: "2026-12-13"
updated: "2026-12-13"
description: "How hardware multiplies two binary numbers: the shift-and-add method, the array multiplier and its delay, the sequential multiplier with registers C, A and Q, and the Booth algorithm that handles signed operands with one uniform rule."
tags: ["computer-architecture", "computer-arithmetic", "multiplication", "array-multiplier", "booth-algorithm", "twos-complement"]
series: "coa"
series_order: 36
teaches: ["shift-and-add-multiplication", "array-multiplier-delay", "sequential-multiplier-c-a-q", "signed-multiplicand-sign-extension", "booth-recoding", "booth-sequential-trace", "arithmetic-shift-right", "booth-worst-case"]
mentions: ["partial-product", "product-width-2n", "full-adder", "ripple-carry-delay", "carry-lookahead", "add-sub-unit-with-xor", "twos-complement", "sign-and-zero-extension", "riscv-mul-mulh-mulhu", "mips-hi-lo", "bit-pair-recoding", "carry-save-addition", "baugh-wooley"]
prerequisites: ["numbers-in-a-computer", "signed-number-arithmetic", "computer-arithmetic-from-fast-adders-to-floating-point"]
merged_from: []
---

A processor that can add can also multiply, because multiplying binary numbers reduces to shifting and adding. The design questions are how many adders to spend and how long the answer takes. This chapter builds two answers to that question for unsigned numbers, a large and fast array of adders and a small sequential circuit that reuses one adder, and then extends the sequential circuit to signed numbers with the Booth algorithm.

**Prerequisites:** [Numbers in a computer](/numbers-in-a-computer) for two's complement and sign extension, [arithmetic on signed numbers](/signed-number-arithmetic#overflow) for overflow, and [adders and carry lookahead](/computer-arithmetic-from-fast-adders-to-floating-point) for the full adder, the add/subtract unit and gate-delay counting.

**Conventions.** The multiplicand is $M$ and the multiplier is $Q$, both $n$ bits wide. Bits are numbered from 0 at the right, so $q_0$ is the least significant bit of $Q$. Following the textbook analysis of the array, an AND gate costs 1 gate delay and a full adder costs 2 gate delays from any input to either output. [The adder chapter](/computer-arithmetic-from-fast-adders-to-floating-point#full-adder) also charges 2 for the carry but only 1 for the sum, so the counts here are slightly larger.

## Multiplying by hand in binary {#by-hand}

Long multiplication in binary works exactly like long multiplication in decimal, except that every digit of the multiplier is 0 or 1. Take $M = 1110$ (14) and $Q = 1101$ (13). For each multiplier bit, write one row: the multiplicand itself when the bit is 1, all zeros when it is 0, and shift each row one place further left than the one above. Then add the rows.

![Long multiplication of 1110 by 1101. Four rows are written under the operands: 1110 for q0 = 1, 0000 shifted one place for q1 = 0, 1110 shifted two places for q2 = 1, and 1110 shifted three places for q3 = 1. Their sum is 1011 0110, which is 182. On the right, the running partial products are PP1 = 14, PP2 = 14, PP3 = 70 and PP4 = 182.](figures/by-hand.svg)

*Figure 1. Long multiplication of 14 by 13. Each row is either the shifted multiplicand or zero, and the running sums are the partial products.*

The sum is $1011\,0110 = 182$, and indeed $14 \times 13 = 182$. No digit-by-digit multiplication ever happens: each row is selected by one multiplier bit, which is why the whole method is called **shift and add**. A row is the multiplicand ANDed with one multiplier bit, so in hardware a row costs one AND gate per bit.

**How wide is the product?** The largest $n$-bit unsigned value is $2^n - 1$, and

$$
\begin{aligned}
(2^n - 1)^2 &= 2^{2n} - 2^{n+1} + 1\\
&< 2^{2n}.
\end{aligned}
$$

So the product of two $n$-bit numbers always fits in $2n$ bits. For 4 bits, $15 \times 15 = 225 < 256$. For $n \ge 2$ the largest product is also at least $2^{2n-1}$, so $2n$ bits are needed as well as sufficient.

**Partial products.** Hardware adds the rows one at a time, which gives a second way to write the same computation. Start with the partial product $PP_0 = 0$. Step $i$ adds $M$ shifted left by $i$ places, but only if $q_i = 1$:

$$
PP_{i+1} = PP_i + q_i \cdot M \cdot 2^i .
$$

For the example, $PP_1 = 0 + 14 = 14$, $PP_2 = 14$ because $q_1 = 0$, $PP_3 = 14 + 56 = 70$, and $PP_4 = 70 + 112 = 182$, the product. The two machines in this chapter are two ways of computing this sum.

<Quiz id="q1" />

## The array multiplier {#array}

The first machine builds one row of adders for every row of the long multiplication and lets the bits flow through all of them at once.

**The cell.** Each cell holds an AND gate and a full adder. The AND gate computes $m_j q_i$, which equals $m_j$ when $q_i = 1$ and 0 when $q_i = 0$. The full adder adds that bit to one bit of the incoming partial product $PP_i$ (from above) and to the carry from the cell on its right. Its sum bit goes down and becomes a bit of $PP_{i+1}$; its carry goes left to the next cell of the same row. A row of $n$ cells is therefore an $n$-bit ripple-carry adder whose second input is either $M$ or zero.

**The 4 × 4 array.** Figure 2 stacks four rows, each one place to the left of the row above, just as in Figure 1. Row 0 needs no full adders, because $PP_0 = 0$: its AND outputs are $PP_1$ directly. In the example, row 0 copies $M$ because $q_0 = 1$, and its rightmost bit is already the final product bit $p_0 = 0$. Each later row produces one more final bit at its right end, $p_1 = 1$ and $p_2 = 1$, and the bottom row produces $p_3$ to $p_6$ from its sum bits and $p_7$ from its carry out. Reading $p_7$ down to $p_0$ gives $1011\,0110 = 182$ again.

![A 4 by 4 array multiplier drawn as four rows of four cells, each row shifted one cell to the left of the row above. Row 0 has AND gates only. The critical path is highlighted: the AND gates at time 1, the two rightmost cells of row 1 ending at time 5, the two rightmost cells of row 2 ending at time 9, and all four cells of the bottom row ending at time 17 with the carry out p7. Product bits p0 to p2 leave at the right end of rows 0 to 2, and p3 to p7 leave the bottom row.](figures/array.svg)

*Figure 2. The 4 × 4 array multiplier. The highlighted staircase is the longest path, and the numbers are the times in gate delays at which each step of it finishes.*

### Counting the delay {#array-delay}

The array has no clock: the answer is ready when the slowest signal has settled. Count gate delays along the longest path in Figure 2.

1. All AND gates work at the same time, so every row's inputs are ready after 1 gate delay. Row 0 has no full adders, so it is done at time 1.
2. Row 1 does not wait for row 0 to finish everywhere. The signal that matters passes through the two rightmost cells: the first cell's carry enters the second, and the second cell's sum drops into the right end of row 2. Two full adders cost $2 \times 2 = 4$ gate delays, so row 1 is done at $1 + 4 = 5$.
3. Row 2 repeats the same two-cell step, so it is done at $5 + 4 = 9$.
4. In the bottom row the carry must ripple through all $n = 4$ cells before $p_7$ is ready, which costs $2 \times 4 = 8$ more. The array finishes at $9 + 8 = 17$ gate delays.

For general $n$ the path is one AND delay, then $n - 2$ middle rows with two full adders each, then a bottom row of $n$ full adders:

$$
\begin{aligned}
T &= 1 + 4(n-2) + 2n\\
&= 6n - 7\\
&= 6(n-1) - 1 \text{ gate delays.}
\end{aligned}
$$

| $n$ | 4 | 8 | 16 | 32 |
|:--|--:|--:|--:|--:|
| delay $6(n-1)-1$ | 17 | 41 | 89 | 185 |
| AND gates $n^2$ | 16 | 64 | 256 | 1024 |
| full adders $n(n-1)$ | 12 | 56 | 240 | 992 |

The delay grows linearly in $n$, because the critical path is a staircase down the right edge followed by one ripple along the bottom row. The cost grows as $n^2$: a 32 × 32 array needs 1024 AND gates and 992 full adders.

**Problem.** An array multiplier of this kind must finish within 100 gate delays. (a) What is its worst-case delay for $n = 12$? (b) What is the largest $n$ that meets the budget? (c) How many AND gates and full adders does that array have?

> [!SOLUTION] Show solution
>
> 1. For $n = 12$ the path is 1 AND delay, a staircase through rows 1 to 10 with two cells each, and a bottom row of 12 cells:
>
>    $$
>    \begin{aligned}
>    T &= 1 + 10 \times 4 + 12 \times 2\\
>    &= 1 + 40 + 24 = 65.
>    \end{aligned}
>    $$
>
>    The formula gives the same, $6 \times 11 - 1 = 65$.
>
> 2. The budget requires $6(n-1) - 1 \le 100$, so $n - 1 \le 101/6 \approx 16.8$. Since $n$ is an integer, $n - 1 \le 16$ and $n = 17$, with delay $6 \times 16 - 1 = 95$. For $n = 18$ the delay is $101$, which is over budget.
>
> 3. The array has $17 \times 17 = 289$ AND gates and $17 \times 16 = 272$ full adders, since row 0 has none.
>
> Two traps: assuming every row ripples all the way before the next row starts gives $1 + 11 \times 24 = 265$ for part (a), but each row starts as soon as its own inputs arrive. Rounding $16.8$ up to 17 for $n - 1$ gives $n = 18$, which breaks the budget.

<Quiz id="q2" />

## The sequential multiplier {#sequential}

An array spends $n(n-1)$ full adders to finish in one pass. The sequential multiplier spends one $n$-bit adder and uses it $n$ times, once per multiplier bit.

![The sequential multiplier. Across the top, a flip-flop C, register A and register Q sit side by side and shift right together. Register M holds the multiplicand and feeds a multiplexer whose other input is 0. The multiplexer output and register A enter an n-bit adder, whose sum goes back to A and whose carry out goes to C. Bit q0 of Q drives the multiplexer select line, marked Add or No add, and a control sequencer counts n cycles and issues the shift.](figures/sequential.svg)

*Figure 3. The sequential multiplier: one adder, three registers and the carry flip-flop C.*

**The registers.** Register $M$ holds the multiplicand. Register $Q$ starts with the multiplier. Register $A$ starts at zero and, together with $Q$, holds the running partial product. $A$ and $Q$ are shift registers joined end to end, and a one-bit flip-flop $C$ sits to the left of $A$. A multiplexer feeds the adder either $M$ or 0, chosen by $q_0$, the rightmost bit of $Q$.

**One cycle.** Each of the $n$ cycles has two steps.

1. **Add.** If $q_0 = 1$, the adder computes $A + M$; the $n$-bit sum goes into $A$ and the carry out into $C$. If $q_0 = 0$, the multiplexer passes 0 and $A$ is unchanged ("no add").
2. **Shift.** $C$, $A$ and $Q$ shift right by one place as one $(2n+1)$-bit register: $C$ moves into $a_{n-1}$, the leftmost bit of $A$; $a_0$ moves into $q_{n-1}$, the leftmost bit of $Q$; the old $q_0$ falls off the right end; and $C$ becomes 0.

The shift discards the multiplier bit just used and brings the next one, $q_1$, into position $q_0$, so the multiplexer always reads the right bit. After $n$ cycles the multiplier is gone and the $2n$-bit product sits in $A$ (high half) and $Q$ (low half).

**Trace of 14 × 13.** With $M = 1110$ and $Q = 1101$:

| Cycle | Step | C | A | Q |
|:--|:--|:--|:--|:--|
| | start | 0 | 0000 | 1101 |
| 1 | add, $q_0 = 1$ | 0 | 1110 | 1101 |
| 1 | shift | 0 | 0111 | 0110 |
| 2 | no add, $q_0 = 0$ | 0 | 0111 | 0110 |
| 2 | shift | 0 | 0011 | 1011 |
| 3 | add, $q_0 = 1$ | 1 | 0001 | 1011 |
| 3 | shift | 0 | 1000 | 1101 |
| 4 | add, $q_0 = 1$ | 1 | 0110 | 1101 |
| 4 | shift | 0 | 1011 | 0110 |

In cycle 3, $0011 + 1110 = 1\,0001$, that is $3 + 14 = 17$: five bits, so the carry 1 goes to $C$ and $A$ keeps $0001$. The shift then moves that 1 into the top of $A$, making $A = 1000$. Reading $A$ then $Q$ at the end gives $1011\,0110 = 182$.

<ArkitekReplay input="verify/arkitek/seq-14x13.json" label="Replay 14 × 13 in Arkitek" />

Arkitek shows $A$ and $Q$ as one Product register and $C$ as its Carry column. In its Booth machine, later in this chapter, $A$ is one bit wider than the operands.

The same machine fits in a short C program. Each variable stands for one register, and masking with `0xF` keeps $A$ at 4 bits.

```c title="seqmul.c"
#include <stdio.h>

static void show(const char *what, unsigned C, unsigned A, unsigned Q) {
    printf("%-7s C=%u A=", what, C);
    for (int i = 3; i >= 0; i--) putchar('0' + ((A >> i) & 1));
    printf(" Q=");
    for (int i = 3; i >= 0; i--) putchar('0' + ((Q >> i) & 1));
    putchar('\n');
}

int main(void) {
    const int n = 4;
    unsigned M = 14, Q = 13, A = 0, C = 0;      /* 1110 x 1101 */
    show("start", C, A, Q);
    for (int cycle = 1; cycle <= n; cycle++) {
        unsigned sum = A + ((Q & 1) ? M : 0);   /* MUX: M or 0 */
        C = sum >> n; A = sum & 0xF;            /* carry-out, sum */
        show((Q & 1) ? "add" : "no add", C, A, Q);
        Q = (Q >> 1) | ((A & 1) << (n - 1));    /* a0 -> q3 */
        A = (A >> 1) | (C << (n - 1)); C = 0;   /* C -> a3 */
        show("shift", C, A, Q);
    }
    printf("product = A,Q = %u\n", (A << n) | Q);
    return 0;
}
```

Its output repeats the table.

<details><summary>Full output</summary>

```text output-of="seqmul"
start   C=0 A=0000 Q=1101
add     C=0 A=1110 Q=1101
shift   C=0 A=0111 Q=0110
no add  C=0 A=0111 Q=0110
shift   C=0 A=0011 Q=1011
add     C=1 A=0001 Q=1011
shift   C=0 A=1000 Q=1101
add     C=1 A=0110 Q=1101
shift   C=0 A=1011 Q=0110
product = A,Q = 182
```

</details>

### Why shifting right works {#why-right-shift}

Long multiplication shifts each new row left. The sequential machine never shifts $M$; it shifts the partial product right instead, which has the same effect on the relative position of the two. The precise statement is an invariant: after cycle $i$, the bits of $A$ followed by the first $i$ bits of $Q$ are exactly $PP_i$. The remaining bits of $Q$ are the multiplier bits not yet used.

- After cycle 1, $A = 0111$ and the first bit of $Q$ is 0, giving $01110 = 14 = PP_1$.
- After cycle 2, $A = 0011$ followed by $10$ gives $001110 = 14 = PP_2$.
- After cycle 3, $A = 1000$ followed by $110$ gives $1000110 = 70 = PP_3$.
- After cycle 4, $A$ and all of $Q$ give $1011\,0110 = 182 = PP_4$.

A bit that moves from $A$ into $Q$ is final, because every later addition lands further left. That is why an $n$-bit adder suffices for a $2n$-bit product: the low half is finished one bit per cycle and parked in the space the multiplier frees up.

### Why the carry flip-flop is needed {#carry-c}

Take the largest 4-bit case, $15 \times 15 = 225 = 1110\,0001$. Every multiplier bit is 1, so every cycle adds. The carries out of the adder are 0, 1, 1 and 1 in cycles 1 to 4, and each one is shifted into the top of $A$. At the end $A = 1110$ and $Q = 0001$, the correct product.

Without $C$ the carries of cycles 2, 3 and 4 are lost and the machine produces $0000\,0001 = 1$. The carry out of this adder is not an overflow: it is the top bit of the $(n+1)$-bit partial product $PP_{i+1}$ before the shift, and the shift brings it into $A$.

**Problem.** Trace the sequential multiplier for $M = 1101$ (13) and $Q = 1011$ (11). How many times does the adder add $M$, in which cycles does $C$ become 1, and where is the product?

> [!SOLUTION] Show solution
>
> 1. Start: $C = 0$, $A = 0000$, $Q = 1011$.
> 2. Cycle 1: $q_0 = 1$, so $A = 0000 + 1101 = 1101$ with $C = 0$. Shift: $A = 0110$, $Q = 1101$.
> 3. Cycle 2: $q_0 = 1$, and $0110 + 1101 = 1\,0011$, so $C = 1$, $A = 0011$. Shift: $A = 1001$, $Q = 1110$.
> 4. Cycle 3: $q_0 = 0$, no add. Shift: $A = 0100$, $Q = 1111$.
> 5. Cycle 4: $q_0 = 1$, and $0100 + 1101 = 1\,0001$, so $C = 1$, $A = 0001$. Shift: $A = 1000$, $Q = 1111$.
> 6. The adder adds $M$ three times, once for each 1 in $Q$, and $C$ becomes 1 in cycles 2 and 4. The product is in $A$ then $Q$:
>
>    $$
>    1000\,1111 = 143 = 13 \times 11.
>    $$
>
> A machine that drops the carry ends with $0110\,1111 = 111$.

<Quiz id="q3" />

### Array or sequential {#cost}

For 32-bit operands the two designs sit at opposite ends of the cost and speed trade-off.

- **Hardware.** The array has 1024 AND gates and 992 full adders. The sequential multiplier has one 32-bit adder, a multiplexer, the registers $A$, $Q$, $M$ and $C$, and a small control sequencer.
- **Time.** The array finishes in $6 \times 31 - 1 = 185$ gate delays. The sequential multiplier needs 32 cycles. With a ripple-carry adder each addition takes at least $2 \times 32 = 64$ gate delays, so the total exceeds $32 \times 64 = 2048$. With a [carry-lookahead adder](/computer-arithmetic-from-fast-adders-to-floating-point#three-level-64) of about 10 gate delays per 32-bit addition it exceeds $32 \times 10 = 320$, still slower than the array, and the time to shift the registers each cycle is not yet counted.

The array is fast and large; the sequential circuit is small and slow. The rows being added are called **summands**, and the next chapter, [fast multiplication](/fast-multiplication), attacks both costs at once by [halving the number of summands](/fast-multiplication#bit-pair-table) and [adding them without carry propagation](/fast-multiplication#carry-save-addition).

> [!ARKITEK] Practice in Arkitek
> - [Long multiplication in binary](arkitek:topic/mul-longhand) builds the rows and partial products for operands you choose.
> - [The first shift-and-add multiplier](arkitek:lesson/mul8-seq1) steps through the earlier, simpler version that shifts the multiplicand left instead of the product right.
> - [Additions in shift and add](arkitek:exercise/mul8-x-seq1-adds) asks how many additions a given multiplier causes.

## Full-width products in C, RISC-V and MIPS {#real-products}

The $2n$-bit rule has a direct consequence for programs. On every common platform, where `int` has 32 bits, the product of two `uint32_t` values has type `uint32_t`, so only the low half of the true product survives. (Narrower unsigned types are promoted to `int` first, so two `uint16_t` values multiply as signed `int` and can overflow.) To keep both halves, convert one operand to a 64-bit type before multiplying.

> [!REALRUN] On a real machine
>
> This program multiplies 100000 by itself, once in 32 bits and once after widening, and then squares the largest 32-bit value.
>
> ```c title="products.c"
> #include <inttypes.h>
> #include <stdint.h>
> #include <stdio.h>
>
> int main(void) {
>     uint32_t a = 100000, b = 100000;
>     uint32_t low = a * b;               /* only the low 32 bits survive */
>     uint64_t full = (uint64_t)a * b;    /* widen first: all 64 bits */
>     printf("kept in 32 bits  %" PRIu32 "\n", low);
>     printf("full 64 bit      %" PRIu64 "\n", full);
>     printf("high half 0x%08" PRIX32 ", low half 0x%08" PRIX32 "\n",
>            (uint32_t)(full >> 32), (uint32_t)full);
>     uint32_t x = UINT32_MAX;
>     uint64_t big = (uint64_t)x * x;
>     printf("largest: %" PRIu64 " = 0x%016" PRIX64 "\n", big, big);
>     return 0;
> }
> ```
>
> On an x86-64 machine it prints:
>
> ```text output-of="products"
> kept in 32 bits  1410065408
> full 64 bit      10000000000
> high half 0x00000002, low half 0x540BE400
> largest: 18446744065119617025 = 0xFFFFFFFE00000001
> ```
>
> The true product $10^{10}$ needs 34 bits. Keeping 32 of them removes $2 \times 2^{32}$ and leaves 1410065408, which is wrong without any warning, because unsigned arithmetic in C is defined to wrap around. The largest product $(2^{32}-1)^2$ fills all 64 bits, as the $2n$ rule promised, and its low half is 1.

**RISC-V.** The RISC-V multiply instructions (the M extension) follow the same split. `mul rd, rs1, rs2` writes the low XLEN bits of the product, and three instructions give the high half: `mulhu` for unsigned operands, `mulh` for signed operands and `mulhsu` for a signed `rs1` times an unsigned `rs2`. For this function

```c title="wide.c"
unsigned long long wide_u(unsigned a, unsigned b)
{
    return (unsigned long long)a * b;
}

long long wide_s(int a, int b)
{
    return (long long)a * b;
}
```

a compiler for 32-bit RISC-V (RV32IM) emits a pair of multiplies, returning the low half in `a0` and the high half in `a1`:

```text title="wide.s (RV32IM, instructions only)"
wide_u:
	mul	a2, a1, a0
	mulhu	a1, a1, a0
	mv	a0, a2
	ret
wide_s:
	mul	a2, a1, a0
	mulh	a1, a1, a0
	mv	a0, a2
	ret
```

Only the high-half instruction differs between the unsigned and the signed function. The section on [signed operands](#signed) shows why the low half never depends on the signs.

**MIPS.** Classic MIPS32 keeps the whole $2n$-bit product in two special registers, [HI and LO](/mips-instruction-set-architecture#registers). For the same function a MIPS compiler emits `multu $5, $4` (or `mult` for the signed one) followed by `mfhi` and `mflo` to copy the halves into ordinary registers. Since the multiplier writes HI and LO rather than a register named in the instruction, it can work for many cycles in the background like the sequential machine above, while later instructions that do not read HI or LO proceed.

> [!DEEPER] Going deeper: fusing the pair, and MIPS Release 6
>
> The RISC-V specification recommends that code needing both halves issue `mulh[[s]u] rdh, rs1, rs2` and then `mul rdl, rs1, rs2` with the same source registers, so that a processor can recognize the pair and run one full-width multiplication. The listing above puts `mul` first, which is equally correct and simply forgoes that hint. MIPS32 Release 6 removed HI and LO and the `mult` family, and replaced them with `mul`, `muh`, `mulu` and `muhu`, which write ordinary registers exactly as RISC-V does. On 64-bit RISC-V the 32-bit operands can first be widened to 64 bits, after which one `mul` gives the whole 64-bit product.

## Signed operands {#signed}

Run the unsigned method on a pattern that is meant as a signed number. With $M = 1011$ and $Q = 0011$, the rows are 1011 and 10110 (since $q_0 = q_1 = 1$) and two zero rows, and their sum is $0010\,0001 = 33$. That is right for unsigned operands, $11 \times 3 = 33$. Read as two's complement, however, $1011$ is $-5$, and $-5 \times 3 = -15$ should come out as $1111\,0001$. The bits are the same and the expected answer is different, so two things must be fixed: rows built from a negative multiplicand must be sign-extended, and the top bit of a negative multiplier has weight $-2^{n-1}$ instead of $+2^{n-1}$.

> [!REALRUN] On a real machine
>
> This program multiplies the same 8-bit patterns twice, once as `signed char` and once as `unsigned char`, and prints the 16-bit product.
>
> ```text output-of="signedmul"
> signed    -10 x    7 =    -70 = 11111111 10111010
> unsigned  246 x    7 =   1722 = 00000110 10111010
> signed    -10 x  -13 =    130 = 00000000 10000010
> unsigned  246 x  243 =  59778 = 11101001 10000010
> ```
>
> In both pairs the low byte is identical and only the high byte differs. Before multiplying, C converts each operand to `int`: a `signed char` is [sign-extended](/numbers-in-a-computer#extension) (copies of a 1 sign bit fill the new upper bits) and an `unsigned char` is zero-extended. The product of the extended operands differs, but only in bits 8 and above.

<details><summary>Full program</summary>

```c title="signedmul.c"
#include <stdio.h>

static void bits16(unsigned v) {
    for (int i = 15; i >= 0; i--) {
        putchar('0' + ((v >> i) & 1));
        if (i == 8) putchar(' ');
    }
    putchar('\n');
}

static void both(unsigned char x, unsigned char y) {
    signed char sx = (signed char)x, sy = (signed char)y;
    int s = sx * sy;    /* operands sign-extended to int */
    int u = x * y;      /* operands zero-extended to int */
    printf("signed   %4d x %4d = %6d = ", sx, sy, s);
    bits16((unsigned)s & 0xFFFF);
    printf("unsigned %4d x %4d = %6d = ", x, y, u);
    bits16((unsigned)u);
}

int main(void) {
    both(0xF6, 0x07);   /* 11110110 x 00000111 */
    both(0xF6, 0xF3);   /* 11110110 x 11110011 */
    return 0;
}
```

Converting 0xF6 to `signed char` is implementation-defined in C17, and every common compiler gives $-10$.

</details>

The reason is arithmetic modulo $2^n$. A negative $n$-bit pattern $x$ stands for $x - 2^n$, and

$$
\begin{aligned}
(x - 2^n)(y - 2^n) &= xy - 2^n(x + y)\\
&\quad + 2^{2n},
\end{aligned}
$$

which differs from $xy$ only by multiples of $2^n$. So the low $n$ bits of the product never depend on whether the operands are signed, and RISC-V needs a single `mul` but three high-half instructions.

<ArkitekReplay input="verify/arkitek/booth-m10x7.json" label="See −10 × 7 with mul, mulh and mulhu in Arkitek" />

Arkitek's product table shows the same bytes: 0xBA for `mul`, 0xFF for `mulh` and 0x06 for `mulhu`.

### Negative multiplicand: sign extension {#sign-extension}

Take $M = -9 = 10111$ and $Q = +11 = 01011$ in 5 bits, so the product needs 10 bits. The rows are selected by the multiplier bits as before. The difference is that each selected row must be extended to the full 10 bits by copying its sign bit to the left.

| Row | Multiplier bit | Summand, 10 bits | Value |
|:--|:--|:--|--:|
| 0 | $q_0 = 1$ | `11111 10111` | $-9$ |
| 1 | $q_1 = 1$ | `11111 01110` | $-18$ |
| 2 | $q_2 = 0$ | `00000 00000` | 0 |
| 3 | $q_3 = 1$ | `11101 11000` | $-72$ |
| 4 | $q_4 = 0$ | `00000 00000` | 0 |
| sum | | `11100 11101` | $-99$ |

The 1s to the left of each negative row are copies of its sign bit. Bit 4 of $Q$ is its sign bit, 0 here. Adding the rows and dropping the carry out of bit 9 gives $1110011101 = -99$, which is $-9 \times 11$. Without the copied sign bits each row would read $10111$ as $+23$, and the sum would be $23 \times 11 = 253$. The unsigned hardware therefore handles a negative multiplicand as long as every partial product is sign-extended. In the sequential machine the shift must bring in the sign of the full sum $A + M$, which can need $n + 1$ bits. Giving $A$ and the adder one extra bit, which the [Booth machine needs as well](#guard-bit), lets the [arithmetic shift](#asr) copy the correct sign, and $C$ is then not needed.

### Negative multiplier {#negative-multiplier}

Now take $+9 \times -7$ with $Q = 11001$. In two's complement the top bit carries a negative weight:

$$
11001 = -16 + 8 + 1 = -7.
$$

The shift-and-add rows give bit 4 the weight $+16$, so they read $Q$ as 25 and produce $9 \times 25 = 225$. One fix is to complement both operands: $9 \times (-7) = (-9) \times 7$, which has a positive multiplier and is the case just handled. That costs two extra negations and a sign test before every multiplication. The Booth algorithm handles positive and negative multipliers with one rule and no special case.

<Quiz id="q4" />

> [!ARKITEK] Practice in Arkitek
> - [Signed multiplication by sign conversion](arkitek:topic/mul-signconv) multiplies the magnitudes and negates the product when the signs differ, a variant of the fix above that you can run on operands you choose.
> - [The refined multiplier, and signed operands](arkitek:lesson/mul8-seq2) runs the right-shifting machine of this chapter and then counts the extra negation passes that sign conversion costs.

## Booth recoding {#booth-recoding}

Consider the positive multiplier $0111000 = 56$. Shift and add needs three summands, $8M$, $16M$ and $32M$. But a block of 1s is a difference of two powers of two:

$$
\begin{aligned}
0111000 &= 1000000 - 0001000\\
56 &= 64 - 8,
\end{aligned}
$$

so $56M = 64M - 8M$: one addition and one subtraction do the work of three additions. Written as a **recoded multiplier**, the digits are $+1$ at bit 6, $-1$ at bit 3 and 0 elsewhere.

**The rule.** Scan the multiplier from right to left and look at each bit together with the bit to its right. Where the bits change from 0 to 1 (a block of 1s starts), take $-1$ times the shifted multiplicand; where they change from 1 to 0 (a block ends), take $+1$ times it; inside a block of 0s or of 1s take nothing. Bit 0 has no right neighbour, so an implied $q_{-1} = 0$ is placed there.

| $q_i$ | $q_{i-1}$ | Booth digit | Summand |
|:--|:--|:--|:--|
| 0 | 0 | 0 | $0 \times M$ |
| 0 | 1 | $+1$ | $+M$ (end of a block of 1s) |
| 1 | 0 | $-1$ | $-M$ (start of a block of 1s) |
| 1 | 1 | 0 | $0 \times M$ |

In one line, the digit at position $i$ is

$$
d_i = q_{i-1} - q_i, \qquad q_{-1} = 0 .
$$

**Example.** Recode $01110110 = +118$. With the implied 0 on the right, the pairs give, from bit 7 down to bit 0, the digits $+1, 0, 0, -1, +1, 0, -1, 0$.

![The multiplier 0111 0110 with an implied 0 to its right. Under each bit the pair of that bit and its right neighbour is shown, and under each pair the Booth digit: +1 at bit 7, −1 at bit 4, +1 at bit 3, −1 at bit 1, and 0 elsewhere. The bottom line checks the value: 128 − 16 + 8 − 2 = 118.](figures/booth-recoding.svg)

*Figure 4. Booth recoding of 0111 0110. Each digit comes from a bit and its right neighbour.*

The check is $128 - 16 + 8 - 2 = 118$. Shift and add would use five summands, one per 1; Booth uses four. The single 0 at bit 3, between two blocks of 1s, costs a $+1$ and a $-1$ side by side. [Bit-pair recoding](/fast-multiplication#bit-pair-table) merges such neighbours when they fall in the same pair of bits, and caps every 8-bit multiplier at four summands.

### Why Booth works for a negative multiplier {#booth-negative}

Take $X = 110101 = -11$. Its leftmost 0 is at bit 3. Split $X$ into the part above that 0 and the part below it: $000101 = +5$ and $110000$, which is $-32 + 16 = -16$. So $-11 = -16 + 5$. In general, if the leftmost 0 of a negative number is at bit $k$, its value is $-2^{k+1}$ plus the value of the bits below $k$.

Recoding $110101$ with the table gives, from bit 5 down to bit 0, the digits $0, -1, +1, -1, +1, -1$. The low four digits are worth $+8 - 4 + 2 - 1 = +5$, the $-1$ at bit 4 is worth $-16$, and the run of 1s above it produces only zeros because it never ends inside the number. The total is $-11$. The sign bit needs no special treatment: the $0 \to 1$ step at bit $k+1$ produces exactly the $-2^{k+1}$ term.

> [!THEOREM] Booth recoding preserves the two's complement value
>
> For an $n$-bit multiplier with bits $q_{n-1} \dots q_0$ and $q_{-1} = 0$, the digits $d_i = q_{i-1} - q_i$ satisfy
>
> $$
> \begin{aligned}
> \sum_{i=0}^{n-1} d_i 2^i &= -q_{n-1}2^{n-1}\\
> &\quad + \sum_{i=0}^{n-2} q_i 2^i .
> \end{aligned}
> $$

> [!PROOF]
>
> Split the sum and shift the index of the first part. Since $q_{-1} = 0$,
>
> $$
> \begin{aligned}
> \sum_{i=0}^{n-1} q_{i-1}2^i &= \sum_{j=0}^{n-2} q_j 2^{j+1}\\
> &= \sum_{j=0}^{n-2} 2 q_j 2^{j}.
> \end{aligned}
> $$
>
> Subtracting $\sum_{i=0}^{n-1} q_i 2^i$ leaves one copy of each $q_j 2^j$ for $j \le n-2$ and $-q_{n-1}2^{n-1}$ for the top bit, which is the two's complement value. The sum telescopes, so the identity holds for every pattern, positive or negative.

### Booth examples with every sign {#booth-examples}

With the recoded multiplier, each nonzero digit selects $+M$ or $-M$, shifted to its position, and every row is sign-extended to $2n$ bits as in the section on [sign extension](#sign-extension). Here $-M$ is the two's complement of $M$.

**$+9 \times -7$ in 5 bits.** $M = 01001$, $-M = 10111$, $Q = 11001$. From bit 0 up, the digits are $-1, +1, 0, -1, 0$, so the rows are $-9$, $+18$, 0, $-72$ and 0. Their sum is $-63$, which is $1111000001$ in 10 bits. The negative multiplier needed no complementing, and its sign bit produced a 0 digit.

**$-10 \times -13$ in 5 bits.** $M = 10110$, so $-M = 01010 = +10$, and $Q = 10011$. From bit 0 up, the digits are $-1, 0, +1, 0, -1$. The rows are $-M = +10$ (extended with 0s, since it is positive), $+4M = -40$ (extended with 1s) and $-16M = +160$. The sum is $10 - 40 + 160 = 130 = 0010000010$, the product the real run printed for the same operands in 8 bits.

**Problem.** In 6 bits, $M = 110010$ and $Q = 100111$. Find their values and the Booth digits of $Q$, then write the summands in 12 bits and add them.

> [!SOLUTION] Show solution
>
> 1. $M = 110010 = -14$, so $-M = 001110 = +14$. $Q = 100111 = -32 + 7 = -25$.
> 2. Recode $Q$ with the implied 0. From bit 5 down to bit 0 the digits are $-1, 0, +1, 0, 0, -1$: a block of 1s starts at bit 0, ends at bit 3, and a new block starts at bit 5.
> 3. The three summands, each sign-extended to 12 bits:
>
>    $$
>    \begin{aligned}
>    -M \cdot 2^0 &= +14 = 000000001110\\
>    +M \cdot 2^3 &= -112 = 111110010000\\
>    -M \cdot 2^5 &= +448 = 000111000000
>    \end{aligned}
>    $$
>
> 4. The sum, with the carry out of bit 11 dropped, is $000101011110 = 350$, and $(-14) \times (-25) = 350$.
>
> Two traps: forgetting to sign-extend the $+M$ row turns $-112$ into $+400$ and the total into $862$; and treating $-M$ as negative because the letter has a minus sign, when here $M$ is negative and $-M$ is positive.

<ArkitekReplay input="verify/arkitek/booth-m14xm25.json" label="Replay −14 × −25 in Arkitek" />

<Quiz id="q5" />

## Booth on the sequential hardware {#booth-hardware}

The sequential machine of Figure 3 runs Booth's algorithm after three changes.

1. **A flip-flop $q_{-1}$** sits to the right of $Q$ and starts at 0. Each cycle the control reads the pair $q_0 q_{-1}$, which is exactly the pair in the recoding table.
2. **The adder also subtracts.** Pair 10 computes $A - M$ (by adding the two's complement of $M$, using the add/subtract unit of [the adder chapter](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit)), pair 01 computes $A + M$, and pairs 00 and 11 do nothing.
3. **The shift is arithmetic.** $A$, $Q$ and $q_{-1}$ shift right together, and the sign bit of $A$ is copied into its own position as well as moving right. The carry out of the adder is discarded, so the flip-flop $C$ is no longer needed.

After $n$ cycles, $A$ and $Q$ hold the $2n$-bit product in two's complement.

### Arithmetic shift right {#asr}

Shifting a two's complement number right by one place halves it only if the new top bit is a copy of the old sign bit; a 0 shifted in would make a negative number positive. Figure 5 shows the shift in cycle 2 of the trace below, just after $M$ was subtracted.

![Before and after one arithmetic shift of A, Q and q−1 as one 11-bit register. Before: A = 11001, Q = 01011, q−1 = 0. After: A = 11100, Q = 10101, q−1 = 1. Arrows show the sign bit a4 copied into a4 and moved into a3, bit a0 moving into q4, bit q0 moving into q−1, and the old q−1 falling off the right end.](figures/asr.svg)

*Figure 5. One arithmetic shift of A, Q and q₋₁. The sign bit of A stays and is also copied one place to the right.*

$A$ changes from $11001 = -7$ to $11100 = -4$ and stays negative. Its bit $a_0$ moves into $q_4$, $q_0$ moves into $q_{-1}$, and the old $q_{-1}$ is dropped, so the next cycle reads the pair 11. An arithmetic shift right computes $\lfloor x/2 \rfloor$, rounding toward $-\infty$: $-7$ becomes $-4$. RISC-V provides it as `sra` and `srai` beside the logical `srl` and `srli`, and MIPS as `sra` beside `srl`.

> [!WARNING] Arithmetic shift and C division
>
> C integer division rounds toward zero, so `-7 / 2` is $-3$, while an arithmetic shift gives $-4$. A compiler that replaces a signed division by 2 with a shift must [add a correction](/integer-division#signed-division) for negative operands. Also, right-shifting a negative signed value in C is implementation-defined; common compilers shift arithmetically.

### Trace of 7 × −10 {#booth-trace}

With 5-bit operands, $M = 00111$, $-M = 11001$, $Q = 10110$ and $q_{-1} = 0$. For this $M$ a 5-bit $A$ is enough; the next section shows when it is not.

| Cycle | $q_0 q_{-1}$ | Step | A | Q | $q_{-1}$ |
|:--|:--|:--|:--|:--|:--|
| | | start | 00000 | 10110 | 0 |
| 1 | 00 | nothing | 00000 | 10110 | 0 |
| 1 | | shift | 00000 | 01011 | 0 |
| 2 | 10 | $A - M$ | 11001 | 01011 | 0 |
| 2 | | shift | 11100 | 10101 | 1 |
| 3 | 11 | nothing | 11100 | 10101 | 1 |
| 3 | | shift | 11110 | 01010 | 1 |
| 4 | 01 | $A + M$ | 00101 | 01010 | 1 |
| 4 | | shift | 00010 | 10101 | 0 |
| 5 | 10 | $A - M$ | 11011 | 10101 | 0 |
| 5 | | shift | 11101 | 11010 | 1 |

In cycle 4, $11110 + 00111 = 1\,00101$ and the carry out is dropped. At the end $A\,Q = 11101\,11010 = -70$, and $7 \times (-10) = -70$.

The C version replaces the multiplexer by the pair test and the logical shift by an arithmetic one. Register $A$ gets its own width `wa`, which the next section needs.

```c title="booth.c (the machine)"
/* Booth on n-bit operands; register A has wa bits (n or n + 1). */
static int booth(int m, int q, int n, int wa, int show) {
    const unsigned ma = (1u << wa) - 1, mq = (1u << n) - 1;
    unsigned A = 0, Q = (unsigned)q & mq, q1 = 0;
    const unsigned M = (unsigned)m & ma;
    for (int c = 1; c <= n; c++) {
        if ((Q & 1) == 1 && q1 == 0) A = (A - M) & ma;  /* pair 10 */
        if ((Q & 1) == 0 && q1 == 1) A = (A + M) & ma;  /* pair 01 */
        q1 = Q & 1;                                     /* q0 -> q-1 */
        Q = (Q >> 1) | ((A & 1) << (n - 1));            /* a0 -> q(n-1) */
        A = (A >> 1) | (A & (1u << (wa - 1)));          /* keep sign */
        if (show) {
            printf("cycle %d: A=", c); bits(A, wa);
            printf(" Q="); bits(Q, n); printf(" q-1=%u\n", q1);
        }
    }
    unsigned long p = (((unsigned long)A << n) | Q) & ((1ul << 2 * n) - 1);
    return (p >> (2 * n - 1)) ? (int)p - (1 << 2 * n) : (int)p;
}
```

<details><summary>Full program</summary>

```c title="booth.c"
#include <stdio.h>

static void bits(unsigned v, int n) {
    for (int i = n - 1; i >= 0; i--) putchar('0' + ((v >> i) & 1));
}

/* Booth on n-bit operands; register A has wa bits (n or n + 1). */
static int booth(int m, int q, int n, int wa, int show) {
    const unsigned ma = (1u << wa) - 1, mq = (1u << n) - 1;
    unsigned A = 0, Q = (unsigned)q & mq, q1 = 0;
    const unsigned M = (unsigned)m & ma;
    for (int c = 1; c <= n; c++) {
        if ((Q & 1) == 1 && q1 == 0) A = (A - M) & ma;  /* pair 10 */
        if ((Q & 1) == 0 && q1 == 1) A = (A + M) & ma;  /* pair 01 */
        q1 = Q & 1;                                     /* q0 -> q-1 */
        Q = (Q >> 1) | ((A & 1) << (n - 1));            /* a0 -> q(n-1) */
        A = (A >> 1) | (A & (1u << (wa - 1)));          /* keep sign */
        if (show) {
            printf("cycle %d: A=", c); bits(A, wa);
            printf(" Q="); bits(Q, n); printf(" q-1=%u\n", q1);
        }
    }
    unsigned long p = (((unsigned long)A << n) | Q) & ((1ul << 2 * n) - 1);
    return (p >> (2 * n - 1)) ? (int)p - (1 << 2 * n) : (int)p;
}

int main(void) {
    printf("7 x -10 = %d\n", booth(7, -10, 5, 5, 1));
    printf("-8 x 3, 4-bit A: %d\n", booth(-8, 3, 4, 4, 0));
    printf("-8 x 3, 5-bit A: %d\n", booth(-8, 3, 4, 5, 0));
    for (int wa = 4; wa <= 5; wa++) {
        int bad = 0, other = 0;
        for (int m = -8; m < 8; m++)
            for (int q = -8; q < 8; q++)
                if (booth(m, q, 4, wa, 0) != m * q) {
                    bad++;
                    other += (m != -8);
                }
        printf("%d-bit A: %d of 256 products wrong, %d with M other than -8\n",
               wa, bad, other);
    }
    return 0;
}
```

</details>

Its output starts with the five shift rows of the table and the product:

```text output-of="booth"
cycle 1: A=00000 Q=01011 q-1=0
cycle 2: A=11100 Q=10101 q-1=1
cycle 3: A=11110 Q=01010 q-1=1
cycle 4: A=00010 Q=10101 q-1=0
cycle 5: A=11101 Q=11010 q-1=1
7 x -10 = -70
-8 x 3, 4-bit A: 24
-8 x 3, 5-bit A: -24
4-bit A: 15 of 256 products wrong, 0 with M other than -8
5-bit A: 0 of 256 products wrong, 0 with M other than -8
```

### Register A needs one extra bit {#guard-bit}

The last lines of that output show a fault that small tests rarely catch. With 4-bit registers, $M = 1000 = -8$ and $Q = 0011 = +3$ should give $-24$, but a machine whose $A$ has 4 bits returns $+24$.

The error happens in cycle 1. The pair is 10, so the machine computes $A - M = 0 - (-8) = +8$, and $+8$ does not fit in 4 bits, where the largest value is $+7$. The result $1000$ reads as $-8$, the arithmetic shift copies the wrong sign into $A$, and the error survives to the end. Giving $A$ and the adder one extra bit fixes it: $M$ is sign-extended to $11000$, $-M = 01000 = +8$ fits, and the product comes out as $-24$.

The only multiplicand that breaks an $n$-bit $A$ is $M = -2^{n-1}$, the one value whose negation does not fit in $n$ bits. Checking all 256 pairs of 4-bit operands confirms it: 15 products are wrong, every one with $M = -8$, and the 16th pair with $M = -8$ is $Q = 0$, which never subtracts. Because the fault needs this one multiplicand, tests with friendly numbers pass, and the rule to remember is that $A$ needs $n + 1$ bits.

**Problem.** Trace the corrected machine, with a 5-bit $A$, for $M = -8$ and $Q = 0011$, and read off the product.

> [!SOLUTION] Show solution
>
> $M = 11000$ in 5 bits and $-M = 01000$. Start with $A = 00000$, $Q = 0011$, $q_{-1} = 0$.
>
> 1. Cycle 1: pair 10, so $A = 00000 + 01000 = 01000 = +8$. Shift: $A = 00100$, $Q = 0001$, $q_{-1} = 1$.
> 2. Cycle 2: pair 11, nothing. Shift: $A = 00010$, $Q = 0000$, $q_{-1} = 1$.
> 3. Cycle 3: pair 01, so $A = 00010 + 11000 = 11010 = -6$. Shift: $A = 11101$, $Q = 0000$, $q_{-1} = 0$.
> 4. Cycle 4: pair 00, nothing. Shift: $A = 11110$, $Q = 1000$, $q_{-1} = 0$.
> 5. The low 8 bits of $A\,Q$ are $1110\,1000 = -24 = -8 \times 3$. The extra top bit of $A$ is only a copy of the sign.

<ArkitekReplay input="verify/arkitek/booth-m8x3.json" label="Replay −8 × 3 with a 5-bit A in Arkitek" />

<Quiz id="q6" />

## When Booth helps and when it hurts {#booth-worst-case}

Booth's digits are nonzero only where the multiplier changes from 0 to 1 or from 1 to 0, so the number of summands depends on how the 1s are grouped. Three 16-bit multipliers show the range.

| Multiplier | Ones | Booth summands |
|:--|--:|--:|
| 0101 0101 0101 0101 | 8 | 16 |
| 0110 1100 0101 1100 | 8 | 8 |
| 1111 1111 0000 0111 | 11 | 3 |

The alternating pattern is Booth's worst case: every bit differs from its right neighbour, so every digit is $\pm 1$, and Booth needs 16 summands where shift and add needs 8. An ordinary pattern with short blocks gains nothing. The third multiplier, a negative number with two long blocks of 1s, recodes to $-1$ at bit 8, $+1$ at bit 3 and $-1$ at bit 0, three summands in place of eleven.

Two structural facts make Booth digits easy to check. Reading from the right, the first nonzero digit is always $-1$, because the first change from the implied 0 must be a step from 0 to 1. After that, nonzero digits alternate in sign, because a block of 1s that starts must end before another can start.

Booth therefore treats both signs alike and saves additions when the multiplier has long blocks of 1s, but its worst case is still $n$ summands, and a sequential machine still runs $n$ cycles. The [next chapter](/fast-multiplication#n-over-2) recodes two bits at a time, which guarantees at most $\lceil n/2 \rceil$ summands, and adds them in a carry-save tree.

**Problem.** For the 8-bit multiplier $11011100$, find the Booth digits and compare the number of summands with shift and add. A student's recoding of some other 8-bit multiplier reads $0, +1, -1, 0, 0, +1, 0, 0$ from bit 7 down to bit 0. How can you tell at once that it is wrong?

> [!SOLUTION] Show solution
>
> 1. With the implied 0, the pairs from bit 0 upward give 0 and 0 at bits 0 and 1, $-1$ at bit 2 (a block starts), 0 at bits 3 and 4, $+1$ at bit 5 (the block ends), $-1$ at bit 6 (a new block starts) and 0 at bit 7. From bit 7 down: $0, -1, +1, 0, 0, -1, 0, 0$.
> 2. Check the value:
>
>    $$
>    \begin{aligned}
>    -64 + 32 - 4 &= -36,\\
>    -128 + 64 + 16 + 8 + 4 &= -36.
>    \end{aligned}
>    $$
>
> 3. Booth needs 3 summands; shift and add needs 5, one for each 1.
> 4. In the student's digits the first nonzero digit from the right is $+1$ at bit 2. A correct recoding always starts with $-1$, so the digits are wrong. A common cause is computing $q_i - q_{i-1}$ instead of $q_{i-1} - q_i$, which flips every sign.

<Quiz id="q7" />

<Quiz id="q8" />

> [!DEEPER] Going deeper: unsigned operands, early termination and signed arrays
>
> **Unsigned multipliers.** Booth reads the top bit of $Q$ as a sign. To multiply unsigned numbers with it, append a 0 above the multiplier, which makes $n + 1$ digits and $n + 1$ cycles; the extra digit is $+1$ exactly when the top bit is 1. Zero-extend the multiplicand to $n + 1$ bits as well, or a top bit of 1 reads as a sign. $A$ then needs only $n + 1$ bits, because $M$ is never the most negative value, and the low $2n$ bits of the result are the unsigned product.
>
> **Data-dependent time.** Some older embedded processors shortened multiplication when the upper bits of the multiplier were all 0s or all 1s, so the time of a multiply depended on its operand. Code that handles secret keys avoids instructions whose timing depends on data, because the timing can reveal the data; most current high-performance cores take a fixed number of cycles for an integer multiply.
>
> **Signed arrays.** The array of Figure 2 is unsigned. A signed array can sign-extend its rows, or it can use the Baugh–Wooley arrangement, which complements a few partial-product bits and adds constant 1s in fixed columns so that every cell stays an ordinary full adder. It is covered with the other array and tree multipliers in [fast multiplication](/fast-multiplication#signed-summands).

> [!ARKITEK] Practice in Arkitek
> - [Booth's algorithm](arkitek:lesson/mul8-booth2) traces the pair test, the add or subtract, and the arithmetic shift for operands you choose.
> - [Booth radix 2 by hand](arkitek:exercise/mul8-x-booth2-table) has you fill in the register table and checks each row.
> - [Booth's worst case](arkitek:exercise/mul8-x-booth-worst) asks which multiplier needs the most summands.
> - [An arithmetic shift](arkitek:exercise/alu7-x-sra) checks one shift of a negative pattern.

## A last exercise: −2 × −3 in four bits {#last-exercise}

Use Booth recoding on 4-bit operands to compute $(-2) \times (-3)$, writing each summand in 8 bits.

> [!SOLUTION] Show solution
>
> 1. $M = 1110 = -2$, so $-M = 0010 = +2$. $Q = 1101 = -3$.
> 2. Recode $Q$ with the implied 0. From bit 3 down to bit 0 the digits are $0, -1, +1, -1$; check: $-4 + 2 - 1 = -3$.
> 3. The summands are $-M \cdot 2^0 = +2$, $+M \cdot 2^1 = -4$ and $-M \cdot 2^2 = +8$:
>
>    $$
>    \begin{aligned}
>    00000010 &= +2\\
>    11111100 &= -4\\
>    00001000 &= +8
>    \end{aligned}
>    $$
>
> 4. The sum is $00000110 = 6 = (-2) \times (-3)$.

Division runs the same registers backwards, shifting left and subtracting, as the chapter on [integer division](/integer-division#divider-circuit) shows.

## Sources {#sources}

- The array multiplier, its delay $6(n-1)-1$, the sequential multiplier with $C$, $A$ and $Q$, and the treatment of signed operands and Booth recoding follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, chapter 9, sections 9.3 and 9.4.
- A. D. Booth, "A signed binary multiplication technique", Quarterly Journal of Mechanics and Applied Mathematics 4(2), 1951, pp. 236–240.
- The RISC-V multiply instructions and the recommended `mulh`/`mul` sequence are from The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA, in the chapter on the "M" extension for integer multiplication and division.
