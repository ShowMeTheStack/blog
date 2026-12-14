---
title: "Design Study: An ALU for a Small Processor"
slug: "design-an-alu"
date: "2026-12-13"
updated: "2026-12-13"
description: "A worked design of the ALU and multiply unit for a small 32-bit processor under a 20-gate-delay and 2000-gate budget: choosing the adder, sharing it for subtraction, generating the N, Z, V and C flags, picking a shifter and a multiplier, and checking both budgets."
tags: ["computer-architecture", "alu", "carry-lookahead", "condition-flags", "barrel-shifter", "bit-pair-recoding", "design-study", "risc-v"]
series: "coa"
series_order: 40
teaches: ["alu-operation-set", "adder-choice-by-delay", "flag-generation", "alu-cost-delay-budget"]
mentions: ["ripple-carry-delay", "carry-lookahead-4-bit", "two-level-16-bit-cla", "three-level-64-bit-cla", "add-sub-unit-with-xor", "overflow-from-carries", "gate-delay-counting", "sequential-multiplier-c-a-q", "booth-recoding", "bit-pair-recoding", "csa-tree-levels", "array-multiplier-delay", "arithmetic-shift-right", "condition-codes-vs-compare-and-branch", "performance-equation", "alu-and-muxb"]
prerequisites: ["computer-arithmetic-from-fast-adders-to-floating-point", "multiplication-and-booth", "fast-multiplication", "instruction-execution-and-the-datapath", "the-cpu-performance-equation"]
merged_from: []
---

The arithmetic chapters built the parts one at a time: adders of several speeds, the add/subtract unit, overflow detection, sequential and Booth multipliers, bit-pair recoding and carry-save trees. This chapter designs the arithmetic and logic unit (ALU) and the multiply unit of a small 32-bit processor from them, under a time budget in gate delays and a cost budget in gates. A naive first design misses the time budget badly, and five decisions, each made by counting delays and gates, turn it into one that meets both budgets.

