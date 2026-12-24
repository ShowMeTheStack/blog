---
title: "Bit Manipulation 1: The Lone Number by XOR, Missing Number by XOR and More"
slug: "bit-manipulation-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "The XOR cancellation trick and the bit-counting loop, applied to four small problems: finding the value with no partner, finding the absent number in a range, and counting the bits that are on in one number and in every number up to n."
tags: [data-structures, algorithms, interview-problems, bit-manipulation, c]
series: "Data Structures and Algorithms"
series_order: 148
teaches: [lc136-single-number, lc268-missing-number, lc191-number-of-1-bits, lc338-counting-bits]
mentions: [xor-tricks-single-number]
prerequisites: [bit-manipulation]
merged_from: []
---

A word of 32 bits can be handled with a few operators, each of which works on all the bits at once. The chapter on [bit manipulation](/bit-manipulation) developed three tools that this chapter uses. The expression `x & (x - 1)` erases the lowest set bit of `x`, as shown in [the section on the lowest set bit](/bit-manipulation#lowest-set-bit), so a loop that repeats it runs once per set bit. XOR gives 0 for two equal values and leaves any value unchanged when combined with 0, and it can be reordered freely, so the [XOR of a whole list](/bit-manipulation#xor-tricks) is the XOR of the values that occur an odd number of times. Shifting right by one position drops the last bit of a number, and `i & 1` is that last bit. The four problems below are solved with these tools in this order: the value with no partner, the absent number, the number of bits that are on, and a table of that count for every number up to n.

## How to recognise this pattern {#recognise}

A problem statement points to bit manipulation when it contains one of these signs.

- Every value appears twice except one, or the task is to find the odd one out, and the extra memory must stay constant. Equal values cancel under XOR.
- One number is missing from a complete range of consecutive numbers. The range can be XORed against the list, and everything that is present cancels.
- The question is how many bits of a number are 1, or whether a number has a single 1 bit.
- A table of answers is wanted for every number from 0 to n, and the answer for a number can be built from the answer for a smaller number obtained by a shift.
- The items are few, at most about twenty, and a set of them can be kept as the bits of one integer.

Several statements look similar and need another tool. If the position of the odd value is wanted, XOR returns only the value, and a hash map is the usual answer. If a value may appear three times, XOR alone fails and the bits have to be counted one position at a time. If the order of the elements matters, or the numbers are not integers, the bit tricks do not apply.

## The value with no partner {#lc136}

Practise it on LeetCode: 136. Single Number.

A list `a` holds $n$ whole numbers, and $n$ is odd. Every value appears exactly twice, except one value that appears once. Return that value using extra memory that does not grow with $n$.

Our example is the list 7, 3, 5, 3, 7. The values 7 and 3 each appear twice and 5 appears once, so the answer is 5.

### Brute force {#lc136-brute}

The direct method takes each element and counts how often its value occurs in the whole list. The first element whose count is 1 is the answer. Each count is a pass over $n$ elements, and there are up to $n$ counts, so the work is about $n^2$ comparisons. For a list of $n = 30000$ numbers that is 900 million comparisons. Sorting the list first costs $n \log n$ and changes the input, and a hash set of seen values uses memory that grows with $n$, so neither meets the requirement.

<details><summary>Brute force program</summary>

```c title="single_number_brute.c"
#include <stdio.h>

/* Same task: for every value count how often it appears. */
int single_number_brute(const int a[], int n)
{
    int i, j, count;
    for (i = 0; i < n; i++) {
        count = 0;
        for (j = 0; j < n; j++)
            if (a[j] == a[i])
                count++;
        if (count == 1)
            return a[i];
    }
    return 0;
}

int main(void)
{
    int a[] = {7, 3, 5, 3, 7};
    printf("alone: %d\n", single_number_brute(a, 5));
    return 0;
}
```

```text output-of="single_number_brute.c"
alone: 5
```

</details>

### The key observation {#lc136-idea}

Two facts about XOR do all the work. Any value XORed with itself gives 0, and any value XORed with 0 stays as it is. XOR can also be done in any order, so the pairs in the list can be imagined next to each other even when they sit far apart. If the whole list is combined with XOR, every pair turns into 0, and what remains is 0 combined with the single value, which is that value. The sentence to say aloud is: "Equal values cancel under XOR, so the XOR of the whole list is the value without a partner."

A second way to see the same thing looks at one bit position at a time. In each position the paired values contribute an even number of 1 bits, and the single value contributes its own bit, so the XOR of that column is the single value's bit.

### The solution in C {#lc136-code}

The function keeps one variable `x`, which starts at 0, and combines every element into it with `^=`. There is nothing else to the loop. The comment on the XOR line states the reason: `v ^ v` is 0, so a value that appears twice leaves no trace in `x`.

```c title="single_number.c"
#include <stdio.h>

/* Every value in a[0..n-1] appears twice except one (n is odd).
   Returns that one value. */
int single_number(const int a[], int n)
{
    int x = 0, i;
    for (i = 0; i < n; i++)
        x ^= a[i];          /* equal values cancel: v ^ v is 0 */
    return x;
}

int main(void)
{
    int a[] = {7, 3, 5, 3, 7};
    printf("alone: %d\n", single_number(a, 5));
    return 0;
}
```

```text id="lc136-out" output-of="single_number.c"
alone: 5
```

<SeeLink src="verify/see/single_number.c" output="lc136-out" label="Step through this in See" />

### Trace on our example {#lc136-trace}

The trace shows `x` after each element. At the start `x` is 0. The element 7 gives `0 ^ 7 = 7`, and the element 3 gives `7 ^ 3 = 4`. In binary, 7 is 111 and 3 is 011, and 111 XOR 011 is 100, which is 4. The element 5 is 101, so `4 ^ 5` is 001, which is 1. The second 3 gives `1 ^ 3 = 2`, and the second 7 gives `2 ^ 7 = 5`. The intermediate values 4, 1 and 2 have no meaning of their own. Only the final value counts, and it is 5, the value without a partner.

The bit columns confirm it. The five values 7, 3, 5, 3, 7 have bit 2 equal to 1, 0, 1, 0, 1, which is three 1s, an odd count, so bit 2 of the answer is 1. Bit 1 is 1, 1, 0, 1, 1, with four 1s, so it is 0. Bit 0 is 1 in all five values, which is five 1s, so it is 1. The answer is 101 in binary, which is 5.

<details><summary>Trace of the run</summary>

```text id="lc136-trace" output-of="single_number_trace.c"
start: x = 0
i = 0, a[i] = 7: x = 0 ^ 7 = 7
i = 1, a[i] = 3: x = 7 ^ 3 = 4
i = 2, a[i] = 5: x = 4 ^ 5 = 1
i = 3, a[i] = 3: x = 1 ^ 3 = 2
i = 4, a[i] = 7: x = 2 ^ 7 = 5
return 5
```

</details>

### Cost and edge cases {#lc136-cost}

The loop runs once for each of the $n$ elements, and each XOR is one machine instruction, so the time is $\Theta(n)$. The variables are `x` and the loop counter, so the extra space is $O(1)$. For $n = 30000$ the loop makes 30000 steps against 900 million for the brute force.

Edge cases:

- One element: the list holds only the single value, and XOR with 0 returns it.
- Negative values: XOR works on the bit patterns and does no arithmetic, so nothing overflows. The list -4, 9, -4 gives 9, and a list that contains the largest and smallest `int` values still works.
- Zero as the single value: the list 1, 1, 2, 2, 3, 3, 0 gives 0, which is also the starting value of `x`, and the answer is still right.
- A list where all values are equal cannot occur, because a value appears at most twice.
- A broken promise: if some value appears three times or two values appear once, the loop returns the XOR of all values that occur an odd number of times, which is not meaningful. The function relies on the statement of the problem.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force is $n^2$. Sorting is $n \log n$ and a hash set needs $O(n)$ memory. Because every other value comes in a pair, I use XOR: it is its own inverse and the order does not matter, so all pairs cancel. One pass, one variable, $O(n)$ time and $O(1)$ space."
>
> **Usual follow-ups.** Every value appears three times except one, which counts the 1 bits in each position modulo 3. Two values appear once, which XORs everything to get the XOR of the two, then splits the list by one set bit of that result. The list is sorted, which allows a binary search on the parity of the index.
>
> **Classic mistakes.** Using `+` in place of `^`, since a sum cannot cancel pairs. Starting `x` at the first element and then looping from index 0, which combines that element twice. Assuming the list is sorted. Confusing this problem with the missing number problem that follows.

<Quiz id="q1" />

## The absent number in 0 to n {#lc268}

Practise it on LeetCode: 268. Missing Number.

A list `a` holds $n$ different whole numbers, all taken from the range 0 to $n$. That range has $n + 1$ numbers, so exactly one of them is absent. Return the absent number in one pass with constant extra memory.

Our example is the list 4, 0, 3, 1 with $n = 4$. The numbers 0 to 4 are possible, and 2 does not appear, so the answer is 2.

### Brute force {#lc268-brute}

The direct method takes every number $v$ from 0 to $n$ and searches the list for it. The first $v$ that is not found is the answer. Each search is a pass over $n$ elements and there are $n + 1$ values of $v$, so the work is about $n^2$ comparisons, which is 10 billion for $n = 100000$. A faster method keeps an array of $n + 1$ flags and marks the numbers it sees, but the flags need memory that grows with $n$. Sorting the list costs $n \log n$.

<details><summary>Brute force program</summary>

```c title="missing_number_brute.c"
#include <stdio.h>

/* Same task: for every v in 0..n search the array for it. */
int missing_number_brute(const int a[], int n)
{
    int v, i, found;
    for (v = 0; v <= n; v++) {
        found = 0;
        for (i = 0; i < n; i++)
            if (a[i] == v)
                found = 1;
        if (!found)
            return v;
    }
    return -1;
}

int main(void)
{
    int a[] = {4, 0, 3, 1};
    printf("absent: %d\n", missing_number_brute(a, 4));
    return 0;
}
```

```text output-of="missing_number_brute.c"
absent: 2
```

</details>

### The key observation {#lc268-idea}

If the list were complete, the numbers 0 to $n$ would each occur once among its values. Now put the list's values and all the numbers 0 to $n$ into one big XOR. Every number that is present in the list appears twice and cancels. The absent number appears only once, so it is what remains.

The indices of the array supply the numbers 0 to $n - 1$ for free, and the one number left over is $n$ itself. So the loop XORs `i` and `a[i]` for each position, and `x` starts at $n$ to cover the last number of the range.

An interviewer may also expect the sum formula, in which the answer is $n(n + 1)/2$ minus the sum of the list. It is fine for small $n$, but in `int` arithmetic the product $n(n + 1)$ overflows once $n$ reaches 46341. XOR does no arithmetic and cannot overflow.

### The solution in C {#lc268-code}

The variable `x` starts at `n`. For each index `i` the loop folds both `i` and `a[i]` into `x`. By the end, `x` has absorbed the numbers 0 to $n$ once from the indices and the starting value, and the list's values once. The comment in the code says it briefly: a number that is present occurs twice and cancels.

```c title="missing_number.c"
#include <stdio.h>

/* a[0..n-1] holds n different numbers taken from 0..n, so exactly
   one number of 0..n is absent. Returns it. */
int missing_number(const int a[], int n)
{
    int x = n, i;
    for (i = 0; i < n; i++)
        x ^= i ^ a[i];      /* a number present twice cancels */
    return x;
}

int main(void)
{
    int a[] = {4, 0, 3, 1};
    printf("absent: %d\n", missing_number(a, 4));
    return 0;
}
```

```text id="lc268-out" output-of="missing_number.c"
absent: 2
```

<SeeLink src="verify/see/missing_number.c" output="lc268-out" label="Step through this in See" />

### Trace on our example {#lc268-trace}

The trace uses the list 4, 0, 3, 1. The variable `x` starts at 4. At index 0 the element is 4, so `x = 4 ^ 0 ^ 4`. The two 4s cancel, and `x` is 0. At index 1 the element is 0, so `x = 0 ^ 1 ^ 0`, which is 1. At index 2 the element is 3, so `x = 1 ^ 2 ^ 3`. The value 1 XOR 2 is 3, and 3 XOR 3 is 0, so `x` is 0. At index 3 the element is 1, so `x = 0 ^ 3 ^ 1`, which is 2. The function returns 2.

The picture behind the numbers is a set of cancelling pairs. The number 4 comes from the starting value and from the list, 0 from index 0 and from the list, 1 from index 1 and from the list, and 3 from index 3 and from the list. Only 2 has a source on one side alone, because it is an index but not a value of the list.

<details><summary>Trace of the run</summary>

```text id="lc268-trace" output-of="missing_number_trace.c"
start: x = n = 4
i = 0, a[i] = 4: x = 4 ^ 0 ^ 4 = 0
i = 1, a[i] = 0: x = 0 ^ 1 ^ 0 = 1
i = 2, a[i] = 3: x = 1 ^ 2 ^ 3 = 0
i = 3, a[i] = 1: x = 0 ^ 3 ^ 1 = 2
return 2
```

</details>

### Cost and edge cases {#lc268-cost}

The loop makes $n$ turns with two XORs each, so the time is $\Theta(n)$ and the extra space is $O(1)$. For $n = 100000$ that is 100000 turns against 10 billion comparisons.

Edge cases:

- An empty list: $n = 0$, the only possible number is 0, and `x` starts at 0 and is returned.
- The absent number is $n$ itself: for the list 0, 1, 2 the answer is 3. This is the reason for starting `x` at `n`. A loop that starts at 0 returns 0 here, because the indices and values cancel completely.
- The absent number is 0, as in the list 1, 2, 3, where the answer is 0.
- The order of the list does not matter, because XOR can be reordered.
- The statement promises no duplicates and no values outside the range. If that promise is broken, the result has no meaning.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force is $n^2$. A flag array uses $O(n)$ memory. The sum formula uses constant memory but its product can overflow in `int`. With XOR, every number that is present meets its index and cancels, and the absent number remains. That is $O(n)$ time, $O(1)$ space and no overflow."
>
> **Usual follow-ups.** The range is 1 to $n$, so the indices become `i + 1`. Two numbers are absent, which is the two-values trick of the previous problem. One number is missing and another is repeated, which needs a sum and a sum of squares or an XOR with a split. The list is sorted, so a binary search for the first index with `a[i] != i` finds the answer in $O(\log n)$.
>
> **Classic mistakes.** Starting `x` at 0 and forgetting $n$. Looping up to `n` inclusive and reading `a[n]`, which is outside the array. Computing $n(n + 1)/2$ in `int` and overflowing. Assuming the list is sorted.

<Quiz id="q2" />

## How many bits are on {#lc191}

Practise it on LeetCode: 191. Number of 1 Bits.

Given an unsigned 32-bit number `x`, return how many of its 32 bits are 1.

Our example is $x = 1000$. In binary this is 1111101000, which has six 1 bits, so the answer is 6.

### Brute force {#lc191-brute}

The direct method looks at each of the 32 positions. For position $i$ it shifts `x` right by $i$, tests the lowest bit, and adds 1 to the count if that bit is set. It does 32 steps for every input, even for $x = 1$ and $x = 0$. For a word of fixed size that is a constant, so the method is not slow in absolute terms. The cost that an improvement can remove is the work per bit position, which is replaced by work per bit that is on.

<details><summary>Brute force program</summary>

```c title="bits_on_brute.c"
#include <stdio.h>

/* Same task: test each of the 32 positions. */
int bits_on_brute(unsigned x)
{
    int n = 0, i;
    for (i = 0; i < 32; i++)
        if ((x >> i) & 1)
            n++;
    return n;
}

int main(void)
{
    printf("bits on in 1000: %d\n", bits_on_brute(1000u));
    return 0;
}
```

```text output-of="bits_on_brute.c"
bits on in 1000: 6
```

</details>

### The key observation {#lc191-idea}

Subtracting 1 from `x` flips the lowest 1 bit to 0 and turns all the 0 bits below it into 1s. The bits above the lowest 1 bit stay unchanged. Therefore `x & (x - 1)` agrees with `x` above that position, and at and below it the two operands have no 1 in common, so everything from the lowest 1 bit downwards is 0. The expression erases exactly the lowest 1 bit and nothing else, which is shown in the [lowest set bit](/bit-manipulation#lowest-set-bit) section of the theory chapter.

Repeat the step until `x` becomes 0. Each repetition removes one 1 bit, so the number of repetitions is the number of 1 bits. This is Kernighan's method, and it is also the loop of the [popcount section](/bit-manipulation#popcount).

### The solution in C {#lc191-code}

The function keeps the counter `n` and a loop that runs while `x` is not 0. The line `x &= x - 1` erases the lowest 1 bit, and `n++` counts it. The parameter is `unsigned`, which keeps all the arithmetic well defined for every 32-bit pattern.

```c title="bits_on.c"
#include <stdio.h>

/* Returns how many of the 32 bits of x are 1. */
int bits_on(unsigned x)
{
    int n = 0;
    while (x != 0) {
        x &= x - 1;         /* erase the lowest 1 bit */
        n++;
    }
    return n;
}

int main(void)
{
    printf("bits on in 1000: %d\n", bits_on(1000u));
    return 0;
}
```

```text id="lc191-out" output-of="bits_on.c"
bits on in 1000: 6
```

<SeeLink src="verify/see/bits_on.c" output="lc191-out" label="Step through this in See" />

### Trace on our example {#lc191-trace}

The trace writes `x` with ten binary digits. At the start `x` is 1000, which is 1111101000. Subtracting 1 gives 999, which is 1111100111, because the lowest 1 bit (the 8) became 0 and the three zeros below it became 1s. The AND of the two is 992, which is 1111100000, so one bit is gone and `n` is 1. The same step turns 992 into 960, then 960 into 896, then 896 into 768, then 768 into 512, and finally 512 into 0. Each step removes the lowest 1 bit and increases `n` by one, and after the sixth step `x` is 0. The function returns 6.

<details><summary>Trace of the run</summary>

```text id="lc191-trace" output-of="bits_on_trace.c"
start: x = 1000 = 1111101000, n = 0
x - 1 = 999 = 1111100111, x & (x - 1) = 992 = 1111100000, n = 1
x - 1 = 991 = 1111011111, x & (x - 1) = 960 = 1111000000, n = 2
x - 1 = 959 = 1110111111, x & (x - 1) = 896 = 1110000000, n = 3
x - 1 = 895 = 1101111111, x & (x - 1) = 768 = 1100000000, n = 4
x - 1 = 767 = 1011111111, x & (x - 1) = 512 = 1000000000, n = 5
x - 1 = 511 = 0111111111, x & (x - 1) = 0 = 0000000000, n = 6
x is 0, return 6
```

</details>

### Cost and edge cases {#lc191-cost}

Each turn of the loop removes exactly one 1 bit, so the loop runs as many times as there are 1 bits in `x`, at most 32. The time is $\Theta$ of the number of 1 bits, and the extra space is $O(1)$. A number with a single 1 bit takes one turn, and the number with all 32 bits set takes 32.

Edge cases:

- $x = 0$: the loop does not run and the answer is 0.
- $x = 1$ gives 1, and $x = 255$ gives 8.
- The top bit alone, $2^{31} = 2147483648$, gives 1.
- All bits set, 4294967295, gives 32, and 2863311530, which is 1010 repeated eight times, gives 16.
- Signed input: LeetCode may pass the number as a signed `int`. Convert it to `unsigned` first. A loop that shifts a negative `int` to the right is implementation-defined, and for -8 the loop `while (x != 0) { n += x & 1; x >>= 1; }` never ends with common compilers, because the shift keeps the sign bit.

> [!NOTE] Interview corner
> **What to say aloud.** "Shifting and testing checks all 32 positions. Clearing the lowest set bit with `x &= x - 1` takes one step per set bit. In production code I would call `__builtin_popcount`, which compiles to one instruction on most processors."
>
> **Usual follow-ups.** Whether a number is a power of two: `x != 0 && (x & (x - 1)) == 0`, from the [power-of-two test](/bit-manipulation#power-of-two). The Hamming distance of two numbers, which is the count of `a ^ b`. The parity of the count. A table of 256 counts and four lookups. The next problem in this chapter, the count for every number up to $n$.
>
> **Classic mistakes.** Writing `x & x - 1 == 0`, because `==` binds more tightly than `&`. Forgetting the guard `x != 0` in the power-of-two follow-up. Counting with a signed `int` and `>>` on negative values. Writing `x -= 1` where `x &= x - 1` is meant.

<Quiz id="q3" />

## A table of bits on, 0 to n {#lc338}

Practise it on LeetCode: 338. Counting Bits.

Given $n$, build a table with $n + 1$ entries where entry $i$ is the number of 1 bits of $i$, for $i$ from 0 to $n$.

Our example is $n = 8$. The numbers 0 to 8 in binary are 0, 1, 10, 11, 100, 101, 110, 111, 1000, so the table is 0, 1, 1, 2, 1, 2, 2, 3, 1.

### Brute force {#lc338-brute}

Count the bits of every number from scratch with the 32-position loop of the previous problem. That is 32 steps for each of the $n + 1$ numbers, which is about 3.2 million steps for $n = 100000$. A Kernighan loop per number does fewer steps but still repeats work. The question to ask is whether the answer for $i$ can reuse an answer that is already in the table, so that each entry costs a constant number of steps.

<details><summary>Brute force program</summary>

```c title="bits_table_brute.c"
#include <stdio.h>

/* Same task: count the bits of every number from scratch. */
void bits_table_brute(int n, int ans[])
{
    int i, j, c;
    for (i = 0; i <= n; i++) {
        c = 0;
        for (j = 0; j < 32; j++)
            if (((unsigned)i >> j) & 1)
                c++;
        ans[i] = c;
    }
}

int main(void)
{
    int ans[9], i;
    bits_table_brute(8, ans);
    for (i = 0; i <= 8; i++)
        printf("%d%c", ans[i], i == 8 ? '\n' : ' ');
    return 0;
}
```

```text output-of="bits_table_brute.c"
0 1 1 2 1 2 2 3 1
```

</details>

### The key observation {#lc338-idea}

The number `i >> 1` is `i` without its last bit, so it is smaller than `i` and its entry is already filled when the table is built in increasing order. The bits of `i` are the bits of `i >> 1` plus the last bit, which is `i & 1`. Therefore

$$\text{ans}[i] = \text{ans}[i \gg 1] + (i \mathbin{\&} 1)$$

with `ans[0] = 0` as the starting point. For $i = 6$, which is 110, the number `i >> 1` is 3, which is 11 and has two 1 bits, and the last bit of 6 is 0, so the table entry for 6 is 2. A second form uses the lowest-set-bit step of the previous problem: `ans[i] = ans[i & (i - 1)] + 1`, since erasing the lowest 1 bit leaves a smaller number with one bit fewer.

### The solution in C {#lc338-code}

The function writes `ans[0] = 0` and then fills the positions from 1 to `n` in increasing order. The increasing order is required, because the entry `ans[i >> 1]` that each step reads must already hold its final value. The array passed in must have room for $n + 1$ entries.

```c title="bits_table.c"
#include <stdio.h>

/* ans[i] = number of 1 bits of i, for i = 0..n. ans must hold n + 1 ints. */
void bits_table(int n, int ans[])
{
    int i;
    ans[0] = 0;
    for (i = 1; i <= n; i++)
        ans[i] = ans[i >> 1] + (i & 1);
}

int main(void)
{
    int ans[9], i;
    bits_table(8, ans);
    for (i = 0; i <= 8; i++)
        printf("%d%c", ans[i], i == 8 ? '\n' : ' ');
    return 0;
}
```

```text id="lc338-out" output-of="bits_table.c"
0 1 1 2 1 2 2 3 1
```

<SeeLink src="verify/see/bits_table.c" output="lc338-out" label="Step through this in See" />

### Trace on our example {#lc338-trace}

The trace fills the table from the left. The entry for 0 is 0. For $i = 1$ the shifted number is 0 and the last bit is 1, so the entry is 0 + 1 = 1. For $i = 2$ the shifted number is 1 and the last bit is 0, so the entry is the entry of 1, which is 1. For $i = 3$ the shifted number is again 1 and the last bit is 1, which gives 1 + 1 = 2. The numbers 4 and 5 both shift to 2, whose entry is 1, and they add 0 and 1, so their entries are 1 and 2. The numbers 6 and 7 both shift to 3, whose entry is 2, and they add 0 and 1, which gives 2 and 3. Finally 8 shifts to 4, whose entry is 1, and its last bit is 0, so the entry is 1. The table is 0, 1, 1, 2, 1, 2, 2, 3, 1.

<details><summary>Trace of the run</summary>

```text id="lc338-trace" output-of="bits_table_trace.c"
ans[0] = 0
i = 1: i >> 1 = 0, i & 1 = 1, ans[0] = 0 + 1 = 1
i = 2: i >> 1 = 1, i & 1 = 0, ans[1] = 1 + 0 = 1
i = 3: i >> 1 = 1, i & 1 = 1, ans[1] = 1 + 1 = 2
i = 4: i >> 1 = 2, i & 1 = 0, ans[2] = 1 + 0 = 1
i = 5: i >> 1 = 2, i & 1 = 1, ans[2] = 1 + 1 = 2
i = 6: i >> 1 = 3, i & 1 = 0, ans[3] = 2 + 0 = 2
i = 7: i >> 1 = 3, i & 1 = 1, ans[3] = 2 + 1 = 3
i = 8: i >> 1 = 4, i & 1 = 0, ans[4] = 1 + 0 = 1
```

</details>

### Cost and edge cases {#lc338-cost}

The loop runs $n$ times and each turn does one shift, one AND, one read, one addition and one write, so the time is $\Theta(n)$. The table has $n + 1$ entries, and since it is the output, no other memory is used. Against the brute force that is $n$ turns in place of $32n$ steps.

Edge cases:

- $n = 0$: the table has one entry, 0, and the loop does not run.
- $n = 1$: the table is 0, 1.
- The array must have $n + 1$ slots. Allocating $n$ slots is the usual crash.
- There is no overflow, because every entry is at most 31 for any $n$ below $2^{31}$.

> [!NOTE] Interview corner
> **What to say aloud.** "Counting the bits of each number separately costs about $n \log n$. The numbers $i$ and `i >> 1` differ only in the last bit, so I reuse the table: `ans[i] = ans[i >> 1] + (i & 1)`. That is one pass and $O(n)$."
>
> **Usual follow-ups.** The same table with the recurrence `ans[i & (i - 1)] + 1`. A version that removes the highest power of two instead. The total number of 1 bits from 0 to $n$, which is the sum of the table. The Gray code of `i`, which is `i ^ (i >> 1)`.
>
> **Classic mistakes.** Allocating $n$ entries instead of $n + 1$. Filling the table from the top down, so that `ans[i >> 1]` is still empty. Forgetting `ans[0] = 0`. Calling the from-scratch count inside the loop and still describing the result as $O(n)$.

<Quiz id="q4" />

## Cancelling, erasing and reusing {#bit-tools}

All four problems use the idea that a single operator can act on all bits at once. XOR cancels equal values, which solves the value with no partner in one pass and the absent number when the indices are XORed against the values. The expression `x & (x - 1)` erases the lowest 1 bit, which counts the bits that are on in a time proportional to their number. A shift reuses a smaller answer, which fills a whole table of counts in $n$ steps.

As a last exercise, solve the absent-number problem for the range 1 to $n$ with the same loop, and check it on the list 3, 1, 4 with $n = 4$ by hand. Then write the short version of the table that uses `ans[i & (i - 1)] + 1`, and confirm that it gives the same table for $n = 8$.

<Quiz id="q5" />
