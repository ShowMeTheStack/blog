---
title: "Bit Manipulation 2: Power of Two Test, Reversing Bits and More"
slug: "bit-manipulation-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three bit problems solved with one identity and one loop: testing for a power of 2, testing for a power of 4, and writing the 32 bits of a word in the opposite order."
tags: [data-structures, algorithms, interview-problems, bit-manipulation, c]
series: "Data Structures and Algorithms"
series_order: 149
teaches: [lc231-power-of-two, lc190-reverse-bits, lc342-power-of-four]
mentions: [power-of-two-test]
prerequisites: [bit-manipulation, bit-manipulation-problems-1]
merged_from: []
---

The chapter on [bit manipulation](/bit-manipulation) treated an `int` as a row of 32 bits, where bit $i$ has weight $2^i$. It showed that subtracting 1 from a number flips its lowest 1 bit and every 0 below it, so `n & (n - 1)` erases the lowest 1 bit (the [lowest set bit](/bit-manipulation#lowest-set-bit) section), and the previous problem chapter, [Bit Manipulation 1](/bit-manipulation-problems-1), used that to count bits. Shifting left by one place doubles a number, and shifting right by one place halves it and drops bit 0.

This chapter has three problems. The first tests whether a number is a power of 2, and it rests on the fact that such a number has exactly one 1 bit. The second writes the 32 bits of a word in the opposite order, using shifts. The third tests for a power of 4 by adding one more check to the first test. The brute force for each problem is already fast for a single number, so what an interviewer wants to hear is the short identity and the guards that keep it correct.

## Is it a power of 2? {#lc231}

Practise it on LeetCode: 231. Power of Two.

An `int` named `n` is given, and it may be 0 or negative. The answer is yes when `n` equals $2^k$ for some whole number $k \ge 0$, which means `n` is one of 1, 2, 4, 8, 16, and so on. Otherwise the answer is no.

Our example has three inputs. The number 64 is $2^6$, so the answer is yes. The number 96 is $64 + 32$, so the answer is no. The number 0 is not a power of 2, so the answer is no.

### Brute force {#lc231-brute}

Divide by 2 while the number is even. A power of 2 comes down to 1, and any other positive number gets stuck at an odd number larger than 1. For 64 the halving takes 6 steps and ends at 1. For 96 it goes 48, 24, 12, 6, 3 and stops after 5 steps, because 3 is odd and not 1. Zero and negative numbers are answered no before the loop.

The number of halvings equals the number of 0 bits at the right end of `n`, which is at most 30 for a positive `int`, so the cost is $O(\log n)$. A loop of 30 steps is nothing for one number. It starts to matter only when the test runs millions of times, for example every time a hash table checks that its capacity is a power of 2.

<details><summary>Brute force program</summary>

```c title="power_of_two_brute.c"
#include <stdio.h>

/* Same question by halving: divide by 2 while even; a power
   of 2 ends at 1, anything else gets stuck at an odd number. */
int power_of_two_brute(int n)
{
    if (n <= 0)
        return 0;
    while (n % 2 == 0)
        n /= 2;
    return n == 1;
}

int main(void)
{
    printf("64: %s\n", power_of_two_brute(64) ? "yes" : "no");
    printf("96: %s\n", power_of_two_brute(96) ? "yes" : "no");
    printf("0: %s\n", power_of_two_brute(0) ? "yes" : "no");
    return 0;
}
```

```text output-of="power_of_two_brute.c"
64: yes
96: no
0: no
```

</details>

### The key observation {#lc231-idea}

A power of 2 has exactly one 1 bit: 64 is `01000000` in 8 bits, and every power of 2 looks like this, a single 1 followed by zeros. Recall that `n - 1` flips the lowest 1 bit to 0 and turns every 0 below it into 1, so `n & (n - 1)` is `n` with its lowest 1 bit erased. If `n` has one 1 bit, erasing it leaves 0. If `n` has two or more 1 bits, something is left over and the result is not 0. The test is therefore: `n` is a power of 2 exactly when it is positive and `n & (n - 1)` is 0.

Two details decide whether the answer is correct. The first is the guard `n > 0`. For `n` equal to 0, `n - 1` is $-1$, which has every bit set, and `0 & -1` is 0, so the identity alone would say that 0 is a power of 2. Negative numbers are never powers of 2, and the guard also keeps `n - 1` from overflowing when `n` is the smallest `int`. The second detail is the parentheses. In C the operator `==` binds more tightly than `&`, so `n & (n - 1) == 0` means `n & ((n - 1) == 0)`, which is true only when `n` is 1.

### The solution in C {#lc231-code}

The function returns 0 for `n` that is 0 or negative, and otherwise returns the truth value of `(n & (n - 1)) == 0`. The comment on the last line says what the test measures: the number has exactly one 1 bit. The `main` function runs our three inputs.

```c title="power_of_two.c"
#include <stdio.h>

/* 1 if n is 2 to the power k for some k >= 0, else 0. */
int power_of_two(int n)
{
    if (n <= 0)                /* 0 and negatives: never */
        return 0;
    return (n & (n - 1)) == 0; /* exactly one 1 bit */
}

int main(void)
{
    printf("64: %s\n", power_of_two(64) ? "yes" : "no");
    printf("96: %s\n", power_of_two(96) ? "yes" : "no");
    printf("0: %s\n", power_of_two(0) ? "yes" : "no");
    return 0;
}
```

```text id="lc231-out" output-of="power_of_two.c"
64: yes
96: no
0: no
```

<SeeLink src="verify/see/power_of_two.c" output="lc231-out" label="Step through this in See" />

### Trace on our example {#lc231-trace}

The trace prints the numbers in 8 bits to keep the rows short. For 64 the row is `01000000`, and `n - 1` is 63, which is `00111111`. The single 1 turned into 0 and the six 0 bits below it turned into 1, so no column has a 1 in both rows and the AND is 0. The answer is yes.

For 96 the row is `01100000` and `n - 1` is 95, which is `01011111`. Only the lowest 1 bit, at position 5, was erased. The 1 at position 6 is in both rows, so the AND is `01000000`, which is 64. It is not 0, so the answer is no. The last line is for 0, where the guard returns no before any bit operation.

<details><summary>Trace of the run</summary>

```text id="lc231-trace" output-of="power_of_two_trace.c"
n = 64 = 01000000, n - 1 = 63 = 00111111, n & (n - 1) = 0 = 00000000, 0 so yes
n = 96 = 01100000, n - 1 = 95 = 01011111, n & (n - 1) = 64 = 01000000, not 0 so no
n = 0 = 00000000, n <= 0, return 0 (no)
```

</details>

### Cost and edge cases {#lc231-cost}

The function does a comparison, a subtraction, an AND and a comparison. That is 4 operations whatever the value of `n`, with no loop and no extra memory, so the time is $\Theta(1)$ and the space is $O(1)$. The halving brute force takes one step per trailing 0 bit and is $O(\log n)$, at most 30 steps for an `int`.

Edge cases:

- `n = 1` is $2^0$, so the answer is yes. The identity gives `1 & 0`, which is 0.
- `n = 0` and negative numbers: the guard answers no. For `-8` the AND would not be 0 anyway, and for the smallest `int` the guard avoids the overflow in `n - 1`.
- The largest power of 2 in an `int` is $2^{30}$, which is 1073741824, and the answer is yes. The largest `int`, 2147483647, has 31 bits set and the answer is no.
- Duplicates and empty inputs do not apply, since the input is a single number.

> [!NOTE] Interview corner
> **What to say aloud.** "A power of 2 has exactly one 1 bit. `n & (n - 1)` erases the lowest 1 bit, so the result is 0 exactly when at most one bit was set. I check `n > 0` first, which rules out 0 and negatives and avoids the overflow in `n - 1` for the smallest `int`."
>
> **Usual follow-ups.** The same test written as `(n & -n) == n`, which also accepts 0 and so keeps the guard. Rounding a number up to the next power of 2, which the [bit manipulation chapter](/bit-manipulation#power-of-two) shows. Why hash tables use a power of 2 as capacity: the remainder `i % cap` becomes `i & (cap - 1)`. The same question for an `unsigned` argument, where only the check for 0 is needed. Whether 1 is a power of 2, which it is, as $2^0$.
>
> **Classic mistakes.** Forgetting `n > 0`, so that 0 passes. Writing `n & (n - 1) == 0` without parentheses. Using `n % 2 == 0` as the test, since every power of 2 above 1 is even but 6 is even and is not a power of 2. Calling the halving loop $O(1)$.

<Quiz id="q1" />

<Quiz id="q2" />

## Mirror the 32 bits {#lc190}

Practise it on LeetCode: 190. Reverse Bits.

An `unsigned` 32-bit number `x` is given. Write its 32 bits in the opposite order, so that bit 0 becomes bit 31, bit 1 becomes bit 30, and so on, and return the number that these bits make. The input always has all 32 bits, so leading zeros count.

Our example is $x = 13$. In 32 bits it is 28 zeros followed by `1101`. Mirrored, it is `1011` followed by 28 zeros, which is the number 2952790016. A 4-bit reading helps to see the idea: `1101` becomes `1011`, and the bit that was last is now first.

### Brute force {#lc190-brute}

Write the 32 bits of `x` into an array `bit[0..31]`, then read the array from the other end: whenever `bit[i]` is 1, set bit `31 - i` of the answer. This is the definition written as two passes of 32 steps with a 32-byte array. It is correct and easy to read. The time is constant and the extra memory is the array, so the next version only removes the array.

<details><summary>Brute force program</summary>

```c title="reverse_bits_brute.c"
#include <stdio.h>

/* Same task written out: store the 32 bits in an array,
   then read them back from the other end. */
unsigned reverse_bits_brute(unsigned x)
{
    char bit[32];
    unsigned r = 0;
    int i;
    for (i = 0; i < 32; i++)
        bit[i] = (char)((x >> i) & 1u); /* bit i of x */
    for (i = 0; i < 32; i++)
        if (bit[i])
            r |= 1u << (31 - i);     /* lands at 31 - i */
    return r;
}

int main(void)
{
    printf("reverse of 13: %u\n", reverse_bits_brute(13u));
    return 0;
}
```

```text output-of="reverse_bits_brute.c"
reverse of 13: 2952790016
```

</details>

### The key observation {#lc190-idea}

The array is not needed. Think of `x` and `r` as two stacks of bits. The low bit of `x` is popped with `x & 1` and `x >>= 1`, and it is pushed onto `r` by `r = (r << 1) | bit`. The first bit popped is pushed first, and the 31 bits that follow each push it one place to the left, so it ends at position 31, exactly where the mirror wants it. The second bit ends at position 30, and so on. After 32 rounds the order of all bits has been reversed.

The type is `unsigned` because the right shift of a negative `int` is implementation-defined, and on common compilers it copies the sign bit into the vacated place. An `unsigned` shift fills with 0, which is what the loop needs.

### The solution in C {#lc190-code}

The loop runs exactly 32 times, once for each bit, whatever the value of `x`. In the body, `r << 1` makes room at the right end of `r`, `| (x & 1)` puts the lowest bit of `x` into that room, and `x >>= 1` removes that bit from `x`. There is no special case for zero bits, because a 0 is pushed in the same way as a 1.

```c title="reverse_bits.c"
#include <stdio.h>

/* Returns x with its 32 bits in the opposite order:
   bit 0 goes to bit 31, bit 1 to bit 30, and so on. */
unsigned reverse_bits(unsigned x)
{
    unsigned r = 0;
    int i;
    for (i = 0; i < 32; i++) {
        r = (r << 1) | (x & 1);  /* low bit of x enters r */
        x >>= 1;                 /* and leaves x */
    }
    return r;
}

int main(void)
{
    printf("reverse of 13: %u\n", reverse_bits(13u));
    return 0;
}
```

```text id="lc190-out" output-of="reverse_bits.c"
reverse of 13: 2952790016
```

<SeeLink src="verify/see/reverse_bits.c" output="lc190-out" label="Step through this in See" />

### Trace on our example {#lc190-trace}

The trace lists all 32 rounds for 13. Reading the `bit` column, the first four rounds pop the bits 1, 0, 1 and 1, which are the bits of `1101` read from the right. After these rounds `r` holds `1`, then `10`, then `101` and then `1011`, which are the numbers 1, 2, 5 and 11. Meanwhile `x` has lost its four set positions and is 0.

The next 28 rounds pop 0 bits. Each of them only shifts `r` one place to the left, which doubles it. So the final value is $11 \times 2^{28}$, which is 2952790016, and the last row shows `1011` at the top of the word.

The last six lines of the trace belong to the faster version that the interviewer may ask for when the function is called very many times. It uses 5 fixed steps: swap every pair of neighbouring bits, then swap neighbouring pairs, then neighbouring groups of 4 bits, then neighbouring bytes, and finally the two 16-bit halves. For 13, the first step turns `1101` into `1110`, because the bits inside each pair trade places (`11` stays `11` and `01` becomes `10`). The second step swaps the two pairs and gives `1011`. The third step moves this group of 4 bits to the top of its byte, the fourth moves that byte up by one place, and the fifth moves the 16-bit half to the top of the word. Each step uses a mask that selects alternate bits, pairs, groups of 4 bits or bytes, so no loop is needed.

<details><summary>Trace of the run</summary>

```text id="lc190-trace" output-of="reverse_bits_trace.c"
start: x = 00000000 00000000 00000000 00001101 (13), r = 00000000 00000000 00000000 00000000
step  1: bit 1, x = 00000000 00000000 00000000 00000110, r = 00000000 00000000 00000000 00000001
step  2: bit 0, x = 00000000 00000000 00000000 00000011, r = 00000000 00000000 00000000 00000010
step  3: bit 1, x = 00000000 00000000 00000000 00000001, r = 00000000 00000000 00000000 00000101
step  4: bit 1, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000000 00001011
step  5: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000000 00010110
step  6: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000000 00101100
step  7: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000000 01011000
step  8: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000000 10110000
step  9: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000001 01100000
step 10: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000010 11000000
step 11: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00000101 10000000
step 12: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00001011 00000000
step 13: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00010110 00000000
step 14: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 00101100 00000000
step 15: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 01011000 00000000
step 16: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000000 10110000 00000000
step 17: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000001 01100000 00000000
step 18: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000010 11000000 00000000
step 19: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00000101 10000000 00000000
step 20: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00001011 00000000 00000000
step 21: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00010110 00000000 00000000
step 22: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 00101100 00000000 00000000
step 23: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 01011000 00000000 00000000
step 24: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000000 10110000 00000000 00000000
step 25: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000001 01100000 00000000 00000000
step 26: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000010 11000000 00000000 00000000
step 27: bit 0, x = 00000000 00000000 00000000 00000000, r = 00000101 10000000 00000000 00000000
step 28: bit 0, x = 00000000 00000000 00000000 00000000, r = 00001011 00000000 00000000 00000000
step 29: bit 0, x = 00000000 00000000 00000000 00000000, r = 00010110 00000000 00000000 00000000
step 30: bit 0, x = 00000000 00000000 00000000 00000000, r = 00101100 00000000 00000000 00000000
step 31: bit 0, x = 00000000 00000000 00000000 00000000, r = 01011000 00000000 00000000 00000000
step 32: bit 0, x = 00000000 00000000 00000000 00000000, r = 10110000 00000000 00000000 00000000
return r = 2952790016
fast, start: 00000000 00000000 00000000 00001101
after 1 bit swaps:  00000000 00000000 00000000 00001110
after 2 bit swaps:  00000000 00000000 00000000 00001011
after 4 bit swaps:  00000000 00000000 00000000 10110000
after byte swaps:   00000000 00000000 10110000 00000000
after half swap:    10110000 00000000 00000000 00000000 = 2952790016
```

</details>

### Cost and edge cases {#lc190-cost}

The loop has 32 rounds with 4 operations each (a shift, an AND, an OR and a shift), so about 128 operations for every input. That is $\Theta(1)$ time, and the only extra memory is the variables `r` and `i`. The array version also does 2 passes of 32 steps and uses 32 bytes. The 5-step version needs about 25 operations. A table of the 256 possible bytes reduces the work to 4 lookups. All of these are constant time, and the differences matter only when the function is called millions of times.

Edge cases:

- `x = 0` gives 0, and `x = 4294967295` (all 32 bits set) gives itself.
- `x = 1` gives 2147483648, since bit 0 becomes bit 31. The reverse is also true: 2147483648 gives 1, because mirroring twice returns the original.
- `x = 65535` (the low 16 bits set) gives 4294901760, the high 16 bits set.
- A signed argument must be converted to `unsigned` first, so that the right shift fills with 0.

> [!NOTE] Interview corner
> **What to say aloud.** "I do 32 fixed rounds. Each round moves the lowest bit of `x` into `r` while `r` shifts left, so the first bit ends at the top. That is constant time and constant memory. I use `unsigned` so that the right shift fills with 0."
>
> **Usual follow-ups.** The function is called millions of times: use a 256-entry table of reversed bytes, or the 5 mask-and-shift steps. Reverse only the low $k$ bits: reverse all 32 and shift right by $32 - k$, and check what happens when $k$ is 0. A 64-bit version uses the same loop with a wider type and 64 rounds. The argument is signed: convert it to `unsigned` first.
>
> **Classic mistakes.** A signed `x`, where the right shift can copy sign bits. Running 31 rounds, or shifting `r` once more after the loop, so that everything lands one position off. Treating 13 as a 4-bit number, when the answer depends on all 32 positions. Writing the loop with a shift by 32 somewhere, which is undefined behaviour. Forgetting that 0 and the all-ones word are their own mirrors, which makes them good quick tests.

<Quiz id="q3" />

## Is it a power of 4? {#lc342}

Practise it on LeetCode: 342. Power of Four.

An `int` named `n` is given, and it may be 0 or negative. The answer is yes when `n` equals $4^k$ for some whole number $k \ge 0$, so `n` is one of 1, 4, 16, 64, 256, and so on. Otherwise the answer is no.

Our example has three inputs. The number 64 is $4^3$, so the answer is yes. The number 32 is $2^5$, a power of 2 that is not a power of 4, so the answer is no. The number 1 is $4^0$, so the answer is yes.

### Brute force {#lc342-brute}

Divide by 4 while 4 divides the number evenly. A power of 4 comes down to 1: 64 goes to 16, then to 4, then to 1. The number 32 goes to 8, which is not divisible by 4 and is not 1, so the answer is no. The largest power of 4 in an `int` is $4^{15}$, which is 1073741824, so the loop runs at most 15 times and the cost is $O(\log n)$. As in the first problem, one number is cheap. The bit pattern shows that the candidate understands the structure of the problem.

<details><summary>Brute force program</summary>

```c title="power_of_four_brute.c"
#include <stdio.h>

/* Same question by dividing: divide by 4 while it goes evenly;
   a power of 4 ends at 1. */
int power_of_four_brute(int n)
{
    if (n <= 0)
        return 0;
    while (n % 4 == 0)
        n /= 4;
    return n == 1;
}

int main(void)
{
    printf("64: %s\n", power_of_four_brute(64) ? "yes" : "no");
    printf("32: %s\n", power_of_four_brute(32) ? "yes" : "no");
    printf("1: %s\n", power_of_four_brute(1) ? "yes" : "no");
    return 0;
}
```

```text output-of="power_of_four_brute.c"
64: yes
32: no
1: yes
```

</details>

### The key observation {#lc342-idea}

Since $4^k = 2^{2k}$, a power of 4 is a power of 2 whose single 1 bit sits at an even position: bit 0, 2, 4, 6, and so on. The number 64 has its bit at position 6, which is even, so it is a power of 4. The number 32 has its bit at position 5, which is odd, so it is not.

To test the position, use a mask that has a 1 at every even position. In 8 bits this is `01010101`, and in 32 bits it is the same pattern four times, written `0x55555555` in hexadecimal. ANDing `n` with this mask is non-zero exactly when `n` has a 1 bit at an even position. The test has three parts: `n` is positive, `n & (n - 1)` is 0 so that there is a single 1 bit, and `n & 0x55555555` is not 0 so that the bit is at an even position.

### The solution in C {#lc342-code}

The function applies the three parts in order. The first `if` rejects 0 and negative numbers. The second rejects any number with more than one 1 bit, using the identity of the first problem. The last line returns whether the surviving single bit lies under the mask. Each part is needed, as the mistakes in the interview box show.

```c title="power_of_four.c"
#include <stdio.h>

/* 1 if n is 4 to the power k for some k >= 0, else 0. */
int power_of_four(int n)
{
    if (n <= 0)
        return 0;
    if ((n & (n - 1)) != 0)       /* more than one 1 bit */
        return 0;
    return (n & 0x55555555) != 0; /* 1 bit at even place */
}

int main(void)
{
    printf("64: %s\n", power_of_four(64) ? "yes" : "no");
    printf("32: %s\n", power_of_four(32) ? "yes" : "no");
    printf("1: %s\n", power_of_four(1) ? "yes" : "no");
    return 0;
}
```

```text id="lc342-out" output-of="power_of_four.c"
64: yes
32: no
1: yes
```

<SeeLink src="verify/see/power_of_four.c" output="lc342-out" label="Step through this in See" />

### Trace on our example {#lc342-trace}

The trace shows the low 8 bits of the mask, `01010101`. The real mask has 32 bits and repeats the same pattern. For 64 (`01000000`), the single-bit test gives 0, and the AND with the mask is `01000000`, which is 64 and not 0, so the answer is yes. For 32 (`00100000`), the single-bit test also gives 0, but the AND with the mask is 0 because the 1 sits at an odd position, so the answer is no. For 1 (`00000001`), the AND with the mask is 1, so the answer is yes.

<details><summary>Trace of the run</summary>

```text id="lc342-trace" output-of="power_of_four_trace.c"
n = 64 = 01000000, n & (n - 1) = 0 (one 1 bit), mask = 01010101, n & mask = 64 = 01000000, not 0 so yes
n = 32 = 00100000, n & (n - 1) = 0 (one 1 bit), mask = 01010101, n & mask = 0 = 00000000, 0 so no
n = 1 = 00000001, n & (n - 1) = 0 (one 1 bit), mask = 01010101, n & mask = 1 = 00000001, not 0 so yes
```

</details>

### Cost and edge cases {#lc342-cost}

The function does a comparison, a subtraction, an AND, a comparison, another AND and a final comparison, which is 6 operations whatever the value of `n`. The time is $\Theta(1)$ and the space is $O(1)$. The division loop is $O(\log n)$ with at most 15 steps.

Edge cases:

- `n = 1` is $4^0$, so the answer is yes.
- 2, 8 and 32 are powers of 2 at odd positions, so the answer is no.
- `n = 0` and negative numbers such as `-4` are rejected by the guard.
- 1073741824 is $4^{15}$ and is the largest power of 4 in an `int`, so the answer is yes. The number 268435456 is $4^{14}$ and also gives yes.
- 5 is `101` and 20 is `10100`. Both have two 1 bits, so the single-bit test rejects them even though one of the bits sits at an even position.

> [!NOTE] Interview corner
> **What to say aloud.** "A power of 4 is a power of 2 whose 1 bit is at an even position. I check `n > 0`, then `(n & (n - 1)) == 0` for a single bit, then `(n & 0x55555555) != 0` for an even position. Three checks, constant time."
>
> **Usual follow-ups.** Why the mask is `0x55555555`: its binary form is `0101` repeated, a 1 at every even position. The remainder test: a power of 2 is a power of 4 exactly when `(n - 1) % 3 == 0`, since 4 leaves remainder 1 when divided by 3, so every power of 4 does as well; for 64 we get $63 = 3 \times 21$, while $31$ is not a multiple of 3. A power of 8 needs positions that are multiples of 3. A power of 3 has no bit trick, because 3 is not a power of 2.
>
> **Classic mistakes.** Testing only the mask, which accepts 5. Testing only for a power of 2, which accepts 32. Using `0xAAAAAAAA`, whose 1 bits sit at odd positions, so the test answers a different question. Forgetting `n > 0`. Counting positions from 1 instead of 0, which swaps even and odd.

<Quiz id="q4" />

<Quiz id="q5" />

## One identity and one loop {#identity}

Both power tests start from the fact that subtracting 1 changes only the lowest 1 bit and the zeros below it, so `n & (n - 1)` leaves 0 exactly when at most one bit was set. The guard `n > 0` and the parentheses around the AND are part of the answer. The power-of-4 test adds a mask of the even positions, and the reversal moves bits one by one with shifts, 32 rounds for a 32-bit word.

As a last exercise, write the test for a power of 2 that is not a power of 4, which needs the mask `0xAAAAAAAA` in place of `0x55555555`. Then check it on 2, 8, 32, 64 and 128 and say which of them it accepts.
