---
title: "Math and Number Theory 1: Palindrome Check Without Strings, Digital Root and More"
slug: "math-and-number-theory-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three number problems solved with digit tricks and remainders: a palindrome test without strings, the digital root by a formula, and adding two integers while detecting overflow."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 25
teaches: [lc9-palindrome-number, lc258-add-digits, lc2235-add-two-integers]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory]
merged_from: []
---

Some problems hand you a single integer and ask for something about it: its digits, its divisors, a power, a sum that might not fit. The chapter on [math and number theory](/math-and-number-theory) collected the tools for these: `n % 10` reads the last digit and `n / 10` drops it, [digit extraction and the overflow guard](/math-and-number-theory#digits) build a reversed number safely, [casting out nines](/math-and-number-theory#nines) links a number to its digit sum, and the section on [integer ranges](/math-and-number-theory#overflow) explains what happens when a result leaves the range of an `int`. This chapter applies those tools to three short problems that interviewers like: deciding whether a number is a palindrome without turning it into text, adding the digits of a number until one digit remains, and adding two integers while detecting that the sum does not fit.

## How to recognise this pattern {#recognise}

A number-theory problem usually shows some of these signs.

- The input is one integer or two, and there is no array. The statement talks about the digits of the number, its sum of digits, its divisors, a power or a reverse.
- The statement forbids converting the number to a string, or the answer looks like a formula that appears when you try small cases by hand.
- The statement mentions the limits of a 32-bit integer. Then overflow is part of the problem, and the first question to ask is whether any intermediate value can leave the range of an `int`.

When the numbers sit in an array and the task is about pairs or ranges, the problem belongs to another pattern such as two pointers or prefix sums. For a number problem a good first step is to work a few small inputs by hand, and then either peel the digits one at a time or look for a remainder argument such as the one modulo 9.

## Is the number a palindrome? {#lc9}

Practise it on LeetCode: 9. Palindrome Number.

You are given an `int` named `x`. Answer yes when its decimal digits read the same from left to right and from right to left, and no otherwise. A negative number is always a no, because the minus sign appears on one side only. The number must not be converted to text.

Our example is $x = 12321$, which is a yes. The program also tries 1221 (yes), 1231 (no), 120 (no) and $-121$ (no).

### Brute force {#lc9-brute}

The direct method writes every digit into an array: take `x % 10`, store it, replace `x` by `x / 10`, and repeat until `x` is 0. For 12321 the array holds 1, 2, 3, 2, 1. Then compare the first digit with the last, the second with the second to last, and so on for the first half of the positions. An `int` has at most 10 digits, so the work is at most 10 steps and the array holds at most 10 numbers. This is $O(\log x)$ time with $O(\log x)$ extra memory. It is fast enough, and the usual interview follow-up asks whether the extra array can be avoided.

<details><summary>Brute force program</summary>

```c title="palindrome_brute.c"
#include <stdio.h>

/* Brute force: write all the digits into an array,
   then compare the ends moving inwards. */
int is_palindrome_brute(int x)
{
    int d[12], n = 0, i;
    if (x < 0)
        return 0;
    if (x == 0)
        return 1;
    while (x > 0) {
        d[n] = x % 10;
        n++;
        x = x / 10;
    }
    for (i = 0; i < n / 2; i++)
        if (d[i] != d[n - 1 - i])
            return 0;
    return 1;
}

int main(void)
{
    int tests[] = {12321, 1221, 1231, 120, -121, 7, 0};
    int i;
    for (i = 0; i < 7; i++)
        printf("%d: %s\n", tests[i],
               is_palindrome_brute(tests[i]) ? "yes" : "no");
    return 0;
}
```

```text output-of="palindrome_brute.c"
12321: yes
1221: yes
1231: no
120: no
-121: no
7: yes
0: yes
```

</details>

### The key observation {#lc9-idea}

Reversing the whole number looks tempting, but the reverse of a valid `int` need not be a valid `int`. The number 2147483647 reverses to 7463847412, which is larger than the largest `int`, and signed overflow in C is undefined behaviour.

Half of the digits can never cause that problem. Peel digits off the end of `x` and push them onto a number `rev` one at a time. After each step `x` has lost a digit and `rev` has gained one. As soon as `rev` is at least as large as `x`, the two numbers have met in the middle. For an even number of digits the left half of the number is now `x` and the reversed right half is `rev`, so the number is a palindrome exactly when they are equal. For an odd number of digits `rev` holds one extra digit, the middle one, and `rev / 10` drops it. This gives the test `x == rev || x == rev / 10`.

Two cases are decided before the loop. A negative number is a no. A positive number that ends in 0 is a no, because its reverse would have to start with 0, which no positive number does. The number 0 itself is a yes.

### The solution in C {#lc9-code}

The guard on the first line returns 0 for the two early cases: negative `x`, or `x` ending in 0 with `x` not equal to 0. In the loop, `rev * 10 + x % 10` appends the last digit of `x` to `rev`, and `x / 10` removes that digit from `x`. The condition `x > rev` keeps the loop going while `x` still has more digits, or the same number of digits and a larger value. The last line compares the two halves. The reverse never gets longer than about half of the digits, so `rev * 10` cannot overflow.

In See, a 32-bit machine, the version of this program with a shorter `main` calls the function on 12321 only and prints `12321 is a palindrome`.

```c title="palindrome.c"
#include <stdio.h>

/* 1 if x reads the same forwards and backwards.
   Builds the reverse of the LAST half only. */
int is_palindrome(int x)
{
    int rev = 0;
    if (x < 0 || (x % 10 == 0 && x != 0))
        return 0;
    while (x > rev) {
        rev = rev * 10 + x % 10;
        x = x / 10;
    }
    return x == rev || x == rev / 10;
}

int main(void)
{
    int tests[] = {12321, 1221, 1231, 120, -121, 7, 0};
    int i;
    for (i = 0; i < 7; i++)
        printf("%d: %s\n", tests[i],
               is_palindrome(tests[i]) ? "yes" : "no");
    return 0;
}
```

```text id="lc9-out" output-of="palindrome.c"
12321: yes
1221: yes
1231: no
120: no
-121: no
7: yes
0: yes
```

<SeeLink src="verify/see/palindrome.c" output="lc9-out" label="Step through this in See" />

### Trace on our example {#lc9-trace}

The trace shows each turn of the loop for 12321, 1221, 1231 and 120. For 12321 the start is $x = 12321$ and $rev = 0$. Turn 1 moves the digit 1, so $rev = 1$ and $x = 1232$. Turn 2 moves the digit 2, so $rev = 12$ and $x = 123$. Turn 3 moves the digit 3, so $rev = 123$ and $x = 12$. Now $x > rev$ is false and the loop stops. The test $x == rev$ compares 12 with 123 and fails, and $x == rev / 10$ compares 12 with 12 and succeeds. The middle digit 3 was thrown away by the division, so the answer is yes.

For 1221 there are two turns. Turn 1 gives $rev = 1$ and $x = 122$, and turn 2 gives $rev = 12$ and $x = 12$. Here $x == rev$ is true directly, because the number has an even number of digits. For 1231 the two turns give $rev = 13$ and $x = 12$. Neither $12 == 13$ nor $12 == 1$ holds, so the answer is no. The number 120 ends in 0 and is rejected before the loop.

<details><summary>Trace of the run</summary>

```text id="lc9-trace" output-of="palindrome_trace.c"
x = 12321
start: x = 12321, rev = 0
step 1: last digit 1, rev = 1, x = 1232
step 2: last digit 2, rev = 12, x = 123
step 3: last digit 3, rev = 123, x = 12
loop ends: x = 12, rev = 123, rev / 10 = 12
x == rev: 0, x == rev / 10: 1, answer 1
x = 1221
start: x = 1221, rev = 0
step 1: last digit 1, rev = 1, x = 122
step 2: last digit 2, rev = 12, x = 12
loop ends: x = 12, rev = 12, rev / 10 = 1
x == rev: 1, x == rev / 10: 0, answer 1
x = 1231
start: x = 1231, rev = 0
step 1: last digit 1, rev = 1, x = 123
step 2: last digit 3, rev = 13, x = 12
loop ends: x = 12, rev = 13, rev / 10 = 1
x == rev: 0, x == rev / 10: 0, answer 0
x = 120
start: x = 120, rev = 0
rejected before the loop
```

</details>

### Cost and edge cases {#lc9-cost}

Each turn removes one digit from `x`, and the loop stops when `rev` has caught up, which happens after at most half of the digits plus one turn. An `int` has at most 10 digits, so $d \le 10$ and the loop runs at most $d / 2 + 1$ turns, which is $O(\log x)$ time. Only `x` and `rev` are stored, so the space is $O(1)$. The brute force has the same running time but needs the array.

Edge cases:

- The number 0 is a palindrome, and every one-digit number is one, because the half-reversal loop ends with `x` equal to `rev / 10`.
- Negative numbers are rejected by the first guard, for example $-121$.
- A number ending in 0 is rejected. Without that guard the number 10 would run as follows: `rev` becomes 0 and `x` becomes 1, then `rev` becomes 1 and `x` becomes 0, and `x == rev / 10` is true because both are 0. The function would answer yes for 10, which is wrong.
- Large palindromes such as 2147447412 work, because the biggest `rev` is a number with 5 or 6 digits.

> [!NOTE] Interview corner
> **What to say aloud.** "Negative numbers and positive numbers ending in 0 are not palindromes, so I return no for them first. For the rest I reverse only the second half of the digits, because reversing all of them can overflow. When `rev` is no smaller than `x` I stop. An even length gives `x == rev`, an odd length gives `x == rev / 10`. The time is $O(\log n)$ and the space is $O(1)$."
>
> **Usual follow-ups.** Solve it without converting to a string (this is that solution). Explain why the whole number is not reversed (the overflow example 2147483647). Test for a palindrome in base 2, where the same code works with 2 in place of 10. Check a string or a linked list for a palindrome, where two pointers from both ends do the work.
>
> **Classic mistakes.** Forgetting the trailing zero case, so that 10 gives yes. Forgetting negative numbers. Testing only `rev == x`, which fails for odd lengths such as 12321. Reversing the whole number and overflowing. Looping with `while (x != 0)` and then comparing, which turns the half-reversal into the full one.

<Quiz id="q1" />

<Quiz id="q2" />

## Add the digits down to one digit {#lc258}

Practise it on LeetCode: 258. Add Digits.

You are given an `int` $n \ge 0$. Replace $n$ by the sum of its digits, and repeat as long as the result has two or more digits. Report the single digit you end with.

Our example is $n = 38$. The digits add up to $3 + 8 = 11$, which has two digits, so we add again, $1 + 1 = 2$, and the answer is 2. A second example is 99, which goes to 18 and then to 9.

### Brute force {#lc258-brute}

Do what the statement says. While `n` is at least 10, compute the digit sum of `n` with the loop of `n % 10` and `n / 10`, and let that sum be the new `n`. A number below 10 is the answer. One round shrinks the number a lot: a number with $d$ digits has a digit sum of at most $9d$. An `int` has at most 10 digits, so one round gives at most 90 and the whole process needs at most 3 rounds. For 2147483647 the numbers are 46, then 10, then 1. The cost is therefore small, $O(\log n)$, and the follow-up asks for an answer with no loop at all.

<details><summary>Brute force program</summary>

```c title="digital_root_brute.c"
#include <stdio.h>

/* Brute force: add the digits, and repeat
   until the number has a single digit. */
int digital_root_brute(int n)
{
    while (n >= 10) {
        int s = 0;
        while (n > 0) {
            s = s + n % 10;
            n = n / 10;
        }
        n = s;
    }
    return n;
}

int main(void)
{
    int tests[] = {38, 0, 9, 10, 999999999, 2147483647};
    int i;
    for (i = 0; i < 6; i++)
        printf("digital_root(%d) = %d\n", tests[i],
               digital_root_brute(tests[i]));
    return 0;
}
```

```text output-of="digital_root_brute.c"
digital_root(38) = 2
digital_root(0) = 0
digital_root(9) = 9
digital_root(10) = 1
digital_root(999999999) = 9
digital_root(2147483647) = 1
```

</details>

### The key observation {#lc258-idea}

The key fact is that 10 leaves remainder 1 when divided by 9, and so do 100, 1000 and every other power of 10. Write 38 as $3 \cdot 10 + 8 = 3 \cdot (9 + 1) + 8 = 3 \cdot 9 + (3 + 8)$. The part $3 \cdot 9$ is a multiple of 9, and what remains is the digit sum 11. The same argument works for every digit of every number, so a number and its digit sum leave the same remainder when divided by 9. Adding the digits again and again therefore never changes the remainder. The sequence for 38 shows it: $38 \bmod 9 = 2$, $11 \bmod 9 = 2$ and $2 \bmod 9 = 2$.

The final answer is a single digit with that remainder. For $n > 0$ the answer lies between 1 and 9, because the digit sum of a positive number is positive. The remainder $n \bmod 9$ lies between 0 and 8, and it is 0 for numbers such as 9, 18 and 99, whose answer is 9. Shifting by one fixes this: compute $(n - 1) \bmod 9$, which lies between 0 and 8, and add 1. The case $n = 0$ is handled on its own, with the answer 0.

### The solution in C {#lc258-code}

The function handles 0 first and then returns `1 + (n - 1) % 9`. It has no loop and no recursion. Since $n \ge 1$ at that point, `n - 1` cannot overflow. The comment above the function states the reason: modulo 9 a number and its digit sum agree.

```c title="digital_root.c"
#include <stdio.h>

/* n >= 0. Adds the digits again and again until
   one digit is left, without any loop: 10 leaves
   remainder 1 mod 9, so n and its digit sum leave
   the same remainder mod 9. */
int digital_root(int n)
{
    if (n == 0)
        return 0;
    return 1 + (n - 1) % 9;
}

int main(void)
{
    int tests[] = {38, 0, 9, 10, 999999999, 2147483647};
    int i;
    for (i = 0; i < 6; i++)
        printf("digital_root(%d) = %d\n", tests[i],
               digital_root(tests[i]));
    return 0;
}
```

```text id="lc258-out" output-of="digital_root.c"
digital_root(38) = 2
digital_root(0) = 0
digital_root(9) = 9
digital_root(10) = 1
digital_root(999999999) = 9
digital_root(2147483647) = 1
```

### Trace on our example {#lc258-trace}

The trace shows the brute force and the formula side by side. For $n = 38$ round 1 gives $8 + 3 = 11$ and round 2 gives $1 + 1 = 2$, so the brute force answer is 2. The formula computes $n - 1 = 37$, then $37 \bmod 9 = 1$, then $1 + 1 = 2$. Both agree, and the check line confirms that $38 \bmod 9 = 2$ equals the remainder of the digit sum.

For $n = 99$ the brute force goes $9 + 9 = 18$ and then $8 + 1 = 9$. The formula gives $n - 1 = 98$, $98 \bmod 9 = 8$ and $1 + 8 = 9$. This is the case where the plain remainder fails: $99 \bmod 9 = 0$, while the answer is 9.

<details><summary>Trace of the run</summary>

```text id="lc258-trace" output-of="digital_root_trace.c"
n = 38
round 1: 8 + 3 = 11
round 2: 1 + 1 = 2
brute force answer 2
formula: n - 1 = 37, (n - 1) % 9 = 1, 1 + that = 2
check: n % 9 = 2, digit sum % 9 as well
n = 99
round 1: 9 + 9 = 18
round 2: 8 + 1 = 9
brute force answer 9
formula: n - 1 = 98, (n - 1) % 9 = 8, 1 + that = 9
check: n % 9 = 0, digit sum % 9 as well
```

</details>

### Cost and edge cases {#lc258-cost}

The formula uses one subtraction, one remainder and one addition, so the time is $O(1)$ and the space is $O(1)$. The loop version is $O(\log n)$ time as computed above.

Edge cases:

- $n = 0$ returns 0 through the explicit case.
- Single digits return themselves, for example 9, and numbers such as 10 and 100 return 1.
- Multiples of 9 such as 18, 99 and 999999999 return 9, never 0, which is the reason for the shift by one.
- The largest `int`, 2147483647, returns 1, matching the chain 46, 10, 1 of the brute force.
- A negative `n` is outside the problem. In an interview, ask about it instead of guessing.

> [!NOTE] Interview corner
> **What to say aloud.** "I would first write the loop that adds digits until one is left. Then I notice that 10 is 1 modulo 9, so a number and its digit sum have the same remainder modulo 9. The answer is a digit from 1 to 9 for a positive number, so it is `1 + (n - 1) % 9`, and 0 for $n = 0$. That is $O(1)$ time and space."
>
> **Usual follow-ups.** Solve it without a loop or recursion (the formula). Handle a number given as a string of 1000 digits: add its digits once, or keep the remainder modulo 9 while reading, and then use the formula. Explain why the answer for 18 is 9 and not 0. Ask what the function should do for a negative input.
>
> **Classic mistakes.** Returning `n % 9`, which gives 0 for 9 and 18. Forgetting $n = 0$. Writing a recursion on the digit sum without the base case `n < 10`.

<Quiz id="q3" />

<Quiz id="q4" />

## Add two ints, or report overflow {#lc2235}

Practise it on LeetCode: 2235. Add Two Integers.

You are given two `int` values `a` and `b`, which may be any values an `int` can hold. If $a + b$ fits in an `int`, report the sum. If it does not fit, report overflow, and in C do not even compute the sum, because signed overflow is undefined behaviour.

Our example is $a = 2000000000$ and $b = 200000000$. The true sum is 2200000000, which is larger than the largest `int`, 2147483647, so the answer is overflow. Two other examples are $1500000000 + 600000000 = 2100000000$, which fits, and $-5 + 8 = 3$.

### Brute force {#lc2235-brute}

The method a child would use is counting: start at `a` and take $|b|$ steps of $+1$ when $b$ is positive, or of $-1$ when $b$ is negative. Before each step, check that the step does not leave the range of an `int`; if it does, report overflow. This is correct and easy to believe, which makes it a good reference. It makes $|b|$ steps, so for $b$ near 2 billion a single addition takes billions of steps.

<details><summary>Brute force program</summary>

```c title="safe_add_brute.c"
#include <stdio.h>
#include <limits.h>

/* Brute force: start at a and take |b| steps of +1
   or -1, stopping if a step would leave the int range. */
int safe_add_brute(int a, int b, int *sum)
{
    int k;
    if (b > 0) {
        for (k = 0; k < b; k++) {
            if (a == INT_MAX)
                return 0;
            a++;
        }
    } else {
        for (k = 0; k > b; k--) {
            if (a == INT_MIN)
                return 0;
            a--;
        }
    }
    *sum = a;
    return 1;
}

int main(void)
{
    int s;
    if (safe_add_brute(2000000000, 200000000, &s))
        printf("sum %d\n", s);
    else
        printf("overflow\n");
    if (safe_add_brute(1500000000, 600000000, &s))
        printf("sum %d\n", s);
    else
        printf("overflow\n");
    if (safe_add_brute(-5, 8, &s))
        printf("sum %d\n", s);
    else
        printf("overflow\n");
    return 0;
}
```

```text output-of="safe_add_brute.c"
overflow
sum 2100000000
sum 3
```

</details>

### The key observation {#lc2235-idea}

Think of the number line from the smallest `int` to the largest. The value `a` is a dot, and `b` is a jump. When $b > 0$, the room to the right of `a` is `INT_MAX - a`, and the jump must be no longer than that room. The condition $a + b > \text{INT\_MAX}$ is the same as $a > \text{INT\_MAX} - b$, and `INT_MAX - b` is a safe expression when $b > 0$, because it is a number between 0 and `INT_MAX`. So the test is done first, on a value that cannot overflow, and the addition happens afterwards.

When $b < 0$ the picture is mirrored: the sum is too small exactly when $a < \text{INT\_MIN} - b$. Here `INT_MIN - b` equals `INT_MIN` plus $|b|$, which is also safe. When $b = 0$ nothing can overflow. Writing `a + b > INT_MAX` in the code does not work, because the sum has already overflowed by the time the comparison runs, and the compiler is allowed to assume that this never happens.

### The solution in C {#lc2235-code}

The function `safe_add` stores the sum through the pointer `sum` and returns 1 when the sum fits. It returns 0 and writes nothing when the sum would overflow. The first `if` covers positive `b`, the second covers negative `b`, and the final two lines are reached only when the sum is safe. The listing below shows the function, and the full program with its `main` is in the box under it.

In See, a 32-bit machine, the version of the program with a shorter `main` calls the function once with 2000000000 and 200000000 and prints `overflow`.

```c id="lc2235-core"
int safe_add(int a, int b, int *sum)
{
    if (b > 0 && a > INT_MAX - b)
        return 0;
    if (b < 0 && a < INT_MIN - b)
        return 0;
    *sum = a + b;
    return 1;
}
```

<details><summary>Full program</summary>

```c title="safe_add.c"
#include <stdio.h>
#include <limits.h>

/* Stores a + b in *sum and returns 1 when it
   fits in an int. Returns 0 (and writes nothing)
   when it would overflow. The check itself
   never overflows. */
int safe_add(int a, int b, int *sum)
{
    if (b > 0 && a > INT_MAX - b)
        return 0;
    if (b < 0 && a < INT_MIN - b)
        return 0;
    *sum = a + b;
    return 1;
}

int main(void)
{
    int s;
    if (safe_add(2000000000, 200000000, &s))
        printf("sum %d\n", s);
    else
        printf("overflow\n");
    if (safe_add(1500000000, 600000000, &s))
        printf("sum %d\n", s);
    else
        printf("overflow\n");
    if (safe_add(-5, 8, &s))
        printf("sum %d\n", s);
    else
        printf("overflow\n");
    return 0;
}
```

</details>

```text id="lc2235-out" output-of="safe_add.c"
overflow
sum 2100000000
sum 3
```

<SeeLink src="verify/see/safe_add.c" output="lc2235-out" label="Step through this in See" />

### Trace on our example {#lc2235-trace}

The trace prints the bound that each test compares against. For $a = 2000000000$ and $b = 200000000$ the bound `INT_MAX - b` is 1947483647, and `a` is larger, so the answer is overflow. For $a = 1500000000$ and $b = 600000000$ the bound is 1547483647 and `a` is not larger, so the sum 2100000000 is stored. For $a = -5$ and $b = 8$ the bound is 2147483639, the test fails, and the sum is 3.

The last case is the mirror image. For $a = -2000000000$ and $b = -200000000$ the bound `INT_MIN - b` is $-1947483648$, and `a` is smaller than it, so the answer is overflow again.

<details><summary>Trace of the run</summary>

```text id="lc2235-trace" output-of="safe_add_trace.c"
a = 2000000000, b = 200000000
b > 0: INT_MAX - b = 1947483647, a > that: 1
overflow
a = 1500000000, b = 600000000
b > 0: INT_MAX - b = 1547483647, a > that: 0
fits, a + b = 2100000000
a = -5, b = 8
b > 0: INT_MAX - b = 2147483639, a > that: 0
fits, a + b = 3
a = -2000000000, b = -200000000
b < 0: INT_MIN - b = -1947483648, a < that: 1
overflow
```

</details>

### Cost and edge cases {#lc2235-cost}

The function does two comparisons and one addition, so the time is $O(1)$ and the space is $O(1)$. The counting method needs up to $|b|$ steps, which can be about 2 billion.

Edge cases:

- $0 + 0$ and $a + 0$ never overflow, because neither test applies when $b = 0$.
- $2147483647 + 1$ overflows, while $2147483647 + (-1) = 2147483646$ fits.
- $-2147483648 + (-1)$ overflows, while $-2147483648 + 2147483647 = -1$ fits.
- Both arguments at the maximum, $2147483647 + 2147483647$, overflow.
- Negating `INT_MIN` overflows too, so the check never negates `b`.

> [!NOTE] Interview corner
> **What to say aloud.** "The answer is `a + b`, but first I ask what range the inputs have. If they can be any `int`, I check before adding: for positive `b` I test `a > INT_MAX - b`, and for negative `b` I test `a < INT_MIN - b`. Both right-hand sides are safe, and only then do I add."
>
> **Usual follow-ups.** Use a wider type, for example a 64-bit integer, to add and then compare with the limits. Explain unsigned overflow, which wraps around by definition. Explain why checking after the addition is wrong: signed overflow is undefined, so the compiler may remove the check. Adding without the `+` operator is a question about bit operations.
>
> **Classic mistakes.** Checking after the addition. Writing `INT_MAX + b`, which overflows for positive `b`, in place of `INT_MAX - b`. Forgetting the case of negative `b`. Negating `INT_MIN`.

<Quiz id="q5" />

<Quiz id="q6" />

## Three habits for number problems {#habits}

The three problems share a short routine. Look at the small cases by hand first. Then decide whether the digits should be peeled one at a time with `% 10` and `/ 10`, as in the palindrome, or whether a remainder argument gives a formula, as with the digital root. In both cases ask before writing a line whether an intermediate value can leave the range of an `int`; the half-reversal and the check before the addition are the two ways this chapter keeps every value inside it.

As a last exercise, count how many numbers from 1 to 1000 have the digital root 7, using the formula and then using the brute force, and check that the two counts agree.
