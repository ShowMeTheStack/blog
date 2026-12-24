---
title: "Math and Number Theory 2: Perfect Number by Divisor Pairs and Ugly Number by Repeated Division"
slug: "math-and-number-theory-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems about the divisors and prime factors of an int. The first decides whether a number equals the sum of its smaller divisors, and the second decides whether 2, 3 and 5 are the only primes that divide a number."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 26
teaches: [lc507-perfect-number, lc263-ugly-number]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-1]
merged_from: []
---

The [math and number theory chapter](/math-and-number-theory) showed that divisors come in pairs. If $d$ divides $n$, then $n / d$ divides $n$ as well, and one of the two is at most the square root of $n$, so a [trial-division loop](/math-and-number-theory#trial-division) only has to run up to the square root. The same chapter described the [limits of an int](/math-and-number-theory#overflow), and the [previous practice chapter](/math-and-number-theory-problems-1#lc2235) used them to guard an addition. Both ideas return here. The first problem adds up divisors in pairs, with guards that keep the sum inside the int range. The second divides a number by 2, 3 and 5 again and again and looks at what is left.

## Does n equal its divisor sum? {#lc507}

Practise it on LeetCode: 507. Perfect Number.

A positive whole number $n$ is called perfect when the divisors of $n$ that are smaller than $n$ add up to $n$. The number 28 has the smaller divisors 1, 2, 4, 7 and 14, and $1 + 2 + 4 + 7 + 14 = 28$, so 28 is perfect. The number 12 has the smaller divisors 1, 2, 3, 4 and 6, which add up to 16, too much. The number 8 has 1, 2 and 4, which add up to 7, too little. The number 6 is perfect, and 1 is not, because it has no smaller divisor and the sum is 0. Given an int `n`, return 1 if it is perfect and 0 otherwise. The function must also be safe for the largest ints, up to 2147483647.

### Brute force {#lc507-brute}

The direct method tries every candidate $d$ from 1 to $n - 1$, tests `n % d == 0` and adds the divisors. It makes $n - 1$ divisions. For $n = 33550336$ that is about 33 million steps, and for an $n$ near 2 billion it is about 2 billion steps. A single call is still possible in C, but a program that answers many queries, or an interview with $n$ up to $10^8$, needs something much faster.

<details><summary>Brute force program</summary>

```c title="perfect_brute.c"
#include <stdio.h>

/* Brute force: try every d from 1 to n - 1
   and add the ones that divide n. */
int is_perfect_brute(int n)
{
    int sum = 0, d;
    for (d = 1; d < n; d++)
        if (n % d == 0)
            sum = sum + d;
    return n > 1 && sum == n;
}

int main(void)
{
    int tests[] = {28, 12, 8, 6, 1, 33550336};
    int i;
    for (i = 0; i < 6; i++)
        printf("%d: %s\n", tests[i],
               is_perfect_brute(tests[i]) ? "perfect" : "no");
    return 0;
}
```

```text output-of="perfect_brute.c"
28: perfect
12: no
8: no
6: perfect
1: no
33550336: perfect
```

</details>

### The key observation {#lc507-idea}

If $d$ divides $n$, then $n / d$ divides $n$ too. The divisors therefore form pairs $(i,\ n / i)$, a small one with $i \le \sqrt{n}$ and a large one. For $n = 28$ the pairs are $(1, 28)$, $(2, 14)$ and $(4, 7)$, and the square root of 28 is about 5.3, so scanning $i$ up to 5 finds every pair. The loop adds both members of each pair it finds. Four details decide whether the code is right.

1. The divisor 1 is always present, and $n$ itself must not be added. The sum starts at 1 (for $n > 1$) and the loop starts at $i = 2$, so the pair $(1, n)$ is never touched.
2. When $n$ is a perfect square, the middle pair has $i = n / i$, for example $6 \cdot 6 = 36$. That divisor is a single divisor and is added once.
3. The loop condition is written `i <= n / i` and not `i * i <= n`. For $n = 2147483647$ the product reaches $46341 \cdot 46341 = 2147488281$, which is larger than the biggest int, so the multiplication would overflow, and signed overflow is undefined behaviour in C.
4. For large $n$ the sum of the divisors can itself pass the int range. Before each addition the code checks whether the sum would go beyond $n$. A sum that is already above $n$ can never return to $n$, so the function can answer 0 at once. The test is written `sum > n - d` instead of `sum + d > n`, because the subtraction cannot overflow and the addition could.

<Quiz id="q1" />

### The solution in C {#lc507-code}

The function follows the four details. The variable `sum` holds the divisors found so far, and `i` is the small member of the pair being tested.

```c id="lc507-core"
int is_perfect(int n)
{
    int sum = 1, i;
    if (n <= 1)
        return 0;
    for (i = 2; i <= n / i; i++) {
        if (n % i == 0) {
            if (sum > n - i)
                return 0;
            sum = sum + i;
            if (i != n / i) {
                if (sum > n - n / i)
                    return 0;
                sum = sum + n / i;
            }
        }
    }
    return sum == n;
}
```

<details><summary>Full program</summary>

```c title="perfect.c"
#include <stdio.h>

/* 1 if n equals the sum of its divisors that
   are smaller than n. Every divisor i up to
   sqrt(n) comes with n / i. The guards stop
   sum + d from passing n, so no overflow. */
int is_perfect(int n)
{
    int sum = 1, i;
    if (n <= 1)
        return 0;
    for (i = 2; i <= n / i; i++) {
        if (n % i == 0) {
            if (sum > n - i)
                return 0;
            sum = sum + i;
            if (i != n / i) {
                if (sum > n - n / i)
                    return 0;
                sum = sum + n / i;
            }
        }
    }
    return sum == n;
}

int main(void)
{
    int tests[] = {28, 12, 8, 6, 1, 33550336};
    int i;
    for (i = 0; i < 6; i++)
        printf("%d: %s\n", tests[i],
               is_perfect(tests[i]) ? "perfect" : "no");
    return 0;
}
```

</details>

```text id="lc507-out" output-of="perfect.c"
28: perfect
12: no
8: no
6: perfect
1: no
33550336: perfect
```

<SeeLink src="verify/see/perfect.c" output="lc507-out" label="Step through this in See" />

In See, a 32-bit machine, the step-through version checks only $n = 28$ and prints `28 is perfect`.

### Trace on our example {#lc507-trace}

For $n = 28$ the sum starts at 1. At $i = 2$ the remainder is 0, so the pair $(2, 14)$ is added and the sum becomes $1 + 2 + 14 = 17$. At $i = 3$ the remainder is 1 and nothing happens. At $i = 4$ the pair $(4, 7)$ adds 11 and the sum is 28. At $i = 5$ the remainder is 3. At $i = 6$ the loop condition fails, because $n / i = 4$ is smaller than $i$, and the final comparison $28 = 28$ returns 1.

For $n = 12$ the pair $(2, 6)$ brings the sum to 9. At $i = 3$ the guard sees that adding 4 would give a sum above 12, so the function returns 0 without finishing. The real divisor sum of 12 is 16, so the answer is correct.

The case $n = 36$ shows that reaching $n$ early is not enough. The pairs $(2, 18)$ and $(3, 12)$ bring the sum to 36, but the divisors 4, 6 and 9 are still to come. At $i = 4$ the guard finds that adding 4 would pass 36 and returns 0. The complete sum for 36 is 55.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc507-trace" output-of="perfect_trace.c"
n = 28, sum starts at 1
i = 2 (limit n / i = 14): n % i = 0, add 2 and 14, sum = 17
i = 3 (limit n / i = 9): n % i = 1
i = 4 (limit n / i = 7): n % i = 0, add 4 and 7, sum = 28
i = 5 (limit n / i = 5): n % i = 3
i = 6: 6 > n / i = 4, loop ends. sum = 28, n = 28, perfect: 1
n = 12, sum starts at 1
i = 2 (limit n / i = 6): n % i = 0, add 2 and 6, sum = 9
i = 3 (limit n / i = 4): n % i = 0, add 3, adding 4 would pass n: not perfect
n = 36, sum starts at 1
i = 2 (limit n / i = 18): n % i = 0, add 2 and 18, sum = 21
i = 3 (limit n / i = 12): n % i = 0, add 3 and 12, sum = 36
i = 4 (limit n / i = 9): n % i = 0, adding 4 would pass n: not perfect
```

</details>

### Cost and edge cases {#lc507-cost}

The loop runs while $i \le n / i$, which means $i \le \sqrt{n}$, and $i$ starts at 2. So it makes at most $\sqrt{n} - 1$ turns, and each turn does a constant amount of work, which gives $O(\sqrt{n})$ time and $O(1)$ space. For $n = 33550336$ the loop turns about 5792 times, instead of 33 million for the brute force. For $n = 2147483647$ the last value of $i$ is 46340, so the loop makes under fifty thousand turns instead of two billion.

The edge cases are these.

- Numbers up to 1, that is 1, 0 and all negative numbers, are rejected at the first line. The number 1 has no smaller divisor, so it is not perfect.
- The numbers 2, 3 and 4 and every prime go through the loop without a sum that reaches $n$ and return 0. The prime 2147483647 passes the whole loop, so it tests the loop bound against overflow.
- A perfect square such as 36 adds its root once, because of the test `i != n / i`.
- Large numbers such as 2095133040 have a divisor sum much larger than $n$. The guards stop the sum before it overflows. The answer would still come out as 0 without the guards, but the addition would be signed overflow, which is undefined behaviour.

Only five perfect numbers fit in an int: 6, 28, 496, 8128 and 33550336.

> [!NOTE] Interview corner
> **What to say aloud.** The brute force tries every divisor up to $n$ and costs $O(n)$. Divisors come in pairs $(i, n / i)$, so it is enough to scan $i$ up to the square root and add both members, which costs $O(\sqrt{n})$. The sum starts at 1, the middle divisor of a square is added once, and the loop test is `i <= n / i` so the multiplication cannot overflow.
>
> **Usual follow-ups.** Can it be faster? Every even perfect number has the form $2^{p-1}(2^p - 1)$ where $2^p - 1$ is prime, so a table of the five values that fit in an int is enough. Whether an odd perfect number exists is an open question. To count the divisors, use the same pair loop and add 2 for each pair, or 1 for a square root.
>
> **Classic mistakes.** Looping to $n / 2$ or to $n$, which is too slow. Using `i * i <= n`, which overflows near the top of the range. Adding the root of a square twice. Including $n$ itself, which makes the sum $2n$. Keeping the sum in an int without a guard.

<Quiz id="q3" />

## Only the factors 2, 3 and 5 {#lc263}

Practise it on LeetCode: 263. Ugly Number.

Call a positive int a 2-3-5 number when every prime in its factorisation is 2, 3 or 5. The number 90 is $2 \cdot 3 \cdot 3 \cdot 5$, so it qualifies. The number 14 is $2 \cdot 7$, and the prime 7 disqualifies it. The numbers 30 and 1 qualify (1 has no prime factors at all), and 49 does not, since it is $7 \cdot 7$. Zero and the negative numbers never qualify. Given an int `n`, return 1 if it is a 2-3-5 number and 0 otherwise.

### Brute force {#lc263-brute}

The direct method looks at every $d$ from 2 to $n$. If $d$ divides $n$, $d$ is larger than 5 and $d$ is prime, then $n$ has a prime factor besides 2, 3 and 5 and the answer is 0. Deciding whether $d$ is prime takes trial division, up to $d$ steps with the plain loop of the program. The outer loop alone makes about $n$ turns, so an $n$ around a billion is out of reach, and the code has to find primes that the problem never asks about.

<details><summary>Brute force program</summary>

```c title="only235_brute.c"
#include <stdio.h>

/* 1 if d is a prime number (trial division) */
int prime_slow(int d)
{
    int k;
    for (k = 2; k < d; k++)
        if (d % k == 0)
            return 0;
    return d > 1;
}

/* Brute force: look at every d from 2 to n. If d divides n
   and d is a prime other than 2, 3, 5, then n has another prime. */
int only_235_brute(int n)
{
    int d;
    if (n <= 0)
        return 0;
    for (d = 2; d <= n; d++)
        if (n % d == 0 && d > 5 && prime_slow(d))
            return 0;
    return 1;
}

int main(void)
{
    int tests[] = {90, 14, 1, 30, 49, 0, -6};
    int i;
    for (i = 0; i < 7; i++)
        printf("%d: %s\n", tests[i],
               only_235_brute(tests[i]) ? "yes" : "no");
    return 0;
}
```

```text output-of="only235_brute.c"
90: yes
14: no
1: yes
30: yes
49: no
0: no
-6: no
```

</details>

### The key observation {#lc263-idea}

The primes never have to be found. If $n$ is built only from 2, 3 and 5, then dividing by 2 as long as it divides, then by 3 as long as it divides, then by 5 as long as it divides, removes every factor and leaves 1. If something other than 1 is left, that remainder is a product of primes that are not 2, 3 or 5. The order of the three loops does not matter, because each loop removes one prime completely.

<Quiz id="q4" />

### The solution in C {#lc263-code}

The function first rejects zero and the negative numbers. Then three `while` loops divide out 2, 3 and 5, and the function returns whether `n` has become 1.

```c title="only235.c"
#include <stdio.h>

/* 1 if n > 0 and its only prime factors are
   2, 3 and 5 (1 counts: it has no prime factor). */
int only_235(int n)
{
    if (n <= 0)
        return 0;
    while (n % 2 == 0)
        n = n / 2;
    while (n % 3 == 0)
        n = n / 3;
    while (n % 5 == 0)
        n = n / 5;
    return n == 1;
}

int main(void)
{
    int tests[] = {90, 14, 1, 30, 49, 0, -6};
    int i;
    for (i = 0; i < 7; i++)
        printf("%d: %s\n", tests[i],
               only_235(tests[i]) ? "yes" : "no");
    return 0;
}
```

```text id="lc263-out" output-of="only235.c"
90: yes
14: no
1: yes
30: yes
49: no
0: no
-6: no
```

### Trace on our example {#lc263-trace}

For $n = 90$ the first loop divides once, giving 45. The second loop divides 45 by 3 to get 15 and 15 by 3 to get 5. The third loop divides 5 by 5 and reaches 1, so the answer is 1. For $n = 14$ the first loop gives 7, and neither 3 nor 5 divides 7. The value 7 is left over, and the answer is 0. For $n = 1$ no loop runs, the value stays 1 and the answer is 1.

<details><summary>Trace of the run</summary>

```text id="lc263-trace" output-of="only235_trace.c"
n = 90
divide by 2: n = 45
divide by 3: n = 15
divide by 3: n = 5
divide by 5: n = 1
left over n = 1, answer: 1
n = 14
divide by 2: n = 7
left over n = 7, answer: 0
n = 1
left over n = 1, answer: 1
```

</details>

### Cost and edge cases {#lc263-cost}

Every successful division by 2, 3 or 5 at least halves $n$. A positive int is below $2^{31}$, so at most 30 divisions succeed (the number $2^{30}$ needs all 30), and each of the three loops fails once at its end. That is at most 33 tests of the remainder, which gives $O(\log n)$ time and $O(1)$ space.

The edge cases are these.

- Zero would make the first loop run forever, because $0 \bmod 2 = 0$ and $0 / 2 = 0$. The first test prevents this. Negative numbers are rejected by the same test.
- The number 1 is accepted, since no loop runs and 1 equals 1.
- A prime such as 7 or 2147483647 passes through the loops unchanged and ends with a remainder other than 1.
- A power of two such as 1073741824 is divided down to 1 by the first loop.

> [!NOTE] Interview corner
> **What to say aloud.** Reject zero and the negative numbers first. Then divide out 2, 3 and 5 completely and check that 1 remains. Each division at least halves the number, so the time is $O(\log n)$.
>
> **Usual follow-ups.** Allowing the primes 2, 3, 5 and 7 needs one more loop, or a loop over a small array of primes. Finding the $k$-th such number is a different problem that builds the list in increasing order. Why does the order of the loops not matter? Each loop removes a different prime in full.
>
> **Classic mistakes.** Forgetting the test for $n \le 0$, which makes `n = 0` loop forever. Writing `if` where `while` is needed, which removes each prime only once. Testing `n % 2 == 0 && n % 3 == 0 && n % 5 == 0`, which asks for all three primes to divide $n$ instead of only allowing them. Treating 1 as invalid.

<Quiz id="q5" />

## Two ways to shrink a number {#compare}

Both problems avoid looking at every number up to $n$. The perfect-number loop uses the pairing of divisors to stop at the square root and uses a guard to keep the sum inside an int. The 2-3-5 loop removes the allowed primes one at a time and inspects the remainder, which takes only a logarithmic number of steps. As an exercise, count the divisors of $n$ with the pair loop from the first problem, and then change the second function so that the allowed primes are 2, 3, 5 and 7.