**Prerequisites:** [Adders and carry lookahead](/computer-arithmetic-from-fast-adders-to-floating-point) for ripple-carry and lookahead delays, the add/subtract unit and the overflow rule; [Multiplication and Booth](/multiplication-and-booth) and [Fast multiplication](/fast-multiplication) for the multipliers; [the five-stage datapath](/instruction-execution-and-the-datapath#datapath) for RA, MuxB and RZ; and [the CPU performance equation](/the-cpu-performance-equation) for CPI.

## The brief: what the ALU must do {#the-brief}

The processor is a 32-bit machine with the five-step datapath of [the datapath chapter](/instruction-execution-and-the-datapath#alu-muxb). The ALU works in the Compute step. Its first operand X comes from register RA, which holds the first source register read from the register file, and its second operand Y comes from MuxB, which chooses between the second source register and the instruction's immediate value. The ALU's result goes into RZ.

The operations it must provide are listed below. Register names follow RISC-V, so `add x7, x3, x12` means x7 ← x3 + x12.

| Operation | Computes | Flags |
|:--|:--|:--|
| Add, Subtract | X + Y, X − Y | N, Z, V and C set |
| Compare | X − Y, result not written | N, Z, V and C set |
| And, Or, Xor | bit by bit | N and Z set, V and C cleared |
| LShiftL, LShiftR, AShiftR | X shifted by a count of 0 to 31 | N and Z set, V and C cleared |
| Multiply (optional) | 32 × 32 signed, 64-bit product in two registers | unchanged |

The three shifts are logical left, logical right and [arithmetic right](/multiplication-and-booth#asr); the arithmetic shift fills the vacated bits with copies of the sign bit.

> [!DEFINITION] The four condition flags
>
> - **N** (negative) is 1 when the result's sign bit is 1.
> - **Z** (zero) is 1 when every bit of the result is 0.
> - **V** (overflow) is 1 when a signed addition or subtraction gives a result that does not fit in 32 bits.
> - **C** (carry) is the carry out of the top bit of the adder.

This processor keeps the flags in a status register that later conditional branches read, as [condition-code machines](/demystifying-instruction-set-architecture#condition-codes) such as x86 and ARM do. RISC-V and MIPS have no flags register; the [section on compare-and-branch ISAs](#no-flags) shows that they need the same three signals anyway.

The multiply instruction writes its 64-bit product into two registers, as MIPS `mult` writes [the HI and LO registers](/multiplication-and-booth#real-products). RISC-V obtains the same product with two instructions, `mul` for the low 32 bits and `mulh` for the high 32 bits.

## The budgets {#budgets}

A design study needs numbers to decide with. This one has a time budget, a cost budget and a workload.

**Time.** The clock runs at 1 GHz, so a cycle lasts 1 ns. Reading the operands out of RA and MuxB and setting up RZ takes 0.2 ns, which leaves 0.8 ns for the ALU. With a gate delay of 40 ps, that is

$$
\frac{0.8\ \text{ns}}{40\ \text{ps}} = 20 \text{ gate delays}.
$$

Every output of the ALU, the flags included, must be ready within 20 gate delays of the operands.

**Cost.** The ALU and the multiply unit together may use at most 2000 gates. Registers are counted separately.

**Counting rules.** The rules are the ones used in [the adder chapters](/computer-arithmetic-from-fast-adders-to-floating-point#design-tradeoffs). An AND, OR, XOR or NOR gate with up to 5 inputs counts as 1 gate and adds 1 gate delay. A NOT gate is free, because both polarities of every signal are assumed available. A full adder is 5 gates: one 3-input XOR for the sum and three ANDs and an OR for the carry. The operation-select lines are decoded before the Compute step and are ready at time 0.

**Workload.** If the ALU never makes an instruction wait, the processor averages 1.4 cycles per instruction (CPI). Multiplies are 2% of the instructions. Shifts are 8%, and their average count is 5. An instruction that keeps the ALU busy for $k$ cycles adds $k - 1$ cycles, so

$$
\begin{aligned}
\text{CPI} = 1.4 &+ 0.02\,(m - 1)\\
&+ 0.08\,(s - 1),
\end{aligned}
$$

where $m$ is the number of cycles a multiply takes and $s$ the average number of cycles a shift takes. Time per instruction is CPI times the clock period.

<Quiz id="q1" />

## A naive first design {#naive}

The simplest design uses the slowest parts from the earlier chapters:

- a 32-bit ripple-carry adder for Add;
- a second 32-bit ripple-carry adder for Subtract and Compare, which computes $X + \overline{Y} + 1$;
- a logic unit that forms AND, OR and XOR of every bit pair and selects one;
- a shifter that moves the operand one position per cycle, so a shift by 5 takes 5 cycles;
- a 5-way select that picks the adder, the subtractor, the logic unit, the shifter or the product;
- for Multiply, the sequential shift-and-add multiplier, with its own 32-bit ripple-carry adder.

**Problem.** Does this design meet the time budget and the gate budget? What is its time per instruction? Does its multiplier give correct products?

> [!SOLUTION] Show solution
>
> 1. The longest path runs through the ripple adder. Its top sum bit $s_{31}$ is ready at $2n - 1 = 63$ gate delays. The result select adds 2, and the Z flag, which must look at every result bit, adds 3 more:
>
>    $$
>    63 + 2 + 3 = 68 \text{ gate delays}.
>    $$
>
> 2. In time, $68 \times 40\ \text{ps} = 2.72\ \text{ns}$. Adding the 0.2 ns of register overhead gives a clock period of 2.92 ns, about 342 MHz. The design needs 3.4 times the budget of 20 gate delays.
>
> 3. The gates are well inside the budget:
>
>    | Part | Gates |
>    |:--|--:|
>    | adder | 160 |
>    | subtractor | 160 |
>    | logic unit | 224 |
>    | one-position shifter | 130 |
>    | 5-way select | 192 |
>    | flags | 18 |
>    | multiply unit | 288 |
>    | total | 1172 |
>
> 4. A multiply takes 32 cycles, 31 extra. A shift by the average count of 5 takes 5 cycles, 4 extra. So
>
>    $$
>    \begin{aligned}
>    \text{CPI} &= 1.4 + 0.02 \times 31 + 0.08 \times 4\\
>    &= 2.34,\\
>    \text{time} &= 2.34 \times 2.92\ \text{ns}\\
>    &\approx 6.83\ \text{ns per instruction}.
>    \end{aligned}
>    $$
>
> 5. The shift-and-add multiplier treats both operands as unsigned. In 4 bits, $1101 \times 0101$ means $-3 \times 5$, whose product is $-15$, but the circuit produces $0100\,0001 = 65$, which is $13 \times 5$. It fails the requirement of a signed multiply.

The naive design uses about 59% of the gate budget but runs at about a third of the required clock rate, and its multiplier is wrong for negative operands.

## The plan: five decisions {#plan}

Figure 1 shows the structure that every candidate shares. X and Y feed three units that work in parallel, an adder, a logic unit and a shifter, and a fourth input brings the product halves from the multiply unit. A result select passes one of them to RZ, and the flag logic reads the result and the adder's carries.

![Block diagram. X from RA and Y from MuxB run down two buses on the left. Y passes through a row of XOR gates, ready at 1, into a two-level lookahead adder whose sum is ready at 11. X and Y also feed a logic unit ready at 3 and a five-level shifter ready at 11. A product input comes from the multiply unit. A result select delivers r at 13 to RZ. The flag logic reads r and, by a dashed line, the adder carries c32 and c31, and has Z ready at 16; the flags go to the status register.](figures/alu-block.svg)

*Figure 1. The ALU this chapter arrives at, with the time in gate delays at which each part's output is ready.*

The design is settled by five decisions, each judged by its delay and its gate count:

1. the adder: ripple carry or lookahead, and how many levels of lookahead;
2. subtraction: a second adder, or XOR gates on Y that let one adder do both;
3. the flag logic for N, Z, V and C;
4. the shifter;
5. the multiplier.

## Decision 1: the adder {#adder-choice}

The adder sets the length of the longest path, so it comes first. The table lists three 32-bit adders from [the adder chapter](/computer-arithmetic-from-fast-adders-to-floating-point#three-level-64). The second column gives the times of the top sum bit $s_{31}$ and the carry out $c_{32}$ for the adder alone. The ALU puts a row of XOR gates in front of Y (Decision 2), which delays everything by one gate, as the third column shows.

| Adder | $s_{31}$, $c_{32}$ alone | $s_{31}$ in the ALU | Z at $s_{31} + 5$ | Gates in the ALU |
|:--|:--|--:|--:|--:|
| ripple carry | 63, 64 | 64 | 69 | 192 |
| 4-bit lookahead blocks, carries ripple between them | 18, 17 | 19 | 24 | 240 |
| two levels: two 16-bit lookahead adders in a cascade | 10, 7 | 11 | 16 | 268 |

After $s_{31}$ the result still has to pass the result select (2 gate delays) and the Z flag (3 more), so Z is ready at $s_{31} + 5$, and this must be at most 20. Only the two-level adder passes. It costs 28 gates more than the rippling blocks and brings Z from 24 down to 16.

A third level of lookahead does not help at 32 bits. With two 16-bit groups, the third level's extra gates delay the block carries: $c_{16}$ arrives at 6 instead of 5, and $s_{31}$ at 11 instead of 10. The third level pays off at 64 bits, where it replaces a cascade of four 16-bit adders.

<Quiz id="q2" />

### Inside the chosen adder {#adder-timeline}

Following the chosen adder gate by gate, with the XOR row included, shows where the 11 comes from.

- Every bit of Y passes an XOR gate, so $y'_i$ is ready at 1.
- One gate later, every bit generate $G_i = x_i y'_i$ and propagate $P_i = x_i \oplus y'_i$ is ready, at 2.
- Each 4-bit block forms its block propagate $P^{I}_k$, a single AND, at 3, and its block generate $G^{I}_k$, an AND-OR, at 4.
- The second level of the lower 16-bit adder produces the block carries $c_4$, $c_8$, $c_{12}$ and $c_{16}$ two gate delays after $G^{I}_k$, at 6.
- The second level of the upper 16-bit adder produces $c_{20}$ to $c_{32}$ two gate delays after $c_{16}$, at 8.
- Inside the top block, $c_{31}$ follows $c_{28}$ by two gate delays, at 10, and one more XOR gives $s_{31}$ at 11.

The gates are counted as in the adder chapter. Each 4-bit block has four bit cells of 3 gates each (generate, propagate and sum), 9 gates for its internal carries $c_1$ to $c_3$, and 5 for $G^{I}$ and $P^{I}$, so 26 gates. The adder has 8 blocks, two second-level circuits of 14 gates each and the 32 XOR gates on Y:

$$
8 \times 26 + 2 \times 14 + 32 = 268.
$$

Without the XOR row the adder alone is 236 gates.

## Decision 2: one adder for add and subtract {#subtract}

Subtraction computes $X - Y = X + \overline{Y} + 1$. There are two ways to provide it.

- **Option A.** As in the naive design, add a second two-level adder that computes $X + \overline{Y} + 1$. It needs no XOR gates: $\overline{Y}$ is free and the carry-in is tied to 1.
- **Option B.** Put [an XOR gate on every bit of Y](/computer-arithmetic-from-fast-adders-to-floating-point#add-sub-unit), controlled by the Add/Sub line, and feed the same line into the adder's carry-in $c_0$. With the line at 0 the adder computes $X + Y$; with it at 1, each XOR inverts its bit and the adder computes $X + \overline{Y} + 1$.

Option A keeps the XOR off the adder path, so its adder alone would put Z at $10 + 5 = 15$, but the whole ALU grows to 1526 gates. Option B puts Z at $11 + 5 = 16$ and the ALU needs 1285 gates. B saves 241 gates at the price of one gate delay: 204 gates of the second adder (its 236 gates less the 32 XOR gates it makes unnecessary), 32 gates because the result select needs 4 inputs instead of 5, and 5 gates of a second set of V and C logic. Since 16 is within 20, the delay is affordable, and B is the choice.

Compare uses the same unit. It is a subtraction whose result is not written to a register, so it produces exactly the same flags.

## Decision 3: the flags {#flags}

The flags are cheap in gates but sit at the end of the longest path, so their logic deserves the same counting as the adder.

### The Z flag tree {#z-tree}

Z must be 1 exactly when all 32 result bits are 0. The bits are ready at 13, after the adder or shifter (11) and the result select (2). A 32-input NOR would do it in one gate, but a gate may have at most 5 inputs, so Z is built as a tree, shown in Figure 2.

1. Seven OR gates take the bits in groups of five, the last gate taking the remaining two. They are ready at 14.
2. Two OR gates combine the first five outputs and the last two. They are ready at 15.
3. A NOR gate combines these two. Its output is 1 only when both inputs are 0, that is when every result bit is 0. Z is ready at 16.

The tree has $7 + 2 + 1 = 10$ gates and 3 levels.

![A tree of gates. Seven OR gates take result bits 0-4, 5-9, 10-14, 15-19, 20-24, 25-29 and 30-31 and are ready at 14. Two OR gates combine the first five outputs and the last two, ready at 15. A NOR gate combines those and outputs Z at 16. The path from bits 5-9 is highlighted with the note that if only r9 is 1, its OR gate outputs 1 and the NOR gives Z = 0. A label says 7 + 2 + 1 = 10 gates.](figures/z-tree.svg)

*Figure 2. The Z flag with gates of at most 5 inputs. A single 1 anywhere, here in bit 9, propagates to the NOR and makes Z = 0.*

### N, V and C {#nvc}

- **N** is the result's sign bit, $r_{31}$. It needs no gate and is ready with the result, at 13.
- **V** is the [overflow rule](/computer-arithmetic-from-fast-adders-to-floating-point#overflow) from the adder chapter, $c_{32} \oplus c_{31}$, gated by a control line **arith** that is 1 for Add, Subtract and Compare and 0 otherwise, so that logic and shift operations leave V at 0. That is 2 gates. Since $c_{31}$ is ready at 10, V is ready at 12.
- **C** is $c_{32} \cdot \text{arith}$, 1 gate, ready at 9 because $c_{32}$ is ready at 8.

The four flags take $0 + 10 + 2 + 1 = 13$ gates, and Z is the last of them because it depends on every result bit. Note that in a lookahead adder the last carry is $c_{31}$, which is computed inside the top block, while $c_{32}$ comes straight from the second level; V therefore waits for $c_{31}$.

After a subtraction or a compare, C has a specific meaning. The adder computed $X + \overline{Y} + 1$, which equals $X - Y + 2^{32}$, so the carry out is 1 exactly when $X - Y \ge 0$ for unsigned operands. **C = 1 means that no borrow occurred**, that is $X \ge Y$ as unsigned numbers.

### Reading a comparison {#compare-example}

A conditional branch after Compare reads the flags in three ways:

- **equal:** Z = 1;
- **signed less than:** $N \oplus V = 1$;
- **unsigned less than:** C = 0.

The signed rule needs V because overflow flips the sign of the result: when the true difference does not fit, the N bit shows the opposite of the true sign.

**Problem.** In a 4-bit version of the unit, Compare X = 0101 with Y = 1100. Find N, Z, V and C. Is X less than Y as signed numbers? As unsigned numbers?

> [!SOLUTION] Show solution
>
> 1. Compare subtracts, so the control line is 1. The XOR gates turn Y = 1100 into $y' = 0011$, and $c_0 = 1$.
> 2. The adder computes
>
>    $$
>    0101 + 0011 + 1 = 1001,
>    $$
>
>    with $c_4 = 0$ out of the top bit and $c_3 = 1$ into it.
> 3. The flags are N = 1 (the top bit of 1001), Z = 0, $V = c_4 \oplus c_3 = 0 \oplus 1 = 1$ and $C = c_4 = 0$.
> 4. Signed: $N \oplus V = 1 \oplus 1 = 0$, so X is not less than Y. Indeed X = +5 and Y = −4.
> 5. Unsigned: C = 0, so X < Y. Indeed X = 5 and Y = 12.
>
> The trap is to read N alone and conclude that X − Y is negative. The true difference is $+5 - (-4) = +9$, which does not fit in 4 bits, and V = 1 records exactly that.

<ArkitekReplay input="verify/arkitek/compare-5-12.json" label="Replay this compare in Arkitek's adder lab" />

The program below models an 8-bit version of the add/subtract unit with the control line at 1. It forms $y'$ and the sum, recovers every internal carry from the identity $c_i = x_i \oplus y'_i \oplus s_i$, and reports V. It also evaluates a rule that a student might wire instead, [the sign rule](/signed-number-arithmetic#overflow) "two operands of the same sign give a sum of the other sign" applied to $x_7$, $y_7$ and $s_7$, and compares both with the compiler's own overflow test.

```c title="addsub8.c"
#include <stdio.h>

static void bits8(unsigned v) {
    for (int i = 7; i >= 0; i--) putchar('0' + ((v >> i) & 1));
    putchar(' ');
}

int main(void) {
    signed char pairs[4][2] = {{72, -75}, {-75, -56}, {100, -50}, {20, 90}};
    printf("x        y'       sum      c8 c7 V W OF   x - y\n");
    for (int k = 0; k < 4; k++) {
        signed char a = pairs[k][0], b = pairs[k][1], r;
        unsigned x = (unsigned char)a, y = (unsigned char)b;
        unsigned yp = ~y & 0xFF;              /* XOR with control = 1 */
        unsigned s9 = x + yp + 1;             /* c0 = control = 1 */
        unsigned cin = x ^ yp ^ s9;           /* bit i = carry into bit i */
        unsigned c8 = s9 >> 8, c7 = (cin >> 7) & 1, s7 = (s9 >> 7) & 1;
        unsigned x7 = x >> 7, y7 = y >> 7;    /* the student's rule uses y7 */
        unsigned W = (!x7 && !y7 && s7) || (x7 && y7 && !s7);
        int of = __builtin_sub_overflow(a, b, &r);
        bits8(x); bits8(yp); bits8(s9 & 0xFF);
        printf("%u  %u  %u %u %d  %4d - %3d = %4d\n", c8, c7, c8 ^ c7, W, of, a, b, r);
    }
    return 0;
}
```

```text output-of="addsub8.c"
x        y'       sum      c8 c7 V W OF   x - y
01001000 01001010 10010011 0  1  1 0 1    72 - -75 = -109
10110101 00110111 11101101 0  0  0 0 0   -75 - -56 =  -19
01100100 00110001 10010110 0  1  1 0 1   100 - -50 = -106
00010100 10100101 10111010 0  0  0 1 0    20 -  90 =  -70
```

V agrees with the compiler's OF in every row. In the first row $c_8$ is 0 and V is still 1: $72 - (-75) = 147$ does not fit in 8 bits, so a carry out of 0 says nothing about signed overflow. W misses the overflow of $100 - (-50)$ and flags the correct $20 - 90 = -70$. The sign rule must use the two numbers the adder actually adds, X and $y'$, whose sign bit is the inverse of $y_7$ during a subtraction. Problem 1 works through the 4-bit version.

> [!REALRUN] On a real machine
>
> x86 and ARM both keep N, Z, V and C, but they disagree about C after a subtraction. This program performs four 8-bit subtractions with the x86 `subb` instruction and reads the sign, zero, overflow and carry flags (SF, ZF, OF and CF) with `set` instructions. It was compiled with gcc and run on an Intel Core i9-13900K.
>
> ```c title="flags_x86.c"
> #include <stdio.h>
>
> int main(void) {
>     signed char pairs[4][2] = {{100, -50}, {20, 90}, {-56, 20}, {7, 7}};
>     printf("   x    y   x-y  SF ZF OF CF\n");
>     for (int k = 0; k < 4; k++) {
>         signed char x = pairs[k][0], y = pairs[k][1], r = x;
>         unsigned char sf, zf, of, cf;
>         __asm__("subb %5, %4\n\t"            /* r = r - y, sets flags */
>                 "sets %0\n\tsetz %1\n\tseto %2\n\tsetc %3"
>                 : "=r"(sf), "=r"(zf), "=r"(of), "=r"(cf), "+r"(r)
>                 : "r"(y)
>                 : "cc");
>         printf("%4d %4d %5d   %d  %d  %d  %d\n", x, y, r, sf, zf, of, cf);
>     }
>     return 0;
> }
> ```
>
> ```text output-of="flags_x86.c"
>    x    y   x-y  SF ZF OF CF
>  100  -50  -106   1  0  1  1
>   20   90   -70   1  0  0  1
>  -56   20   -76   1  0  0  0
>    7    7     0   0  1  0  0
> ```
>
> SF, ZF and OF match N, Z and V. CF is the complement of this chapter's C: x86 sets CF to 1 when the subtraction borrows, so $100 - (-50)$, which is $100 - 206$ unsigned, gives CF = 1. The same four subtractions on AArch64, run under an emulator, give C = 0, 0, 1, 1, the complement of CF; ARM, like the ALU designed here, sets C to 1 when no borrow occurs. An unsigned "less than" branch therefore tests CF = 1 on x86 and C = 0 on ARM.

### Compare-and-branch ISAs need the same signals {#no-flags}

RISC-V and MIPS have no flags register. A RISC-V branch compares two registers itself: `beq` needs the zero test of $X - Y$, `blt` needs $N \oplus V$ of the subtraction, and `bltu` needs the inverted carry. `slt` and `sltu` write the same one-bit answers into a register, so gcc compiles `return a < b;` for RISC-V to a single `slt a0,a0,a1`, and the unsigned version to `sltu`. MIPS uses the same `slt` and `sltu` instructions, and AArch64 uses `cmp` followed by `cset` with the condition `lt` or, for unsigned operands, `cc` (carry clear).

So the flag logic remains, only its outputs go elsewhere. In this ALU the bit $N \oplus V$ is ready at 12; adding the `slt` and `sltu` bits as an extra input to bit 0 of the result makes that bit ready at 15, still before Z at 16.

> [!ARKITEK] Practice in Arkitek
> - [Zero detection and overflow](arkitek:topic/alu-zero) builds the zero test and the overflow rule on operands you choose.
> - [Set-less-than, signed and unsigned](arkitek:topic/alu-slt) shows why `slt` uses N xor V and `sltu` the carry.
> - [A subtraction and its flags](arkitek:exercise/add6-x-sub-flags) asks for the result and flags of a subtraction.
> - [ALU control for bltu](arkitek:exercise/alu7-x-ctl-bltu) asks for the ALUOp and ALU control code that the [single-cycle datapath](/mips-single-cycle-datapath) sends for `bltu`.

<Quiz id="q3" />

<Quiz id="q4" />

## The whole ALU on one time line {#timeline}

With the adder, the subtractor and the flags decided, the ALU's outputs can be placed on one time line, as in Figure 3. The logic unit is ready after 3 gate delays, the adder's top sum bit and the shifter (Decision 4) after 11, the result after 13, and the flags at 9 (C), 12 (V), 13 (N) and 16 (Z).

![Bars on a scale from 0 to 20 gate delays: logic unit 3, C flag 9, adder sum s31 11, shifter 11, V flag 12, result r 13, N flag 13, Z flag 16. A dashed line at 20 marks the budget.](figures/alu-timeline.svg)

*Figure 3. Ready times of the chosen ALU's outputs. Z is the last output, 4 gate delays inside the budget.*

Z at 16 leaves 4 gate delays, or $4 \times 40\ \text{ps} = 0.16\ \text{ns}$, of slack. The time line also shows why Option A of Decision 2 would gain nothing: with a separate subtractor the adder path would end one gate delay earlier, but the shifter path also reaches the result select at 11, so the result would still be ready at 13 and Z at 16.

> [!ARKITEK] Practice in Arkitek
> - [The 1-bit ALU slice](arkitek:topic/alu-slice) shows one bit with an AND, an OR and an adder working at once and a multiplexer choosing the result.
> - [An ALU built from slices](arkitek:topic/alu-chain) follows the carry through a ripple chain of slices and reports Zero and overflow.

## Decision 4: the shifter {#shifter}

Shifts are 8% of the instructions, with an average count of 5. Three shifters are possible.

| Shifter | Delay | Gates | Cycles for a shift by $k$ | CPI added |
|:--|--:|--:|:--|--:|
| one position per cycle | 3 | 130 | $k$ | 0.32 |
| five levels: by 1, 2, 4, 8 and 16 | 11 | 620 | 1 | 0 |
| a 32-way select for every output bit | 6 | 1606 | 1 | 0 |

The first shifter is cheap but repeats for $k$ cycles, so an average shift costs 4 extra cycles and adds $0.08 \times 4 = 0.32$ to the CPI.

The second shifter, often called a **logarithmic** or **barrel** shifter, has one level for each bit of the count. Level $j$ shifts by $2^j$ when count bit $b_j$ is 1 and passes its input unchanged when it is 0, so any count from 0 to 31 is a sum of the level distances. Each level is a 3-way select for every bit: the bit keeps its own value, takes the bit $2^j$ places to its right (shift right), or takes the bit $2^j$ places to its left (shift left). A select is an AND-OR of 2 gate delays, so the five levels take 10, plus 1 for the gates that combine each count bit with the shift direction: 11 gate delays.

The third shifter decodes the count and gives every output bit a 32-way select over all the input bits. It is the fastest at 6 gate delays, but with it the ALU alone needs 2271 gates, more than the whole budget. It is out.

The five-level shifter costs $620 - 130 = 490$ gates more than the naive one, removes 0.32 from the CPI, and its 11 gate delays match the adder, so it lengthens nothing. It is the choice.

### A three-level shifter at work {#shifter-example}

An 8-bit shifter has 3 levels, shifting by 1, 2 and 4. Apply AShiftR with a count of 5, binary 101, to $x = 10010110$, which is −106. Figure 4 shows each level.

![Four rows of eight bit cells. The input 10010110 equals −106. Level 1, by 1, is on because b0 = 1 and gives 11001011, −53, with the new left bit filled from the sign. Level 2, by 2, passes because b1 = 0, so the row is again 11001011. Level 3, by 4, is on because b2 = 1 and gives 11111100, −4, with four sign bits filled on the left. Filled cells are highlighted.](figures/shifter-levels.svg)

*Figure 4. AShiftR by 5 in an 8-bit three-level shifter. Each count bit switches one level on or off.*

The program below models each level as the hardware does: every output bit chooses its own input or the input $d$ places away, and the arithmetic shift fills from the sign bit. Level 0 is the input.

```c title="shifter.c"
#include <stdio.h>

/* one level: each output bit takes itself (off) or the bit d places away */
static unsigned level(unsigned v, int d, int on, int left, int arith) {
    unsigned fill = arith && (v & 0x80), out = 0;
    for (int i = 0; i < 8; i++) {
        int from = !on ? i : left ? i - d : i + d;
        unsigned b = from < 0 ? 0 : from > 7 ? fill : (v >> from) & 1;
        out |= b << i;
    }
    return out;
}

int main(void) {
    unsigned x = 0x96, count = 5;         /* 10010110, AShiftR by 101 */
    for (int k = 0; k <= 3; k++) {
        if (k > 0) x = level(x, 1 << (k - 1), (count >> (k - 1)) & 1, 0, 1);
        printf("level %d: ", k);
        for (int i = 7; i >= 0; i--) putchar('0' + ((x >> i) & 1));
        printf(" = %d\n", x >= 128 ? (int)x - 256 : (int)x);
    }
    return 0;
}
```

```text output-of="shifter.c"
level 0: 10010110 = -106
level 1: 11001011 = -53
level 2: 11001011 = -53
level 3: 11111100 = -4
```

As a check, $-106 / 32 = -3.31$, and an arithmetic right shift by 5 rounds toward minus infinity, giving −4. Every count from 0 to 7 uses the same three levels, so every shift takes the same time. In C, `>>` applied to a negative signed value is implementation-defined; gcc and clang use an arithmetic shift, which RISC-V provides as `sra` and `srai`.

> [!ARKITEK] Practice in Arkitek
> - [A barrel shifter, stage by stage](arkitek:exercise/alu7-x-barrel-sra) asks for the value after each stage of an arithmetic right shift of another byte.
> - [ALU control for srai](arkitek:exercise/alu7-x-ctl-srai) asks for the ALUOp and ALU control code of `srai`.

## Decision 5: the multiplier {#multiplier}

The ALU now needs $268 + 224 + 620 + 160 + 13 = 1285$ gates, which leaves $2000 - 1285 = 715$ for the multiply unit. Multiplies are only 2% of the instructions, but every extra cycle of a multiply stalls the pipeline behind it. The candidates come from the multiplication chapters. Each includes a 96-gate select that places A or Q, the two halves of the product, on the ALU's product input, and each adds $0.02\,(m - 1)$ to the CPI.

| Multiplier | Cycles $m$ | Gates | CPI added |
|:--|--:|--:|--:|
| shift-and-add, unsigned (naive) | 32 | 288 | 0.62 |
| sequential Booth | 32 | 399 | 0.62 |
| sequential bit-pair, 2 bits per cycle | 16 | 473 | 0.30 |
| array of full adders | 10 | about 6000 | 0.18 |
| bit-pair, carry-save tree and lookahead adder | 2 | over 5000 | 0.02 |

**Problem.** Which multiplier should the processor have?

> [!SOLUTION] Show solution
>
> 1. The shift-and-add multiplier is out at once: it handles only unsigned operands.
> 2. The [array multiplier's delay](/multiplication-and-booth#array-delay) is $6(n - 1) - 1 = 185$ gate delays for $n = 32$. That spans $185 / 20 = 9.25$, so 10 cycles. Its $32 \times 32$ cells each hold an AND gate and, after the first row, a full adder, about 6000 gates in all, three times the whole budget. It is out.
> 3. The tree first reduces the 32 summands to 16 by bit-pair recoding. A carry-save tree of 3-2 reducers [needs 6 levels](/fast-multiplication#tree-levels) to bring 16 vectors down to 2. Each full-adder row turns 3 vectors into 2, so going from 16 vectors to 2 takes 14 rows of 64 full adders, which is $14 \times 64 = 896$ full adders or 4480 gates before the final adder. It is out.
> 4. Booth gives $\text{CPI} = 1.4 + 0.62 = 2.02$. Bit-pair gives $1.4 + 0.30 = 1.70$. Bit-pair is $2.02 / 1.70 = 1.19$ times faster and costs only $473 - 399 = 74$ gates more.
> 5. The sequential bit-pair unit is the choice. With it the total is $1285 + 473 = 1758$ gates, inside the 2000.
>
> The tree would bring the CPI to 1.42, about 20% faster than 1.70, but it needs more than 2.5 times the entire gate budget.

### The bit-pair multiply unit {#bitpair-unit}

Figure 5 shows the chosen unit. Register M holds the multiplicand. Register Q holds the multiplier, with an extra bit $q_{-1}$ to its right that starts at 0, and register A starts at 0.

![Datapath: M feeds a select of 0, M or 2M, where 2M is M shifted by wiring. A row of XOR gates complements the selected value when the digit is negative, and the negative signal is also the adder's carry-in c0. A 34-bit two-level lookahead adder adds it to A and writes A. A decode block reads q1, q0 and q−1 from Q and the extra bit, and gives the digit's size and sign. Text below: each cycle A := A + digit × M, then A, Q and q−1 shift right by 2 places with the sign copied into A; one cycle is 2 + 2 + 1 + 10 = 15 gate delays.](figures/bitpair-unit.svg)

*Figure 5. The sequential bit-pair multiply unit. It retires two multiplier bits per cycle.*

In every cycle:

1. The decode block reads $q_1$, $q_0$ and $q_{-1}$ and gives the [bit-pair digit](/fast-multiplication#bit-pair-table) $d = -2q_1 + q_0 + q_{-1}$, which is 0, ±1 or ±2.
2. The select passes 0, M or 2M according to the digit's size. 2M is M shifted left by one bit, done by wiring, so it needs no adder.
3. If the digit is negative, the XOR gates invert every bit and the carry-in $c_0$ is 1, which adds the two's complement.
4. The adder computes $A + d \times M$ and writes it back into A.
5. A, Q and $q_{-1}$ shift right together by two places, with the sign of A copied into the two vacated bits.

Each cycle consumes two multiplier bits, so 32 bits take 16 cycles.

**Sizes.** M and Q are 32 bits, but A needs 34. The largest value added is $2M$, which needs one bit more than M, and the running sum needs another, so the unit's adder is a two-level lookahead adder of 34 bits. With A only 32 bits wide, some products overflow A; for 6-bit operands, an A of 6 bits gives 1259 wrong products out of 4096, an A of 7 bits still gives 21 wrong ones, and an A of 8 bits gives none.

**Time per cycle.** Decode takes 2 gate delays, the select 2, the XOR 1 and the adder 10, a total of 15, inside the 20 of a cycle.

**Gates.** The adder is 243 gates, the select 97, the XOR row 33 and the decode 4, so 377 gates, plus the 96-gate product select, for 473.

The unit could share the ALU's adder and save about 243 gates. The price would be a select in front of that adder to choose between the ALU's operands and the multiplier's, and that select would sit on the ALU's longest path. With its own adder, the multiply unit leaves the ALU's 4 gate delays of slack intact.

### A 6-bit trace {#bitpair-trace}

Take $M = 001011$ (+11) and $Q = 110010$ (−14). A has $6 + 2 = 8$ bits, and 6 multiplier bits take 3 cycles. The program below follows the unit cycle by cycle; the 14-bit shift of A and Q copies the sign into the two top bits, as the hardware does.

```c title="bitpair.c"
#include <stdio.h>

static void bin(const char *label, unsigned v, int n) {
    printf("%s", label);
    for (int i = n - 1; i >= 0; i--) putchar('0' + ((v >> i) & 1));
}

int main(void) {
    const int M = 11, Qin = -14;             /* 001011 x 110010, n = 6 */
    unsigned A = 0, Q = Qin & 63, qm = 0;    /* A has n + 2 = 8 bits */
    for (int cyc = 1; cyc <= 3; cyc++) {
        unsigned q1 = (Q >> 1) & 1, q0 = Q & 1;
        int d = -2 * (int)q1 + (int)q0 + (int)qm;   /* digit -2..+2 */
        A = (A + d * M) & 0xFF;              /* A := A + dM */
        printf("cycle %d  %u%u%u  %+d", cyc, q1, q0, qm, d);
        bin("  A+dM ", A, 8);
        unsigned full = (A << 6) | Q, sign = full >> 13;   /* A:Q, 14 bits */
        full = (full >> 2) | (sign ? 0x3000 : 0);   /* arithmetic, by 2 */
        qm = q1; A = full >> 6; Q = full & 63;
        bin("  A ", A, 8); bin("  Q ", Q, 6); printf("  q-1 %u\n", qm);
    }
    unsigned p = ((A & 63) << 6) | Q;        /* 12-bit product */
    bin("product ", p, 12);
    printf(" = %d\n", p & 0x800 ? (int)p - 4096 : (int)p);
    return 0;
}
```

```text output-of="bitpair.c"
cycle 1  100  -2  A+dM 11101010  A 11111010  Q 101100  q-1 1
cycle 2  001  +1  A+dM 00000101  A 00000001  Q 011011  q-1 0
cycle 3  110  -1  A+dM 11110110  A 11111101  Q 100110  q-1 1
product 111101100110 = -154
```

- **Cycle 1.** The bits $q_1 q_0 q_{-1}$ are 1, 0, 0, so the digit is −2 and A becomes $-22 = 11101010$. After the shift A is 11111010 (−6) and Q is 101100.
- **Cycle 2.** The bits are 0, 0, 1 and the digit is +1, so A becomes $-6 + 11 = 5$. After the shift A is 00000001 and Q is 011011.
- **Cycle 3.** The bits are 1, 1, 0 and the digit is −1, so A becomes $1 - 11 = -10$. After the shift A is 11111101 and Q is 100110.

The product is the low 6 bits of A followed by Q, $111101\,100110 = -154$, which is $11 \times (-14)$.

<ArkitekReplay input="verify/arkitek/bitpair-11xm14.json" label="Replay 11 × −14 with bit-pair recoding in Arkitek" />

<Quiz id="q5" />

<Quiz id="q6" />

## Both budgets, checked {#final}

The table collects the chosen parts.

| Part | Gates | Ready at (gate delays) |
|:--|--:|:--|
| add/subtract unit: two-level adder with XOR on Y | 268 | sum at 11 |
| logic unit | 224 | 3 |
| five-level shifter | 620 | 11 |
| 4-way result select | 160 | result at 13 |
| flags | 13 | Z at 16 |
| bit-pair multiply unit | 473 | 15 per cycle |
| total | 1758 | latest output 16 |

Both budgets pass: 1758 gates against 2000, and the last output at 16 against 20.

At 1 GHz the CPI is $1.4 + 0.30 = 1.70$, so an instruction takes 1.70 ns on average. The naive design took 6.83 ns, so the final design is $6.83 / 1.70 = 4.02$ times faster, for $1758 - 1172 = 586$ more gates, and its multiplier is correct for signed operands.

> [!WARNING] Common mistakes in ALU design
>
> - Stopping the delay count at the adder: the result select and Z come after it and set the clock.
> - Forgetting that the XOR row on Y adds a gate delay to every adder output.
> - Computing V from the carry out alone. V needs $c_{32} \oplus c_{31}$; $c_{32}$ answers the unsigned question.
> - Testing signed "less than" with N alone instead of $N \oplus V$. Unsigned "less than" is C = 0 here (CF = 1 on x86).
> - Using shift-and-add for signed operands instead of Booth or bit-pair recoding.
> - Making A only as wide as M in a bit-pair unit; $A + 2M$ needs two more bits.
> - Choosing the fastest part without checking its gates and the CPI it buys.

<Quiz id="q7" />

## Practice: adders and flags under a budget {#practice}

**Problem 1: the student's overflow circuit.** A student builds a 4-bit add/subtract unit and wires the overflow output with the sign rule $W = \overline{x_3}\,\overline{y_3}\,s_3 + x_3 y_3 \overline{s_3}$, using bit $y_3$ of the Y input. With the control line at 1, compute the result, the true V and W for (a) X = 0110, Y = 1101 and (b) X = 0001, Y = 0110, and fix the circuit with one change.

> [!SOLUTION] Show solution
>
> 1. (a) This is $6 - (-3)$. The XOR gates give $y' = 0010$ and $c_0 = 1$, so the adder computes $0110 + 0010 + 1 = 1001$, which reads as −7. The carries are $c_4 = 0$ and $c_3 = 1$, so $V = 1$: the true answer 9 does not fit in 4 bits. The student's formula sees $x_3 = 0$ and $y_3 = 1$, decides that the signs differ, and gives W = 0. The overflow is missed.
> 2. (b) This is $1 - 6$. Now $y' = 1001$ and the adder computes $0001 + 1001 + 1 = 1011$, which is −5 and correct. Both $c_4$ and $c_3$ are 0, so V = 0. The student's formula sees $x_3 = 0$, $y_3 = 0$ and $s_3 = 1$ and gives W = 1, a false alarm.
> 3. The adder adds X and $y'$, and during a subtraction the sign of $y'$ is the inverse of the sign of Y. The fix is to use $y'_3$ in the formula, or to use $V = c_4 \oplus c_3$ directly. Over all 256 subtractions in 4 bits, the student's W is wrong in 128.

**Problem 2: a 12-bit adder four ways.** Build a 12-bit adder (a) as a ripple of 12 full adders, (b) as three 4-bit lookahead blocks whose carries ripple, (c) as three blocks with a second level that produces $c_4$, $c_8$ and $c_{12}$, and (d) as a single level of lookahead over all 12 bits. For each, give the times of $s_{11}$ and $c_{12}$, the gate count and the largest fan-in.

> [!SOLUTION] Show solution
>
> 1. (a) Each stage adds 2 gate delays to the carry: $c_{12}$ at $2 \times 12 = 24$ and $s_{11}$ at 23. There are $12 \times 5 = 60$ gates, with fan-in 3.
> 2. (b) $c_4$ is ready at 3 and each further block adds 2, so $c_8$ at 5 and $c_{12}$ at 7. Inside the top block $c_{11} = 5 + 2 = 7$, so $s_{11}$ at 8. Each block has 12 gates of bit cells and $2 + 3 + 4 + 5 = 14$ for $c_1$ to $c_4$, so $3 \times 26 = 78$ gates. The largest fan-in is 5, in the AND-OR for $c_4$.
> 3. (c) The block signals $P^{I}$ and $G^{I}$ are ready at 2 and 3, and the second level gives $c_8$ and $c_{12}$ at 5. The top block still waits for $c_8$ at 5, so $c_{11}$ is at 7 and $s_{11}$ at 8, as in (b). The blocks now form $G^{I}$ and $P^{I}$ in place of $c_4$, still 26 gates each, and the second level adds $2 + 3 + 4 = 9$, so 87 gates, with fan-in 4.
> 4. (d) As in a single 4-bit lookahead adder, every carry is ready at 3 and every sum at 4. The 12 bit cells take 36 gates and the carries $c_1$ to $c_{12}$ take $2 + 3 + \dots + 13 = 90$, so 126 gates. The carry $c_{12}$ needs gates with 13 inputs, far above the practical limit of about 5.
>
> The second level brought $c_{12}$ from 7 to 5 but left $s_{11}$ at 8: the top block's sums wait for that block's carry-in $c_8$, which is 5 in both designs.

**Problem 3: where to put the fast part.** A 32-bit adder is built from one 16-bit two-level adder and four rippling 4-bit lookahead blocks. Engineer A puts the two-level adder on bits 0 to 15 and the blocks on bits 16 to 31. Engineer B does the opposite. When are $s_{31}$ and $c_{32}$ ready in each design, and which would you build?

> [!SOLUTION] Show solution
>
> 1. Design A. The lower adder's second level gives $c_{16}$ at 5. The carry then ripples through four blocks at 2 gate delays each: $c_{20}$ at 7, $c_{24}$ at 9, $c_{28}$ at 11 and $c_{32}$ at 13. Inside the top block $c_{31} = 11 + 2 = 13$, so $s_{31}$ is ready at 14.
> 2. Design B. The rippling blocks give $c_4$ at 3, $c_8$ at 5, $c_{12}$ at 7 and $c_{16}$ at $3 + 3 \times 2 = 9$. The upper two-level adder has had its $G^{I}$ and $P^{I}$ ready since time 3, so its second level delivers $c_{20}$ to $c_{32}$ only 2 gate delays after $c_{16}$, at 11. Inside the top block $c_{31} = 11 + 2 = 13$ and $s_{31}$ is at 14.
> 3. Both give $s_{31}$ at 14, but B delivers $c_{32}$ at 11, two gate delays before A. B is the better design. A fast adder at the top forwards a late carry-in quickly because its block signals are already waiting.

**Problem 4: how wide fits in one cycle.** A processor runs at 2.5 GHz, and a gate delay is 50 ps. Ignore register overhead. How many gate delays fit in a cycle? What is the widest ripple-carry adder, the widest ripple-carry add/subtract unit with V, and the widest chain of rippling 4-bit lookahead blocks that fit? At what clock rate would the 32-bit two-level add/subtract unit of this chapter run?

> [!SOLUTION] Show solution
>
> 1. The cycle is $1 / 2.5\ \text{GHz} = 400\ \text{ps}$, which is $400 / 50 = 8$ gate delays.
> 2. A ripple-carry adder of $n$ bits has its last output, $c_n$, at $2n$, so $n = 4$.
> 3. The add/subtract unit adds 1 for the XOR on Y and 1 for $V = c_n \oplus c_{n-1}$, so its last output is at $2n + 2$, and $n = 3$.
> 4. Rippling blocks of 4 bits give the last outputs at $2b + 2$ for $b$ blocks ($s_{11}$ at 8 for three blocks), so three blocks, 12 bits, fit. A single 16-bit two-level adder also fits, with its last output at 8. Two of them in a cascade reach 10 and do not.
> 5. The 32-bit two-level add/subtract unit has its sums and V at 11 gate delays, $11 \times 50 = 550\ \text{ps}$, so it runs at most at $1 / 550\ \text{ps} \approx 1.82\ \text{GHz}$.

## A last exercise: the same ALU at 64 bits {#sixty-four-bits}

Widen every part of the chosen design to 64 bits: the add/subtract unit, the logic unit, a six-level shifter, the 4-way select and the flags. Use the same counting rules. Does the ALU still fit in 20 gate delays, and which adder should it use?

> [!SOLUTION] Show solution
>
> 1. A cascade of four 16-bit two-level adders puts $s_{63}$ at 15 with the XOR row. The result is ready at 17 and Z at 20, exactly at the limit with no slack.
> 2. A three-level adder, with a third lookahead level over the four 16-bit groups, puts $s_{63}$ at 13. A six-level shifter also finishes at $6 \times 2 + 1 = 13$, so the result is ready at 15.
> 3. The Z tree for 64 bits needs $\lceil 64/5 \rceil = 13$ OR gates, then 3, then a NOR, still 3 levels, so Z is ready at 18, inside the budget.
> 4. The gate count is the problem: the 64-bit ALU alone needs 2824 gates with the three-level adder, before any multiplier. The time budget still holds, but the cost budget must grow. Here the third lookahead level is worth its 14 extra gates.

The next chapter, [Bus structure and operation](/bus-structure-and-operation), leaves the processor's arithmetic and follows data between the processor, memory and devices. A hardware description of this ALU in Verilog belongs to the [Verilog appendix](/verilog-fundamentals#generate).

## Sources {#sources}

- The design brief, the counting rules (gates of up to 5 inputs, free inverters, a 5-gate full adder), the adder delays and the multiplier units follow C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, Computer Organization and Embedded Systems, 6th edition, chapter 9 (Arithmetic) and chapter 2 (condition codes).
- The x86 flag definitions are from the Intel 64 and IA-32 Architectures Software Developer's Manual, volume 1, the section on the EFLAGS register; the AArch64 NZCV flags are from the Arm Architecture Reference Manual for A-profile architecture.
- The RISC-V comparison and branch instructions (`slt`, `sltu`, `beq`, `blt`, `bltu`, `sra`, `mul`, `mulh`) are from The RISC-V Instruction Set Manual, Volume I: Unprivileged ISA.
