---
title: "Computer Arithmetic I: Adders, Subtraction, Overflow and Carry Lookahead"
slug: "computer-arithmetic-from-fast-adders-to-floating-point"
date: "2026-02-12T02:41:26.215Z"
updated: "2026-12-13"
description: "How a processor adds and subtracts: the full adder, the ripple-carry adder and its delay, one XOR gate for signed overflow, and carry lookahead in one, two and three levels, with every delay counted in gate delays."
tags: ["computer-architecture", "computer-arithmetic", "adder", "carry-lookahead", "overflow", "alu"]
series: "coa"
series_order: 35
teaches: ["full-adder", "ripple-carry-delay", "add-sub-unit-with-xor", "overflow-from-carries", "generate-propagate", "carry-lookahead-4-bit", "block-generate-propagate", "two-level-16-bit-cla", "three-level-64-bit-cla", "gate-delay-counting"]
mentions: ["half-adder", "fan-in", "twos-complement", "overflow-rule", "condition-codes", "risc-v-overflow-check", "mips-add-vs-addu", "carry-select-adder", "parallel-prefix-adder", "alu"]
prerequisites: ["numbers-in-a-computer", "signed-number-arithmetic", "instruction-execution-and-the-datapath"]
merged_from: ["computer-arithmetic-from-fast-adders-to-floating-point"]
---

Every `add`, `sub`, address calculation and branch comparison in a RISC-V processor passes through the adder inside the ALU, so the clock period can be no shorter than the time that adder takes. This chapter builds the adder from logic gates, counts how long it takes, turns it into a subtractor with a row of XOR gates, detects signed overflow with one more XOR gate, and then makes it fast. A plain 64-bit adder needs 128 gate delays; with three levels of carry lookahead the same addition needs 12.

