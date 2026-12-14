---
title: "Integer Division: Restoring and Non-Restoring"
slug: "integer-division"
date: "2026-12-13"
updated: "2026-12-13"
description: "A divider finds one quotient bit per cycle by trial subtraction. This chapter traces restoring and non-restoring division register by register, counts their operations, handles signed operands, and looks at SRT division and the Pentium bug it caused."
tags: [computer-architecture, computer-arithmetic, division, restoring-division, non-restoring-division, srt-division]
series: "coa"
series_order: 38
teaches: [longhand-binary-division, restoring-division, non-restoring-division, final-remainder-correction, signed-division, srt-and-fdiv-bug]
mentions: [sequential-multiplier-c-a-q, twos-complement, add-sub-unit-with-xor, carry-save-addition, risc-v-m-extension, mips-hi-lo, division-by-constant, branch-delay-slot, multiply-latency]
prerequisites: [multiplication-and-booth, computer-arithmetic-from-fast-adders-to-floating-point, numbers-in-a-computer]
merged_from: []
---

Multiplication got fast because all of its summands are known at the start and can be added in parallel, as [Fast multiplication](/fast-multiplication) showed. Division resists that trick. Each quotient bit depends on the remainder left by the bit before it, so a simple divider produces the quotient one bit per cycle. This chapter builds that divider from school long division, runs it in two versions, restoring and non-restoring, and then looks at how real processors divide faster and how one of them got it wrong.

