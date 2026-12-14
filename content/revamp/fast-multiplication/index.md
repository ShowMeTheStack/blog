---
title: "Fast Multiplication: Bit-Pair Recoding and Carry-Save Trees"
slug: "fast-multiplication"
date: "2026-12-13"
updated: "2026-12-13"
description: "Hardware multipliers get fast in two ways: bit-pair recoding halves the number of summands, and carry-save trees add the remaining summands in parallel. This chapter works both ideas through by hand, counts tree levels and gate delays, and measures what a real multiply instruction costs."
tags: [computer-architecture, computer-arithmetic, multiplication, booth-recoding, carry-save-adder, wallace-tree]
series: "coa"
series_order: 37
teaches: [bit-pair-recoding, carry-save-addition, csa-tree-levels, wallace-tree, four-two-reducer, multiplier-delay-comparison]
mentions: [booth-recoding, booth-worst-case, array-multiplier-delay, carry-lookahead-adder, sign-extension, radix-8-booth, dadda-tree, sign-extension-constant, risc-v-m-extension, mips-hi-lo, multiply-latency]
prerequisites: [multiplication-and-booth, computer-arithmetic-from-fast-adders-to-floating-point]
merged_from: []
---

Multiplying two $n$-bit numbers means adding up to $n$ shifted copies of the multiplicand, the **summands**. In [Multiplication and the Booth algorithm](/multiplication-and-booth) an array multiplier added them with $n$ rows of adders and a sequential multiplier reused one adder $n$ times. Booth recoding helped with long runs of 1s, but a multiplier whose bits alternate still produced $n$ summands. This chapter speeds things up in two independent ways. **Bit-pair recoding** guarantees that there are never more than $n/2$ summands. **Carry-save addition** adds the summands in parallel, in a tree, so that the time grows with the logarithm of their number.

**Prerequisites:** [Multiplication and the Booth algorithm](/multiplication-and-booth) for summands, the array multiplier and Booth digits; [Adders and carry lookahead](/computer-arithmetic-from-fast-adders-to-floating-point) for the full adder, the carry-lookahead adder (CLA) and counting gate delays; two's complement from [Numbers in a computer](/numbers-in-a-computer).

**Conventions.** $M$ is the multiplicand and $Q$ the multiplier, both $n$-bit two's-complement numbers unless the text says unsigned. Bit $q_i$ of $Q$ has weight $2^i$, bit 0 is on the right, and $q_{-1} = 0$ is an implied bit to the right of bit 0. Delays are counted as in [the adder chapter](/computer-arithmetic-from-fast-adders-to-floating-point#full-adder): every gate costs one gate delay, so a full adder costs 2.

## Pairs of Booth digits {#booth-pairs}