**Prerequisites:** [Numbers in a computer](/numbers-in-a-computer#twos-complement) for two's complement and [the range of $n$ bits](/numbers-in-a-computer#ranges), [Arithmetic on signed numbers](/signed-number-arithmetic#overflow) for the add rule and the sign rule for overflow, and [the five-stage datapath](/instruction-execution-and-the-datapath#alu-muxb) for where the ALU sits.

## One column of addition: the full adder {#full-adder}

Add 0101 (5) and 0111 (7) by hand, as unsigned 4-bit numbers. Each column adds three bits, $x_i$, $y_i$ and the carry $c_i$ coming in from the right, and produces two bits, a sum bit $s_i$ and a carry $c_{i+1}$ going out to the left.

- Bit 0: $1 + 1 = 2$, so $s_0 = 0$ and $c_1 = 1$.
- Bit 1: $0 + 1 + 1 = 2$, so $s_1 = 0$ and $c_2 = 1$.
- Bit 2: $1 + 1 + 1 = 3$, binary 11, so $s_2 = 1$ and $c_3 = 1$.
- Bit 3: $0 + 0 + 1 = 1$, so $s_3 = 1$ and $c_4 = 0$.

The result is 1100, which is 12. Every column did the same job, three bits in and two bits out, so one circuit for that job, copied $n$ times, adds $n$-bit numbers.

**Notation and gate delay.** Logic expressions in this chapter write AND as a product ($xy$), OR as $+$ (here $+$ means OR, not addition), XOR as $\oplus$ and NOT as a bar ($\overline{x}$). A two-input XOR gate outputs 1 when its inputs differ; with three inputs it outputs 1 when an odd number of them are 1. When an input of a logic gate changes, its output settles to the new value a short time later, one **gate delay**. Following the textbook this chapter is based on (Hamacher and colleagues), every AND, OR and XOR gate counts as one gate delay, whatever its number of inputs, and the delay of a circuit is the number of gates on its longest path from an input to an output.

The truth table of one column has $2^3 = 8$ rows:

| $x_i$ | $y_i$ | $c_i$ | $s_i$ | $c_{i+1}$ |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 |
| 0 | 0 | 1 | 1 | 0 |
| 0 | 1 | 0 | 1 | 0 |
| 0 | 1 | 1 | 0 | 1 |
| 1 | 0 | 0 | 1 | 0 |
| 1 | 0 | 1 | 0 | 1 |
| 1 | 1 | 0 | 0 | 1 |
| 1 | 1 | 1 | 1 | 1 |

The sum bit is 1 exactly when an odd number of inputs are 1, and the carry is 1 when at least two of them are (a majority). Written as logic:

$$
\begin{aligned}
s_i &= x_i \oplus y_i \oplus c_i\\
c_{i+1} &= y_ic_i + x_ic_i + x_iy_i
\end{aligned}
$$

Each product in the carry checks one pair of inputs, and the OR makes the carry 1 as soon as any pair is 1. These two equations become five logic gates, and the circuit is called a **full adder** (FA).

![Three input lines x_i, y_i and c_i run across the top. A three-input XOR gate taps all three and gives the sum s_i, one gate delay after its inputs. Three AND gates form y·c, x·c and x·y, and an OR gate combines them into the carry out c_(i+1), two gate delays after the inputs.](figures/full-adder.svg)

*Figure 1. A full adder: one XOR gate for the sum, three AND gates and an OR gate for the carry.*

The delays are what matter later. The sum needs one XOR gate, so $s_i$ is ready one gate delay after $c_i$ arrives. The carry passes through an AND gate and then an OR gate, so $c_{i+1}$ is ready two gate delays after $c_i$. For example, with $x_i = 1$, $y_i = 0$, $c_i = 1$, the XOR gate sees two ones and gives $s_i = 0$; the AND gate for $x_ic_i$ gives 1, so the OR gate gives $c_{i+1} = 1$. That agrees with $1 + 0 + 1 = 2$, binary 10, and with row 101 of the table.

A **half adder** adds only two bits: $s = x \oplus y$ from an XOR gate and $c = xy$ from an AND gate. It is the right circuit for bit 0 when there is no carry in, and two half adders and an OR gate make a full adder.

**Problem.** A full adder is built from two half adders and an OR gate: the first half adder adds $x_i$ and $y_i$ (giving $p$ and $g$), the second adds $p$ and $c_i$ (giving $s_i$ and $t$), and the OR gate combines $g$ and $t$ into $c_{i+1}$. (a) Trace $x_i = 0$, $y_i = 1$, $c_i = 1$. (b) When are $s_i$ and $c_{i+1}$ ready, counted from the inputs and counted from $c_i$? (c) Four such stages form a ripple-carry adder as in the next section. When are $s_3$ and $c_4$ ready?

> [!SOLUTION] Show solution
>
> 1. First half adder: $p = 0 \oplus 1 = 1$ and $g = 0 \cdot 1 = 0$, both at time 1. Second half adder: $s_i = p \oplus c_i = 1 \oplus 1 = 0$ and $t = p\,c_i = 1$, both at time 2. The OR gate gives $c_{i+1} = g + t = 1$ at time 3. Check: $0 + 1 + 1 = 2$, binary 10.
> 2. From the inputs, $s_i$ is ready at 2 and $c_{i+1}$ at 3, one later than Figure 1. Counted from $c_i$, the sum is one XOR gate away and the carry is an AND gate and an OR gate away: 1 and 2 gate delays, the same as Figure 1, because $p$ and $g$ do not wait for the carry.
> 3. Every $p$ and $g$ is ready at 1. Stage 0 has $s_0$ at 2 and $c_1$ at 3; each later stage adds 2 to the carry:
>
>    $$
>    \begin{aligned}
>    c_2 &= 5, & c_3 &= 7, & c_4 &= 9,\\
>    s_1 &= 4, & s_2 &= 6, & s_3 &= 8.
>    \end{aligned}
>    $$
>
>    So $s_3$ is ready at 8 and $c_4$ at 9; for $n$ bits, $2n$ and $2n + 1$. Multiplying 4 stages by 3 gate levels (12) is the common mistake: only the first stage pays for its $p$ and $g$ on the carry path.

## The ripple-carry adder {#ripple-carry}

To add $n$-bit numbers, connect $n$ full adders in a row: stage 0 (the least significant bit, LSB) on the right, stage $n-1$ (the most significant bit, MSB) on the left, and the carry out of each stage wired to the carry in of the next. The carry ripples from stage to stage, which gives the circuit its name, the **ripple-carry adder**.

Take 1011 + 0101, that is $11 + 5$. All bits and $c_0 = 0$ are present at time 0. Assume every carry line starts at 0.

- Stage 0 adds $1 + 1 = 2$: $s_0 = 0$ at time 1 and $c_1 = 1$ at time 2.
- Stage 1 must wait for $c_1$. Until it arrives, the stage computes with a carry of 0 and shows $s_1 = 1$. When $c_1$ arrives, $1 + 0 + 1 = 2$, so $s_1$ becomes 0 at time 3, and $c_2 = 1$ at time 4.
- Stage 2 adds $0 + 1 + 1$: $s_2 = 0$ at 5, $c_3 = 1$ at 6.
- Stage 3 adds $1 + 0 + 1$: $s_3 = 0$ at 7, $c_4 = 1$ at 8.

The result is sum 0000 with carry out 1, which is 16. Every carry was 1, so the carry had to pass through all four stages, at two gate delays each.

![Top: four full adders in a row adding 1011 and 0101; every carry c1 to c4 is 1 and every sum bit is 0. Bottom: a timing chart in gate delays where each signal is red until valid and green after: s0 at 1, c1 at 2, s1 at 3, c2 at 4, s2 at 5, c3 at 6, s3 at 7 and c4 at 8.](figures/ripple-staircase.svg)

*Figure 2. The 4-bit ripple-carry adder on 1011 + 0101 and the staircase of times at which its outputs become valid.*

<ArkitekReplay input="verify/arkitek/ripple-11-plus-5.json" label="Replay 1011 + 0101 in Arkitek" />

Arkitek builds its ripple stages from generate and propagate gates (introduced below) and treats a carry in of 0 as a constant, so it reports 7 gate delays for four bits where this chapter's count gives 8; the bit values are the same.

The staircase climbs two gate delays per stage. In general $c_i$ is ready at $2i$ and $s_i$ at $2i + 1$, so for $n$ bits

$$
\begin{aligned}
s_{n-1} &\text{ at } 2n - 1,\\
c_n &\text{ at } 2n \text{ gate delays.}
\end{aligned}
$$

The longest path starts at $x_0$, $y_0$ and $c_0$ and ends at $c_n$ and $s_{n-1}$.

**The carry in is a free input.** The adder computes $S = X + Y + c_0$. Setting $c_0 = 1$ adds one more, which is exactly what two's complement negation needs after the bits are flipped. The carry also lets small adders form a larger one. To add 0x3A7F and 0x12C5 with two 8-bit adders, the low adder computes $\text{0x7F} + \text{0xC5} = 127 + 197 = 324 = \text{0x144}$, keeps 0x44 and passes the 1 as $c_8$; the high adder computes $\text{0x3A} + \text{0x12} + 1 = 58 + 18 + 1 = 77 = \text{0x4D}$ with $c_{16} = 0$. The answer is 0x4D44. The carry still moves one bit at a time, so for delay this is a 16-stage ripple-carry adder.

**Problem.** A 64-bit ripple-carry adder is built in a technology where one gate delay is 20 ps (a number chosen for this example). When is $c_{64}$ ready, and how many clock cycles is that at 3 GHz?

> [!SOLUTION] Show solution
>
> 1. $c_n$ is ready at $2n$ gate delays: $2 \times 64 = 128$ gate delays ($s_{63}$ is ready at 127).
> 2. In time:
>
>    $$
>    128 \times 20\ \text{ps} = 2560\ \text{ps} = 2.56\ \text{ns}.
>    $$
>
> 3. A 3 GHz clock has a period of $1/(3 \times 10^9)\ \text{s} \approx 333$ ps, so the addition takes $2560 / 333 \approx 7.7$, that is about 8 cycles. A processor that adds 64-bit numbers in one cycle cannot use this adder.

**Why plan for the worst case.** If every carry line starts at 0, 0101 + 0010 is correct after one gate delay. But carries left over from the previous addition must settle too: after 1111 + 0001, the same addition takes 7 gate delays. The adder gives no signal that it has finished, so the clock must allow for the longest path on every addition.

<Quiz id="q1" />

## Overflow from the two top carries {#overflow}

In two's complement, overflow happens when two numbers of the same sign are added and the sum has the other sign, as the [overflow rule](/signed-number-arithmetic#overflow) states; the carry out $c_n$ is not part of the answer. Written with the sign bits $x_{n-1}$, $y_{n-1}$ and $s_{n-1}$, the rule is

$$
V = \overline{x_{n-1}}\,\overline{y_{n-1}}\,s_{n-1} + x_{n-1}y_{n-1}\overline{s_{n-1}}.
$$

The first term catches two positive numbers with a negative sum, the second two negative numbers with a non-negative sum. The adder already has a cheaper signal: overflow occurs exactly when the carry into the sign stage differs from the carry out of it,

$$
V = c_n \oplus c_{n-1},
$$

which costs one XOR gate. To see why, look only at the sign stage, with inputs $x_{n-1}$, $y_{n-1}$ and $c_{n-1}$. In the table, the column "rule" is the sign rule and the column "XOR" is $c_n \oplus c_{n-1}$:

| $x_{n-1}$ | $y_{n-1}$ | $c_{n-1}$ | $c_n$ | $s_{n-1}$ | rule | XOR |
|---|---|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 0 | 0 | 1 | 0 | 1 | 1 | 1 |
| 1 | 1 | 0 | 1 | 0 | 1 | 1 |
| 1 | 1 | 1 | 1 | 1 | 0 | 0 |
| 0 | 1 | 0 | 0 | 1 | 0 | 0 |
| 0 | 1 | 1 | 1 | 0 | 0 | 0 |
| 1 | 0 | 0 | 0 | 1 | 0 | 0 |
| 1 | 0 | 1 | 1 | 0 | 0 | 0 |

With two 0 sign bits, $c_n$ is always 0, and the sum turns negative exactly when $c_{n-1} = 1$. With two 1 sign bits, $c_n$ is always 1, and the sum turns non-negative exactly when $c_{n-1} = 0$. With different sign bits, the stage passes its carry straight through ($c_n = c_{n-1}$) and the sign rule says overflow is impossible. The last two columns agree on all eight rows.

Three 4-bit additions, where the range is $-8$ to $+7$:

| addition | $c_4$ | $c_3$ | sum | $V$ | true result |
|---|---|---|---|---|---|
| $(+6) + (+3)$ | 0 | 1 | 1001 ($-7$) | 1 | $+9$, out of range |
| $(-4) + (-6)$ | 1 | 0 | 0110 ($+6$) | 1 | $-10$, out of range |
| $(-3) + (-2)$ | 1 | 1 | 1011 ($-5$) | 0 | $-5$, correct |

The third row has a carry out of 1 and a correct answer. For signed numbers the carry out alone says nothing about overflow; $c_n$ is the unsigned carry, and $c_n \oplus c_{n-1}$ is the signed overflow.

> [!DEEPER] Going deeper: where C and V go in an instruction set
>
> Processors with condition codes keep both bits: x86 has the carry flag CF and overflow flag OF, and ARM has C and V. After a subtraction ARM's C holds $c_n$ (1 = no borrow) while x86's CF holds its inverse (1 = borrow). MIPS has no flags; its `add` traps on signed overflow and `addu` never traps, and C compilers use `addu` because C leaves signed overflow undefined. RISC-V has neither flags nor trapping adds. The RISC-V specification gives short sequences that compute the two conditions from ordinary results:
>
> ```asm
> # signed: overflow if (t2 < 0) differs from (t0 < t1)
> add  t0, t1, t2
> slti t3, t2, 0
> slt  t4, t0, t1
> bne  t3, t4, overflow
> # unsigned: carry out if the sum is below an operand
> add  t0, t1, t2
> bltu t0, t1, overflow
> ```
>
> Compiled for 64-bit RISC-V and run under an emulator, these two tests agreed with the compiler's own overflow builtins on a million pseudo-random pairs and on edge cases such as the most positive number plus 1. The same two bits also explain `slt`: the ALU computes $x - y$, and $x < y$ (signed) is $N \oplus V$, the sign of the difference corrected by overflow. [Condition codes versus compare-and-branch](/demystifying-instruction-set-architecture#condition-codes) compares the two designs, and [the MIPS instruction set](/mips-instruction-set-architecture#core-instructions) lists `add` and `addu`.

<Quiz id="q2" />

## One circuit that adds and subtracts {#add-sub-unit}

To compute $X - Y$ in two's complement, add $X$ to the two's complement of $Y$: flip every bit of $Y$ and add 1, as in [subtraction with the same adder](/signed-number-arithmetic#subtraction). One adder does both jobs if each $y_i$ passes through an XOR gate whose other input is a control line, Add/Sub, and the same line drives $c_0$.

![Each bit y_i passes through an XOR gate whose other input is the Add/Sub line before entering a 4-bit adder; the x_i bits go straight in. Add/Sub is also the carry in c0. The sums s3 to s0 come out at the bottom, and an XOR gate combines c4 and c3 into the overflow bit V.](figures/add-sub-unit.svg)

*Figure 3. The add/subtract unit: a row of XOR gates on Y, the control line into $c_0$, and one more XOR gate for overflow.*

- Add/Sub = 0: $y_i \oplus 0 = y_i$ and $c_0 = 0$, so the unit computes $X + Y$.
- Add/Sub = 1: $y_i \oplus 1 = \overline{y_i}$, so the XOR gates form the one's complement of $Y$, and $c_0 = 1$ adds the 1. The unit computes $X + \overline{Y} + 1 = X - Y$.

Call the adder's second input $y'$. For $(+2) - (+5)$, $X = 0010$ and $Y = 0101$, so $y' = 1010$ and $c_0 = 1$. The adder gives 1101, which is $-3$, with $c_4 = c_3 = 0$ and $V = 0$. For $(-6) - (+4)$, $X = 1010$ and $y' = 1011$; the adder gives 0110 with $c_4 = 1$ and $c_3 = 0$, so $V = 1$: the true result $-10$ does not fit, and the bits 0110 ($+6$) are wrong.

In a subtraction the same carry out means no borrow: for unsigned numbers $X \ge Y$ exactly when $c_n = 1$, as in $(+2) - (+5)$ above, where $c_4 = 0$.

<ArkitekReplay input="verify/arkitek/addsub-minus6-minus4.json" label="Replay −6 − 4 in Arkitek" />

**Delay.** The XOR row costs one gate delay before the adder can start, so with Add/Sub = 1 and $n$ bits every sum bit is ready by $2n$, $c_n$ at $2n + 1$, and $V$, one XOR gate after $c_n$ and $c_{n-1}$, at $2n + 2$. For 4 bits these are 8, 9 and 10; for 32 bits, 64, 65 and 66.

### The unit on a real processor {#addsub-program}

A processor's add instruction returns only the sum, so a program cannot read the internal carries directly. It can recover them. Since $s_i = x_i \oplus y'_i \oplus c_i$, XOR-ing both sides with $x_i \oplus y'_i$ leaves

$$
c_i = x_i \oplus y'_i \oplus s_i,
$$

so bit $i$ of `x ^ y' ^ sum` is the carry into bit $i$. Adding in 9 bits gives $c_8$ as bit 8. The program below runs the 8-bit unit on the processor's own adder: it forms $y'$, adds with $c_0$, takes $c_8$ and $c_7$, and compares $V$ with the compiler's own overflow test (`OF`, from GCC's `__builtin_add_overflow` and `__builtin_sub_overflow`). Column `W` is explained after the output.

```c id="addsub-core"
static void unit(int8_t x, int8_t y, int sub)
{
    unsigned xb = (uint8_t)x;
    unsigned yp = (uint8_t)(sub ? ~(uint8_t)y : (uint8_t)y);
    unsigned s9 = xb + yp + (unsigned)sub;    /* 9 bits: c8, sum */
    unsigned c = xb ^ yp ^ s9;                /* carries in */
    unsigned c8 = (s9 >> 8) & 1, c7 = (c >> 7) & 1;
    unsigned xs = xb >> 7, ys = (uint8_t)y >> 7;
    unsigned ss = (s9 >> 7) & 1;
    unsigned w = (!xs && !ys && ss) || (xs && ys && !ss);
    int8_t r;
    int of = sub ? __builtin_sub_overflow(x, y, &r)
                 : __builtin_add_overflow(x, y, &r);

    printf("%4d %c %4d  ", x, sub ? '-' : '+', y);
    for (int i = 7; i >= 0; i--)
        putchar('0' + ((s9 >> i) & 1));
    printf("  %u  %u  %u %u %d  %4d\n", c8, c7, c8 ^ c7, w, of, r);
}
```

<details><summary>Full program</summary>

```c title="addsub.c"
#include <stdio.h>
#include <stdint.h>

/* The 8-bit add/subtract unit, run on the processor's own adder.
   y' = y XOR sub and c0 = sub. Bit i of x ^ y' ^ sum is the carry
   into bit i. V = c8 XOR c7. W is the sign rule wired to the sign
   of y instead of y'. OF is the compiler's own overflow check. */
static void unit(int8_t x, int8_t y, int sub)
{
    unsigned xb = (uint8_t)x;
    unsigned yp = (uint8_t)(sub ? ~(uint8_t)y : (uint8_t)y);
    unsigned s9 = xb + yp + (unsigned)sub;    /* 9 bits: c8, sum */
    unsigned c = xb ^ yp ^ s9;                /* carries in */
    unsigned c8 = (s9 >> 8) & 1, c7 = (c >> 7) & 1;
    unsigned xs = xb >> 7, ys = (uint8_t)y >> 7;
    unsigned ss = (s9 >> 7) & 1;
    unsigned w = (!xs && !ys && ss) || (xs && ys && !ss);
    int8_t r;
    int of = sub ? __builtin_sub_overflow(x, y, &r)
                 : __builtin_add_overflow(x, y, &r);

    printf("%4d %c %4d  ", x, sub ? '-' : '+', y);
    for (int i = 7; i >= 0; i--)
        putchar('0' + ((s9 >> i) & 1));
    printf("  %u  %u  %u %u %d  %4d\n", c8, c7, c8 ^ c7, w, of, r);
}

int main(void)
{
    static const int8_t x[] = {90, -70, 90, 127, 30, -100, 72, 20};
    static const int8_t y[] = {60, -80, -60, 1, 100, 60, -75, 90};
    static const int sub[] = {0, 0, 0, 0, 1, 1, 1, 1};

    printf("   x op   y  sum       c8 c7 V W OF  r\n");
    for (int i = 0; i < 8; i++)
        unit(x[i], y[i], sub[i]);
    return 0;
}
```

</details>

```text output-of="addsub.c"
   x op   y  sum       c8 c7 V W OF  r
  90 +   60  10010110  0  1  1 1 1  -106
 -70 +  -80  01101010  1  0  1 1 1   106
  90 +  -60  00011110  1  1  0 0 0    30
 127 +    1  10000000  0  1  1 1 1  -128
  30 -  100  10111010  0  0  0 1 0   -70
-100 -   60  01100000  1  0  1 0 1    96
  72 -  -75  10010011  0  1  1 0 1  -109
  20 -   90  10111010  0  0  0 1 0   -70
```

In every row $V = c_8 \oplus c_7$ equals the compiler's `OF`. Row 1 overflows with $c_8 = 0$, and row 3 has $c_8 = 1$ without overflow, as in the 4-bit table above. In row 4 ($127 + 1$) the carry ripples from bit 0 all the way to bit 7.

Column `W` is the sign rule from the start of the [overflow section](#overflow), wired the way a student might wire it inside this unit: to $x_7$, $y_7$ and $s_7$. It agrees with $V$ on the four additions and fails on all four subtractions: it misses the overflow in $-100 - 60$ and $72 - (-75)$, and raises a false alarm on $30 - 100$ and $20 - 90$, whose results are correct.

**Problem.** Explain the failures of `W` with 4-bit examples, with Add/Sub = 1: (a) $X = 0110$, $Y = 1101$; (b) $X = 0001$, $Y = 0110$. Then fix the circuit with one change.

> [!SOLUTION] Show solution
>
> 1. (a) is $6 - (-3)$. The unit adds $X = 0110$ and $y' = 0010$ with $c_0 = 1$, giving 1001 ($-7$), $c_4 = 0$, $c_3 = 1$, so $V = 1$: the true result 9 does not fit. The student's rule sees $x_3 = 0$ and $y_3 = 1$, different signs, and gives $W = 0$, a missed overflow.
> 2. (b) is $1 - 6$. The unit adds $0001$ and $y' = 1001$ with $c_0 = 1$, giving 1011 ($-5$), which is correct, and $c_4 = c_3 = 0$, so $V = 0$. The rule sees $x_3 = 0$, $y_3 = 0$ and $s_3 = 1$ and gives $W = 1$, a false alarm.
> 3. The sign rule is about the two numbers the adder actually adds, $X$ and $y'$, and in a subtraction the sign of $y'$ is the opposite of the sign of $Y$. Wire the rule to $y'_{n-1}$ instead of $y_{n-1}$, or use $c_n \oplus c_{n-1}$, which never looks at the inputs. Over all 256 pairs of 4-bit subtractions, the rule wired to $y_3$ is wrong on 128.

**Problem.** In the 8-bit unit with Add/Sub = 1, compute $y'$, the sum, $c_8$, $c_7$ and $V$ for (a) $X = \text{0x48}$, $Y = \text{0xB5}$ and (b) $X = \text{0xB5}$, $Y = \text{0xC8}$. Is each result correct?

> [!SOLUTION] Show solution
>
> 1. (a) $\text{0x48} = 72$, and 0xB5 has its top bit set, so it is $181 - 256 = -75$. Flipping 10110101 gives $y' = 01001010 = \text{0x4A}$, and $c_0 = 1$. Then $\text{0x48} + \text{0x4A} + 1 = \text{0x93}$. The low seven bits overflow into bit 7, so $c_7 = 1$; bit 7 adds $0 + 0 + 1$, so $s_7 = 1$ and $c_8 = 0$. $V = 0 \oplus 1 = 1$: the result 0x93 reads as $147 - 256 = -109$, while $72 - (-75) = 147$ does not fit in 8 bits.
> 2. (b) $\text{0xC8} = 200 - 256 = -56$, $y' = \text{0x37}$, $c_0 = 1$. $\text{0xB5} + \text{0x37} + 1 = \text{0xED}$ with $c_8 = c_7 = 0$, so $V = 0$. 0xED is $237 - 256 = -19 = -75 - (-56)$, correct.
> 3. Both parts have $c_8 = 0$, and only (a) overflows. Read as unsigned numbers, both are borrows: $\text{0x48} < \text{0xB5}$ and $\text{0xB5} < \text{0xC8}$. Forgetting $c_0 = 1$, or reading "no carry out" as "no overflow", are the two usual mistakes.

<Quiz id="q3" />

> [!ARKITEK] Practice in Arkitek
> - [The ripple-carry adder](arkitek:topic/add-ripple) animates the carry moving stage by stage.
> - [Subtraction: borrows, and the adder that subtracts](arkitek:lesson/add6-sub) is a short lesson that steps through borrows, then the XOR row and the carry in.
> - [Where the +1 comes from](arkitek:exercise/add6-x-addsub-cin) asks which input supplies the 1 of two's complement.
> - [The half adder's carry](arkitek:exercise/add6-x-ha-carry) checks the half adder's equations.

## Generate and propagate {#generate-propagate}

Ripple carry is slow because $c_{i+1}$ waits for $c_i$. The textbook gives two ways to make the adder faster: faster electronics, or a carry-lookahead network that computes the carries without waiting. The second starts from the carry equation. The last two terms share $c_i$; factoring it out works as in ordinary algebra, with AND as multiplication and OR as addition:

$$
\begin{aligned}
c_{i+1} &= x_iy_i + (x_i + y_i)\,c_i\\
&= G_i + P_i\,c_i,
\end{aligned}
$$

with $G_i = x_iy_i$, the **generate** function, and $P_i = x_i + y_i$, the **propagate** function. If $G_i = 1$, stage $i$ produces a carry out whatever $c_i$ is. If $P_i = 1$, a carry coming in goes out.

| $x_i\ y_i$ | $G_i$ | $P_i = x_i + y_i$ | $P_i = x_i \oplus y_i$ | carry out |
|---|---|---|---|---|
| 0 0 | 0 | 0 | 0 | 0 |
| 0 1 or 1 0 | 0 | 1 | 1 | $c_i$, passed on |
| 1 1 | 1 | 1 | 0 | 1, generated |

$P_i$ may also be computed as $x_i \oplus y_i$. The two versions differ only in the row where both bits are 1, and there $G_i = 1$ already makes the carry 1. The XOR version is the one used, because the same XOR gate also serves the sum: $s_i = P_i \oplus c_i$. The OR version gives correct carries but wrong sums.

All $G_i$ and $P_i$ are computed side by side, one gate delay after $X$ and $Y$ arrive, and none of them waits for a carry. The textbook calls the cell that forms them a **B cell**: an AND gate for $G_i$, an XOR gate for $P_i$, and a second XOR gate for $s_i = P_i \oplus c_i$. The cell does not make its own carry out; that comes from the lookahead logic.

## The 4-bit carry-lookahead adder {#cla-4}

Substitute $c_i = G_{i-1} + P_{i-1}c_{i-1}$ into $c_{i+1} = G_i + P_ic_i$, and keep going down to $c_0$:

$$
\begin{aligned}
c_{i+1} = {}& G_i + P_iG_{i-1} + P_iP_{i-1}G_{i-2}\\
&+ \cdots + P_iP_{i-1}\cdots P_1G_0\\
&+ P_iP_{i-1}\cdots P_0\,c_0.
\end{aligned}
$$

Read it as a sentence: there is a carry into stage $i+1$ if some stage $j$ generates one and every stage from $j+1$ up to $i$ propagates it, or if $c_0 = 1$ and every stage propagates it. Only $G$, $P$ and $c_0$ appear, no other carry. $G$ and $P$ take one gate delay, every product term one AND gate, and the sum of products one OR gate, so every carry is ready at 3 gate delays and every sum bit at 4, however far the carry has to travel. For four bits:

$$
\begin{aligned}
c_1 &= G_0 + P_0c_0\\
c_2 &= G_1 + P_1G_0 + P_1P_0c_0\\
c_3 &= G_2 + P_2G_1 + P_2P_1G_0\\
&\quad + P_2P_1P_0c_0\\
c_4 &= G_3 + P_3G_2 + P_3P_2G_1\\
&\quad + P_3P_2P_1G_0 + P_3P_2P_1P_0c_0
\end{aligned}
$$

![Four B cells, bit 3 on the left to bit 0 on the right, each take x_i and y_i and send G_i and P_i down to one carry-lookahead block, which returns the carry c_i to each cell, sends c4 out on the left, takes c0 from the right, and outputs G0^I and P0^I. G and P are ready at 1 gate delay, c1 to c4 at 3, every sum at 4.](figures/cla4.svg)

*Figure 4. The 4-bit carry-lookahead adder: B cells above, the lookahead logic below.*

Compared with the 4-bit ripple-carry adder, the carry out arrives at 3 instead of 8 and the last sum bit at 4 instead of 7.

**Worked example.** Add $X = 1011$ (11) and $Y = 0110$ (6) with $c_0 = 0$.

- $G = X \text{ AND } Y = 0010$: only bit 1 has two ones.
- $P = X \oplus Y = 1101$: $P_1 = 0$ because bit 1 has two ones.
- $c_1 = G_0 + P_0c_0 = 0$.
- $c_2$: its first term $G_1$ is 1, so $c_2 = 1$.
- $c_3$: $G_2 = 0$, but $P_2G_1 = 1$, so $c_3 = 1$.
- $c_4$: $G_3 = 0$ and $P_3G_2 = 0$, but $P_3P_2G_1 = 1$, so $c_4 = 1$.
- Carries $c_3c_2c_1c_0 = 1100$, sum $= P \oplus c = 1101 \oplus 1100 = 0001$, carry out 1: the result is 1 0001, which is 17.

The carry generated in bit 1 reaches $c_4$ through the single AND gate $P_3P_2G_1$; it does not pass through bits 2 and 3 one at a time, and that is why all four carries are ready together at 3 gate delays.

<ArkitekReplay input="verify/arkitek/cla4-11-plus-6.json" label="Replay 11 + 6 on the lookahead adder in Arkitek" />

The same quantities can be printed for real additions. This program prints $G$, $P$, the carries (recovered as $c = s \oplus x \oplus y$, as before) and the sum of two 16-bit additions:

```c title="gp.c"
#include <stdio.h>

/* G, P, the carries and the sum of a 16-bit addition. */
static void show(const char *name, unsigned v)
{
    printf("%-8s", name);
    for (int i = 15; i >= 0; i--)
        printf("%u%s", (v >> i) & 1, i % 4 == 0 && i ? " " : "");
    putchar('\n');
}

int main(void)
{
    static const unsigned xs[] = {11, 65535}, ys[] = {6, 1};
    for (int k = 0; k < 2; k++) {
        unsigned x = xs[k], y = ys[k], t = x + y;  /* t has c16 */
        printf("%u + %u = %u, c16 = %u\n", x, y, t & 0xFFFF, t >> 16);
        show("G=x&y", x & y);
        show("P=x^y", x ^ y);
        show("c", t ^ x ^ y);      /* bit i: carry into bit i */
        show("s", t);
    }
    return 0;
}
```

```text output-of="gp.c"
11 + 6 = 17, c16 = 0
G=x&y   0000 0000 0000 0010
P=x^y   0000 0000 0000 1101
c       0000 0000 0001 1100
s       0000 0000 0001 0001
65535 + 1 = 0, c16 = 1
G=x&y   0000 0000 0000 0001
P=x^y   1111 1111 1111 1110
c       1111 1111 1111 1110
s       0000 0000 0000 0000
```

The first addition shows the worked example: carries into bits 2, 3 and 4. In the second, only bit 0 generates and bits 1 to 15 all propagate, so the carry from bit 0 reaches every bit and $c_{16} = 1$. That is the longest possible carry chain, 32 gate delays in a 16-bit ripple-carry adder.

<Quiz id="q4" />

## Why one level stops at four bits {#fan-in}

The number of inputs of a logic gate is its **fan-in**. The last AND gate for $c_{i+1}$ takes $P_i, \dots, P_0$ and $c_0$, which is $i + 2$ inputs, and the OR gate collects $i + 2$ terms. For $c_4$ the fan-in is 5, which the textbook treats as about the practical limit for real gates. A single level of lookahead for $c_{32}$ would need gates with 33 inputs.

So longer adders are built from 4-bit lookahead blocks, and there are two ways to connect them. The simple way lets the carry ripple from block to block. Block 0 produces $c_4$ at 3. Every later block already has its $G$ and $P$ (since time 1), so its carry out needs only one AND gate and one OR gate after its carry in arrives: two gate delays per block. For eight blocks (32 bits), $c_8$ is ready at 5, $c_{28}$ at $6 \times 2 + 3 = 15$, $c_{32}$ at 17, and $s_{31}$, one XOR gate after $c_{31}$, at 18. The ripple-carry adder needs 64 and 63. In general, $b$ rippling blocks give the carry out at $2b + 1$ and the last sum at $2b + 2$. The carries still ripple, but by blocks instead of by bits.

<Quiz id="q5" />

## Block generate and propagate: a 16-bit adder {#two-level-16}

The second way applies lookahead again, to the blocks. Each 4-bit block $k$ computes two functions of its own $G$ and $P$, marked with superscript I for the first level:

$$
\begin{aligned}
P_k^{I} &= P_3P_2P_1P_0\\
G_k^{I} &= G_3 + P_3G_2 + P_3P_2G_1\\
&\quad + P_3P_2P_1G_0
\end{aligned}
$$

(using the block's own four bits). $P_k^I = 1$ means every stage of the block propagates, so a carry into the block comes out of it. $G_k^I$ is the $c_4$ equation without its $c_0$ term, so $G_k^I = 1$ means the block produces a carry out by itself. The block's carry out is therefore $G_k^I + P_k^I c_{\text{in}}$, the same form as $c_{i+1} = G_i + P_ic_i$. $P_k^I$ is one AND gate after $P$, ready at 2; $G_k^I$ is an AND gate and an OR gate, ready at 3.

Because the form is the same, the same lookahead circuit works one level up. A second-level circuit takes the four $G_k^I$, $P_k^I$ and $c_0$ and produces $c_4$, $c_8$, $c_{12}$ and $c_{16}$ together; for example

$$
\begin{aligned}
c_{16} = {}& G_3^I + P_3^IG_2^I + P_3^IP_2^IG_1^I\\
&+ P_3^IP_2^IP_1^IG_0^I\\
&+ P_3^IP_2^IP_1^IP_0^I\,c_0.
\end{aligned}
$$

The blocks' own $c_4$ outputs are no longer needed. The second level also outputs $G_0^{II}$ and $P_0^{II}$, the same functions for the whole 16-bit adder, for a third level.

![Four 4-bit blocks, block 3 (bits 15 to 12) on the left to block 0 (bits 3 to 0) on the right, send their block generate and propagate down to a second-level lookahead block, which returns c12, c8, c4 and c0 to the blocks, sends c16 out on the left and outputs G0^II and P0^II. G and P at 1, P^I at 2, G^I at 3, c4 to c16 by 5, carries inside a block at 7, s15 at 8.](figures/cla16.svg)

*Figure 5. The two-level 16-bit carry-lookahead adder.*

**Timing.** $G_i$, $P_i$ at 1; $P_k^I$ at 2; $G_k^I$ at 3; the second level adds an AND gate and an OR gate, so all block carries are ready by 5 ($c_4$, which needs no $G^I$ term beyond $G_0^I$, is ready at 4). Inside the top block, $c_{13}$, $c_{14}$ and $c_{15}$ come two gate delays after $c_{12}$, at 7, and $s_{15}$ one XOR gate later, at 8. With the four blocks rippling instead, $c_{16}$ would be ready at 9 and $s_{15}$ at 10; with a ripple-carry adder, at 32 and 31.

The equations translate directly into code. This function is one lookahead unit; the full program uses it on the bits of each block, then on the blocks, then again inside each block with its carry in, and checks the result against the processor's `+`:

```c id="cla16-core"
static void look4(const int g[4], const int p[4], int c[5],
                  int *G, int *P)
{
    c[1] = g[0] | (p[0] & c[0]);
    c[2] = g[1] | (p[1] & g[0]) | (p[1] & p[0] & c[0]);
    c[3] = g[2] | (p[2] & g[1]) | (p[2] & p[1] & g[0])
         | (p[2] & p[1] & p[0] & c[0]);
    *G = g[3] | (p[3] & g[2]) | (p[3] & p[2] & g[1])
       | (p[3] & p[2] & p[1] & g[0]);
    *P = p[3] & p[2] & p[1] & p[0];
    c[4] = *G | (*P & c[0]);
}
```

<details><summary>Full program</summary>

```c title="cla16.c"
#include <stdio.h>

/* One lookahead unit: c[1..4] from g[0..3], p[0..3] and c[0],
   plus the group functions G and P of the four positions. */
static void look4(const int g[4], const int p[4], int c[5],
                  int *G, int *P)
{
    c[1] = g[0] | (p[0] & c[0]);
    c[2] = g[1] | (p[1] & g[0]) | (p[1] & p[0] & c[0]);
    c[3] = g[2] | (p[2] & g[1]) | (p[2] & p[1] & g[0])
         | (p[2] & p[1] & p[0] & c[0]);
    *G = g[3] | (p[3] & g[2]) | (p[3] & p[2] & g[1])
       | (p[3] & p[2] & p[1] & g[0]);
    *P = p[3] & p[2] & p[1] & p[0];
    c[4] = *G | (*P & c[0]);
}

/* The two-level 16-bit adder: the same unit on bits, then on blocks. */
static unsigned add16(unsigned x, unsigned y, int c0, int bc[5],
                      int GI[4], int PI[4])
{
    int g[16], p[16], t[5], G2, P2;
    unsigned s = 0;
    for (int i = 0; i < 16; i++) {
        g[i] = (int)((x & y) >> i) & 1;
        p[i] = (int)((x ^ y) >> i) & 1;
    }
    for (int k = 0; k < 4; k++) {      /* block G and P (level I) */
        t[0] = 0;
        look4(g + 4 * k, p + 4 * k, t, &GI[k], &PI[k]);
    }
    bc[0] = c0;                        /* level II: c4 c8 c12 c16 */
    look4(GI, PI, bc, &G2, &P2);
    for (int k = 0; k < 4; k++) {      /* carries inside each block */
        t[0] = bc[k];
        look4(g + 4 * k, p + 4 * k, t, &G2, &P2);
        for (int i = 0; i < 4; i++)
            s |= (unsigned)(p[4 * k + i] ^ t[i]) << (4 * k + i);
    }
    return s | (unsigned)bc[4] << 16;
}

int main(void)
{
    int bc[5], GI[4], PI[4];
    unsigned r = add16(0x4B2E, 0xB4D3, 0, bc, GI, PI);
    printf("0x4B2E + 0xB4D3 = 0x%05X\n", r);
    printf("G3..G0 (I) = %d%d%d%d   P3..P0 (I) = %d%d%d%d\n",
           GI[3], GI[2], GI[1], GI[0], PI[3], PI[2], PI[1], PI[0]);
    printf("c4 c8 c12 c16 = %d %d %d %d\n", bc[1], bc[2], bc[3], bc[4]);

    unsigned long bad = 0, n = 0, seed = 1;
    for (; n < 1000000; n++) {           /* LCG: random pairs */
        seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
        unsigned x = (unsigned)(seed >> 8) & 0xFFFF;
        unsigned y = (unsigned)(seed * 7UL >> 3) & 0xFFFF;
        int cin = (int)(seed & 1);
        bad += add16(x, y, cin, bc, GI, PI) != x + y + (unsigned)cin;
    }
    for (unsigned x = 0; x < 65536; x++, n++)  /* every x + 0xFFFF */
        bad += add16(x, 0xFFFF, 1, bc, GI, PI) != x + 0x10000;
    printf("%lu additions, %lu wrong\n", n, bad);
    return 0;
}
```

</details>

```text output-of="cla16.c"
0x4B2E + 0xB4D3 = 0x10001
G3..G0 (I) = 0001   P3..P0 (I) = 1110
c4 c8 c12 c16 = 1 1 1 1
1065536 additions, 0 wrong
```

**Problem.** In the 16-bit adder of Figure 5, add $X = \text{0x4B2E}$ and $Y = \text{0xB4D3}$ with $c_0 = 0$. Find every $G_i$ and $P_i$, each block's $G_k^I$ and $P_k^I$, $G_0^{II}$ and $P_0^{II}$, the block carries and the sum.

> [!SOLUTION] Show solution
>
> 1. Each hex digit is one block. Only bit 1 has a 1 in both numbers (block 0 has $x$ bits 1110 and $y$ bits 0011), so $G_1 = 1$ and every other $G_i = 0$. Every other bit has exactly one 1, so $P_i = 1$ everywhere except $P_1 = 0$.
> 2. Block 0: $P_3P_2G_1 = 1$, so $G_0^I = 1$; $P_1 = 0$, so $P_0^I = 0$. Blocks 1, 2 and 3: all $G = 0$, all $P = 1$, so $G_k^I = 0$ and $P_k^I = 1$. They pass on whatever carry they receive.
> 3. Second level: $c_4 = G_0^I + P_0^Ic_0 = 1$. $c_8$ contains $P_1^IG_0^I = 1$, $c_{12}$ contains $P_2^IP_1^IG_0^I = 1$, and $c_{16}$ contains $P_3^IP_2^IP_1^IG_0^I = 1$, so all four block carries are 1. $G_0^{II} = 1$ (the $c_{16}$ terms without $c_0$) and $P_0^{II} = P_3^IP_2^IP_1^IP_0^I = 0$.
> 4. Inside block 0: $c_1 = G_0 + P_0c_0 = 0$, $c_2 = G_1 + P_1c_1 = 1$, $c_3 = G_2 + P_2c_2 = 1$. With $P = 1101$ and carries 1100, the sum bits are 0001. In blocks 1 to 3 every carry is 1 and every $P$ is 1, so each sum digit is 0. The result is 0x0001 with $c_{16} = 1$, matching $19246 + 46291 = 65537$.
> 5. Two traps: with $P_i = x_i + y_i$, block 0 would have $P = 1111$ and sum bits $1111 \oplus 1100 = 0011$, wrong in bit 1; and $P_0^I = 0$ does not make $c_4 = 0$, because the block generates its own carry.

<ArkitekReplay input="verify/arkitek/cla16-4b2e-b4d3.json" label="Replay 0x4B2E + 0xB4D3 in Arkitek" />

<Quiz id="q6" />

## 32 and 64 bits: one more level {#three-level-64}

For 32 bits, the textbook cascades two 16-bit adders of Figure 5, the carry out $c_{16}$ of the lower one feeding the upper one. $c_{16}$ is ready at 5. The upper adder's $G_k^I$ and $P_k^I$ have been ready since 3, so its second level delivers $c_{20}$ to $c_{32}$ two gate delays after $c_{16}$, at 7. Inside its top block, $c_{31}$ follows at 9 and $s_{31}$ at 10.

| 32-bit design | $c_{32}$ | $s_{31}$ |
|---|---|---|
| ripple-carry | 64 | 63 |
| eight 4-bit blocks, rippling | 17 | 18 |
| two 16-bit two-level adders | 7 | 10 |

**A third level.** $G_0^{II}$ and $P_0^{II}$ are built from the $G_k^I$ and $P_k^I$ in the same form, so they say whether the whole 16-bit adder generates or propagates a carry. $P^{II}$ is ready at 3 and $G^{II}$ at 5. A 64-bit adder uses four 16-bit adders and a third-level lookahead circuit, which produces $c_{16}$, $c_{32}$, $c_{48}$ and $c_{64}$ by $5 + 2 = 7$. In the top 16-bit adder, $c_{60}$ follows at 9, $c_{63}$ at 11 and $s_{63}$ at 12. So a 64-bit addition needs 12 gate delays instead of the ripple-carry adder's 128.

Each level of lookahead multiplies the width by four (4, 16, 64 bits) and adds two gate delays to the carries. The delay therefore grows with the logarithm of the width, base 4, while the ripple-carry delay grows in proportion to it.

**Problem.** Find when $s_{63}$ and $c_{64}$ are ready in four 64-bit designs: (a) a ripple-carry adder; (b) sixteen 4-bit lookahead blocks with the carry rippling between blocks; (c) four 16-bit two-level adders with the carry rippling between them; (d) the three-level adder.

> [!SOLUTION] Show solution
>
> 1. (a) $c_{64}$ at $2 \times 64 = 128$, $s_{63}$ at 127.
> 2. (b) $c_4$ at 3, and each of the other 15 blocks adds 2: $c_{64}$ at $3 + 15 \times 2 = 33$. $c_{60}$ is at $3 + 14 \times 2 = 31$; inside the top block $c_{63}$ is at 33, so $s_{63}$ is at 34.
> 3. (c) $c_{16}$ at 5, then each 16-bit adder adds 2: $c_{32}$ at 7, $c_{48}$ at 9, $c_{64}$ at 11. In the top adder the second level gives $c_{52}$, $c_{56}$ and $c_{60}$ together at $9 + 2 = 11$; then $c_{63}$ at 13 and $s_{63}$ at 14.
> 4. (d) $c_{64}$ at 7 and $s_{63}$ at 12, as above.
> 5. The usual mistake in (c) is to let the carry ripple through three blocks from $c_{48}$ to $c_{60}$ and add 6; the top adder's own second level produces $c_{52}$ to $c_{60}$ together, two gate delays after $c_{48}$.

<Quiz id="q7" />

> [!ARKITEK] Practice in Arkitek
> - [Generate, propagate and the 4-bit lookahead unit](arkitek:topic/add-cla4) builds the carries term by term.
> - [Group lookahead: two and three levels](arkitek:topic/add-cla-levels) shows the 16-bit and 64-bit adders and their timing.
> - [A 4-bit lookahead by hand](arkitek:exercise/add6-x-gp-4) and [Generate, propagate and carries: 8 bits](arkitek:exercise/add6-x-gp-8) give you operands and check your $G$, $P$ and carries.

## Choosing a design: delay, gate count and fan-in {#design-tradeoffs}

A faster adder costs more gates and wider gates, and the fastest design on paper may be impossible to build. Count gates as the textbook does: a full adder is 5 gates (an XOR gate, three AND gates and an OR gate); a B cell is 3; the lookahead logic for $c_{i+1}$ is $i + 1$ AND gates and one OR gate, $i + 2$ gates in all; $P^I$ is one AND gate and $G^I$ is 3 AND gates and an OR gate.

**Problem.** A 12-bit adder can be built four ways: (a) 12 full adders rippling; (b) three 4-bit lookahead blocks, the carry rippling between them; (c) three blocks with a second level that produces $c_4$, $c_8$, $c_{12}$; (d) one level of lookahead over all 12 bits. For each, find when $s_{11}$ and $c_{12}$ are ready, the gate count and the largest fan-in.

> [!SOLUTION] Show solution
>
> 1. Times. (a) $c_{12}$ at 24, $s_{11}$ at 23. (b) $c_4$ at 3, $c_8$ at 5, $c_{12}$ at 7; inside the top block $c_{11}$ at 7, so $s_{11}$ at 8. (c) $P^I$ at 2, $G^I$ at 3, so $c_8$ and $c_{12}$ at 5; the top block waits for $c_8$ (5), so $c_{11}$ is at 7 and $s_{11}$ at 8, as in (b). (d) Every carry at 3 and every sum at 4.
> 2. Gate counts. (a) $12 \times 5 = 60$, fan-in 3. (b) Per block, four B cells (12 logic gates) and carries $c_1$ to $c_4$ ($2 + 3 + 4 + 5 = 14$ logic gates), 26 in all; $3 \times 26 = 78$, fan-in 5. (c) Each block drops $c_4$ but adds $G^I$ and $P^I$ (5 logic gates), still 26; the second level for $c_4$, $c_8$, $c_{12}$ is $2 + 3 + 4 = 9$; total 87, fan-in only 4. (d) 12 B cells (36 logic gates) plus $2 + 3 + \cdots + 13 = 90$ logic gates for the carries: 126, and $c_{12}$ needs fan-in 13.
>
> | design | $s_{11}$ | $c_{12}$ | gate count | fan-in |
> |---|---|---|---|---|
> | (a) ripple | 23 | 24 | 60 | 3 |
> | (b) blocks rippling | 8 | 7 | 78 | 5 |
> | (c) two levels | 8 | 5 | 87 | 4 |
> | (d) one level | 4 | 3 | 126 | 13 |
>
> 3. Design (d) is fastest on paper but needs 13-input logic gates, far beyond the practical limit of about 5. The second level in (c) speeds up only the block carries: $c_{12}$ moves from 7 to 5, but $s_{11}$ still waits for $c_8$, which is ready at 5 in both (b) and (c).

**Problem.** A 32-bit adder is made of one 16-bit two-level adder (Figure 5) and four 4-bit lookahead blocks with rippling carries. Engineer A puts the two-level adder on bits 15 to 0 and the four blocks on bits 31 to 16; engineer B does the opposite. When are $s_{31}$ and $c_{32}$ ready in each, and which design is better?

> [!SOLUTION] Show solution
>
> 1. Design A: the two-level adder gives $c_{16}$ at 5. The carry then ripples through four blocks at 2 each: $c_{20}$ at 7, $c_{24}$ at 9, $c_{28}$ at 11, $c_{32}$ at 13. Inside the top block, $c_{31}$ is at $11 + 2 = 13$ and $s_{31}$ at 14.
> 2. Design B: the four rippling blocks give $c_4$ at 3, $c_8$ at 5, $c_{12}$ at 7 and $c_{16}$ at $3 + 3 \times 2 = 9$. The upper two-level adder has had its $G^I$ and $P^I$ since 3, so its second level gives $c_{20}$ to $c_{32}$ two gate delays after $c_{16}$, all at 11. Inside the top block $c_{31}$ is at 13 and $s_{31}$ at 14.
> 3. Both have $s_{31}$ at 14, but B delivers the carry out two gate delays earlier (11 against 13), so B is better. The intuition that the fast part belongs at the bottom, where the carry starts, is wrong here: a fast adder on top forwards a late carry in only two gate delays, because its group signals are already waiting.

**Problem.** A 32-bit add/subtract unit (Figure 3) is built on two cascaded 16-bit two-level adders, with $V = c_{32} \oplus c_{31}$. With Add/Sub = 1 and every input present at time 0, when are all sum bits, $c_{32}$ and $V$ ready? Compare with the 32-bit ripple-carry unit (64, 65 and 66).

> [!SOLUTION] Show solution
>
> 1. The XOR row makes $y'$ ready at 1, so every $G_i$ and $P_i$ moves from 1 to 2, $P^I$ to 3 and $G^I$ to 4. Everything is one gate delay later than in the adder alone.
> 2. The lower adder's $c_{16}$ is ready at 6; the upper second level gives $c_{28}$ and $c_{32}$ at 8.
> 3. $c_{31}$ comes from inside the top block, two gate delays after $c_{28}$: 10. So $s_{31}$, the latest sum bit, is at 11.
> 4. $V$ needs both $c_{32}$ (8) and $c_{31}$ (10), so it is ready at $10 + 1 = 11$, together with the sums. That is 6 times faster than the ripple-carry unit's 66. Placing $V$ at 9, one gate delay after $c_{32}$, is the trap: in a lookahead adder $c_{31}$ arrives after $c_{32}$.

<Quiz id="q8" />

## Where the gate delay model breaks {#model-limits}

Counting every gate as one delay is a teaching model. In real CMOS circuits a gate slows down as its fan-in and fan-out grow, an XOR gate costs more than a NAND gate, and long wires add delay of their own, which is why the fan-in limit of about 5 matters as much as the count. Real 64-bit adders use the same generate and propagate signals arranged differently: **parallel-prefix** adders (Kogge–Stone, Brent–Kung and others) combine $(G, P)$ pairs in a tree with about $\log_2 n$ levels of two-input cells, and carry-select and carry-skip adders trade extra hardware for shorter carry paths in other ways. The ideas of this chapter, the carry equation $c_{i+1} = G_i + P_ic_i$ and its regrouping into blocks, are the core of all of them.

> [!ARKITEK] Practice in Arkitek
> - [Carry-select and carry-skip](arkitek:topic/add-select-skip) shows two other ways to shorten the carry path.
> - [Parallel-prefix adders](arkitek:topic/add-prefix) builds the prefix tree on the same $(G, P)$ pairs.
> - [The fastest at 32 bits](arkitek:exercise/add6-x-fastest32) asks you to compare the designs at one width.

The next chapter, [multiplication and the Booth algorithm](/multiplication-and-booth), builds multipliers from rows of these adders, and [fast multiplication](/fast-multiplication#carry-save-addition) replaces most of them with carry-save adders, which postpone the carries altogether. [Design study: an ALU](/design-an-alu#adder-choice) chooses an adder for a small processor by the same gate delay, gate count and fan-in figures used here.