**Prerequisites:** [Multiplication and the Booth algorithm](/multiplication-and-booth#sequential) for the sequential multiplier with registers A, Q and M; [Adders and carry lookahead](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit) for the add/subtract unit; two's complement from [Numbers in a computer](/numbers-in-a-computer).

**Conventions.** The dividend and the divisor are $n$-bit unsigned integers until the section on [signed division](#signed-division). The divisor is $M$; the result is a quotient $q$ and a remainder $r$ with dividend $= q \cdot M + r$ and $0 \le r < M$. Register A has $n+1$ bits and is read as a two's-complement number, so its leftmost bit is its sign. Bit 0 is on the right. Assembly examples are RISC-V, with MIPS for comparison.

## Long division in decimal and binary {#longhand}

Start with the method from school: divide 203 by 9. The divisor 9 does not fit into 2, but it fits twice into 20, leaving $20 - 18 = 2$. Bring down the next digit, 3, to make 23; 9 fits twice again, leaving $23 - 18 = 5$. No digits are left, so the quotient is 22 and the remainder is 5, and indeed $22 \times 9 + 5 = 203$.

Each decimal step is a guess of a digit from 0 to 9, checked by a multiplication. In binary a quotient digit is 0 or 1, so each step asks a single question: does the divisor fit into what we have so far? If it fits, the quotient bit is 1 and we subtract; otherwise the bit is 0 and nothing is subtracted.

In binary, 203 is 11001011 and 9 is 1001. Figure 1 shows the division.

![Binary long division of 11001011 by 1001. The quotient 10110 sits above the last five dividend bits. Under the dividend: 1100 minus 1001 leaves 11; bringing down 1 gives 111, which is 7 and smaller than 9, so the quotient bit is 0; bringing down 0 gives 1110, which is 14, and 1001 is subtracted, leaving 101; bringing down 1 gives 1011, which is 11, and 1001 is subtracted, leaving 10; bringing down the last 1 gives 101, which is 5 and smaller than 9, so the last quotient bit is 0 and the remainder is 101.](figures/longhand-binary.svg)

*Figure 1. 203 ÷ 9 in binary. Each step brings down one bit and asks whether 1001 fits.*

The first three trials, 1, 11 and 110, are smaller than 1001, and a person skips them without writing anything. The fourth, 1100 (12), is large enough, so the first 1 of the quotient goes above the fourth dividend bit, and $12 - 9 = 3$ remains. The rest follows the same pattern: 111 (7) gives a 0, 1110 (14) gives a 1 and leaves 5, 1011 (11) gives a 1 and leaves 2, and the final 101 (5) gives a 0. The quotient is $10110_2 = 22$ and the remainder is $101_2 = 5$, as in decimal.

A circuit takes no shortcuts. It makes one trial for every dividend bit, including the three that a person skips, and each trial takes one cycle. Those early trials produce the leading zeros of the quotient 00010110.

**Problem.** Divide 274 by 13 in binary by long division, and check the answer in decimal.

> [!SOLUTION] Show solution
>
> 1. Convert: $274 = 100010010_2$ and $13 = 1101_2$.
> 2. The first four bits 1000 are 8, too small. The first five, 10001, are 17, so the first quotient bit is 1 and
>
>    $$17 - 13 = 4 = 100_2.$$
>
> 3. Bring down 0: 1000 (8), too small, quotient bit 0. Bring down 0: 10000 (16), quotient bit 1, and $16 - 13 = 3 = 11_2$.
> 4. Bring down 1: 111 (7), quotient bit 0. Bring down 0: 1110 (14), quotient bit 1, and $14 - 13 = 1$.
> 5. The quotient bits are 10101 and the remainder is 1:
>
>    $$274 = 21 \times 13 + 1.$$

<Quiz id="q1" />

## The divider circuit {#divider-circuit}

The hardware for division reuses the parts of the [sequential multiplier](/multiplication-and-booth#sequential): three registers, one adder and a control sequencer. Figure 2 shows the arrangement.

![Register A with n+1 bits, a_n on the left to a_0 on the right, sits to the left of register Q with n bits, q_(n-1) to q_0. An arrow labelled shift left runs over both, and a short arrow carries q_(n-1) into a_0. Below A is an (n+1)-bit adder, with one arrow from A down into it and one from it back up into A. Below the adder is register M, a cell holding 0 followed by the divisor, with an arrow up into the adder. A control sequencer on the right sends an add-or-subtract signal to the adder, reads the sign bit a_n, and sets q_0. Notes at the bottom say what Q, A and M hold at the start and at the end.](figures/divider-circuit.svg)

*Figure 2. The divider: A and Q shift left together, the adder subtracts or adds M, and the sign of A decides the quotient bit.*

- **Q** holds the $n$-bit dividend at the start and the $n$-bit quotient at the end.
- **A** starts at 0 and ends holding the remainder. It has $n+1$ bits because a trial subtraction can give a negative result, and the extra bit $a_n$ holds its sign.
- **M** holds the $n$-bit divisor with a 0 in front, so that it is an $(n+1)$-bit positive number of the same width as A.
- The **adder** computes $A + M$ or $A - M$. Subtraction adds the two's complement of M, using the XOR add/subtract unit from [the adder chapter](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit).
- The **control** reads $a_n$ after each subtraction and sets the quotient bit $q_0$.

The multiplier shifted its registers right, because it consumed the multiplier from its low end. The divider shifts left, because long division consumes the dividend from its high end.

### One shift, bit by bit {#shift-step}

Every cycle starts by shifting A and Q left by one position, as if they formed one $(2n+1)$-bit register. Figure 3 shows this shift at the start of dividing 13 by 3 with $n = 4$.

![Before the shift, A holds 00000 and Q holds 1101, drawn as one row of nine cells. After the shift, A holds 00001 and Q holds 101 followed by an empty cell. A grey arrow shows the leftmost bit of A, a 0, dropping out on the left, and an orange arrow labelled bring down shows the leftmost bit of Q, a 1, moving into the rightmost cell of A. The empty cell q_0 is dashed. Notes below say that every bit moves one cell to the left, that the top bit of Q enters A as the next dividend bit, and that q_0 is empty until this cycle's quotient bit arrives.](figures/shift-step.svg)

*Figure 3. The shift moves the next dividend bit into A, which is long division's "bring down", and frees $q_0$ for the next quotient bit.*

Three things happen at once. The old $a_n$ falls off the left end; in restoring division it is always 0, because A is never negative when a cycle starts. The top bit of Q crosses into $a_0$, which brings down the next dividend bit. And $q_0$ becomes empty, ready for the quotient bit that this cycle will produce.

So each cycle one dividend bit leaves Q on the left and one quotient bit enters on the right. After $n$ cycles every dividend bit has gone and Q holds the quotient.

## Restoring division {#restoring}

The restoring algorithm repeats three steps $n$ times, starting with A = 0 and the dividend in Q.

1. Shift A and Q left by one bit.
2. Subtract M from A and put the result in A.
3. If the sign of A is 1, set $q_0 = 0$ and add M back to A. If the sign is 0, set $q_0 = 1$.

Step 3 is the trial of long division. A non-negative result means the divisor fitted, so the quotient bit is 1 and the subtraction stands. A negative result means it did not fit, so the quotient bit is 0 and the adder undoes the subtraction. That undo, which restores A to its value before the subtraction, gives the algorithm its name.

### Trace: 13 ÷ 3 {#restoring-trace}

Take $n = 4$, Q = 1101 (13) and M = 00011 (3). Subtracting M means adding its two's complement: invert 00011 to get 11100 and add 1, so $-M$ = 11101. In the table, ? marks the empty $q_0$ after a shift, and a 5-bit pattern of A is followed by its signed value where the sign matters.

| Cycle | Step | A | Q |
|:--|:--|:--|:--|
| | start | 00000 | 1101 |
| 1 | shift | 00001 | 101? |
| 1 | subtract M | 11110 (−2) | 101? |
| 1 | sign 1: $q_0 = 0$, restore | 00001 | 1010 |
| 2 | shift | 00011 | 010? |
| 2 | subtract M | 00000 (0) | 010? |
| 2 | sign 0: $q_0 = 1$ | 00000 | 0101 |
| 3 | shift | 00000 | 101? |
| 3 | subtract M | 11101 (−3) | 101? |
| 3 | sign 1: $q_0 = 0$, restore | 00000 | 1010 |
| 4 | shift | 00001 | 010? |
| 4 | subtract M | 11110 (−2) | 010? |
| 4 | sign 1: $q_0 = 0$, restore | 00001 | 0100 |

In cycle 1, $00001 + 11101 = 11110$. Its top bit has weight $-16$ in five bits, so the value is $-16 + 8 + 4 + 2 = -2$: 3 does not fit into 1, and the bit is 0. In cycle 2 the result is exactly 0, which has sign bit 0, so 3 fits into 3 and the bit is 1. After four cycles Q = 0100 = 4 and A = 00001 = 1, and $4 \times 3 + 1 = 13$.

The adder ran 7 times: 4 subtractions and 3 restores, one restore for every 0 in the quotient.

<ArkitekReplay input="verify/arkitek/restoring-13-3.json" label="Replay 13 ÷ 3 with restoring division in Arkitek" />

The same algorithm in C, with an `int` standing in for register A:

```c title="restoring.c"
#include <stdio.h>

int main(void) {
    int n = 4, M = 3, A = 0, ops = 0;
    unsigned Q = 13, mask = (1u << n) - 1;
    for (int i = 1; i <= n; i++) {
        A = 2 * A + (int)(Q >> (n - 1));  /* shift A and Q left */
        Q = (Q << 1) & mask;
        A = A - M;                        /* subtract M */
        ops++;
        if (A < 0) {                      /* q0 = 0, restore */
            A = A + M;
            ops++;
        } else {
            Q = Q | 1;                    /* q0 = 1 */
        }
        printf("cycle %d: A = %2d, Q = %u%u%u%u\n", i, A,
               Q >> 3 & 1, Q >> 2 & 1, Q >> 1 & 1, Q & 1);
    }
    printf("quotient %u, remainder %d, %d operations\n", Q, A, ops);
    return 0;
}
```

The shift is written as arithmetic: shifting A left doubles it, and the top bit of Q is added in. The program prints A and Q at the end of each cycle, which are the "restore" and "$q_0 = 1$" rows of the table:

```text output-of="restoring.c"
cycle 1: A =  1, Q = 1010
cycle 2: A =  0, Q = 0101
cycle 3: A =  0, Q = 1010
cycle 4: A =  1, Q = 0100
quotient 4, remainder 1, 7 operations
```

<Quiz id="q2" />

### Practice: 11 ÷ 5 {#restoring-practice}

**Problem.** Run restoring division with $n = 4$ on the dividend 1011 (11) and the divisor 0101 (5). Give A and Q after each cycle, the quotient, the remainder, and the number of adder operations.

> [!SOLUTION] Show solution
>
> 1. M = 00101, so $-M$ = 11011. Start with A = 00000 and Q = 1011.
> 2. Cycle 1: the shift gives A = 00001. Subtracting gives 11100 (−4), which is negative, so $q_0 = 0$ and the restore returns A to 00001. Q = 0110.
> 3. Cycle 2: the shift gives A = 00010. Subtracting gives 11101 (−3), so $q_0 = 0$ and A is restored to 00010. Q = 1100.
> 4. Cycle 3: the shift gives A = 00101. Subtracting gives exactly 00000. Its sign bit is 0, so $q_0 = 1$ and there is no restore. Q = 1001.
> 5. Cycle 4: the shift gives A = 00001. Subtracting gives 11100, so $q_0 = 0$ and A is restored to 00001. Q = 0010.
> 6. The quotient is 0010 (2) and the remainder is 00001 (1); check:
>
>    $$2 \times 5 + 1 = 11.$$
>
> 7. The adder ran 4 times to subtract and 3 times to restore, 7 operations in all.
>
> The trap is cycle 3. A result of 0 means the divisor fitted exactly. Treating 0 as a failure and restoring gives the quotient 0001 and a "remainder" of 6, larger than the divisor, which is impossible.

<Quiz id="q3" />

> [!DEEPER] Going deeper: why it works, and why n + 1 bits are enough
>
> **The invariant.** After cycle $i$, Q holds the quotient of the top $i$ dividend bits divided by M, and A holds the remainder of that division. Cycle $i+1$ forms $2A + b$, where $b$ is the next dividend bit, which is exactly the next partial dividend of long division. Since $0 \le A < M$ before the shift, $0 \le 2A + b \le 2M - 1$, so M fits at most once and one quotient bit suffices. The result of the subtraction then lies in
>
> $$-M \le 2A + b - M \le M - 1.$$
>
> **The width.** That range fits $n+1$ signed bits, because $M \le 2^n - 1$. The shifted value $2A + b$ itself can need $n+1$ unsigned bits: with M = 15 and A = 14, the shift gives 29 = 11101, which as a signed 5-bit number would read −3. The circuit does not care, because the adder works modulo $2^{n+1}$: 11101 minus 01111 is 01110, which is 14, the right answer with the right sign. Only the result of the add or subtract is read as signed, and it always fits.
>
> **Skipping the restore cycle.** A restore is just an addition that puts back the old value, so many designs never perform it. They compute $A - M$ into a temporary, look at its sign, and load it into A only when it is non-negative. This variant, sometimes called non-performing division, makes one adder pass per cycle at the cost of a multiplexer in front of A. Patterson and Hennessy present yet another arrangement first, with a $2n$-bit divisor register that shifts right past a $2n$-bit remainder, before refining it into the A-and-Q form used here.

> [!ARKITEK] Practice in Arkitek
> - [Long division in binary](arkitek:topic/div-longhand) steps through binary long division on your own numbers.
> - [The refined restoring divider](arkitek:topic/div-restore2) steps the combined remainder-and-quotient register through a division of your choice.
> - [The restoring divider](arkitek:lesson/div9-restore) walks through trial subtraction and restoring, then ends with questions on what gets restored.

## Non-restoring division {#non-restoring}

Every 0 in the quotient costs restoring division an extra adder operation, and the restore is immediately followed by another subtraction in the next cycle. Combining the two removes the restore altogether.

### Why the restore can be skipped {#skip-restore}

Follow A from one subtraction to the next. Write $b$ for the dividend bit that the shift brings in.

- If A is non-negative, the next cycle shifts and subtracts: the next result is $2A + b - M$.
- If A is negative, restoring division first restores to $A + M$, then shifts and subtracts:

$$
\begin{aligned}
2(A + M) + b - M &= 2A + 2M + b - M\\
&= 2A + b + M.
\end{aligned}
$$

So a negative A can be shifted as it is, and M added instead of subtracted; the result is the same. Check it on cycle 2 of the 13 ÷ 3 trace, where A was −2 after the subtraction and the next bit is 1. Restoring computes $-2 + 3 = 1$, then $2 \times 1 + 1 = 3$, then $3 - 3 = 0$. Without the restore, $2 \times (-2) + 1 = -3$, and $-3 + 3 = 0$. Both reach 0. The restore and the next subtraction merge into one addition.

### The algorithm {#nonrestoring-algorithm}

Start with A = 0 and the dividend in Q.

**Stage 1**, repeated $n$ times:

1. If the sign of A is 0, shift A and Q left and subtract M from A. If the sign of A is 1, shift A and Q left and add M to A.
2. If the sign of A is now 0, set $q_0 = 1$; otherwise set $q_0 = 0$.

**Stage 2**, once: if the sign of A is 1, add M to A.

Stage 2 is the **final remainder correction**. Inside Stage 1 a negative A is fixed by the next cycle's addition, but after the last cycle there is no next cycle. A negative A is not a valid remainder, so one addition of M makes it the true remainder. The quotient bits are already correct and Stage 2 does not touch Q.

### Trace: 13 ÷ 3 again {#nonrestoring-trace}

The same numbers: Q = 1101, M = 00011, $-M$ = 11101.

| Cycle | Sign of A | Step | A | Q |
|:--|:--|:--|:--|:--|
| | | start | 00000 | 1101 |
| 1 | 0 | shift | 00001 | 101? |
| 1 | | subtract M | 11110 (−2) | 1010 |
| 2 | 1 | shift | 11101 (−3) | 010? |
| 2 | | add M | 00000 (0) | 0101 |
| 3 | 0 | shift | 00000 | 101? |
| 3 | | subtract M | 11101 (−3) | 1010 |
| 4 | 1 | shift | 11011 (−5) | 010? |
| 4 | | add M | 11110 (−2) | 0100 |
| Stage 2 | 1 | add M | 00001 | 0100 |

In cycle 2 the negative A = 11110 is shifted as it stands, with the dividend bit 1 coming in, giving 11101 (−3), and adding M gives 0, the value restoring division reached. The quotient is 0100 (4) and, after Stage 2, the remainder is 00001 (1). The adder ran 5 times: 4 times in Stage 1 and once in Stage 2, against 7 times for restoring division.

<ArkitekReplay input="verify/arkitek/nonrestoring-13-3.json" label="Replay 13 ÷ 3 with non-restoring division in Arkitek" />

Arkitek draws A one bit wider than the circuit here, so its patterns carry an extra copy of the sign bit; the values are the same.

Figure 4 lines up the two traces. After each cycle's add or subtract, A holds the same value in both algorithms: −2, 0, −3 and −2. The quotient bit comes from the sign of that value, so the quotient bits agree as well. The algorithms differ only in what they do between those points.

![Two columns of boxes, restoring on the left and non-restoring on the right, one row per cycle of 13 divided by 3, with the quotient bit between them. Cycle 1: both subtract and get 11110 (−2); restoring then restores to 00001, while non-restoring notes that the next cycle shifts and adds M; the bit is 0. Cycle 2: restoring subtracts, non-restoring adds, and both get 00000 (0); the bit is 1. Cycle 3: both subtract and get 11101 (−3); restoring restores to 00000; the bit is 0. Cycle 4: restoring subtracts, non-restoring adds, and both get 11110 (−2); restoring restores to 00001 and non-restoring needs Stage 2; the bit is 0. Boxes with a negative value are shaded. A last row shows the remainder 00001 already in A for restoring, and Stage 2 turning 11110 into 00001 for non-restoring.](figures/compare-traces.svg)

*Figure 4. The value after each add or subtract is the same in both algorithms; non-restoring division drops the restores and pays once, in Stage 2.*

The program changes in two places: the sign of A, saved before the shift, chooses between adding and subtracting, and Stage 2 follows the loop.

```c title="nonrestoring.c"
#include <stdio.h>

int main(void) {
    int n = 4, M = 3, A = 0, ops = 0;
    unsigned Q = 13, mask = (1u << n) - 1;
    for (int i = 1; i <= n; i++) {
        int negative = A < 0;             /* sign of A decides */
        A = 2 * A + (int)(Q >> (n - 1));  /* shift A and Q left */
        Q = (Q << 1) & mask;
        A = negative ? A + M : A - M;     /* add or subtract M */
        ops++;
        if (A >= 0)
            Q = Q | 1;                    /* q0 = 1, else q0 = 0 */
        printf("cycle %d: A = %2d, Q = %u%u%u%u\n", i, A,
               Q >> 3 & 1, Q >> 2 & 1, Q >> 1 & 1, Q & 1);
    }
    if (A < 0) {                          /* Stage 2 */
        A = A + M;
        ops++;
        printf("stage 2: A = %2d\n", A);
    }
    printf("quotient %u, remainder %d, %d operations\n", Q, A, ops);
    return 0;
}
```

```text output-of="nonrestoring.c"
cycle 1: A = -2, Q = 1010
cycle 2: A =  0, Q = 0101
cycle 3: A = -3, Q = 1010
cycle 4: A = -2, Q = 0100
stage 2: A =  1
quotient 4, remainder 1, 5 operations
```

### Trace: 14 ÷ 4, no correction {#no-correction}

Here Q = 1110 (14), M = 00100 (4) and $-M$ = 11100. The sign of A after one cycle chooses the operation of the next. Two negative results occur in a row, so two additions follow each other.

| Cycle | Shift gives A | Then | A after | Q |
|:--|:--|:--|:--|:--|
| 1 | 00001 | − M | 11101 (−3) | 1100 |
| 2 | 11011 (−5) | + M | 11111 (−1) | 1000 |
| 3 | 11111 (−1) | + M | 00011 (3) | 0001 |
| 4 | 00110 (6) | − M | 00010 (2) | 0011 |

A is non-negative after cycle 4, so Stage 2 does nothing. The quotient is 0011 (3) and the remainder is 00010 (2): $3 \times 4 + 2 = 14$, with 4 operations.

**When Stage 2 runs.** The last quotient bit $q_0$ is 0 exactly when A is negative after the last cycle, and that is exactly when Stage 2 runs. Since $q_0$ is the lowest bit of the quotient, Stage 2 runs exactly when the quotient is even. For 13 ÷ 3 the quotient 4 is even and the correction ran; for 14 ÷ 4 the quotient 3 is odd and it did not.

<Quiz id="q4" />

<Quiz id="q5" />

### Practice: 11 ÷ 5 without restoring {#nonrestoring-practice}

**Problem.** Divide 1011 (11) by 0101 (5) with non-restoring division and $n = 4$. Give A after each cycle, say whether Stage 2 is needed, and compare the operation count with restoring division.

> [!SOLUTION] Show solution
>
> 1. Cycle 1: A is 0, so shift and subtract. The shift gives 00001, and $1 - 5 = -4$ = 11100, so $q_0 = 0$ and A stays negative.
> 2. Cycle 2: A is negative, so shift and add. The shift gives 11000 (−8), and $-8 + 5 = -3$ = 11101, so $q_0 = 0$. Restoring division also had −3 after its second subtraction.
> 3. Cycle 3: shift and add. The shift gives 11011 (−5), and $-5 + 5 = 0$, so $q_0 = 1$.
> 4. Cycle 4: shift and subtract. The shift gives 00001, and $1 - 5 = -4$ = 11100, so $q_0 = 0$.
> 5. A is negative after Stage 1, so Stage 2 adds M once: 11100 + 00101 = 00001. Q is 0010.
> 6. The quotient is 2 and the remainder is 1, as with restoring division, using
>
>    $$4 + 1 = 5$$
>
>    adder operations against 7. Reading 11100 as the remainder would be wrong: a remainder lies between 0 and $M - 1$.

> [!ARKITEK] Practice in Arkitek
> - [Non-restoring division](arkitek:topic/div-nonrestore) shows the add-or-subtract decision on your own operands.
> - [Non-restoring, step by step](arkitek:exercise/div9-x-nonrestore-steps) asks for each step of a trace and checks it.
> - [Non-restoring at 6 bits](arkitek:exercise/div9-x-nonrestore-big) is a longer trace with the final correction.

## Restoring or non-restoring {#comparison}

The two algorithms use the same registers and the same adder and produce the same quotient bits. They differ in how often the adder runs.

- **Restoring** makes one subtraction per cycle and one extra addition for every 0 bit of the quotient, leading zeros included. That is between $n$ and $2n$ operations.
- **Non-restoring** makes exactly one addition or subtraction per cycle, plus one more in Stage 2 when the quotient is even. That is $n$ or $n + 1$ operations.

They also make their decision at different times. Restoring division looks at the sign of A after a subtraction to decide whether to undo it. Non-restoring division looks at the same sign to decide whether the next cycle adds or subtracts. And restoring division always ends with the remainder ready in A, while non-restoring division sometimes needs the Stage 2 correction.

**Example: 200 ÷ 7 with $n = 8$.** Since $200 = 28 \times 7 + 4$, the 8-bit quotient is 00011100. Restoring division makes 8 subtractions and one restore for each of the 5 zeros, three leading and two trailing, so 13 operations. Non-restoring division makes 8 operations and, because 28 is even, one correction, so 9. A frequent mistake counts only the zeros of 11100 and gets 10 for restoring; the circuit tries all eight positions, including the leading ones.

The worst case for restoring is a dividend smaller than the divisor: the quotient is all zeros and every cycle restores, giving $2n = 16$ operations. Non-restoring never needs more than $n + 1 = 9$.

A program that runs both algorithms on every 8-bit dividend and every divisor from 1 to 255 confirms these bounds and compares every result with C's `/` and `%`:

```text output-of="divider.c"
 n    a / m    q   r  restoring  non-restoring
 4   13 / 3    4   1      7 ops        5 ops
 4   14 / 4    3   2      6 ops        4 ops
 4   11 / 5    2   1      7 ops        5 ops
 4   15 / 4    3   3      6 ops        4 ops
 8  200 / 7   28   4     13 ops        9 ops
65280 pairs, 0 wrong
restoring: 8 to 16 ops, non-restoring: 8 to 9 ops
```

<details><summary>Full program: both dividers and the exhaustive test</summary>

```c title="divider.c"
#include <stdio.h>

/* Both dividers for an n-bit unsigned dividend a and divisor m >= 1.
   An int stands in for the (n+1)-bit register A. Each function stores
   the quotient and the remainder and returns the adder operations. */
static int restoring(int n, unsigned a, int m, unsigned *q, int *r) {
    int A = 0, ops = 0;
    unsigned Q = a, mask = (1u << n) - 1;
    for (int i = 0; i < n; i++) {
        A = 2 * A + (int)(Q >> (n - 1));
        Q = (Q << 1) & mask;
        A -= m; ops++;
        if (A < 0) { A += m; ops++; } else Q |= 1;
    }
    *q = Q; *r = A;
    return ops;
}

static int nonrestoring(int n, unsigned a, int m, unsigned *q, int *r) {
    int A = 0, ops = 0;
    unsigned Q = a, mask = (1u << n) - 1;
    for (int i = 0; i < n; i++) {
        int negative = A < 0;
        A = 2 * A + (int)(Q >> (n - 1));
        Q = (Q << 1) & mask;
        A = negative ? A + m : A - m; ops++;
        if (A >= 0) Q |= 1;
    }
    if (A < 0) { A += m; ops++; }
    *q = Q; *r = A;
    return ops;
}

int main(void) {
    int n[] = {4, 4, 4, 4, 8}, m[] = {3, 4, 5, 4, 7};
    unsigned a[] = {13, 14, 11, 15, 200}, q1, q2;
    int r1, r2;
    printf(" n    a / m    q   r  restoring  non-restoring\n");
    for (int i = 0; i < 5; i++) {
        int o1 = restoring(n[i], a[i], m[i], &q1, &r1);
        int o2 = nonrestoring(n[i], a[i], m[i], &q2, &r2);
        printf("%2d  %3u / %d  %3u  %2d  %5d ops  %7d ops\n",
               n[i], a[i], m[i], q1, r1, o1, o2);
        if (q1 != q2 || r1 != r2) printf("  the two dividers disagree\n");
    }
    /* every 8-bit dividend and every divisor from 1 to 255 */
    long pairs = 0, bad = 0;
    int lo1 = 99, hi1 = 0, lo2 = 99, hi2 = 0;
    for (unsigned x = 0; x < 256; x++)
        for (int d = 1; d < 256; d++) {
            int o1 = restoring(8, x, d, &q1, &r1);
            int o2 = nonrestoring(8, x, d, &q2, &r2);
            pairs++;
            if (q1 != x / (unsigned)d || r1 != (int)(x % (unsigned)d)) bad++;
            if (q2 != q1 || r2 != r1) bad++;
            if (o1 < lo1) lo1 = o1;
            if (o1 > hi1) hi1 = o1;
            if (o2 < lo2) lo2 = o2;
            if (o2 > hi2) hi2 = o2;
        }
    printf("%ld pairs, %ld wrong\n", pairs, bad);
    printf("restoring: %d to %d ops, non-restoring: %d to %d ops\n",
           lo1, hi1, lo2, hi2);
    return 0;
}
```

</details>

Counting operations is a fair measure only if every cycle costs the same. In both algorithms each operation is a full $(n+1)$-bit addition whose carry must ripple or look ahead across all bits before the sign is known, and that addition sets the length of the cycle.

<Quiz id="q6" />

## Signed division {#signed-division}

[Booth recoding](/multiplication-and-booth#booth-recoding) gave multiplication a direct way to handle two's-complement operands. Division has no equally simple direct method, so the usual approach converts the operands to positive values, divides, and then fixes the signs of the results.

Take −23 ÷ 5. Dividing the magnitudes, 23 ÷ 5, gives quotient 4 and remainder 3. Then two rules fix the signs:

- The quotient is negative when the operands have different signs, so it is −4.
- The remainder takes the sign of the dividend, so it is −3.

Check: $-4 \times 5 + (-3) = -23$. These rules make the quotient the true quotient **truncated toward zero** ($-23/5 = -4.6$ becomes −4), and the identity dividend $= q \times \text{divisor} + r$ always holds. They are the rules of C since C99 (C89 left the rounding direction for negative operands to the implementation), and also of Java, RISC-V's `div` and `rem`, and x86's `idiv`.

The program below prints C's quotient and remainder for every combination of signs, with their 8-bit patterns, and multiplies back.

```c title="sdiv.c"
#include <stdio.h>

static void bits8(int v) {
    for (int b = 7; b >= 0; b--)
        putchar('0' + (int)(((unsigned)v >> b) & 1u));
}

int main(void) {
    int a[] = {13, 23, -23, 23, -23}, b[] = {3, 5, 5, -5, -5};
    for (int i = 0; i < 5; i++) {
        int q = a[i] / b[i], r = a[i] % b[i];
        printf("%3d/%2d  q %2d ", a[i], b[i], q);
        bits8(q);
        printf("  r %2d ", r);
        bits8(r);
        printf("  %3d\n", q * b[i] + r);
    }
    return 0;
}
```

```text output-of="sdiv.c"
 13/ 3  q  4 00000100  r  1 00000001   13
 23/ 5  q  4 00000100  r  3 00000011   23
-23/ 5  q -4 11111100  r -3 11111101  -23
 23/-5  q -4 11111100  r  3 00000011   23
-23/-5  q  4 00000100  r -3 11111101  -23
```

The first line is the 13 ÷ 3 of the traces. In the fourth line the remainder is +3 although the divisor is negative, because the remainder follows the dividend. In every line, $q \times b + r$ gives back the dividend.

<ArkitekReplay input="verify/arkitek/signed-m23-5.json" label="Replay −23 ÷ 5 by sign conversion in Arkitek" />

Truncation is one of several conventions, and languages disagree:

| Rule | −23 and 5 | 23 and −5 | Used by |
|:--|:--|:--|:--|
| truncate toward zero | q −4, r −3 | q −4, r 3 | C, Java, RISC-V, x86 |
| floor | q −5, r 2 | q −5, r −2 | Python `//` and `%` |
| Euclidean ($r \ge 0$) | q −5, r 2 | q −4, r 3 | Rust `div_euclid`, `rem_euclid` |

Under floor division the remainder takes the sign of the divisor. Code ported between C and Python therefore changes behaviour for negative operands, a classic source of bugs.

> [!DEEPER] Going deeper: shifting is not dividing
>
> For a non-negative $x$, $x / 2^k$ equals $x$ shifted right by $k$. For a negative $x$ they differ, because an [arithmetic right shift](/multiplication-and-booth#asr) rounds toward minus infinity (it is floor division by $2^k$) while C's `/` truncates toward zero. With $x = -7$:
>
> $$
> \begin{aligned}
> -7 \gg 1 &= -4,\\
> -7 / 2 &= -3.
> \end{aligned}
> $$
>
> So a compiler cannot turn a signed `x / 2` into a single shift. It adds $2^k - 1$ to a negative $x$ before shifting, which moves the rounding to zero. (Shifting a negative value right is itself implementation-defined in C; the usual compilers shift arithmetically.)

### Division instructions and their corner cases {#division-instructions}

RISC-V puts division in its M extension: `div` and `divu` give the signed and unsigned quotient, and `rem` and `remu` the remainders. MIPS has one instruction for both: `div` writes the quotient into the special register LO and the remainder into HI, and `mflo` and `mfhi` copy them out, just as `mult` [did for products](/multiplication-and-booth#real-products). A compiler turns `a / b` and `a % b` on `int` into the following.

```asm
# int quo(int a, int b) { return a / b; }
# int rem(int a, int b) { return a % b; }

# RISC-V (RV32IM)
quo:    div   a0, a0, a1
        ret
rem:    rem   a0, a0, a1
        ret

# MIPS32
quo:    div   $zero, $4, $5    # LO = quotient, HI = remainder
        teq   $5, $zero, 7     # trap if the divisor is 0
        jr    $ra
        mflo  $2               # runs in the branch delay slot
rem:    div   $zero, $4, $5
        teq   $5, $zero, 7
        jr    $ra
        mfhi  $2
```

The `mflo` after `jr` sits in the [branch delay slot](/memory-and-branch-delays), so it executes before the return takes effect. MIPS32 Release 6 replaced this pair with `div` and `mod`, which write a general register directly, as RISC-V does. AArch64 has `sdiv` but no remainder instruction; compilers compute $a - q \times b$ with one multiply-subtract.

Two inputs have no proper answer: a divisor of 0, and the most negative number divided by −1, whose true quotient $2^{31}$ does not fit in 32 bits. The architectures handle them differently.

| Case | RISC-V `div`, `rem` | x86 `idiv` | MIPS `div` |
|:--|:--|:--|:--|
| $x / 0$ | quotient −1 (all ones), remainder $x$ | trap | result unpredictable |
| $-2^{31} / (-1)$ | quotient $-2^{31}$, remainder 0 | trap | no trap; overflow ignored |

RISC-V never traps on division. Its designers did not want division to be the only arithmetic instruction that traps, and a program that cares can test the divisor with one branch. For `divu` the zero-divisor results are exactly what a restoring divider produces anyway: with M = 0 every trial subtraction succeeds, so every quotient bit is 1, and A collects the dividend bits one by one and ends holding the dividend. The spec gives signed `div` the same all-ones quotient so that one unsigned divider can serve both, although the sign fix-up would otherwise turn it into +1 for a negative dividend. On x86 both cases raise a divide error, which Linux delivers to the program as the signal SIGFPE. MIPS never traps on division: a zero divisor leaves the result unpredictable, which is why the compiler inserts the `teq` trap above, and overflow is simply ignored. In C both cases are undefined behaviour, so a portable program must test before it divides. Running the 32-bit RISC-V instructions on these inputs gives exactly the table's values, including $-23 / 5 = -4$ with remainder −3, and `divu` by 0 gives 4294967295, the all-ones pattern.

<Quiz id="q7" />

<Quiz id="q8" />

> [!DEEPER] Going deeper: dividing by a constant without dividing
>
> When the divisor is a constant, compilers avoid the divider entirely. For unsigned 32-bit $x$,
>
> $$
> \begin{aligned}
> \left\lfloor \frac{x}{10} \right\rfloor &= \left\lfloor \frac{x \cdot m}{2^{35}} \right\rfloor,\\
> m &= \left\lceil \frac{2^{35}}{10} \right\rceil .
> \end{aligned}
> $$
>
> Here $m = 3435973837$ exceeds $2^{35}/10$ by $0.2$, so $x \cdot m / 2^{35}$ exceeds $x/10$ by $0.2x/2^{35}$, which is less than $0.025$ for every 32-bit $x$. That error is smaller than the gap of at least $0.1$ between $x/10$ and the next integer, so the floor is unchanged; a program that tries all $2^{32}$ values finds no exception. On 32-bit RISC-V the compiler builds $m$ with `lui a1, 838861` and `addi a1, a1, -819`, multiplies with `mulhu` (the high 32 bits, a shift by 32) and finishes with `srli a0, a0, 3`, for a total shift of 35. A multiply takes a few cycles, as the measurement below shows for this machine, while a divide takes many more.

## Faster division: SRT {#srt}

Restoring and non-restoring division produce one quotient bit per cycle, and every cycle contains a full carry-propagating addition, because the next step depends on the exact sign of A. Real processors are faster, but division remains far slower than [multiplication](/fast-multiplication#multiply-instruction). How a pipeline makes room for such a long-latency unit is covered under [operations that take many cycles](/exceptions-and-long-latency-pipelines#multicycle).

> [!REALRUN] On a real machine
>
> A chain of 100 million divisions, each waiting for the result of the one before, measures the latency of the divide instruction. Each step divides by 3 and adds a constant to keep the dividend large. On an Intel Core i9-13900K (gcc, optimised build):
>
> ```text output-of="divchain"
> 64-bit divide:   2.73 ns per step
> 32-bit divide:   2.19 ns per step
> 64-bit multiply: 0.55 ns per step
> add:             0.18 ns per step
> (x = 13835058055282163711, w = 3221225471, y = 5478338451055735809, z = 300000001)
> ```
>
> An addition takes one cycle, so 0.18 ns is one cycle of a core running at about 5.6 GHz. Subtracting the add from each divide step leaves about 14 cycles for a 64-bit divide and 11 for a 32-bit divide, against about 3 for a multiply. A radix-2 divider would need 64 cycles for 64 quotient bits, so this divider produces several bits per cycle, and still takes almost five times as long as the multiplier.

<details><summary>Full program: the divide chain</summary>

```c title="divchain.c"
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
    const unsigned long n = 100000000, top = 1ul << 63;
    unsigned long k = (unsigned long)argc + 2;   /* 3, unknown to the compiler */
    unsigned long x = top, y = 1, z = 1;
    unsigned int w = 1u << 31, k32 = (unsigned int)k;
    double t0 = now();
    for (unsigned long i = 0; i < n; i++) {
        x = x / k + top;              /* 64-bit divide, waits for the last one */
        __asm__ __volatile__("" : "+r"(x));
    }
    double t1 = now();
    for (unsigned long i = 0; i < n; i++) {
        w = w / k32 + (1u << 31);     /* 32-bit divide */
        __asm__ __volatile__("" : "+r"(w));
    }
    double t2 = now();
    for (unsigned long i = 0; i < n; i++) {
        y = y * k;                    /* 64-bit multiply */
        __asm__ __volatile__("" : "+r"(y));
    }
    double t3 = now();
    for (unsigned long i = 0; i < n; i++) {
        z = z + k;                    /* add */
        __asm__ __volatile__("" : "+r"(z));
    }
    double t4 = now();
    printf("64-bit divide:   %.2f ns per step\n", (t1 - t0) / n * 1e9);
    printf("32-bit divide:   %.2f ns per step\n", (t2 - t1) / n * 1e9);
    printf("64-bit multiply: %.2f ns per step\n", (t3 - t2) / n * 1e9);
    printf("add:             %.2f ns per step\n", (t4 - t3) / n * 1e9);
    printf("(x = %lu, w = %u, y = %lu, z = %lu)\n", x, w, y, z);
    return 0;
}
```

The divisor comes from the argument count, so the compiler cannot replace the division by a multiplication, and the empty `__asm__` statement stops it from merging the steps of a chain.

</details>

### Radix-2 SRT {#srt-radix-2}

The method used in fast dividers is named **SRT** after Sweeney, Robertson and Tocher, who found it independently around 1958. It is usually described for fractions: the divisor $d$ is normalised so that $\tfrac12 \le d < 1$, the dividend $x$ satisfies $|x| < d$, and the partial remainder $r$ starts at $x$ and stays in the range $-d \le r < d$.

The idea is to allow a third quotient digit. Each step doubles $r$, picks a digit $q \in \{-1, 0, +1\}$, and sets the new remainder to $2r - q\,d$. The selection rule is

$$
q = \begin{cases}
+1 & \text{if } 2r \ge \tfrac12,\\
-1 & \text{if } 2r < -\tfrac12,\\
\ \ 0 & \text{otherwise.}
\end{cases}
$$

Digit +1 is a subtraction, as in restoring division, and digit −1 is an addition, as in non-restoring division. The new digit 0 does nothing at all.

Why is this faster? Digit +1 keeps the new remainder in range whenever $0 \le 2r < 2d$, and digit 0 whenever $-d \le 2r < d$. These ranges overlap, so near the boundary both choices are correct, and the comparison with $\tfrac12$ does not have to be exact. A few leading bits of $2r$ decide the digit. The remainder can therefore be kept in [carry-save form](/fast-multiplication#carry-save-addition), as two vectors whose sum is never computed in full, and each step costs a carry-save adder plus a small lookup, with no carry running across the word.

![A horizontal axis for 2r from −1.5 to 1.5, for the divisor d = 0.75. Three bars above it show where each digit keeps the new remainder in range: digit −1 from −1.5 up to 0, digit 0 from −0.75 up to 0.75, and digit +1 from 0 up to 1.5. The bars overlap between −0.75 and 0 and between 0 and 0.75. Below the axis, the selection rule divides it at −0.5 and 0.5 into regions labelled −1, 0 and +1; both thresholds fall inside the overlaps. Dots on the axis mark the 2r values of the worked example: 0.625, −0.25, −0.5 and −1.](figures/srt-selection.svg)

*Figure 5. Radix-2 SRT with d = 0.75. Where the bars overlap, two digits are both correct, so the thresholds ±½ can be fixed and checked on a few bits.*

**Example.** Divide $x = 0.3125$ by $d = 0.75$ to 8 quotient digits. In the table, $Q$ is the quotient so far, written with the digit −1 as $\bar 1$.

| Step | $2r$ | Digit | New $r$ | $Q$ |
|:--|:--|:--|:--|:--|
| 1 | 0.625 | 1 | −0.125 | 0.1 |
| 2 | −0.25 | 0 | −0.25 | 0.10 |
| 3 | −0.5 | 0 | −0.5 | 0.100 |
| 4 | −1 | −1 | −0.25 | 0.100$\bar 1$ |
| 5 | −0.5 | 0 | −0.5 | 0.100$\bar 1$0 |
| 6 | −1 | −1 | −0.25 | 0.100$\bar 1$0$\bar 1$ |
| 7 | −0.5 | 0 | −0.5 | 0.100$\bar 1$0$\bar 1$0 |
| 8 | −1 | −1 | −0.25 | 0.100$\bar 1$0$\bar 1$0$\bar 1$ |

In step 3, $2r = -0.5$ is not below $-\tfrac12$, so the digit is 0. The digits become an ordinary binary number by subtracting the pattern of the −1 digits from the pattern of the +1 digits:

$$
\begin{aligned}
Q &= 0.10000000 - 0.00010101\\
&= 0.01101011 = \tfrac{107}{256}.
\end{aligned}
$$

The final remainder is negative, so as in Stage 2 one correction follows: subtract one unit in the last place from $Q$ and add $d$ to the remainder. The result is $Q = 0.01101010 = 0.4140625$, which is $\tfrac{106}{256}$, the exact quotient $0.41666\ldots$ truncated to 8 bits.

<ArkitekReplay input="verify/arkitek/srt2-0p3125.json" label="Replay this SRT division in Arkitek" />

### Radix 4 and the Pentium FDIV bug {#fdiv-bug}

A radix-4 SRT divider produces two quotient bits per step, using digits from −2 to +2 and multiples of the divisor that need only shifts. Its digit is chosen by a table indexed by a few leading bits of the partial remainder and of the divisor. The Intel Pentium used such a divider in its floating-point unit. In 1994 Thomas Nicely, a mathematician at Lynchburg College, noticed wrong results while summing reciprocals of prime numbers. The cause turned out to be five entries of the 1066-entry digit table that should have held +2 but gave 0. Those entries are reached only for a few divisor patterns and only after particular remainders, so ordinary testing had missed them.

The best-known example is

$$
\frac{4195835}{3145727} = 1.333820449136\ldots,
$$

for which a faulty Pentium returned 1.333739068902, wrong from the fourth decimal on. Multiplying back exposes it at once: the correct quotient gives $x - (x/y) \cdot y = 0$, while the Pentium's gives 256. Intel offered to replace the processors and took a charge of 475 million dollars. The bug is a standard case study in verification: a divider whose selection table is wrong in a handful of cells still gives the right answer for almost every input.

> [!ARKITEK] Practice in Arkitek
> - [SRT division, radix 2](arkitek:topic/div-srt2) plots each step on the remainder-divisor plane.
> - [Near the top of the range](arkitek:exercise/div9-x-srt-pick2) gives a divisor and a shifted remainder and asks for a valid digit and the new remainder.
> - [A radix-4 digit](arkitek:exercise/div9-x-srt4-pick1) asks you to pick a digit from the radix-4 table.

Floating-point division divides the significands of two numbers with exactly this kind of hardware, then subtracts the exponents and rounds; the Pentium flaw lived in that path. [Floating-point arithmetic](/floating-point-arithmetic#multiply-divide) continues from there.

## Sources {#sources}

- The divider circuit, the restoring and non-restoring algorithms and the 13 ÷ 3 example follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th edition, McGraw-Hill, 2012, chapter 9 (section on integer division).
- D. A. Patterson and J. L. Hennessy, Computer Organization and Design, RISC-V Edition, Morgan Kaufmann, for the first and refined restoring dividers and for division instructions.
- *The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA*, chapter "M" Extension for Integer Multiplication and Division, for the results of division by zero and of overflow.
- J. E. Robertson, "A New Class of Digital Division Methods", *IRE Transactions on Electronic Computers*, EC-7(3), 1958, pp. 218–222, for SRT division.
- A. Edelman, "The Mathematics of the Pentium Division Bug", *SIAM Review* 39(1), 1997, pp. 54–67, for the table, the missing entries and the example quotient.
