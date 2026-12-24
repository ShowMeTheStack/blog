---
title: "Math and Number Theory 3: Reversing Digits with an Overflow Guard and Fast Power by Squaring"
slug: "math-and-number-theory-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two small number problems that need care: reversing the digits of an int without letting the result overflow, and computing x to the power n with a loop that halves the exponent every round."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 27
teaches: [lc7-reverse-integer, lc50-powx-n]
mentions: [int-ranges-and-overflow-in-c, mulmod-by-doubling, fast-exponentiation, digit-reversal-overflow-guard]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-2]
merged_from: []
---

Two tools from [math and number theory](/math-and-number-theory) carry this chapter. The first is digit peeling: `x % 10` gives the last digit, `x / 10` drops it, and `rev * 10 + d` appends a digit to a number being built. The [section on digits](/math-and-number-theory#digits) showed that the append step can overflow and has to be guarded before it runs. The second is [fast exponentiation](/math-and-number-theory#fast-power), which replaces a long chain of multiplications by a short chain of squarings. The [previous chapter](/math-and-number-theory-problems-2) worked with divisors. Both problems here are about keeping numbers inside their type and about doing less work than a straight loop.

The first problem reverses the digits of an int and answers 0 when the result does not fit. The second computes $x^n$ for a real $x$ and an int $n$ that may be negative and may be as large as two billion in size.

## Reverse the digits of an int {#lc7}

Practise it on LeetCode: 7. Reverse Integer.

You are given an int `x`, positive or negative. Write its decimal digits in the opposite order and keep the sign, so 12345 becomes 54321 and -4120 becomes -214, because the zero at the end of 4120 turns into a leading zero that disappears. If the reversed number does not fit in an int, the answer is 0. The number 1534236469 is a valid int, but its reversal 9646324351 is larger than 2147483647, so the answer for it is 0. The number 1463847412 reverses to 2147483641, which fits by a margin of only six.

### Brute force {#lc7-brute}

The direct approach peels every digit into an array, then rebuilds the reversed number in a wider type and compares it with the int limits at the end. A double holds any 10-digit integer exactly, so the program below uses one. The cost is one pass over at most 10 digits, which is as cheap as it gets. The weakness is the wider type: an interviewer will say that only 32-bit ints are available, and then the check has to happen inside the 32 bits.

<details><summary>Brute force program</summary>

```c title="reverse_digits_brute.c"
#include <stdio.h>
#include <limits.h>

/* Brute force: peel ALL the digits into an array, rebuild
   the number in a double (exact for 10 digits), and only
   then compare with the int limits. Needs a wider type. */
int reverse_digits_brute(int x)
{
    int d[12], n = 0, i;
    double r = 0;
    while (x != 0) {
        d[n] = x % 10;
        n++;
        x = x / 10;
    }
    for (i = 0; i < n; i++)
        r = r * 10 + d[i];
    if (r > INT_MAX || r < INT_MIN)
        return 0;
    return (int)r;
}

int main(void)
{
    int tests[] = {12345, -4120, 1200, 0,
                   1463847412, 1534236469, -2147483647};
    int i;
    for (i = 0; i < 7; i++)
        printf("%d -> %d\n", tests[i], reverse_digits_brute(tests[i]));
    return 0;
}
```

```text output-of="reverse_digits_brute.c"
12345 -> 54321
-4120 -> -214
1200 -> 21
0 -> 0
1463847412 -> 2147483641
1534236469 -> 0
-2147483647 -> 0
```

</details>

### The key observation {#lc7-idea}

Appending a digit computes `rev * 10 + d`, and that product is safe only when `rev` is at most `INT_MAX / 10`, which is 214748364. If `rev` is already larger, the multiplication overflows, and signed overflow in C is undefined behaviour, so testing the result afterwards proves nothing: the compiler may assume the overflow never happened and delete the test. The check therefore goes before the multiplication. For negative numbers the mirror check compares `rev` with `INT_MIN / 10`, which is -214748364.

Only these two comparisons are needed, with no test on the last digit `d`. The final digit peeled is the leading digit of `x`, and an int never has a leading digit above 2, because 2147483647 is the largest. If `rev` equals 214748364 at that last step, then `d` is at most 2 and `rev * 10 + d` is at most 2147483642, which fits. A `rev` equal to the limit is therefore allowed, and the test uses a strict `>`.

<Quiz id="q1" />

### The solution in C {#lc7-code}

The loop runs until `x` becomes 0. Each round peels the last digit `d`, shrinks `x`, runs the guard and then appends `d`. In C99 and later, `%` and `/` round toward zero, so for -4120 the digits come out as 0, -2, -1, -4 with no special code for the sign, and the guard on the low side handles negative results. The function never negates `x`, which matters because the smallest int has no positive counterpart in an int.

```c id="lc7-core"
int reverse_digits(int x)
{
    int rev = 0;
    while (x != 0) {
        int d = x % 10;
        x = x / 10;
        if (rev > INT_MAX / 10 || rev < INT_MIN / 10)
            return 0;
        rev = rev * 10 + d;
    }
    return rev;
}
```

<details><summary>Full program</summary>

```c title="reverse_digits.c"
#include <stdio.h>
#include <limits.h>

/* Reverses the digits of x (the sign stays).
   Returns 0 when the answer does not fit in
   an int. The check comes BEFORE rev * 10,
   so nothing overflows. */
int reverse_digits(int x)
{
    int rev = 0;
    while (x != 0) {
        int d = x % 10;
        x = x / 10;
        if (rev > INT_MAX / 10 || rev < INT_MIN / 10)
            return 0;
        rev = rev * 10 + d;
    }
    return rev;
}

int main(void)
{
    int tests[] = {12345, -4120, 1200, 0,
                   1463847412, 1534236469, -2147483647};
    int i;
    for (i = 0; i < 7; i++)
        printf("%d -> %d\n", tests[i], reverse_digits(tests[i]));
    return 0;
}
```

</details>

```text id="lc7-out" output-of="reverse_digits.c"
12345 -> 54321
-4120 -> -214
1200 -> 21
0 -> 0
1463847412 -> 2147483641
1534236469 -> 0
-2147483647 -> 0
```

<SeeLink src="verify/see/reverse_digits.c" output="lc7-out" label="Step through this in See" />

### Trace on our example {#lc7-trace}

The step-through version in See runs a single call, 1534236469, so its terminal shows one line.

The trace follows three inputs. The first, -4120, shows the sign and the trailing zero. Step 1 peels the digit 0 and `rev` stays 0, which is how the trailing zero vanishes. Steps 2 to 4 peel -2, -1 and -4, and `rev` grows from -2 to -21 to -214 while `x` shrinks to 0.

The second input, 1534236469, peels 9, 6, 4, 6, 3, 2, 4, 3 and 5 without trouble, and `rev` reaches 964632435 after step 9. In step 10 the digit 1 is peeled, and the guard compares 964632435 with 214748364. The value is larger, so appending the 1 would produce 9646324351, which does not fit, and the function returns 0 before the multiplication happens.

The third input, 1463847412, is the closest fit. After step 9, `rev` is exactly 214748364, equal to the limit and not above it. The guard lets step 10 go through, and `rev * 10 + 1` gives 2147483641.

<details><summary>Trace of the run</summary>

```text id="lc7-trace" output-of="reverse_digits_trace.c"
x = -4120, INT_MAX / 10 = 214748364, INT_MIN / 10 = -214748364
step 1: digit 0, x = -412, rev = 0 -> rev = 0
step 2: digit -2, x = -41, rev = 0 -> rev = -2
step 3: digit -1, x = -4, rev = -2 -> rev = -21
step 4: digit -4, x = 0, rev = -21 -> rev = -214
x is 0: answer -214
x = 1534236469, INT_MAX / 10 = 214748364, INT_MIN / 10 = -214748364
step 1: digit 9, x = 153423646, rev = 0 -> rev = 9
step 2: digit 6, x = 15342364, rev = 9 -> rev = 96
step 3: digit 4, x = 1534236, rev = 96 -> rev = 964
step 4: digit 6, x = 153423, rev = 964 -> rev = 9646
step 5: digit 3, x = 15342, rev = 9646 -> rev = 96463
step 6: digit 2, x = 1534, rev = 96463 -> rev = 964632
step 7: digit 4, x = 153, rev = 964632 -> rev = 9646324
step 8: digit 3, x = 15, rev = 9646324 -> rev = 96463243
step 9: digit 5, x = 1, rev = 96463243 -> rev = 964632435
step 10: digit 1, x = 0, rev = 964632435, rev is past the limit: answer 0
x = 1463847412, INT_MAX / 10 = 214748364, INT_MIN / 10 = -214748364
step 1: digit 2, x = 146384741, rev = 0 -> rev = 2
step 2: digit 1, x = 14638474, rev = 2 -> rev = 21
step 3: digit 4, x = 1463847, rev = 21 -> rev = 214
step 4: digit 7, x = 146384, rev = 214 -> rev = 2147
step 5: digit 4, x = 14638, rev = 2147 -> rev = 21474
step 6: digit 8, x = 1463, rev = 21474 -> rev = 214748
step 7: digit 3, x = 146, rev = 214748 -> rev = 2147483
step 8: digit 6, x = 14, rev = 2147483 -> rev = 21474836
step 9: digit 4, x = 1, rev = 21474836 -> rev = 214748364
step 10: digit 1, x = 0, rev = 214748364 -> rev = 2147483641
x is 0: answer 2147483641
```

</details>

### Cost and edge cases {#lc7-cost}

The loop body runs once per digit, and an int has at most 10 digits, so the time is $O(\log_{10} |x|)$, which is at most 10 rounds. The extra space is the two variables `rev` and `d`, so $O(1)$. The brute force has the same time but needs an array and a wider type.

Edge cases worth running by hand are these. The number 0 skips the loop and returns 0. A single digit such as 5 returns itself. Trailing zeros disappear, as in 120 giving 21. A negative number keeps its sign, so -123 gives -321. The largest int, 2147483647, reverses to 7463847412 and returns 0, and so does the smallest int. The number 1000000003 reverses to 3000000001, which is above the limit, so its answer is 0. The guard also has to be tested at the exact limit, which is what 1463847412 does: writing `>=` in place of `>` rejects it wrongly.

> [!NOTE] Interview corner
> **Say aloud:** "I take the last digit with `% 10`, drop it with `/ 10` and append it with `rev * 10 + d`. Before appending I check whether `rev` is already beyond `INT_MAX / 10` or `INT_MIN / 10`, and if so I return 0. The loop runs once per digit, so it takes constant time for a 32-bit int."
>
> **Usual follow-ups:** why not use a bigger type (allowed in real code, but the problem fixes 32 bits and the guard works for any width); reversing in base 2 or base 16 (replace 10 by the base); what happens with the sign (the truncating division keeps it); why the last digit needs no check (the leading digit of an int is at most 2).
>
> **Classic mistakes:** checking after the multiplication, which is undefined behaviour; negating `x` or calling `abs`, which fails for the smallest int; converting to a string; forgetting that 120 reverses to 21; returning -1 instead of 0 on overflow; using `>=` against the limit.

<Quiz id="q2" />

## x to the power n by squaring {#lc50}

Practise it on LeetCode: 50. Pow(x, n).

You are given a real number `x` and an int `n` that may be positive, zero or negative, and as large as two billion in size. Compute $x^n$. For example, $3^{13} = 1594323$, a negative exponent means one divided by the positive power so that $2^{-3} = 0.125$, and $(-2)^3 = -8$. For $x = 0$ with a negative $n$ the result is undefined, and we assume that case does not occur.

### Brute force {#lc50-brute}

Multiply `x` into a running product `|n|` times, and take one over the result when `n` is negative. The cost is `|n|` multiplications. For $n$ near two billion that is billions of steps, several seconds in C for a single call, and far too slow if the function is called many times. The brute force is correct, which makes it the reference to compare against.

<details><summary>Brute force program</summary>

```c title="power_brute.c"
#include <stdio.h>

/* Brute force: multiply by x, |n| times. */
double power_brute(double x, int n)
{
    unsigned int e = n < 0 ? 0u - (unsigned int)n
                           : (unsigned int)n;
    unsigned int k;
    double r = 1.0;
    for (k = 0; k < e; k++)
        r = r * x;
    if (n < 0)
        return 1.0 / r;
    return r;
}

int main(void)
{
    printf("3^13 = %.0f\n", power_brute(3.0, 13));
    printf("2^10 = %.0f\n", power_brute(2.0, 10));
    printf("2^-3 = %.3f\n", power_brute(2.0, -3));
    printf("-2^3 = %.0f\n", power_brute(-2.0, 3));
    printf("5^0 = %.0f\n", power_brute(5.0, 0));
    printf("1.5^4 = %.4f\n", power_brute(1.5, 4));
    return 0;
}
```

```text output-of="power_brute.c"
3^13 = 1594323
2^10 = 1024
2^-3 = 0.125
-2^3 = -8
5^0 = 1
1.5^4 = 5.0625
```

</details>

### The key observation {#lc50-idea}

Squaring the base and halving the exponent gives the same value in far fewer steps. When $n$ is even, $x^n = (x^2)^{n/2}$. When $n$ is odd, $x^n = x \cdot (x^2)^{(n-1)/2}$, and the integer division `n / 2` drops the 1, so one extra factor `x` goes into the result. Written in binary, 13 is 1101, so $x^{13} = x^1 \cdot x^4 \cdot x^8$: the base is squared to get $x, x^2, x^4, x^8$, and the result collects the powers that match a 1 bit of the exponent. Each round does one squaring and at most one multiplication into the result, and the exponent halves every round.

Two pitfalls decide whether the code is correct for all ints. The first is the exponent `INT_MIN`: its negation does not fit in an int, so writing `n = -n` is undefined. The fix is to keep the absolute value in an unsigned int, with `0u - (unsigned int)n`, which is exactly 2147483648 for the smallest int and needs no signed overflow. The second is a negative exponent: replace `x` by `1 / x` once at the start, and then the same loop works.

<Quiz id="q3" />

### The solution in C {#lc50-code}

The loop keeps three values: `r`, the product collected so far, `x`, the current power of the base, and `e`, the remaining exponent. Each round asks whether the lowest bit of `e` is set with `e % 2 == 1`, multiplies `r` by `x` if so, squares `x` and halves `e`. The result `r` starts at 1.0, so an exponent of 0 returns 1 without entering the loop.

```c id="lc50-core"
double power(double x, int n)
{
    unsigned int e = n < 0 ? 0u - (unsigned int)n
                           : (unsigned int)n;
    double r = 1.0;
    if (n < 0)
        x = 1.0 / x;
    while (e > 0) {
        if (e % 2 == 1)
            r = r * x;
        x = x * x;
        e = e / 2;
    }
    return r;
}
```

<details><summary>Full program</summary>

```c title="power.c"
#include <stdio.h>

/* x to the power n by squaring: at most 32
   rounds for any n. e holds |n| as an unsigned
   number, so n = INT_MIN works too. */
double power(double x, int n)
{
    unsigned int e = n < 0 ? 0u - (unsigned int)n
                           : (unsigned int)n;
    double r = 1.0;
    if (n < 0)
        x = 1.0 / x;
    while (e > 0) {
        if (e % 2 == 1)
            r = r * x;
        x = x * x;
        e = e / 2;
    }
    return r;
}

int main(void)
{
    printf("3^13 = %.0f\n", power(3.0, 13));
    printf("2^10 = %.0f\n", power(2.0, 10));
    printf("2^-3 = %.3f\n", power(2.0, -3));
    printf("-2^3 = %.0f\n", power(-2.0, 3));
    printf("5^0 = %.0f\n", power(5.0, 0));
    printf("1.5^4 = %.4f\n", power(1.5, 4));
    return 0;
}
```

</details>

```text id="lc50-out" output-of="power.c"
3^13 = 1594323
2^10 = 1024
2^-3 = 0.125
-2^3 = -8
5^0 = 1
1.5^4 = 5.0625
```

<SeeLink src="verify/see/power.c" output="lc50-out" label="Step through this in See" />

### Trace on our example {#lc50-trace}

The first trace is $3^{13}$ with `e` starting at 13. In step 1, `e` is odd, so `r` becomes 3, then `x` becomes 9 and `e` becomes 6. In step 2, `e` is even, so `r` stays 3 while `x` becomes 81 and `e` becomes 3. In step 3, `e` is odd, so `r` becomes 3 times 81, which is 243, while `x` becomes 6561 and `e` becomes 1. In step 4, `e` is odd again, `r` becomes 243 times 6561, which is 1594323, and `e` drops to 0. The base was squared once more, to 43046721, and that value is never used. The four rounds match the four binary digits of 13.

The second trace is $2^{-3}$. Since `n` is negative, `x` becomes 0.5 first, and `e` is 3. Step 1 multiplies `r` by 0.5, squares `x` to 0.25 and halves `e` to 1. Step 2 multiplies `r` by 0.25, giving 0.125, and `e` reaches 0.

<details><summary>Trace of the run</summary>

```text id="lc50-trace" output-of="power_trace.c"
x = 3, n = 13, e = 13
start: r = 1, x = 3, e = 13
step 1: e = 13, e % 2 = 1, r = r * x = 3, x squared = 9, e halved = 6
step 2: e = 6, e % 2 = 0, x squared = 81, e halved = 3
step 3: e = 3, e % 2 = 1, r = r * x = 243, x squared = 6561, e halved = 1
step 4: e = 1, e % 2 = 1, r = r * x = 1594323, x squared = 43046721, e halved = 0
e is 0: answer 1594323
x = 2, n = -3, e = 3
n < 0: x becomes 1 / x = 0.5
start: r = 1, x = 0.5, e = 3
step 1: e = 3, e % 2 = 1, r = r * x = 0.5, x squared = 0.25, e halved = 1
step 2: e = 1, e % 2 = 1, r = r * x = 0.125, x squared = 0.0625, e halved = 0
e is 0: answer 0.125
```

</details>

### Cost and edge cases {#lc50-cost}

The value `e` becomes `e / 2` in every round, so the loop runs as long as it takes to halve `e` down to 0. That is $\lfloor \log_2 e \rfloor + 1$ rounds, which is 4 for 13 and 32 for 2147483648. Each round costs one or two multiplications, so the time is $O(\log n)$ and the space is $O(1)$, against $O(n)$ for the brute force. For an exponent of two billion the difference is two billion multiplications against at most 32 rounds.

Edge cases. An exponent of 0 returns 1 for any `x`. A negative base works unchanged, since the sign comes out of the multiplications, as in $(-2)^3 = -8$. The bases 1 and -1 give 1 or -1 whatever the exponent. The smallest int as exponent is handled by the unsigned copy. The answer can leave the range of a double: $2^{1024}$ becomes infinity and $2^{-2147483648}$ becomes 0, both quietly and without a crash. Squaring and repeated multiplication round differently, so for non-integer bases the last digits of the two methods may differ, while exact cases such as $3^{13}$ agree exactly.

> [!NOTE] Interview corner
> **Say aloud:** "Multiplying `n` times is $O(n)$. Squaring the base and halving the exponent gives $O(\log n)$. I take the absolute value of `n` in an unsigned int, because negating the smallest int overflows, and for a negative exponent I invert the base once at the start."
>
> **Usual follow-ups:** a recursive version (compute `power(x, n / 2)` once, square it, multiply by `x` if `n` is odd; the depth is $\log n$ and it uses stack space); modular power (the same loop with a remainder after each multiplication); what to do for $x = 0$ with a negative exponent (ask the interviewer, since it divides by zero); precision (different orders of multiplication can differ in the last digits).
>
> **Classic mistakes:** `n = -n` for the smallest int; recursing on `n - 1`, which gives depth $O(n)$; calling `power(x, n / 2)` twice in the recursive version, which brings back $O(n)$ work; forgetting negative exponents; calling the library `pow` when the task is to write it; keeping `r` in an int.

<Quiz id="q4" />

## What to carry away {#summary}

Both problems are solved by a short loop with one idea behind it. Reversing digits peels with `% 10` and `/ 10`, appends with `rev * 10 + d`, and tests `rev` against `INT_MAX / 10` or `INT_MIN / 10` before the multiplication, because afterwards it is too late. Fast power squares the base, halves the exponent and multiplies the base into the result whenever the exponent is odd, so $n$ costs about $\log_2 n$ rounds instead of $n$. The edge cases come from the limits of the types: the smallest int has no negation, a reversed number can leave the int range, and a double power can leave the double range.