[Booth recoding](/multiplication-and-booth#booth-recoding) replaces bit $q_i$ of the multiplier by a digit $d_i = q_{i-1} - q_i$, which is $-1$, $0$ or $+1$. A run of 1s becomes $-1$ at its right end and $+1$ just past its left end, so only the ends of each run cost a summand.

Now look at two neighbouring Booth digits together, the ones at positions $i+1$ and $i$. Their combined weight is

$$
\begin{aligned}
&d_{i+1}\,2^{i+1} + d_i\,2^{i}\\
&\quad= (2d_{i+1} + d_i)\,2^{i}.
\end{aligned}
$$

So the pair acts like a single digit $2d_{i+1} + d_i$ at position $i$. Three pairs show what happens:

- The pair $(+1, -1)$ has value $2 - 1 = +1$. Adding $M$ at position $i+1$ and subtracting it at position $i$ is the same as adding $M$ once at position $i$, so the pair is equivalent to $(0, +1)$.
- The pair $(+1, 0)$ has value $+2$, equivalent to $(0, +2)$: add $2M$ at position $i$.
- The pair $(-1, +1)$ has value $-2 + 1 = -1$, equivalent to $(0, -1)$.

Two neighbouring nonzero Booth digits never have the same sign. A run of 1s opens with $-1$ and closes with $+1$, so the nonzero digits alternate in sign along the multiplier, and the pairs $(+1,+1)$ and $(-1,-1)$ cannot occur. Every pair therefore has one of the values $-2, -1, 0, +1, +2$, and each pair needs **one summand** at most: $0$, $\pm M$ or $\pm 2M$, placed at position $i$.

These multiples cost no arithmetic. $2M$ is $M$ shifted left by one bit, and $-M$ and $-2M$ are the two's complements of $M$ and $2M$, which the hardware forms by inverting bits and adding 1 in the tree, as the section on [signed summands](#signed-summands) explains.

## The bit-pair table {#bit-pair-table}

Hardware does not write Booth digits first. The pair at position $i$ depends on $d_{i+1} = q_i - q_{i+1}$ and $d_i = q_{i-1} - q_i$, so it depends on three multiplier bits, $q_{i+1}$, $q_i$ and $q_{i-1}$. Substituting gives the value of the pair directly:

$$
\begin{aligned}
2d_{i+1} + d_i
&= 2(q_i - q_{i+1}) + q_{i-1} - q_i\\
&= -2q_{i+1} + q_i + q_{i-1}.
\end{aligned}
$$

The top bit of the triplet weighs $-2$ and the other two weigh $+1$ each. All eight triplets give this table:

| $q_{i+1}\,q_i\,q_{i-1}$ | Booth pair | Multiple selected at position $i$ |
|:--:|:--:|:--:|
| 000 | $(0, 0)$ | $0$ |
| 001 | $(0, +1)$ | $+M$ |
| 010 | $(+1, -1)$ | $+M$ |
| 011 | $(+1, 0)$ | $+2M$ |
| 100 | $(-1, 0)$ | $-2M$ |
| 101 | $(-1, +1)$ | $-M$ |
| 110 | $(0, -1)$ | $-M$ |
| 111 | $(0, 0)$ | $0$ |

For example, triplet 010 has Booth digits $d_{i+1} = 1 - 0 = +1$ and $d_i = 0 - 1 = -1$, and its value is $+1$. Triplets 000 and 111 give 0, because no run of 1s starts or ends inside them.

The triplets are taken at positions $i = 0, 2, 4, \dots$, and neighbouring triplets **overlap by one bit**: the triplet at position $i$ reads $q_{i-1}$, which is also the top bit of the triplet at position $i-2$. The first triplet reads the implied $q_{-1} = 0$. Bit-pair recoding is also called modified Booth or radix-4 Booth recoding, since each digit now weighs a power of 4.

> [!THEOREM] Bit-pair recoding is exact
>
> For an $n$-bit two's-complement multiplier with $n$ even and $q_{-1} = 0$,
>
> $$
> \begin{aligned}
> Q = \sum_{j=0}^{n/2-1}\big(&-2q_{2j+1} + q_{2j}\\
> &+ q_{2j-1}\big)\,4^{j}.
> \end{aligned}
> $$

> [!DEEPER] Going deeper: why the sum telescopes
>
> Collect the terms that contain each bit. An even bit $q_{2j}$ appears once, with weight $4^j = 2^{2j}$, its ordinary weight. An odd bit $q_{2j+1}$ appears twice: as the top of triplet $j$ with weight $-2 \cdot 4^j = -2^{2j+1}$, and as the bottom of triplet $j+1$ with weight $4^{j+1} = 2 \cdot 2^{2j+1}$. The two add up to $+2^{2j+1}$, again its ordinary weight. The only exception is the sign bit $q_{n-1}$, which tops the last triplet and has no triplet above it, so it keeps weight $-2^{n-1}$. That is exactly the two's-complement value of $Q$.
>
> For odd $n$, extend the multiplier by one copy of its sign bit first. Sign extension does not change the value, and the extended multiplier has $n+1$ bits, an even number.

<Quiz id="q1" />

## Worked example: −19 × 26 {#worked-bit-pair}

Take the multiplier $Q = 011010$, which is $+26$. Its Booth digits, from bit 5 down to bit 0 with the implied 0 on the right, are $+1, 0, -1, +1, -1, 0$: four nonzero digits, so four summands for plain Booth.

Taking the Booth digits in pairs from the right:

1. Positions 1 and 0 hold $(-1, 0)$, value $-2$: select $-2M$ at position 0.
2. Positions 3 and 2 hold $(-1, +1)$, value $-2 + 1 = -1$: select $-M$ at position 2.
3. Positions 5 and 4 hold $(+1, 0)$, value $+2$: select $+2M$ at position 4.

The table gives the same digits straight from the bits. Bits 1, 0 and the implied bit read 100, which selects $-2M$; bits 3, 2, 1 read 101, which selects $-M$; bits 5, 4, 3 read 011, which selects $+2M$. Check the value: $2 \cdot 16 - 1 \cdot 4 - 2 \cdot 1 = 26$. The recoded multiplier has three nonzero digits.

![The multiplier 011010 in six cells, bit 5 on the left, with a dashed cell for the implied 0 on the right of bit 0. Under each bit is its Booth digit: +1, 0, -1, +1, -1, 0. Three overlapping brackets below read the triplets 100 at position 0 (select -2M), 101 at position 2 (select -M) and 011 at position 4 (select +2M); neighbouring brackets share one bit. The check line reads +2·16 - 1·4 - 2·1 = 26.](figures/bitpair-triplets.svg)

*Figure 1. Bit-pair recoding of 011010. Each triplet overlaps its neighbour by one bit and selects one multiple.*

**The multiples.** Let $M = 101101$. Bit 5 weighs $-32$, so $M = -32 + 8 + 4 + 1 = -19$. Six bits hold the values $-32$ to $31$, but $\pm 2M$ reaches $\pm 38$, so each multiple is formed in 7 bits:

- $M$, sign-extended by one bit: $1101101$, which is $-19$.
- $-M$: invert $1101101$ to get $0010010$, then add 1 to get $0010011$, which is $+19$.
- $2M$: shift $M$ left by one bit, $1011010$, which is $-64 + 16 + 8 + 2 = -38$.
- $-2M$: shift $-M$ left by one bit, $0100110$, which is $+38$.

**The summands.** Each selected multiple is shifted to its position and sign-extended to 12 bits, the width of a 6-bit by 6-bit product:

| Position | Multiple | Value | 12-bit row |
|:--:|:--:|--:|:--|
| 0 | $-2M$ | $+38$ | `0000 0010 0110` |
| 2 | $-M$, shifted 2 | $+76$ | `0000 0100 1100` |
| 4 | $+2M$, shifted 4 | $-608$ | `1101 1010 0000` |
| | sum | $-494$ | `1110 0001 0010` |

The first two rows are positive and are extended with 0s. The third, $-38$ shifted left 4 places, is $-608$ and is extended with 1s. The sum $38 + 76 - 608 = -494$ equals $-19 \times 26$. An array adds 6 rows for a 6-bit multiplier (3 of them nonzero here), Booth gives 4 nonzero digits, and bit-pair recoding needs only 3 rows whatever the multiplier.

The program below does the same thing in C. `bit` reads multiplier bits, returns the implied 0 for position $-1$ and repeats the sign bit above the top, and `bitpair` walks the positions $0, 2, 4, \dots$, looks the triplet up in the table and adds the shifted multiple.

```c id="bitpair-core"
/* multiple of M chosen by the triplet q(i+1) q(i) q(i-1) */
static const int MULT[8] = {0, 1, 1, 2, -2, -1, -1, 0};

/* bit j of the n-bit pattern q, sign-extended above
   bit n-1; the implied bit right of bit 0 is 0 */
static int bit(unsigned q, int j, int n) {
    if (j < 0) return 0;
    return (q >> (j < n ? j : n - 1)) & 1;
}

static long bitpair(long m, unsigned q, int n) {
    long sum = 0;
    for (int i = 0; i < n; i += 2) {
        int t = bit(q, i + 1, n) << 2 | bit(q, i, n) << 1
              | bit(q, i - 1, n);
        int d = MULT[t];
        printf("  position %d: %d%d%d selects %+dM\n",
               i, t >> 2, (t >> 1) & 1, t & 1, d);
        sum += d * m * (1L << i);   /* shifted multiple */
    }
    return sum;
}
```

<details><summary>Full program</summary>

```c title="bitpair.c"
#include <stdio.h>

/* multiple of M chosen by the triplet q(i+1) q(i) q(i-1) */
static const int MULT[8] = {0, 1, 1, 2, -2, -1, -1, 0};

/* bit j of the n-bit pattern q, sign-extended above
   bit n-1; the implied bit right of bit 0 is 0 */
static int bit(unsigned q, int j, int n) {
    if (j < 0) return 0;
    return (q >> (j < n ? j : n - 1)) & 1;
}

static long bitpair(long m, unsigned q, int n) {
    long sum = 0;
    for (int i = 0; i < n; i += 2) {
        int t = bit(q, i + 1, n) << 2 | bit(q, i, n) << 1
              | bit(q, i - 1, n);
        int d = MULT[t];
        printf("  position %d: %d%d%d selects %+dM\n",
               i, t >> 2, (t >> 1) & 1, t & 1, d);
        sum += d * m * (1L << i);   /* shifted multiple */
    }
    return sum;
}

static long value(unsigned q, int n) {
    return bit(q, n - 1, n) ? (long)q - (1L << n) : (long)q;
}

static void bits(long p, int w) {
    unsigned long u = (unsigned long)p & ((1UL << w) - 1);
    for (int j = w - 1; j >= 0; j--)
        printf("%lu%s", (u >> j) & 1, j % 4 == 0 && j ? " " : "");
    printf("\n");
}

int main(void) {
    struct { long m; unsigned q; int n; } ex[] = {
        {-19, 0x1A, 6}, {13, 0x2A, 6}, {13, 0x1A, 5}, {29, 0x55, 8}};
    for (int k = 0; k < 4; k++) {
        long q = value(ex[k].q, ex[k].n);
        printf("%ld x %ld, %d-bit multiplier\n", ex[k].m, q, ex[k].n);
        long p = bitpair(ex[k].m, ex[k].q, ex[k].n);
        printf("  sum %ld, C's * gives %ld, bits ", p, ex[k].m * q);
        bits(p, 2 * ex[k].n);
    }
    return 0;
}
```

</details>

The full program runs four multiplications and compares each sum with C's `*` operator, which uses the processor's multiply instruction. The first is this section's example, and the others appear in the problems and the next section:

```text output-of="bitpair"
-19 x 26, 6-bit multiplier
  position 0: 100 selects -2M
  position 2: 101 selects -1M
  position 4: 011 selects +2M
  sum -494, C's * gives -494, bits 1110 0001 0010
13 x -22, 6-bit multiplier
  position 0: 100 selects -2M
  position 2: 101 selects -1M
  position 4: 101 selects -1M
  sum -286, C's * gives -286, bits 1110 1110 0010
13 x -6, 5-bit multiplier
  position 0: 100 selects -2M
  position 2: 101 selects -1M
  position 4: 111 selects +0M
  sum -78, C's * gives -78, bits 11 1011 0010
29 x 85, 8-bit multiplier
  position 0: 010 selects +1M
  position 2: 010 selects +1M
  position 4: 010 selects +1M
  position 6: 010 selects +1M
  sum 2465, C's * gives 2465, bits 0000 1001 1010 0001
```

Arkitek's multiplier lab runs the same recoding as a sequential radix-4 multiplier: each step adds one selected multiple and shifts the partial product right by two bits, so the 6-bit example takes 3 steps and 3 additions.

<ArkitekReplay input="verify/arkitek/bitpair-19x26.json" label="Replay −19 × 26 with bit-pair recoding in Arkitek" />

**Problem.** Let $M = +13$ and $Q = 101010$ ($-22$), both 6 bits. (a) How many summands does Booth recoding give? (b) How many does bit-pair recoding give? (c) Form the bit-pair summands and add them to get the 12-bit product.

> [!SOLUTION] Show solution
>
> 1. The bits of $Q$ change at every position, so its Booth digits, bit 5 down to bit 0, are $-1, +1, -1, +1, -1, 0$. That is **5 summands**, more than the 3 ones in $Q$.
> 2. Read the triplets with the implied 0. Position 0: bits 1, 0, $-1$ read 100, giving $-2M$. Position 2: bits 3, 2, 1 read 101, giving $-M$. Position 4: bits 5, 4, 3 read 101, giving $-M$. That is **3 summands**, and
>
>    $$
>    -1 \cdot 16 - 1 \cdot 4 - 2 = -22.
>    $$
>
> 3. $2M = 011010$ (shift left) and $-2M = 100110$ (its two's complement), so no multiple needs an adder. The rows are $-26$ at position 0, $-13 \cdot 4 = -52$ at position 2 and $-13 \cdot 16 = -208$ at position 4. All three are negative, so all are extended with 1s:
>
>    $$
>    \begin{aligned}
>    &\texttt{1111 1110 0110}\\
>    {}+{}&\texttt{1111 1100 1100}\\
>    {}+{}&\texttt{1111 0011 0000}\\
>    {}={}&\texttt{1110 1110 0010}.
>    \end{aligned}
>    $$
>
> 4. The sum is $-26 - 52 - 208 = -286 = 13 \times (-22)$. Two traps: cutting the multiplier into pairs without the overlapping bit, and shifting the rows by 1, 2, 3 places instead of 0, 2, 4.

## At most n/2 summands {#n-over-2}

Booth recoding has [a bad case](/multiplication-and-booth#booth-worst-case). The 8-bit multiplier $01010101$ ($85$) changes value at every bit, so all 8 of its Booth digits are nonzero: $+1, -1, +1, -1, +1, -1, +1, -1$. Plain shift-and-add would need only 4 summands, one per 1 bit, so Booth does twice the work.

Bit-pair recoding repairs this. Every pair is $(+1, -1)$, which equals $(0, +1)$, so each of the 4 triplets reads 010 and selects $+M$. With $M = 29$, the 4 summands add up to $29 \times 85 = 2465$, as the last block of the program output shows.

<ArkitekReplay input="verify/arkitek/worst-booth2-85.json" label="Replay 29 × 85 with radix-2 Booth in Arkitek" />

<ArkitekReplay input="verify/arkitek/worst-bitpair-85.json" label="Replay 29 × 85 with bit-pair recoding in Arkitek" />

Arkitek's radix-2 Booth run makes 8 additions for this multiplier, and its radix-4 run makes 4.

The guarantee holds for every multiplier. An $n$-bit multiplier with $n$ even has $n/2$ triplets, and each selects at most one summand, so there are never more than $n/2$ summands, whether the multiplier is positive or negative. For odd $n$ the multiplier is first sign-extended by one bit, which gives $\lceil n/2 \rceil$ triplets. For 32-bit operands that means at most 16 summands, against up to 32 with Booth alone. An array or a tree pays for every row it has, zero or not, so its cost is set by the row count; a sequential multiplier can skip zero digits, so its time is set by the number of nonzero summands.

**Problem.** Multiply $M = +13$ by the 5-bit multiplier $Q = 11010$ ($-6$) with bit-pair recoding. How many triplets are there, and how many of them select a nonzero multiple?

> [!SOLUTION] Show solution
>
> 1. Five is odd, so sign-extend $Q$ by one bit to $111010$, which is still $-6$. There are $\lceil 5/2 \rceil = 3$ triplets.
> 2. Position 0 reads 100 and selects $-2M = -26$. Position 2 reads 101 and selects $-M$, shifted to $-52$. Position 4 reads the sign copy, $q_4$ and $q_3$: 111, which selects 0.
> 3. The 10-bit rows are $\texttt{11111 00110}$, $\texttt{11110 01100}$ and all zeros, and their sum is
>
>    $$
>    -26 - 52 + 0 = -78 = 13 \times (-6),
>    $$
>
>    which is $\texttt{11 1011 0010}$ in 10 bits.
> 4. So there are 3 triplets, and 2 of them select a nonzero multiple. Hardware wired for 3 summands still has the third row; it just carries zeros.

> [!DEEPER] Going deeper: why not three bits at a time?
>
> Recoding three Booth digits at once (radix-8 Booth) reads four bits per group and gives about $n/3$ summands, 11 for 32 bits. The digit values are then $-4$ to $+4$, so the multiples include $\pm 3M$. $2M$ and $4M$ are shifts, but $3M = 2M + M$ needs a real carry-propagate addition before any summand can be formed. That extra adder, the **hard multiple**, sits in front of the whole tree, and in most designs it costs more time than the saved summands win back. Radix-4 needs no such adder, which is why it is the common choice.

<Quiz id="q2" />

<Quiz id="q3" />

> [!ARKITEK] Practice in Arkitek
> - [Modified Booth: radix 4](arkitek:topic/mul-booth4) steps through the triplet table on your own operands.
> - [Recode for radix 4](arkitek:exercise/mul8-x-recode4) asks for the radix-4 digits of a multiplier and checks them.
> - [Steps of radix 4](arkitek:exercise/mul8-x-booth4-steps) asks how many steps a radix-4 multiplier takes.
> - [The hard multiple](arkitek:exercise/mul8-x-booth8-3m) asks which multiple radix 8 cannot get by shifting.

## Carry-save addition {#carry-save-addition}

Bit-pair recoding reduces the number of summands. The second idea speeds up adding them. A full adder takes three bits $x$, $y$, $z$ of the same weight and produces a sum bit $s$ and a carry bit $c$ of twice that weight:

$$
x + y + z = s + 2c.
$$

Three bits go in and two come out, so a full adder is also called a **3-2 reducer**.

Now add three numbers, $x = 25$, $y = 14$ and $z = 19$, by placing one full adder in every column and connecting none of them to each other. Column 4 holds the bits 1, 0 and 1, whose total is 2, so its sum bit is 0 and its carry bit is 1, with the weight of column 5. Every column does the same at the same time. The sum bits form a vector $S = 000100 = 4$ and the carry bits, each moved one column left, form a vector $C = 110110 = 54$. Finally $S + C = 4 + 54 = 58 = 25 + 14 + 19$.

![Three five-bit numbers in columns 4 to 0: 25 is 11001, 14 is 01110 and 19 is 10011. Under each column is one full adder, with no connection between the adders. Sum bits go straight down into S = 000100 = 4 and carry bits go one column left into C = 110110 = 54. Column 4 is highlighted: bits 1, 0, 1 give sum 0 and carry 1. Bottom line: S + C = 4 + 54 = 58.](figures/csa-row.svg)

*Figure 2. A carry-save adder is a row of unconnected full adders. Three numbers become two in one full-adder delay.*

No carry travels from column to column, so $S$ and $C$ are ready after **one full-adder delay** whatever the width. This row of full adders is a **carry-save adder** (CSA): it takes three numbers and returns two, $S$ and $C$, and the carries are saved for a later step instead of being propagated. The carries ripple only in the last step, when an ordinary adder adds $S$ and $C$.

In C, a whole CSA is two lines. Bit $k$ of `x ^ y ^ z` is the sum bit of column $k$, and the majority of the three bits is its carry, shifted one place left:

```c title="csa.c"
#include <stdio.h>

/* one carry-save adder: x + y + z == *s + *c */
static void csa(unsigned x, unsigned y, unsigned z,
                unsigned *s, unsigned *c) {
    *s = x ^ y ^ z;                          /* sum bits */
    *c = ((x & y) | (x & z) | (y & z)) << 1; /* carries */
}

int main(void) {
    unsigned s, c, m = 57, q = 55, r[6];
    unsigned s1, c1, s2, c2, s3, c3, s4, c4;
    csa(25, 14, 19, &s, &c);
    printf("S = %u, C = %u, S + C = %u\n", s, c, s + c);
    for (int j = 0; j < 6; j++)      /* M shifted j places */
        r[j] = ((q >> j) & 1) ? m << j : 0;
    csa(r[0], r[1], r[2], &s1, &c1); /* level 1 */
    csa(r[3], r[4], r[5], &s2, &c2);
    csa(s1, c1, s2, &s3, &c3);       /* level 2 */
    csa(s3, c3, c2, &s4, &c4);       /* level 3 */
    printf("S1 %u C1 %u S2 %u C2 %u\n", s1, c1, s2, c2);
    printf("S3 %u C3 %u\n", s3, c3);
    printf("S4 %u C4 %u\n", s4, c4);
    printf("S4 + C4 = %u = %u\n", s4 + c4, m * q);
}
```

The first line of output is the example above. The rest belongs to the tree in the section after next.

```text output-of="csa.c"
S = 4, C = 54, S + C = 58
S1 175 C1 224 S2 1200 C2 1536
S3 1279 C3 320
S4 959 C4 2176
S4 + C4 = 3135 = 3135
```

<Quiz id="q4" />

## Carry-save rows in an array multiplier {#carry-save-array}

The array multiplier from [Multiplication and the Booth algorithm](/multiplication-and-booth#array) is built from rows of full adders, and each row is a ripple-carry adder: it adds the next summand to the running total, and its own carries must ripple before the row's result is complete.

The same hardware can be wired in carry-save form. The carries of each row are passed to the next row, one position to the left, instead of along the row. Every row except the last is then a CSA whose $S$ and $C$ outputs are ready one full-adder delay after its inputs, and only the last row is a ripple-carry adder that adds the final $S$ and $C$. This shortens the delay somewhat. The rows still work one after another, though: $k$ summands still pass through about $k$ rows. For long operands the summands should be added in a tree.

## A carry-save tree: 57 × 55 {#csa-tree}

Take the 6-bit unsigned numbers $M = 111001 = 57$ and $Q = 110111 = 55$. Summand $j$ is $M$ shifted $j$ places if $q_j = 1$, and 0 if $q_j = 0$. Since $q_3 = 0$, summand D is zero:

| Summand | A | B | C | D | E | F |
|:--|--:|--:|--:|--:|--:|--:|
| Shift | 0 | 1 | 2 | 3 | 4 | 5 |
| Value | 57 | 114 | 228 | 0 | 912 | 1824 |

A tree takes the summands in groups of three and gives each group a CSA.

1. **Level 1.** A, B and C go into one CSA and D, E and F into another, and both work at the same time. In column 5, A, B and C all have a 1, so the total is 3, the sum bit is 1 and a carry goes to column 6. The first CSA gives $S_1 = 175$ and $C_1 = 224$; as a check, $175 + 224 = 399 = 57 + 114 + 228$. The second gives $S_2 = 1200$ and $C_2 = 1536$. D is all zeros, but its full adders are still there, because the wiring cannot depend on $Q$.
2. **Level 2.** $S_1$, $C_1$ and $S_2$ go into one CSA, which gives $S_3 = 1279$ and $C_3 = 320$. $C_2$ has no partner yet and waits.
3. **Level 3.** $S_3$, $C_3$ and $C_2$ give $S_4 = 959$ and $C_4 = 2176$.
4. **Final addition.** Only two vectors remain, and a carry-lookahead adder adds them: $959 + 2176 = 3135 = 110000111111_2$, which is $57 \times 55$.

![Six summands at the top: A 57, B 114, C 228, D 0, E 912, F 1824. Level 1 has two carry-save adders working in parallel: A, B, C give S1 175 and C1 224; D, E, F give S2 1200 and C2 1536. Level 2: S1, C1, S2 give S3 1279 and C3 320, while C2 passes down on a dashed line. Level 3: S3, C3, C2 give S4 959 and C4 2176. A carry-lookahead adder adds them: 959 + 2176 = 3135.](figures/csa-tree.svg)

*Figure 3. A CSA tree for six summands. Three levels of one full-adder delay each, then one fast addition.*

Reaching $S_4$ and $C_4$ took three full-adder delays, and one fast addition, as in [the carry-lookahead chapter](/computer-arithmetic-from-fast-adders-to-floating-point#two-level-16), finishes the product. The structure was proposed by C. S. Wallace in 1964 and is called a **Wallace tree**, or CSA tree. The C program of the previous section builds the same four CSAs and prints the same vectors.

Arkitek's Wallace tree works on single bits, column by column, so its intermediate rows differ from the vectors above. It also needs 3 reduction stages for this product, using 16 full adders and 9 half adders, and it ends with the same 3135.

<ArkitekReplay input="verify/arkitek/wallace-57x55.json" label="Replay the Wallace tree for 57 × 55 in Arkitek" />

> [!DEEPER] Going deeper: Wallace and Dadda trees in dot diagrams
>
> Designers usually draw a multiplier's summands as a **dot diagram**: one dot per partial-product bit, aligned by column. Column $k$ of an $n \times n$ product holds up to $n$ dots, so the columns form a parallelogram rather than full rows. Wallace's method reduces every column as early as possible, with full adders on groups of three dots and half adders on pairs. L. Dadda's method (1965) reduces each stage only to the next height in the sequence $2, 3, 4, 6, 9, 13, 19, 28, \dots$, which needs the same number of stages and fewer adders. For $57 \times 55$, Arkitek's Dadda tree also takes 3 stages but uses 15 full adders and 5 half adders. The sequence is the one derived in the next section: each term is the most summands one more level can bring down to the previous term.

## How many levels a tree needs {#tree-levels}

Each level takes every complete group of three summands and turns it into two vectors. The one or two summands left over wait for the next level unchanged. With $k$ summands, one level leaves

$$
2\lfloor k/3 \rfloor + (k \bmod 3).
$$

For the 6 summands above this gives $6 \to 4 \to 3 \to 2$, three levels, as in Figure 3. For 16 summands, the first level has 5 full groups and 1 left over, which leaves $10 + 1 = 11$; the next has 3 groups and 2 left over, which leaves $6 + 2 = 8$. The whole sequences:

| Summands $k$ | Counts after each level | 3-2 levels |
|--:|:--|--:|
| 6 | 4, 3, 2 | 3 |
| 9 | 6, 4, 3, 2 | 4 |
| 12 | 8, 6, 4, 3, 2 | 5 |
| 16 | 11, 8, 6, 4, 3, 2 | 6 |
| 32 | 22, 15, 10, 7, 5, 4, 3, 2 | 8 |

**An approximate formula.** Each level keeps about two thirds of the summands, so $L$ levels bring $k$ down to 2 when $k\,(2/3)^L \approx 2$:

$$
\begin{aligned}
L &\approx \log_{3/2}(k/2)\\
&= \frac{\log_2 k - 1}{\log_2 3 - 1}\\
&\approx 1.7\log_2 k - 1.7.
\end{aligned}
$$

For $k = 32$ the formula gives 6.8, and the true count is 8; for $k = 12$ it gives 4.4, and the true count is 5. It is exact only when every level has a multiple of three summands. The level count grows with $\log k$, and that is the formula's real message; for an actual design, count level by level.

**Running it backwards.** Which $k$ can $L$ levels handle? If a level leaves $k'$ vectors, the most it can have received is $3k'/2$ for even $k'$, and $3(k'-1)/2 + 1$ for odd $k'$, where the extra summand waited. Starting from 2 this gives $3, 4, 6, 9, 13, 19, 28, 42$ for $L = 1$ to $8$. So 6 levels handle at most 19 summands, and 20 summands need a seventh level.

<details><summary>Full program: level counts</summary>

The program computes both tables, including the 4-2 levels of the next section:

```c title="levels.c"
#include <stdio.h>

/* one level of 3-2 reducers: full groups of 3 become 2, the rest wait */
static int level3(int k) { return 2 * (k / 3) + k % 3; }

/* one level of 4-2 reducers; a leftover 3 goes through one full adder */
static int level4(int k) { return 2 * (k / 4) + (k % 4 == 3 ? 2 : k % 4); }

int main(void) {
    int ks[] = {6, 9, 12, 16, 32};
    for (int i = 0; i < 5; i++) {
        int k = ks[i], l3 = 0, l4 = 0;
        printf("%2d:", k);
        for (int x = k; x > 2; l3++) {
            x = level3(x);
            printf(" %d", x);
        }
        for (int x = k; x > 2; l4++)
            x = level4(x);
        printf("  (3-2 levels %d, 4-2 levels %d)\n", l3, l4);
    }
    int most = 2;            /* most summands that L levels bring to 2 */
    for (int L = 1; L <= 8; L++) {
        most = 3 * (most / 2) + most % 2;
        printf("%d levels: up to %d summands\n", L, most);
    }
    return 0;
}
```

```text output-of="levels.c"
 6: 4 3 2  (3-2 levels 3, 4-2 levels 2)
 9: 6 4 3 2  (3-2 levels 4, 4-2 levels 3)
12: 8 6 4 3 2  (3-2 levels 5, 4-2 levels 3)
16: 11 8 6 4 3 2  (3-2 levels 6, 4-2 levels 3)
32: 22 15 10 7 5 4 3 2  (3-2 levels 8, 4-2 levels 4)
1 levels: up to 3 summands
2 levels: up to 4 summands
3 levels: up to 6 summands
4 levels: up to 9 summands
5 levels: up to 13 summands
6 levels: up to 19 summands
7 levels: up to 28 summands
8 levels: up to 42 summands
```

</details>

**Problem.** (a) How many 3-2 levels reduce 12 summands to 2, and what does the approximate formula say? (b) A design has room for only 6 levels of 3-2 reducers. What is the largest number of summands it can take, and how wide can the operands be if bit-pair recoding produces the summands?

> [!SOLUTION] Show solution
>
> 1. With 12 summands, level 1 has 4 groups and leaves 8. Level 2 has 2 groups and 2 left over and leaves 6. Then $6 \to 4 \to 3 \to 2$, so the count is **5 levels**.
> 2. The formula gives
>
>    $$
>    1.7\log_2 12 - 1.7 \approx 4.4.
>    $$
>
>    Rounding it down to 4 would be wrong; the formula is only an estimate.
> 3. Work backwards from 2: $2 \to 3 \to 4 \to 6 \to 9 \to 13 \to 19$. Six levels take at most **19 summands**.
> 4. Bit-pair recoding of an $n$-bit multiplier gives $n/2$ summands, and the negation bit of the last row (see [signed summands](#signed-summands)) makes the tallest column $n/2 + 1$ bits high. So $n/2 + 1 \le 19$, and the operands can be up to **36 bits** wide. Ignoring that bit would suggest 38 bits, but 38-bit operands give a column of 20 bits, which needs a seventh level.

<Quiz id="q5" />

## The 4-2 reducer {#four-two-reducer}

A 3-2 tree is irregular: the leftovers and waiting vectors, such as $C_2$ in Figure 3, make the wiring differ from level to level. A **4-2 reducer** takes four summands and returns two, so each level halves the count and the tree is binary.

A 4-2 cell for one column takes the four bits $w, x, y, z$ of that column. Their total can be 4, which a sum bit $s$ and a carry bit $c$ alone cannot represent (they reach 3 at most). So the cell has a side carry: it sends $c_{out}$ to the cell of the next column on the left and receives $c_{in}$ from the cell on its right. Both $c$ and $c_{out}$ have twice the weight of the column, and the five inputs satisfy

$$
\begin{aligned}
&w + x + y + z + c_{in}\\
&\quad= s + 2(c + c_{out}).
\end{aligned}
$$

Many cell designs satisfy this equation. A common rule is that $c_{out} = 1$ when two or more of $w, x, y, z$ are 1. Then $s$ and $c$ take whatever is left:

- $wxyz = 0101$: two 1s, so $c_{out} = 1$. With $c_{in} = 0$ the total is 2, so $s = 0$ and $c = 0$.
- $wxyz = 1101$ with $c_{in} = 1$: the total is 4, $c_{out} = 1$, and the remaining 2 gives $s = 0$ and $c = 1$.

![Two 4-2 cells side by side, column i+1 on the left and column i on the right. Each cell takes w, x, y, z from above and sends s and c down. A side carry cin enters each cell from the right, and cout leaves to the left; the cout of column i is the cin of column i+1. Below: w + x + y + z + cin = s + 2(c + cout), and cout = 1 when two or more of w, x, y, z are 1.](figures/four-two-reducer.svg)

*Figure 4. Neighbouring 4-2 cells. The side carry moves one column and stops, because cout does not depend on cin.*

The important property is that $c_{out}$ depends only on $w, x, y, z$ and never on $c_{in}$. The side carry therefore moves one column and stops, and nothing ripples along the row, so a level of 4-2 cells works in constant time like a level of full adders.

With 4-2 reducers, $k$ summands need about $\log_2 k - 1$ levels: 32 summands go $32 \to 16 \to 8 \to 4 \to 2$ in 4 levels, where 3-2 reducers need 8. When $k$ is not a power of 2, the leftovers pass down, as in the 3-2 tree. The main gain is the regular structure, which is easier to lay out on a chip than the irregular 3-2 tree.

> [!DEEPER] Going deeper: a 4-2 level is not one full-adder delay
>
> Halving the level count does not halve the delay. A 4-2 cell is often built from two full adders: the first adds $w, x, y$ and emits $c_{out}$ (its carry), and the second adds the first one's sum, $z$ and $c_{in}$. Built that way it has the delay of two full adders, the same as the two 3-2 levels it replaces. Cells designed at the gate level do better, roughly one and a half full-adder delays, and the regular wiring shortens the long wires of a large tree. When an interviewer asks whether 4 levels of 4-2 cells are twice as fast as 8 levels of full adders, the answer is no; the gain is a moderate speed-up plus a much simpler layout.

<Quiz id="q6" />

> [!ARKITEK] Practice in Arkitek
> - [Carry-save addition: 3:2 and 4:2](arkitek:topic/add-csa) reduces a set of numbers layer by layer with 3:2 counters or 4:2 compressors, whichever you choose.
> - [Wallace and Dadda trees](arkitek:topic/mul-tree) reduces the dot diagram of a product stage by stage, with the tree and the operands you pick.
> - [One Wallace stage at 4 bits](arkitek:exercise/mul8-x-dot-wallace4) asks for the column heights after the first stage of a 4 × 4 tree and the adders it uses.
> - [Dadda's targets](arkitek:exercise/mul8-x-dadda-targets) asks for the stage heights that Dadda's rule allows below a column of 13 dots.

## Signed summands in a tree {#signed-summands}

With bit-pair recoding some summands are negative, as $-608$ was in the worked example. A CSA adds bit vectors of one fixed width, so every summand must be **sign-extended** to the full product width before it enters the tree; otherwise the missing 1s on the left of a negative row are simply lost. In the $-19 \times 26$ example the third row was extended with 1s to 12 bits, and the sum came out right only because of that.

There is one subtle case. All multiples fit in $n + 1$ bits except $-2M$ when $M$ is the most negative number: for $n = 6$ and $M = -32$, $-2M = +64$, which does not fit in 7 bits. Hardware avoids the problem by never forming $-2M$ or $-M$ as a finished number. It inverts the bits of $2M$ or $M$, sign-extends the inverted row, and adds the missing 1 as one extra bit in the row's lowest column. Since inverting a sign-extended number is the same as sign-extending the inverted one, this gives the right value for every $M$.

These negation bits are almost free. Row $j$ starts at column $2j$, which only rows $0$ to $j$ reach, so its extra 1 fills a gap there. The last row is the exception: all $k$ rows reach its lowest column, which therefore holds $k + 1$ bits, and the tree must reduce a column one bit taller than the number of summands. Unsigned operands need a sign bit of 0, so they are zero-extended first and give $n/2 + 1$ rows.

> [!DEEPER] Going deeper: removing the long sign extensions
>
> Copying sign bits across the full width wastes adders: with 16 summands, the left part of the tree would add long columns of copies. Designers use the identity
>
> $$
> -s\,2^p = (1 - s)\,2^p - 2^p
> $$
>
> for a row whose sign bit $s$ sits at position $p$. The row keeps its own width, its sign bit is replaced by its complement $\bar s$, and the constant $-2^p$ is set aside. The constants of all rows add up to one fixed number that is computed in advance and added as one extra constant row, or folded into the first rows. The Baugh–Wooley array multiplier applies the same idea to signed operands without recoding.

## Comparing multiplier delays {#delay-comparison}

The two ideas combine. Bit-pair recoding turns $n$ summands into $n/2$; a reduction tree of 3-2 or 4-2 reducers brings them down to two vectors in a number of levels that grows like $\log k$, each level one adder delay; and a carry-lookahead adder adds the two vectors into the product.

To compare the designs for a 32-bit by 32-bit multiplier, use the counting of the adder chapter: a full adder costs 2 gate delays, an AND gate 1, and the [64-bit three-level carry-lookahead adder](/computer-arithmetic-from-fast-adders-to-floating-point#three-level-64) delivers its top sum bit $s_{63}$ after 12 gate delays.

- **Ripple-carry array.** The critical path of [the array multiplier](/multiplication-and-booth#array-delay) is $6(n-1) - 1$ gate delays, so 185 for $n = 32$.
- **3-2 tree on all 32 summands.** One AND gate forms the summand bits, 8 levels cost 2 each, and the CLA adds 12: $1 + 8 \cdot 2 + 12 = 29$ gate delays.
- **Bit-pair recoding, then a 3-2 tree on 16 summands.** The last row's negation bit makes the tallest column 17 bits high, which still takes six levels, and with the CLA that gives $6 \cdot 2 + 12 = 24$ gate delays, plus a few gate delays for the multiplexers that select $0$, $\pm M$ or $\pm 2M$ in place of the AND gates.

![Three horizontal bars on one scale in gate delays: the ripple-carry array is 185, the 3-2 tree on 32 summands is 29 (1 AND + 8 levels × 2 + 12 CLA), and bit pairs followed by a 3-2 tree on 16 summands is 24 (6 levels × 2 + 12 CLA, plus selection).](figures/delay-bars.svg)

*Figure 5. Gate delays of three 32 × 32 multipliers. The tree designs are about six to eight times faster than the array.*

The tree alone does most of the work, and recoding trims two more levels. Recoding also roughly halves the number of full adders in the tree, since every CSA removes one summand and the tree needs $k - 2$ CSAs for $k$ summands, which saves area and power even where it saves little time. Designers of high-performance processors combine the three ideas, recoding, a reduction tree and a fast final adder, in whatever mix suits their delay and area budget.

**Problem.** For the 6-bit by 6-bit multiplier of the CSA tree example, compare the ripple-carry array with the CSA tree. Use a two-level 16-bit carry-lookahead adder for the 12-bit final addition; its top sum bit is ready after 8 gate delays.

> [!SOLUTION] Show solution
>
> 1. The array's critical path is
>
>    $$
>    6(6 - 1) - 1 = 29
>    $$
>
>    gate delays.
> 2. The tree needs one AND delay for the summand bits, three CSA levels of 2 gate delays each and the final adder:
>
>    $$
>    1 + 3 \cdot 2 + 8 = 15.
>    $$
>
> 3. Even at 6 bits the tree is almost twice as fast, and the gap widens with $n$, since the array grows linearly and the tree logarithmically apart from its final adder.

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [Baugh–Wooley: signed partial products](arkitek:topic/mul-baugh) complements the partial products that involve one sign bit and adds two constant 1s, so a signed array adds only bits.
> - [Fixed point, and choosing a multiplier](arkitek:lesson/mul8-fixed) first multiplies fixed-point numbers, then compares the tree, array and sequential multipliers by delay and gate count.
> - [Carry-save rows](arkitek:exercise/mul8-x-array-rows) asks how many carry-save rows an array multiplier has.

## The multiply instruction on a real processor {#multiply-instruction}

A program reaches this hardware through the multiply instructions of [the previous chapter](/multiplication-and-booth#real-products): RISC-V's `mul` for the low half of the product and `mulh`, `mulhu` or `mulhsu` for the high half, or classic MIPS's `mult` into HI and LO. Either way, the instruction hands the hardware two 32-bit operands, and a recoded tree produces the product.

> [!REALRUN] On a real machine
>
> How long does a multiply take on a current core? The program below times a chain of 400 million 64-bit multiplies in which each multiply waits for the previous one, so the time per step is the multiply's latency, and compares it with the same chain of additions. On an Intel Core i9-13900K (gcc, optimised build):
>
> ```text output-of="mulchain"
> multiply chain: 0.53 ns per step
> add chain:      0.17 ns per step
> ratio 3.1
> (x = 18426497509653860353, y = 1200000001)
> ```
>
> An addition takes one cycle, and 0.17 ns is one cycle of a core running near 6 GHz. A 64-bit multiply therefore completes in about 3 cycles. A sequential shift-and-add multiplier would need 64 steps for the same operands; only recoding and a carry-save tree make 3 cycles possible.

<details><summary>Full program: the multiply chain</summary>

```c title="mulchain.c"
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <time.h>

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

int main(int argc, char **argv) {
    (void)argv;
    unsigned long n = 400000000, x = 1, y = 1;
    unsigned long k = (unsigned long)argc + 2;  /* unknown to the compiler */
    double t0 = now();
    for (unsigned long i = 0; i < n; i++) {
        x = x * k;                    /* waits for the previous multiply */
        __asm__ __volatile__("" : "+r"(x));
    }
    double t1 = now();
    for (unsigned long i = 0; i < n; i++) {
        y = y + k;                    /* waits for the previous add */
        __asm__ __volatile__("" : "+r"(y));
    }
    double t2 = now();
    printf("multiply chain: %.2f ns per step\n", (t1 - t0) / n * 1e9);
    printf("add chain:      %.2f ns per step\n", (t2 - t1) / n * 1e9);
    printf("ratio %.1f\n", (t1 - t0) / (t2 - t1));
    printf("(x = %lu, y = %lu)\n", x, y);
    return 0;
}
```

The empty `__asm__` statement tells the compiler that `x` may have changed, which stops it from replacing the chain of additions by a single multiplication. `k` comes from the argument count so that the compiler cannot turn the multiply into shifts.

</details>

Because the levels of a tree are separate stages of logic, registers can be placed between them, and the multiplier becomes a short pipeline that accepts a new multiply every cycle even though each one takes three. How a pipeline copes with an execution unit that needs several cycles is the subject of [Exceptions, multicycle operations and deeper pipelines](/exceptions-and-long-latency-pipelines#multicycle).

**A last exercise.** A designer must multiply 64-bit operands with bit-pair recoding and 4-2 reducers. How many summands enter the tree, and how many levels does it need before the final addition? (Answer: 32 summands. With the last row's negation bit the tallest column holds 33 bits, so $33 \to 17 \to 9 \to 5 \to 3 \to 2$ takes 5 levels, the last one only full adders. Counting summands alone would give $\log_2 32 - 1 = 4$.) [Integer division](/integer-division) turns to the operation that resists these tricks, because each quotient bit depends on the remainder left by the one before. Its fast form, [SRT division](/integer-division#srt), still borrows two ideas from this chapter: a redundant digit set, as in Booth recoding, and a remainder kept in carry-save form.
