---
title: "Bit Manipulation 3: Adding Without Plus and Division by Shifting"
slug: "bit-manipulation-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two interview problems that rebuild arithmetic from bit operations: adding two integers with XOR and AND, and dividing two integers with shifts and subtraction. Both work on unsigned values so that negative numbers and INT_MIN stay safe."
tags: [data-structures, algorithms, interview-problems, bit-manipulation, c]
series: "Data Structures and Algorithms"
series_order: 150
teaches: [lc371-sum-of-two-integers, lc29-divide-two-integers]
mentions: [power-of-two-test]
prerequisites: [bit-manipulation, bit-manipulation-problems-2]
merged_from: []
---

The [bit manipulation chapter](/bit-manipulation) treats an unsigned word as a row of 32 bits and combines whole rows with AND, OR, XOR and shifts. A shift left by 1 doubles a number, a shift right by 1 halves it and drops bit 0, and XOR puts a 1 in every column where its two inputs differ. The first two problem chapters ([part 1](/bit-manipulation-problems-1) and [part 2](/bit-manipulation-problems-2)) used these operations for cancelling, counting and testing single bits. This chapter uses them to rebuild arithmetic itself: addition from XOR and AND, and then division from shifts and subtraction.

Signed numbers need care in both problems. Shifting a 1 into or past the sign bit of an `int` is undefined in C, and negating `INT_MIN` overflows (the [signed integers](/bit-manipulation#signed-pitfalls) section lists the rules). Both solutions therefore convert to `unsigned`, do the bit work there and convert back at the end.

## Adding 2 numbers without plus {#lc371}

Practise it on LeetCode: 371. Sum of Two Integers.

Two `int` values `a` and `b` are given, and either may be negative. Return `a + b` without using the operators `+` and `-` (`++` and `--` are ruled out as well). The true sum is promised to fit in an `int`. Our example is 13 + 7 = 20, and a second one with a negative operand is 9 + (-4) = 5. In binary, 13 is 1101, 7 is 0111 and the answer 20 is 10100.

### Brute force {#lc371-brute}

The first idea is to add the way we do on paper, one column at a time. In each column the sum bit is the XOR of the two input bits and the incoming carry, and the outgoing carry is 1 when at least two of those three bits are 1. Going from bit 0 up to bit 31 produces the sum, and the method is correct for negative numbers too, because two's complement addition is column addition with the carry out of bit 31 dropped. The loop always makes 32 passes with a few operations each, so its cost is a fixed amount whatever the inputs are. An interviewer will accept it as a correct start and then ask for the XOR and AND idea. The other obvious idea, counting up by 1 exactly `b` times, needs `++`, which is addition in disguise, and could take over two billion steps.

<details><summary>Brute force program</summary>

```c title="add_bits_brute.c"
#include <stdio.h>

/* Same task, the school way: one column at a time from bit 0 to
   bit 31, with a 1 bit carry, always 32 steps. */
int add_bits_brute(int a, int b)
{
    unsigned x = (unsigned)a, y = (unsigned)b;
    unsigned r = 0, carry = 0, p, q, s;
    int i;
    for (i = 0; i < 32; i++) {
        p = (x >> i) & 1u;
        q = (y >> i) & 1u;
        s = p ^ q ^ carry;        /* the column's sum bit */
        carry = (p & q) | (p & carry) | (q & carry);
        r |= s << i;
    }
    return (int)r;
}

int main(void)
{
    printf("13 + 7 = %d\n", add_bits_brute(13, 7));
    printf("9 + (-4) = %d\n", add_bits_brute(9, -4));
    return 0;
}
```

```text output-of="add_bits_brute.c"
13 + 7 = 20
9 + (-4) = 5
```

</details>

### The key observation {#lc371-idea}

Look at one column. Adding two bits gives a sum bit and a carry bit: 0 + 0 gives sum 0 and carry 0, 0 + 1 and 1 + 0 give sum 1 and carry 0, and 1 + 1 gives sum 0 and carry 1. So the sum bit is the XOR of the two bits and the carry is their AND. If every column is handled at the same time, `x ^ y` is the sum of all columns with the incoming carries left out, and `x & y` marks the columns that produce a carry. A carry belongs to the next column up, so shifting `x & y` left by 1 puts each carry where it has to be added.

For 13 + 7, with 1101 and 0111, the XOR is 1010 and the AND is 0101, which shifted left is 1010. Therefore

$$13 + 7 = 1010 + 1010,$$

which is the same kind of problem with a new pair of numbers. The reasoning to say aloud is that `x + y` equals `(x ^ y) + ((x & y) << 1)`, so we replace the pair by (sum without carries, carries) and repeat until the carries are 0. Then the sum without carries is the answer. Each repetition moves every remaining carry at least one column up, so the loop must end, and the bound is shown in the cost section.

<Quiz id="q1" />

### The solution in C {#lc371-code}

The function works on `unsigned` copies of the arguments. Shifting a 1 into bit 31 is well defined for `unsigned`, and a carry that leaves bit 31 simply disappears, which is exactly what two's complement addition wants. The loop condition tests `y`, the carries still to be added, and each pass of the body does the three steps of the idea.

```c title="add_bits.c"
#include <stdio.h>

/* Returns a + b without + or -: XOR is the sum of every
   column with the carries left out, AND shifted left is the
   carries; repeat until no carry is left. */
int add_bits(int a, int b)
{
    unsigned x = (unsigned)a, y = (unsigned)b, carry;
    while (y != 0) {
        carry = (x & y) << 1;  /* 1s that move up */
        x = x ^ y;             /* sum, no carries */
        y = carry;             /* add the carries next */
    }
    return (int)x;
}

int main(void)
{
    printf("13 + 7 = %d\n", add_bits(13, 7));
    printf("9 + (-4) = %d\n", add_bits(9, -4));
    return 0;
}
```

```text id="lc371-out" output-of="add_bits.c"
13 + 7 = 20
9 + (-4) = 5
```

<SeeLink src="verify/see/add_bits.c" output="lc371-out" label="Step through this in See" />

### Trace on our example {#lc371-trace}

Each line below shows `x` and `y` after one pass of the loop, in 32 bits; the upper three bytes of the first example are all 0, so only the lowest byte carries information. At the start `x` is 13 (1101) and `y` is 7 (0111).

In round 1 the AND is 0101, and shifted left it becomes 1010, which is the new `y`. The XOR is 1010, the new `x`, which is 10 in decimal. In round 2 the two values are equal, so the AND is 1010 and the shifted carry is 10100, the new `y` (20). The XOR of equal values is 0, so `x` becomes 0. In round 3 the AND of 0 and 10100 is 0, so no carry is left, and `x` becomes 0 ^ 10100 = 10100, which is 20. Now `y` is 0, the loop stops after 3 rounds and 20 is returned.

The second example, 9 + (-4), takes 29 rounds. The number -4 has 1 bits in columns 2 to 31, and 9 has a 1 in column 0 and column 3. In round 1 the carry is created in column 3 and moves to column 4, and from then on a single carry climbs through the 1 bits of `x` one column per round, with the sum bits after the climb left as 0. In round 28 it reaches column 31, and in round 29 it leaves the word, `y` becomes 0 and `x` is 5. The trace lists every round, and the last line shows the stopping count.

<details><summary>Trace of the run</summary>

```text id="lc371-trace" output-of="add_bits_trace.c"
add_bits(13, 7)
start:   x = 00000000 00000000 00000000 00001101  y = 00000000 00000000 00000000 00000111
round 1: x = 00000000 00000000 00000000 00001010  y = 00000000 00000000 00000000 00001010  (x = 10)
round 2: x = 00000000 00000000 00000000 00000000  y = 00000000 00000000 00000000 00010100  (x = 0)
round 3: x = 00000000 00000000 00000000 00010100  y = 00000000 00000000 00000000 00000000  (x = 20)
y is 0 after 3 rounds, return 20
add_bits(9, -4)
start:   x = 00000000 00000000 00000000 00001001  y = 11111111 11111111 11111111 11111100
round 1: x = 11111111 11111111 11111111 11110101  y = 00000000 00000000 00000000 00010000  (x = -11)
round 2: x = 11111111 11111111 11111111 11100101  y = 00000000 00000000 00000000 00100000  (x = -27)
round 3: x = 11111111 11111111 11111111 11000101  y = 00000000 00000000 00000000 01000000  (x = -59)
round 4: x = 11111111 11111111 11111111 10000101  y = 00000000 00000000 00000000 10000000  (x = -123)
round 5: x = 11111111 11111111 11111111 00000101  y = 00000000 00000000 00000001 00000000  (x = -251)
round 6: x = 11111111 11111111 11111110 00000101  y = 00000000 00000000 00000010 00000000  (x = -507)
round 7: x = 11111111 11111111 11111100 00000101  y = 00000000 00000000 00000100 00000000  (x = -1019)
round 8: x = 11111111 11111111 11111000 00000101  y = 00000000 00000000 00001000 00000000  (x = -2043)
round 9: x = 11111111 11111111 11110000 00000101  y = 00000000 00000000 00010000 00000000  (x = -4091)
round 10: x = 11111111 11111111 11100000 00000101  y = 00000000 00000000 00100000 00000000  (x = -8187)
round 11: x = 11111111 11111111 11000000 00000101  y = 00000000 00000000 01000000 00000000  (x = -16379)
round 12: x = 11111111 11111111 10000000 00000101  y = 00000000 00000000 10000000 00000000  (x = -32763)
round 13: x = 11111111 11111111 00000000 00000101  y = 00000000 00000001 00000000 00000000  (x = -65531)
round 14: x = 11111111 11111110 00000000 00000101  y = 00000000 00000010 00000000 00000000  (x = -131067)
round 15: x = 11111111 11111100 00000000 00000101  y = 00000000 00000100 00000000 00000000  (x = -262139)
round 16: x = 11111111 11111000 00000000 00000101  y = 00000000 00001000 00000000 00000000  (x = -524283)
round 17: x = 11111111 11110000 00000000 00000101  y = 00000000 00010000 00000000 00000000  (x = -1048571)
round 18: x = 11111111 11100000 00000000 00000101  y = 00000000 00100000 00000000 00000000  (x = -2097147)
round 19: x = 11111111 11000000 00000000 00000101  y = 00000000 01000000 00000000 00000000  (x = -4194299)
round 20: x = 11111111 10000000 00000000 00000101  y = 00000000 10000000 00000000 00000000  (x = -8388603)
round 21: x = 11111111 00000000 00000000 00000101  y = 00000001 00000000 00000000 00000000  (x = -16777211)
round 22: x = 11111110 00000000 00000000 00000101  y = 00000010 00000000 00000000 00000000  (x = -33554427)
round 23: x = 11111100 00000000 00000000 00000101  y = 00000100 00000000 00000000 00000000  (x = -67108859)
round 24: x = 11111000 00000000 00000000 00000101  y = 00001000 00000000 00000000 00000000  (x = -134217723)
round 25: x = 11110000 00000000 00000000 00000101  y = 00010000 00000000 00000000 00000000  (x = -268435451)
round 26: x = 11100000 00000000 00000000 00000101  y = 00100000 00000000 00000000 00000000  (x = -536870907)
round 27: x = 11000000 00000000 00000000 00000101  y = 01000000 00000000 00000000 00000000  (x = -1073741819)
round 28: x = 10000000 00000000 00000000 00000101  y = 10000000 00000000 00000000 00000000  (x = -2147483643)
round 29: x = 00000000 00000000 00000000 00000101  y = 00000000 00000000 00000000 00000000  (x = 5)
y is 0 after 29 rounds, return 5
```

</details>

### Cost and edge cases {#lc371-cost}

**Rounds.** A carry only ever moves up. After round $t$ the lowest $t$ bits of `y` are 0: the first round shifts left, so bit 0 of the new `y` is 0, and in each later round a 1 in `y` can only come from a 1 in the old `y` shifted up by one column. After 32 rounds all 32 bits of `y` are 0, so the loop makes at most 32 rounds. Each round costs 3 operations (AND, shift, XOR), so the running time is at most 32 times 3 operations, which is constant for 32-bit values. The loop is no faster than the column-by-column method in the worst case, and for most inputs it finishes in a few rounds, as 13 + 7 did in 3. The space is the three variables `x`, `y` and `carry`.

**Edge cases.** Zero as an operand finishes in 0 rounds. The sum of 5 and -5 is 0, and the carry has to climb through the whole word before it falls off the top. The sum of -1 and -1 is -2. The extreme values work as well: `INT_MAX + INT_MIN`, that is 2147483647 + (-2147483648), is -1. If the true sum does not fit in an `int`, plain `+` is undefined in C, while this loop wraps around to the other end because it runs on `unsigned` values. That wrap-around is a property of the implementation and the problem promises it never happens.

> [!NOTE] Interview corner
> **Say aloud.** "XOR is the sum without carries, and AND shifted left by 1 is the carries. I repeat with the new pair until the carry is 0, at most 32 rounds. I compute in unsigned so that no shift touches the sign bit in an undefined way, and I convert back at the end."
>
> **Follow-ups.** Subtraction without a minus: `a - b` is `a + ~b + 1`, so call the adder on `a` and the adder result of `~b` and 1. Multiplication with shifts and adds, which is school multiplication in binary. The recursive form of the same loop, `add(a ^ b, (a & b) << 1)` with the base case `b == 0`. The worst number of rounds and an input that reaches it. What happens when the sum overflows, as discussed above. Why the same loop does not terminate in a language with unbounded integers when one operand is negative.
>
> **Classic mistakes.** Using `int` for `x` and `y`, which makes the left shift of a negative value undefined. Stopping when `x` is 0 instead of when `y` is 0. Writing `x & y` and forgetting the shift. Doing only one round. Using `+` somewhere inside the loop, for example in a shift amount. Presenting the method as faster than `+`: it is an exercise in how an adder works, and the hardware adder is quicker.

<Quiz id="q2" />

## Division by shifting {#lc29}

Practise it on LeetCode: 29. Divide Two Integers.

Two `int` values `a` (the dividend) and `b` (the divisor, not 0) are given. Return `a / b` with the fraction thrown away, which means rounded toward 0, and without using the operators `*`, `/` and `%`. The one quotient that does not fit in an `int` is `INT_MIN / -1`, and the problem asks for `INT_MAX` in that case. Our example is 43 / 5 = 8, since 5 times 8 is 40 and 3 is left over. With a negative dividend, -43 / 5 is -8, because rounding toward 0 gives -8 rather than -9.

### Brute force {#lc29-brute}

Division is repeated subtraction. Take the size of `b` out of the size of `a` as long as it fits and count the subtractions. For 43 and 5 this goes 43, 38, 33, 28, 23, 18, 13, 8, 3, which is 8 subtractions, and 3 is smaller than 5, so we stop. The sign of the answer is negative when exactly one of the two numbers is negative. The cost equals the quotient: 8 steps here, but for `INT_MIN / 1` it is 2147483648 steps, which is seconds to minutes of running time. So the method is correct and far too slow for large quotients.

<details><summary>Brute force program</summary>

```c title="divide_shift_brute.c"
#include <stdio.h>
#include <limits.h>

/* Same task by repeated subtraction: take |b| out of |a| as
   often as it fits, counting the times. As many steps as the
   quotient: up to 2147483648 for INT_MIN / 1. */
int divide_shift_brute(int a, int b)
{
    unsigned ua, ub, q = 0;
    int neg = (a < 0) != (b < 0);
    ua = a < 0 ? 0u - (unsigned)a : (unsigned)a;
    ub = b < 0 ? 0u - (unsigned)b : (unsigned)b;
    while (ua >= ub) {
        ua -= ub;
        q++;
    }
    if (!neg && q > (unsigned)INT_MAX)
        return INT_MAX;
    if (!neg)
        return (int)q;
    if (q > (unsigned)INT_MAX)
        return INT_MIN;
    return -(int)q;
}

int main(void)
{
    printf("43 / 5 = %d\n", divide_shift_brute(43, 5));
    printf("-43 / 5 = %d\n", divide_shift_brute(-43, 5));
    return 0;
}
```

```text output-of="divide_shift_brute.c"
43 / 5 = 8
-43 / 5 = -8
```

</details>

### The key observation {#lc29-idea}

Instead of taking `b` out of `a` one copy at a time, we can take out `b` times a power of 2 at once, as binary long division does. Try $s$ from 31 down to 0. If $b \cdot 2^s$ still fits in what is left of `a`, subtract it and write a 1 at position $s$ of the quotient. A bit of the quotient is then decided in a single step, and 32 steps decide the whole quotient, however large it is. Going from the top down matters: the largest piece that fits is taken first, exactly as the leading digit is found first in long division on paper.

Three details make the code safe.

1. The test "does $b \cdot 2^s$ fit" is written `(ua >> s) >= ub`. Shifting `ub` left could overflow for large $s$, while shifting `ua` right only discards low bits, and `ua >> s` is at least `ub` exactly when `ua` is at least `ub` times $2^s$.
2. The work is done on the magnitudes of `a` and `b` as `unsigned` values. The expression `0u - (unsigned)a` is $2^{32}$ minus the bits of `a`, which is the magnitude of a negative `a` even for `INT_MIN`, where the usual `-a` would overflow.
3. The quotient is negative when exactly one of the two numbers is negative. The two results that do not fit as an ordinary conversion are named by hand: a positive quotient above `INT_MAX` can only be `INT_MIN / -1` and becomes `INT_MAX`, and a negative one with magnitude $2^{31}$ is `INT_MIN` itself.

The reason the greedy order is correct is an invariant. Before the step for $s$, the remainder `ua` is smaller than `ub` times $2^{s+1}$. This holds at the start, because `ua` is below $2^{32}$ and `ub` is at least 1. If $b \cdot 2^s$ fits we subtract it and the remainder drops below $b \cdot 2^s$. If it does not fit, the remainder is already below $b \cdot 2^s$. After the step for $s = 0$ the remainder is smaller than `ub`, so `q` is the quotient rounded down, and `ua` is the remainder.

<Quiz id="q3" />

### The solution in C {#lc29-code}

The function below is the core of the program. The full program, with the `main` that prints our two examples, is in the box after it.

```c id="lc29-core"
int divide_shift(int a, int b)
{
    unsigned ua, ub, q = 0;
    int neg = (a < 0) != (b < 0), s;
    ua = a < 0 ? 0u - (unsigned)a : (unsigned)a;
    ub = b < 0 ? 0u - (unsigned)b : (unsigned)b;
    for (s = 31; s >= 0; s--) {
        if ((ua >> s) >= ub) {  /* ub * 2^s fits? */
            ua -= ub << s;      /* take it out */
            q |= 1u << s;       /* 2^s joins q */
        }
    }
    if (!neg && q > (unsigned)INT_MAX)
        return INT_MAX;         /* INT_MIN / -1 */
    if (!neg)
        return (int)q;
    if (q > (unsigned)INT_MAX)
        return INT_MIN;         /* INT_MIN / 1 */
    return -(int)q;
}
```

<details><summary>Full program</summary>

```c title="divide_shift.c"
#include <stdio.h>
#include <limits.h>

/* Returns a / b rounded toward 0 without * / or %; b is not 0.
   The one quotient that does not fit an int, INT_MIN / -1,
   is returned as INT_MAX. */
int divide_shift(int a, int b)
{
    unsigned ua, ub, q = 0;
    int neg = (a < 0) != (b < 0), s;
    ua = a < 0 ? 0u - (unsigned)a : (unsigned)a;
    ub = b < 0 ? 0u - (unsigned)b : (unsigned)b;
    for (s = 31; s >= 0; s--) {
        if ((ua >> s) >= ub) {  /* ub * 2^s fits? */
            ua -= ub << s;      /* take it out */
            q |= 1u << s;       /* 2^s joins q */
        }
    }
    if (!neg && q > (unsigned)INT_MAX)
        return INT_MAX;         /* INT_MIN / -1 */
    if (!neg)
        return (int)q;
    if (q > (unsigned)INT_MAX)
        return INT_MIN;         /* INT_MIN / 1 */
    return -(int)q;
}

int main(void)
{
    printf("43 / 5 = %d\n", divide_shift(43, 5));
    printf("-43 / 5 = %d\n", divide_shift(-43, 5));
    return 0;
}
```

</details>

```text id="lc29-out" output-of="divide_shift.c"
43 / 5 = 8
-43 / 5 = -8
```

<SeeLink src="verify/see/divide_shift.c" output="lc29-out" label="Step through this in See" />

### Trace on our example {#lc29-trace}

For 43 / 5 both numbers are positive, so `neg` is 0. Write 43 as 00101011 and 5 as 00000101, and `q` starts at 0. For $s$ from 31 down to 6, `ua >> s` is 0, which is less than 5, so nothing happens. At $s = 5$, `ua >> s` is 1, and at $s = 4$ it is 2; both are less than 5 and are skipped. At $s = 3$ the shifted value is 5, which is at least `ub`. The divisor shifted left by 3 is 40, so `ua` becomes 43 - 40 = 3 (00000011) and bit 3 of `q` is set, making `q` equal to 8 (00001000). The remaining steps $s = 2, 1, 0$ see 0, 1 and 3, all less than 5, so they are skipped. The function returns `q`, which is 8, and the 3 left in `ua` is the remainder.

The second call, -43 / 5, makes the same 8 steps on the magnitudes 43 and 5, because `0u - (unsigned)a` turns the bits of -43 into 43. Only `neg` differs, and it is 1, so the function returns `-q`, which is -8.

<details><summary>Trace of the run</summary>

```text id="lc29-trace" output-of="divide_shift_trace.c"
divide_shift(43, 5): neg = 0, ua = 43 = 00101011, ub = 5 = 00000101, q = 0
s = 31 down to 6: ua >> s = 0, less than ub, nothing happens
s = 5: ua >> s = 1 < 5, skip
s = 4: ua >> s = 2 < 5, skip
s = 3: ua >> s = 5 >= 5, ub << s = 40, ua = 43 - 40 = 3 = 00000011, q = 8 = 00001000
s = 2: ua >> s = 0 < 5, skip
s = 1: ua >> s = 1 < 5, skip
s = 0: ua >> s = 3 < 5, skip
neg = 0, return q = 8
divide_shift(-43, 5): neg = 1, ua = 43 = 00101011, ub = 5 = 00000101, q = 0
s = 31 down to 6: ua >> s = 0, less than ub, nothing happens
s = 5: ua >> s = 1 < 5, skip
s = 4: ua >> s = 2 < 5, skip
s = 3: ua >> s = 5 >= 5, ub << s = 40, ua = 43 - 40 = 3 = 00000011, q = 8 = 00001000
s = 2: ua >> s = 0 < 5, skip
s = 1: ua >> s = 1 < 5, skip
s = 0: ua >> s = 3 < 5, skip
neg = 1, return -q = -8
```

</details>

### Cost and edge cases {#lc29-cost}

**Steps.** The loop runs exactly 32 times. Each pass has a shift and a comparison and, when the test succeeds, a shift, a subtraction and an OR. The running time is therefore the same constant for every input, and the space is a few variables. The repeated subtraction takes as many steps as the quotient, so it is quicker for a tiny quotient such as 8 and hopeless for `INT_MIN / 1`, with its 2147483648 steps against 32.

**Edge cases.**
- The sign combinations 43 / (-5) and (-43) / (-5) give -8 and 8.
- A dividend smaller than the divisor, such as 3 / 5, gives 0, and a dividend of 0 gives 0.
- Rounding goes toward 0, so -7 / 2 is -3 and 7 / (-2) is -3.
- `INT_MIN / -1` would be 2147483648, which does not fit, so the function returns `INT_MAX`. The C language itself leaves this division undefined, and the mapping is the problem's rule.
- `INT_MIN / 1` has magnitude $2^{31}$. It does not fit as a positive number but is exactly `INT_MIN` as a negative one, which is why the code names `INT_MIN` instead of converting.
- A divisor equal to the dividend gives 1, and a divisor of 1 returns the dividend. Powers of 2 as divisors, such as 1024 / 8 = 128, set a single bit of the quotient.
- The divisor 0 is excluded by the problem.

> [!NOTE] Interview corner
> **Say aloud.** "This is binary long division. For s from 31 down to 0, if the divisor times 2 to the s fits in what is left, I subtract it and set bit s of the quotient, so it takes 32 steps whatever the quotient is. I work on magnitudes in unsigned, so `INT_MIN` is safe. I compare `ua >> s` with `ub` so that no shift overflows, and I handle `INT_MIN / -1` by hand."
>
> **Follow-ups.** Return the remainder as well, which is `ua` at the end with the sign of `a`. Round toward negative infinity: subtract 1 from the quotient when the signs differ and the remainder is not 0. The doubling variant that doubles the divisor until it exceeds what is left, subtracts and repeats. A version with 64-bit arithmetic. What C does with negative operands: truncation toward 0 since C99.
>
> **Classic mistakes.** Calling `abs` or negating `INT_MIN`. Comparing `ua` with `ub << s`, which overflows for large $s$. Forgetting `INT_MIN / -1`. Deciding the sign with a product `a * b < 0`, which uses the forbidden operator and can overflow. Looping $s$ upward instead of downward. Starting at $s = 30$ and missing bit 31, which `INT_MIN / 1` needs. Rounding toward negative infinity by accident, so that -7 / 2 comes out as -4.

<Quiz id="q4" />

## Arithmetic from bits {#bit-arithmetic}

Addition and division, the two operations of this chapter, both turned into loops over bit positions. For addition, XOR gives every column's sum without carries and AND shifted left gives the carries, and the pair is replaced by (sum, carries) until no carry remains. For division, binary long division decides one quotient bit per step, from bit 31 down to bit 0, so 32 steps suffice for any input. In both solutions the work happens on `unsigned` values: shifts into the sign bit are defined there, a carry out of bit 31 vanishes as two's complement wants, and the magnitude of `INT_MIN` can be formed. The few results that cannot be converted back safely, such as `INT_MIN / -1`, are named in the code.

With the three problem chapters on bits ([first](/bit-manipulation-problems-1), [second](/bit-manipulation-problems-2) and this one), the pattern has covered XOR cancelling and counting, single-bit tests and mirroring, and arithmetic rebuilt from bits. As a last exercise, write `subtract(a, b)` using the adder of this chapter and the identity `a - b = a + ~b + 1`, and check it on 20 - 7 = 13.

<Quiz id="q5" />
