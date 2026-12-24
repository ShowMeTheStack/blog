---
title: "Math and Number Theory for Algorithms: GCD, Primes and the Sieve, Modular Arithmetic, Fast Power and Digits"
slug: "math-and-number-theory"
date: "2026-12-24"
updated: "2026-12-24"
description: "A small set of integer tools behind many interview problems: Euclid's algorithm and why it is fast, trial division and the sieve of Eratosthenes, overflow and modular arithmetic in C, exponentiation by squaring with inverses modulo a prime, digit loops with an overflow guard, and the median as the best meeting point."
tags: [data-structures, algorithms, number-theory, gcd, primes, sieve, modular-arithmetic, overflow, fast-exponentiation, c]
series: "Data Structures and Algorithms"
series_order: 24
teaches: [euclid-gcd, euclid-step-bound, lcm-divide-first, trial-division, sieve-of-eratosthenes, sieve-cost, int-ranges-and-overflow-in-c, modular-arithmetic, negative-remainder-fix, mod-1e9-plus-7, widening-before-multiplying, mulmod-by-doubling, fast-exponentiation, modular-inverse-fermat, digit-extraction, digit-reversal-overflow-guard, casting-out-nines, trailing-zeros-of-factorial, median-minimises-distance]
mentions: [big-o, binary-search-midpoint-overflow, signed-overflow-ub, unsigned-wraparound, lames-theorem, extended-euclid, segmented-sieve, quickselect, undefined-behaviour-sanitizer]
prerequisites: [performance-of-algorithms]
merged_from: []
---

Many interview problems that look like array or string problems are really questions about integers. Two fractions are equal when they reduce to the same form, which needs a greatest common divisor. A count of arrangements grows past any C type, so the problem asks for the answer modulo 1,000,000,007. A number must be reversed without converting it to a string, and the reversal may not fit in an `int`. This chapter collects the tools for these questions, with the cost of each and the overflow trap that comes with it.

**Prerequisites:** [Performance of algorithms](/performance-of-algorithms#notation) for $O$ and $\Theta$, and [halving loops](/performance-of-algorithms#halving-loops), which run $O(\log n)$ times. That loop shape appears in almost every section below.

## Euclid's algorithm for the greatest common divisor {#euclid}

A **divisor** of $a$ is a whole number that divides $a$ with remainder 0. The **greatest common divisor** $\gcd(a, b)$ is the largest number that divides both $a$ and $b$. The divisors of 12 are 1, 2, 3, 4, 6 and 12, those of 18 are 1, 2, 3, 6, 9 and 18, so $\gcd(12, 18) = 6$. Listing divisors is slow for large numbers. Euclid's algorithm rests on one fact that makes it fast.

> [!THEOREM] The remainder step
> For whole numbers $a \ge 0$ and $b > 0$, the common divisors of $a$ and $b$ are exactly the common divisors of $b$ and $a \bmod b$. Hence $\gcd(a, b) = \gcd(b, a \bmod b)$, and $\gcd(a, 0) = a$.

> [!PROOF]
> Write $a = qb + r$ with $r = a \bmod b$. A number that divides $a$ and $b$ also divides $r = a - qb$. A number that divides $b$ and $r$ also divides $a = qb + r$. So the two pairs have the same common divisors and the same greatest one. Every number divides 0, so the common divisors of $a$ and 0 are the divisors of $a$, and the greatest is $a$ itself.

The algorithm replaces $(a, b)$ by $(b, a \bmod b)$ until the second number is 0, and the first number is then the answer. For 252 and 105:

$$
\begin{aligned}
252 &= 2 \cdot 105 + 42,\\
105 &= 2 \cdot 42 + 21,\\
42 &= 2 \cdot 21 + 0.
\end{aligned}
$$

The pairs are $(252, 105)$, $(105, 42)$, $(42, 21)$ and $(21, 0)$, so $\gcd(252, 105) = 21$ after 3 steps. Indeed $252 = 12 \cdot 21$ and $105 = 5 \cdot 21$, and 12 and 5 share no factor.

![A table with columns step, a, b and a mod b. Step 1: a 252, b 105, remainder 42. Step 2: a 105, b 42, remainder 21. Step 3: a 42, b 21, remainder 0. Arrows show that each row's b and remainder become the next row's a and b. The last row reads a 21, b 0, so the gcd is 21.](figures/euclid.svg)

*Figure 1. Euclid's algorithm on 252 and 105. The b and the remainder of each row become the a and b of the next.*

In C the loop needs one temporary:

```c id="gcd-fn"
/* Euclid: the common divisors of a and b are
   exactly the common divisors of b and a % b,
   so the greatest one is the same */
int gcd(int a, int b)
{
    while (b != 0) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* divide first: a / g * b stays small,
   a * b / g may overflow */
int lcm(int a, int b)
{
    return a / gcd(a, b) * b;
}
```

The program below prints $\gcd(252, 105) = 21$, $\gcd(17, 5) = 1$, $\gcd(0, 9) = 9$ and $\gcd(1071, 462) = 21$. When $a < b$ the first step only swaps them, because $a \bmod b = a$: the pair $(0, 9)$ becomes $(9, 0)$ in one step.

The **least common multiple** $\operatorname{lcm}(a, b)$ is the smallest positive number that both divide. Each prime appears in $\gcd(a, b)$ with the smaller of its two exponents and in $\operatorname{lcm}(a, b)$ with the larger, so $\gcd(a, b) \cdot \operatorname{lcm}(a, b) = a \cdot b$. For 252 and 105 the lcm is $252 \cdot 105 / 21 = 1260$. The order of operations matters in C. With $a = 50000$ and $b = 60000$, the product $a \cdot b = 3{,}000{,}000{,}000$ does not fit in a 32-bit `int`, although the lcm, 300,000, fits easily. Dividing first, $50000 / 10000 \cdot 60000$, never builds the large product.

<details><summary>Full program</summary>

```c title="gcd.c"
#include <stdio.h>

/* Euclid: the common divisors of a and b are
   exactly the common divisors of b and a % b,
   so the greatest one is the same */
int gcd(int a, int b)
{
    while (b != 0) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* divide first: a / g * b stays small,
   a * b / g may overflow */
int lcm(int a, int b)
{
    return a / gcd(a, b) * b;
}

int main(void)
{
    printf("gcd(252, 105) = %d\n", gcd(252, 105));
    printf("lcm(252, 105) = %d\n", lcm(252, 105));
    printf("gcd(17, 5) = %d\n", gcd(17, 5));
    printf("gcd(0, 9) = %d\n", gcd(0, 9));
    printf("gcd(1071, 462) = %d\n", gcd(1071, 462));
    return 0;
}
```

```text output-of="gcd"
gcd(252, 105) = 21
lcm(252, 105) = 1260
gcd(17, 5) = 1
gcd(0, 9) = 9
gcd(1071, 462) = 21
```

</details>

<SeeLink src="verify/see/gcd.c" label="Step through gcd in See" />

<Quiz id="q1" />

## How many steps Euclid takes {#euclid-steps}

Each step costs one division, so the running time is the number of steps. The key observation is that a remainder is always less than half of the number it came from.

> [!THEOREM] The halving lemma
> If $0 < b \le a$, then $a \bmod b < a/2$.

> [!PROOF]
> If $b \le a/2$, the remainder is smaller than $b$, so it is smaller than $a/2$. If $b > a/2$, then $b$ fits into $a$ exactly once and the remainder is $a - b$, which is smaller than $a - a/2 = a/2$.

Two steps take $(a, b)$ to $(b, r)$ and then to $(r, \ldots)$, so after every two steps the first number has dropped below half its value. After $2k$ steps it is below $a / 2^k$, and while the loop runs that number is at least 1, so $2^k < a$. The loop therefore makes at most about $2 \log_2 a$ steps. After at most two steps the first number is no larger than $\min(a, b)$ (when $a < b$ the first step only swaps the pair), so the cost is $O(\log \min(a, b))$ divisions.

The slowest inputs are consecutive Fibonacci numbers, where every quotient except the last is 1 and the numbers shrink as little as possible. For 89 and 55 the remainders are 34, 21, 13, 8, 5, 3, 2, 1 and 0, which is 9 steps, against the bound $2 \log_2 89 \approx 13$. Most pairs finish much sooner: 1071 and 462 take 3 steps.

> [!DEEPER] Going deeper
> Gabriel Lamé proved in 1844 that the number of steps is at most five times the number of decimal digits of the smaller number, and the proof uses exactly the Fibonacci worst case: if Euclid takes $k$ steps on $a > b$, then $b$ is at least the $(k+1)$-th Fibonacci number. It is often described as one of the first results in the analysis of algorithms.
>
> **Extended Euclid.** Running the same steps backwards gives whole numbers $x$ and $y$ with $ax + by = \gcd(a, b)$ (Bézout's identity). For 252 and 105, $21 = 105 - 2 \cdot 42$ and $42 = 252 - 2 \cdot 105$, so $21 = 5 \cdot 105 - 2 \cdot 252$. When $\gcd(a, m) = 1$, the $x$ in $ax + my = 1$ is the inverse of $a$ modulo $m$, which works for any modulus.
>
> **Signs and zero.** For negative inputs C's `%` can return negative remainders, and the loop can then return a negative gcd; call it on absolute values (and remember that `abs(INT_MIN)` overflows). By convention $\gcd(0, 0) = 0$, which the loop returns. Taking the gcd of a whole array costs one call per element, and a running gcd that reaches 1 can stop early.

<Quiz id="q2" />

## Testing one number for primality {#trial-division}

A **prime** is a whole number greater than 1 whose only divisors are 1 and itself. A number greater than 1 that is not prime is **composite**. Trial division tests whether $n$ is prime by trying divisors, and one observation keeps the number of tries small.

If $n = d \cdot e$ with $d \le e$, then $d \cdot d \le d \cdot e = n$. So a composite $n$ always has a divisor $d$ with $d^2 \le n$, and it is enough to try $d = 2, 3, 4, \ldots$ while $d \cdot d \le n$. Writing the condition as `d * d <= n` avoids calling `sqrt` and the rounding of floating point.

For 91 the remainders for $d = 2, 3, 4, 5, 6$ are 1, 1, 3, 1, 1, and $91 \bmod 7 = 0$, so 91 is composite, $7 \cdot 13$. For 97 the remainders for $d = 2$ to 9 are 1, 1, 1, 2, 1, 6, 1 and 7, and then $10 \cdot 10 = 100 > 97$ stops the loop: 97 is prime after 8 divisions.

```c id="isprime-fn"
/* trial division: in a divisor pair d * (n / d)
   one side is <= sqrt(n) */
int is_prime(int n)
{
    int d;
    if (n < 2)
        return 0;
    for (d = 2; d * d <= n; d++)
        if (n % d == 0)
            return 0;
    return 1;
}
```

The cost is $O(\sqrt{n})$ divisions for one number. For $n$ near $10^9$ the loop may try every $d$ up to 31,622, which is fast for one number and slow for a million of them.

> [!DEEPER] Going deeper
> The test `d * d <= n` overflows when $n$ is close to `INT_MAX`. The largest `int`, $2^{31} - 1 = 2147483647$, is itself prime, so the loop reaches $d = 46341$, and $46341^2 = 2147488281$ is larger than `INT_MAX`. Writing the test as `d <= n / d` keeps every value in range. Testing only 2 and then odd divisors halves the work. Numbers far beyond $10^{12}$ are tested with the Miller-Rabin test, which uses fast exponentiation from later in this chapter.

## The sieve of Eratosthenes {#sieve}

To list every prime up to $n$, the sieve of Eratosthenes crosses out composites instead of testing numbers one by one. Write down 2 to $n$. The smallest number not crossed out is prime; cross out its multiples and move on to the next number still standing.

Run it with $n = 30$. The prime 2 crosses out 4, 6, 8 up to 30, which is 14 numbers. The prime 3 crosses out 9, 12, 15, 18, 21, 24, 27 and 30, of which 12, 18, 24 and 30 were already gone. The number 4 is crossed out, so it is skipped. The prime 5 crosses out 25 and 30. The next candidate is 6, and $6 \cdot 6 = 36 > 30$, so the sieve stops. The 10 numbers left standing are the primes 2, 3, 5, 7, 11, 13, 17, 19, 23 and 29.

![A grid of the numbers 1 to 30 in three rows of ten. The numbers crossed out by 2 are shaded blue, those first crossed out by 3 are shaded orange, and 25 is shaded green for 5. The number 1 is grey. The primes 2, 3, 5, 7, 11, 13, 17, 19, 23 and 29 stand out in white boxes with a dark border. A note reads: 14 + 8 + 2 = 24 crossings, including repeats.](figures/sieve.svg)

*Figure 2. The sieve on 2 to 30. Each composite is coloured by the smallest prime that crosses it out.*

Two details make the sieve efficient, and both come from the same fact: every composite $m \le n$ has a prime factor $p$ with $p^2 \le m$.

- **Start at $p^2$.** A multiple $kp$ with $2 \le k < p$ has a prime factor smaller than $p$ (any prime factor of $k$), so a smaller prime has already crossed it out. When 5 starts, 10, 15 and 20 are gone, and 25 is the first new one.
- **Stop when $p^2 > n$.** Every composite up to $n$ has a prime factor $p$ with $p^2 \le n$, so after those primes nothing is left to cross out.

```c id="sieve-fn"
#define N 100
char comp[N + 1];   /* comp[m] = 1: m is composite */

/* Sieve of Eratosthenes: each prime p crosses out
   p*p, p*p + p, p*p + 2p, ... */
void sieve(int n)
{
    int p, m;
    comp[0] = comp[1] = 1;
    for (p = 2; p * p <= n; p++)
        if (!comp[p])
            for (m = p * p; m <= n; m += p)
                comp[m] = 1;
}
```

The program prints the primes up to 30 and counts 25 primes up to 100. A global array starts filled with zeros, so every number begins as a candidate.

**The cost.** The prime $p$ crosses out at most $n/p$ numbers, so the total work is at most

$$
\frac{n}{2} + \frac{n}{3} + \frac{n}{5} + \frac{n}{7} + \cdots
= n \sum_{p \le \sqrt{n}} \frac{1}{p}.
$$

The sum of the reciprocals of the primes up to $x$ grows like $\ln \ln x$, so the sieve runs in $O(n \log \log n)$ time, which is nearly linear. For $n = 30$ the bound is $15 + 10 + 6 = 31$ against the 24 actual crossings, and for $n = 1{,}000{,}000$ the inner loop runs 2,122,048 times, about 2.1 times per number. The memory is $n + 1$ bytes, about 1 MB for a million.

Choose by the question. To test one number, use trial division in $O(\sqrt{n})$. To answer many questions about numbers up to $n$, sieve once and answer each in $O(1)$.

<details><summary>Full program</summary>

```c title="sieve.c"
#include <stdio.h>

/* trial division: in a divisor pair d * (n / d)
   one side is <= sqrt(n) */
int is_prime(int n)
{
    int d;
    if (n < 2)
        return 0;
    for (d = 2; d * d <= n; d++)
        if (n % d == 0)
            return 0;
    return 1;
}

#define N 100
char comp[N + 1];   /* comp[m] = 1: m is composite */

/* Sieve of Eratosthenes: each prime p crosses out
   p*p, p*p + p, p*p + 2p, ... */
void sieve(int n)
{
    int p, m;
    comp[0] = comp[1] = 1;
    for (p = 2; p * p <= n; p++)
        if (!comp[p])
            for (m = p * p; m <= n; m += p)
                comp[m] = 1;
}

int main(void)
{
    int k, count = 0;
    sieve(N);
    printf("primes up to 30:");
    for (k = 2; k <= 30; k++)
        if (!comp[k])
            printf(" %d", k);
    printf("\n");
    for (k = 2; k <= N; k++)
        count += !comp[k];
    printf("primes up to %d: %d\n", N, count);
    printf("is_prime(97) = %d, is_prime(91) = %d\n",
           is_prime(97), is_prime(91));
    return 0;
}
```

```text output-of="sieve"
primes up to 30: 2 3 5 7 11 13 17 19 23 29
primes up to 100: 25
is_prime(97) = 1, is_prime(91) = 0
```

</details>

> [!DEEPER] Going deeper
> For $n$ in the billions, an array of $n$ bytes no longer fits comfortably. A **segmented sieve** first sieves the primes up to $\sqrt{n}$, then crosses out their multiples in one block of a few hundred kilobytes at a time, so the memory is $O(\sqrt{n})$ plus one block. Storing only odd numbers halves the array, and one bit per number divides it by eight. A **linear sieve** crosses out each composite exactly once, by its smallest prime factor, and runs in $O(n)$; the array of smallest prime factors it builds also factors any number up to $n$ in $O(\log n)$ divisions.

<Quiz id="q3" />

## Integer ranges and overflow in C {#overflow}

Every bug in the next three sections is an overflow, so the ranges come first. On every mainstream platform an `int` has 32 bits and holds $-2^{31}$ to $2^{31} - 1$, which is $-2{,}147{,}483{,}648$ to $2{,}147{,}483{,}647$. A `long long` has 64 bits and holds up to $2^{63} - 1$, about $9.2 \times 10^{18}$. The C standard guarantees less: at least 16 bits for `int` and at least 64 for `long long`. `INT_MAX` and `LLONG_MAX` in `<limits.h>` give the exact limits.

What happens beyond the limit depends on the type.

- **Unsigned types wrap around.** Arithmetic on `unsigned int` is defined modulo $2^{32}$. The product `100000u * 100000u` is $10^{10}$, which leaves 1,410,065,408 after removing multiples of $2^{32}$, and that is what the program prints.
- **Signed overflow is undefined behaviour.** The C standard says nothing about the result, and the compiler may assume that it never happens. On most machines the bits wrap around in practice, but an optimising compiler can remove code that relies on the wrap.

The type of a product is decided by its operands before the multiplication happens. In `long long x = a * b;` with `int` operands, the product is computed in `int`, it overflows, and only then is it converted. Widen one operand first: `(long long)a * b` is a 64-bit product. The same trap appears in the midpoint $lo + hi$ of [binary search](/binary-search#midpoint), in $a \cdot b / g$ for the lcm, in `d * d` near `INT_MAX`, and in `abs(INT_MIN)` and `-INT_MIN`, which have no `int` value at all.

> [!REALRUN] On a real machine
> A function that relies on the wrap to detect overflow, `int y = x + 1; return y < x;`, called with `INT_MAX` and built twice by gcc on x86-64 Linux:
>
> ```text output-of="wrapcheck"
> gcc -O0: will_wrap(INT_MAX) = 1
> gcc -O2: will_wrap(INT_MAX) = 0
> ```
>
> Without optimisation the addition wraps to a negative number and the test returns 1. With `-O2` the compiler reasons that a signed $x + 1$ is always larger than $x$ when nothing overflows, replaces the test by 0, and the check disappears. A safe test compares before the operation, as in `x > INT_MAX - 1`.

## Modular arithmetic {#modular}

When an answer is astronomically large, a problem asks for it modulo a fixed number, so that it fits in a C type. The **modulus** $m$ is the number we divide by, and $a \bmod m$ is the remainder $r$ with $0 \le r < m$ and $a = qm + r$ for some whole $q$. The remainders behave like a clock with $m$ hours: with $m = 7$, the number 10 lands on 3 and 14 lands on 0.

The rules that make this useful are that addition, subtraction and multiplication can be reduced at every step. Writing $\bar{a}$ for $a \bmod m$ and $\bar{b}$ for $b \bmod m$,

$$
\begin{aligned}
(a + b) \bmod m &= (\bar{a} + \bar{b}) \bmod m,\\
(a \cdot b) \bmod m &= (\bar{a} \cdot \bar{b}) \bmod m.
\end{aligned}
$$

So a long computation can keep every intermediate value below $m$ and reduce after each operation. Division does not follow this rule; it needs an inverse, which the next section builds.

**Why 1,000,000,007.** The usual modulus $M = 10^9 + 7$ is chosen for three properties. It is prime, so every number not divisible by $M$ has an inverse. A sum of two remainders is below $2M = 2{,}000{,}000{,}014$, which is less than `INT_MAX`, so it fits in an `int`. A product of two remainders is at most $(M-1)^2 \approx 1.0 \times 10^{18}$, which fits in a `long long` with room to spare, but needs up to 60 bits, far more than an `int` has.

![Two horizontal bars on a scale of powers of ten. The int bar ends at INT_MAX = 2,147,483,647, just above 2M = 2,000,000,014, which every sum of two remainders stays below, so sums fit. The long long bar ends at about 9.2 × 10^18, above (M − 1)² ≈ 1.0 × 10^18, the largest product of two remainders, which fits there and not in int.](figures/ranges.svg)

*Figure 3. Why $M = 10^9 + 7$ suits C: sums of two remainders fit in `int`, products fit in `long long`.*

**The sign of `%`.** In C, integer division truncates toward zero, and `a % b` has the sign of `a`, so that `(a / b) * b + a % b == a` always holds. Thus `-7 / 3` is $-2$ and `-7 % 3` is $-1$, which is not a remainder in the mathematical sense. A subtraction such as $3 - 5$ produces a negative number in the same way. The fix adds $m$ once when the result is negative: $-1 + 3 = 2$, and $-7 = -3 \cdot 3 + 2$. The same rule is why a left turn written `(d - 1) % 4` fails for the [direction vectors of the matrix chapter](/matrix-and-simulation#directions), and why that chapter writes it `(d + 3) % 4`.

```c id="modarith-fn"
#define M 1000000007  /* prime, and 2 * M < INT_MAX */

/* % keeps the sign of a; this is always in 0..m-1 */
int mod(int a, int m)
{
    int r = a % m;
    return r < 0 ? r + m : r;
}

/* a and b are remainders in 0..M-1 */
int addmod(int a, int b)
{
    int s = a + b;              /* below 2M: fits */
    return s >= M ? s - M : s;
}

int submod(int a, int b)
{
    int s = a - b;              /* above -M: fits */
    return s < 0 ? s + M : s;
}

/* widen first: the product needs up to 60 bits */
int mulmod(int a, int b)
{
    return (int)((long long)a * b % M);
}
```

```text id="modarith-out"
INT_MAX = 2147483647
-7 % 3 = -1, mod(-7, 3) = 2
100000u * 100000u = 1410065408
addmod(M - 1, 5) = 4
submod(3, 5) = 1000000005
mulmod(123456789, 987654321) = 259106859
mulmod(M - 1, M - 1) = 1
```

Since $M - 1 \equiv -1$, the last line is $(-1) \cdot (-1) = 1$, a quick sanity test for any `mulmod`.

<details><summary>Full program</summary>

```c title="modarith.c"
#include <stdio.h>
#include <limits.h>

#define M 1000000007  /* prime, and 2 * M < INT_MAX */

/* % keeps the sign of a; this is always in 0..m-1 */
int mod(int a, int m)
{
    int r = a % m;
    return r < 0 ? r + m : r;
}

/* a and b are remainders in 0..M-1 */
int addmod(int a, int b)
{
    int s = a + b;              /* below 2M: fits */
    return s >= M ? s - M : s;
}

int submod(int a, int b)
{
    int s = a - b;              /* above -M: fits */
    return s < 0 ? s + M : s;
}

/* widen first: the product needs up to 60 bits */
int mulmod(int a, int b)
{
    return (int)((long long)a * b % M);
}

int main(void)
{
    unsigned u = 100000u;
    printf("INT_MAX = %d\n", INT_MAX);
    printf("-7 %% 3 = %d, mod(-7, 3) = %d\n", -7 % 3, mod(-7, 3));
    printf("100000u * 100000u = %u\n", u * u);
    printf("addmod(M - 1, 5) = %d\n", addmod(M - 1, 5));
    printf("submod(3, 5) = %d\n", submod(3, 5));
    printf("mulmod(123456789, 987654321) = %d\n",
           mulmod(123456789, 987654321));
    printf("mulmod(M - 1, M - 1) = %d\n", mulmod(M - 1, M - 1));
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> The same product written as `long long wrong = a * b % M;` with `int` operands, built by gcc with the undefined-behaviour sanitizer:
>
> ```text output-of="badmul"
> runtime error: signed integer overflow: 123456789 * 987654321 cannot be represented in type 'int'
> wrong = -67153019, right = 259106859
> ```
>
> The `int` product kept only the low 32 bits of 121,932,631,112,635,269, read them as a negative number, and the remainder of that is negative too. The variable on the left being a `long long` changed nothing, because the multiplication was already done.

### Products without a wider type {#mulmod-doubling}

When no wider type is available, for instance when the modulus itself is close to $2^{62}$, a product can be built from additions, the way multiplication is done by hand in binary. Since $13 = 8 + 4 + 1$, we have $13a = 8a + 4a + a$. Keep doubling $a$ modulo $m$, halve $b$, and add the current $a$ to the result whenever the last bit of $b$ (that is, $b \bmod 2$) is 1. Every value stays below $2m$, so it is enough that $2m$ fits.

For $7 \cdot 13 \bmod 50$: $b = 13$ is odd, so $r = 7$, then $a = 14$ and $b = 6$. $b = 6$ is even, so $a = 28$ and $b = 3$. $b = 3$ is odd, so $r = 35$, then $a = 56 - 50 = 6$ and $b = 1$. $b = 1$ is odd, so $r = 41$, $a = 12$ and $b = 0$. The answer 41 agrees with $91 \bmod 50$. The loop runs once per bit of $b$, at most 30 times for $b < M$, so a product costs $O(\log b)$ additions.

<details><summary>Full program</summary>

```c title="mulmod2.c"
#include <stdio.h>

/* a * b % m for a, b in 0..m-1 using only int:
   double a and add it when the bit of b is 1;
   every value stays below 2m, so 2m must fit in int */
int mulmod2(int a, int b, int m)
{
    int r = 0;
    while (b > 0) {
        if (b % 2 == 1) {
            r = r + a;
            if (r >= m)
                r = r - m;
        }
        a = a + a;
        if (a >= m)
            a = a - m;
        b = b / 2;
    }
    return r;
}

#define M 1000000007

int main(void)
{
    printf("mulmod2(7, 13, 50) = %d\n", mulmod2(7, 13, 50));
    printf("mulmod2(123456789, 987654321, M) = %d\n",
           mulmod2(123456789, 987654321, M));
    printf("mulmod2(M - 1, M - 1, M) = %d\n", mulmod2(M - 1, M - 1, M));
    return 0;
}
```

```text output-of="mulmod2"
mulmod2(7, 13, 50) = 41
mulmod2(123456789, 987654321, M) = 259106859
mulmod2(M - 1, M - 1, M) = 1
```

</details>

> [!DEEPER] Going deeper
> A `long long` holds $(M-1)^2$ nine times over, so up to 9 products of remainders can be added before one reduction, a trick used in tight matrix loops; a tenth would overflow. gcc and clang also offer the non-standard type `unsigned __int128`, which multiplies two 64-bit remainders directly. For overflow tests, gcc and clang provide `__builtin_mul_overflow`, and C23 adds `ckd_mul` and its relatives in `<stdckdint.h>`.

<Quiz id="q4" />

## Fast exponentiation by squaring {#fast-power}

Computing $a^n \bmod m$ by multiplying $n$ times is hopeless when $n$ is a billion. Squaring is much faster: $a^2 = a \cdot a$, $a^4 = a^2 \cdot a^2$, $a^8 = a^4 \cdot a^4$, so the powers $a^{2^k}$ cost one multiplication each. Any exponent is a sum of powers of two, read off its binary digits. Since 13 is $1101$ in binary, $13 = 8 + 4 + 1$ and $a^{13} = a^8 \cdot a^4 \cdot a$.

The loop keeps a result $r$, starting at 1, and the current power $a$. It looks at the last bit of $n$ with $n \bmod 2$: if the bit is 1 it multiplies $r$ by $a$, then it squares $a$ and halves $n$. For $3^{13} \bmod 1000$:

1. $n = 13$ is odd: $r = 3$, $a = 9$, $n = 6$.
2. $n = 6$ is even: $r$ stays 3, $a = 81$, $n = 3$.
3. $n = 3$ is odd: $r = 243$, $a = 6561 \bmod 1000 = 561$, $n = 1$.
4. $n = 1$ is odd: $r = 243 \cdot 561 \bmod 1000 = 323$, $a = 721$, $n = 0$.

Indeed $3^{13} = 1594323$, which ends in 323.

![The exponent 13 written in binary as 1 1 0 1, with the bits read from the right labelled a, a^2, a^4 and a^8. Below, a table with columns step, n, bit, r and a. Start: n 13, r 1, a 3. Step 1: n 13, bit 1, r 3, a 9. Step 2: n 6, bit 0, r 3, a 81. Step 3: n 3, bit 1, r 243, a 561. Step 4: n 1, bit 1, r 323, a 721. The result 323 is highlighted.](figures/fastpow.svg)

*Figure 4. $3^{13} \bmod 1000$ by squaring. The bits of 13, read from the right, decide when $r$ is multiplied.*

```c id="powmod-fn"
/* a^n % m by squaring, for a >= 0, n >= 0, m >= 1;
   (m - 1) * (m - 1) must fit in long long */
long long powmod(long long a, long long n, long long m)
{
    long long r = 1 % m;
    a = a % m;
    while (n > 0) {
        if (n % 2 == 1)
            r = r * a % m;   /* this bit of n is 1 */
        a = a * a % m;       /* a, a^2, a^4, a^8, ... */
        n = n / 2;
    }
    return r;
}
```

**Why it is correct.** Call the original base and exponent $A$ and $N$. The loop keeps the invariant $r \cdot a^n \equiv A^N \pmod m$. It holds at the start, where $r = 1$. If $n$ is odd, $r \cdot a^n = (r a) \cdot (a^2)^{(n-1)/2}$, which is exactly what the new $r$, $a$ and $n$ describe; if $n$ is even, $r \cdot a^n = r \cdot (a^2)^{n/2}$. When $n$ reaches 0, $r$ is the answer.

**The cost.** The exponent halves every round, so the loop runs $\lfloor \log_2 n \rfloor + 1$ times with at most two multiplications each: $\Theta(\log n)$ against $n - 1$ for the naive loop. For $2^{30} \bmod M$ the loop runs 5 times and gives 73,741,817, which is $2^{30} = 1{,}073{,}741{,}824$ minus $M$. Two edge cases are handled by the first line: for $n = 0$ the loop never runs and $7^0 \bmod 13 = 1$, and `1 % m` makes the result 0 when $m = 1$.

### Division modulo a prime {#inverse}

To divide by $y$ modulo $p$, multiply by the **inverse** of $y$, the number $y^{-1}$ with $y \cdot y^{-1} \equiv 1 \pmod p$. For a prime $p$ fast power finds it.

> [!THEOREM] Fermat's little theorem
> If $p$ is prime and $p$ does not divide $a$, then $a^{p-1} \equiv 1 \pmod p$. Hence $a \cdot a^{p-2} \equiv 1$, so $a^{p-2} \bmod p$ is the inverse of $a$.

The program computes the inverse of 3 modulo $M$ as $3^{M-2} \bmod M = 333{,}333{,}336$, and checks that $3 \cdot 333{,}333{,}336 = 1{,}000{,}000{,}008 = M + 1 \equiv 1$. So $6 / 3$ modulo $M$ is $6 \cdot 333{,}333{,}336 \bmod M = 2$, as it should be. The exponent $M - 2$ has 30 bits, so the inverse costs 30 rounds of the loop. For a modulus that is not prime, $a$ has an inverse exactly when $\gcd(a, m) = 1$, and extended Euclid finds it: modulo 10, the inverse of 3 is 7 because $21 \equiv 1$, while 2 has none.

<details><summary>Full program</summary>

```c title="fastpow.c"
#include <stdio.h>

/* a^n % m by squaring, for a >= 0, n >= 0, m >= 1;
   (m - 1) * (m - 1) must fit in long long */
long long powmod(long long a, long long n, long long m)
{
    long long r = 1 % m;
    a = a % m;
    while (n > 0) {
        if (n % 2 == 1)
            r = r * a % m;   /* this bit of n is 1 */
        a = a * a % m;       /* a, a^2, a^4, a^8, ... */
        n = n / 2;
    }
    return r;
}

#define M 1000000007

int main(void)
{
    long long inv = powmod(3, M - 2, M);
    printf("3^13 mod 1000 = %lld\n", powmod(3, 13, 1000));
    printf("2^10 mod 1000 = %lld\n", powmod(2, 10, 1000));
    printf("2^30 mod M = %lld\n", powmod(2, 30, M));
    printf("7^0 mod 13 = %lld\n", powmod(7, 0, 13));
    printf("inverse of 3 mod M = %lld\n", inv);
    printf("check: 3 * %lld mod M = %lld\n", inv, 3 * inv % M);
    return 0;
}
```

```text output-of="fastpow"
3^13 mod 1000 = 323
2^10 mod 1000 = 24
2^30 mod M = 73741817
7^0 mod 13 = 1
inverse of 3 mod M = 333333336
check: 3 * 333333336 mod M = 1
```

</details>

<SeeLink src="verify/see/fastpow.c" label="Watch n halve and a square in See" />

> [!DEEPER] Going deeper
> The same loop computes any associative product by squaring: powers of a matrix (the $n$-th Fibonacci number in $O(\log n)$ matrix products), repeated function composition, and the modular powers inside RSA and the Miller-Rabin primality test. A recursive version, $a^n = (a^{n/2})^2$ times an extra $a$ for odd $n$, does the same work with $O(\log n)$ stack depth. Fermat's theorem also shrinks exponents: $a^n \equiv a^{n \bmod (p-1)} \pmod p$ when $p$ does not divide $a$. Interviewers who ask for $x^n$ with a real $x$ and a negative $n$ expect $1 / x^{-n}$, with care for the most negative `int`, whose negation overflows.

<Quiz id="q5" />

## Digits: extraction, reversal and the overflow guard {#digits}

The decimal digits of a non-negative $n$ come out from the right: `n % 10` is the last digit and `n / 10` removes it. For 12345 the loop sees 5, 4, 3, 2 and 1, and stops when $n$ reaches 0. Counting the rounds gives the number of digits (5, with 0 counted as one digit), and adding the digits gives the digit sum, 15. Any such loop runs once per digit, $O(\log_{10} n)$ times, at most 10 times for an `int`.

Reversing builds a new number by pushing each digit onto the right: `rev = rev * 10 + d`. For 12345, rev goes 5, 54, 543, 5432 and 54321. Zeros at the end of $n$ become leading zeros of the result and vanish, so 1200 reverses to 21.

The step `rev * 10 + d` can overflow. The reversal of 1534236469 would be 9,646,324,351, more than `INT_MAX`. The guard has to run before the step, because after an overflow nothing about the result can be trusted. Write MAX for `INT_MAX`. For whole numbers, with integer division rounding down,

$$
\begin{aligned}
& \text{rev} \cdot 10 + d \le \text{MAX}\\
\iff\ & \text{rev} \cdot 10 \le \text{MAX} - d\\
\iff\ & \text{rev} \le \left\lfloor \frac{\text{MAX} - d}{10} \right\rfloor .
\end{aligned}
$$

So the step is safe exactly when rev is at most `(INT_MAX - d) / 10`, and the code tests the opposite.

```c id="reverse-fn"
/* the digits in reverse order;
   0 when the result would not fit in int */
int reverse(int n)
{
    int rev = 0;
    while (n > 0) {
        int d = n % 10;
        if (rev > (INT_MAX - d) / 10)
            return 0;    /* rev * 10 + d overflows */
        rev = rev * 10 + d;
        n = n / 10;
    }
    return rev;
}
```

For 1534236469, after 9 digits rev is 964,632,435, the last digit is 1, and the limit is $(2147483647 - 1) / 10 = 214{,}748{,}364$, so the function returns 0. The boundary case matters. For 1463847412, rev is exactly 214,748,364 before the last digit 1, which equals the limit, and the result 2,147,483,641 fits. Writing `>=` instead of `>` would wrongly reject it, and only a test that lands exactly on the limit can catch that mistake. Another common form of the same guard rejects the step when rev is larger than `INT_MAX / 10`, or equal to it with $d > 7$, because `INT_MAX` ends in 7.

![Top: reversing 12345, a table with columns n, d and rev: 12345, 5, 5; 1234, 4, 54; 123, 3, 543; 12, 2, 5432; 1, 1, 54321. Bottom: two guard checks at the last digit. For 1534236469, rev is 964,632,435 and the limit for d = 1 is 214,748,364, so rev is larger and the function returns 0. For 1463847412, rev is 214,748,364, equal to the limit, so the step is allowed and the result is 2,147,483,641.](figures/reverse.svg)

*Figure 5. Top: digits move from the right of n to the right of rev. Bottom: the guard compares rev with the limit before the last step.*

> [!DEEPER] Going deeper
> Negative numbers need care. Since C99, division truncates toward zero, so `-123 % 10` is $-3$ and `-123 / 10` is $-12$. A reversal loop written with `while (n != 0)` therefore handles a negative $n$ directly, producing negative digits, and its guard for the low end is `rev < (INT_MIN - d) / 10`. Turning $n$ into $-n$ first fails for `INT_MIN`, whose negation does not fit.

<Quiz id="q6" />

## Casting out nines and trailing zeros {#nines}

Two classic facts follow from looking at numbers digit by digit.

**Digit sums modulo 9.** Since $10 = 9 + 1$, every power of 10 leaves remainder 1 when divided by 9. So $n = \sum d_k 10^k$ leaves the same remainder as $\sum d_k$, its digit sum. For 12345 the digit sum is 15, and both 12345 and 15 leave remainder 6. This is why the divisibility tests for 3 and 9 look at the digit sum. Repeating the digit sum until one digit remains gives the **digital root**: $12345 \to 15 \to 6$. The root of $n > 0$ is $(n - 1) \bmod 9 + 1$, which is 9 for 999; the plain $n \bmod 9$ would give 0 there. **Casting out nines** uses the same fact to check arithmetic by hand: a correct product agrees with the product of its factors modulo 9. For $12345 \cdot 6 = 74070$ the factors leave 6 and 6, and $6 \cdot 6 = 36$ leaves 0; the digits of 74070 add to 18, which also leaves 0, so the product passes. The check cannot see an error that changes the answer by a multiple of 9, such as two swapped digits: 74700 passes too.

**Trailing zeros of $n!$.** Each zero at the end of $n! = 1 \cdot 2 \cdots n$ is a factor $10 = 2 \cdot 5$. Factors 2 are far more common than factors 5, so the count of zeros is the count of factors 5 in $1, 2, \ldots, n$. There are $\lfloor n/5 \rfloor$ multiples of 5, of which $\lfloor n/25 \rfloor$ contribute a second 5, $\lfloor n/125 \rfloor$ a third, and so on. For $25!$ that is $5 + 1 = 6$ zeros, and for $100!$ it is $20 + 4 = 24$. The code divides $n$ by 5 repeatedly and adds each quotient, so it never forms the powers $5^k$, which could overflow. Both functions are in the full program below.

<details><summary>Full program</summary>

```c title="digits.c"
#include <stdio.h>
#include <limits.h>

/* n % 10 is the last digit, n / 10 drops it
   (n >= 0 everywhere in this file) */
int ndigits(int n)
{
    int c = 1;
    while (n >= 10) {
        n = n / 10;
        c++;
    }
    return c;
}

int digit_sum(int n)
{
    int s = 0;
    while (n > 0) {
        s = s + n % 10;
        n = n / 10;
    }
    return s;
}

/* the digits in reverse order;
   0 when the result would not fit in int */
int reverse(int n)
{
    int rev = 0;
    while (n > 0) {
        int d = n % 10;
        if (rev > (INT_MAX - d) / 10)
            return 0;    /* rev * 10 + d overflows */
        rev = rev * 10 + d;
        n = n / 10;
    }
    return rev;
}

/* 10 = 9 + 1: n and its digit sum agree mod 9 */
int digital_root(int n)
{
    return n == 0 ? 0 : (n - 1) % 9 + 1;
}

/* zeros at the end of n! = factors 5 in 1..n */
int trailing_zeros(int n)
{
    int z = 0;
    while (n > 0) {
        n = n / 5;      /* multiples of 5, 25, 125 ... */
        z = z + n;
    }
    return z;
}

int main(void)
{
    printf("12345: %d digits, digit sum %d, reversed %d, root %d\n",
           ndigits(12345), digit_sum(12345), reverse(12345),
           digital_root(12345));
    printf("reverse(1200) = %d\n", reverse(1200));
    printf("reverse(1534236469) = %d\n", reverse(1534236469));
    printf("reverse(1463847412) = %d\n", reverse(1463847412));
    printf("digital_root(999) = %d, digit_sum(999) = %d\n",
           digital_root(999), digit_sum(999));
    printf("zeros at the end of 25! = %d, of 100! = %d\n",
           trailing_zeros(25), trailing_zeros(100));
    return 0;
}
```

```text output-of="digits"
12345: 5 digits, digit sum 15, reversed 54321, root 6
reverse(1200) = 21
reverse(1534236469) = 0
reverse(1463847412) = 2147483641
digital_root(999) = 9, digit_sum(999) = 27
zeros at the end of 25! = 6, of 100! = 24
```

</details>

<Quiz id="q7" />

## The median minimises total distance {#median}

Suppose several friends live on one long street at house numbers 1, 10, 2, 9 and 7, and they want to meet at the house that makes the total walking distance $\sum_i |a_i - t|$ smallest. The answer is the **median**, the middle value of the sorted list, and the reason is a pairing argument.

Sort the points: 1, 2, 7, 9, 10. Pair the smallest with the largest, 1 with 10. For any target $t$ between them, their two distances add up to $10 - 1 = 9$, and outside that range the sum is larger. The next pair, 2 and 9, also costs its fixed minimum, 7, for any $t$ between 2 and 9. These ranges are nested, and the middle point 7 lies inside all of them, so it gives every pair its minimum at once. The total is $6 + 5 + 0 + 2 + 3 = 16$.

![A number line from 1 to 10 with the five points 1, 2, 7, 9 and 10 marked. Above each target from 1 to 10 a bar shows the total distance: 24, 21, 20, 19, 18, 17, 16, 17, 18 and 21. The bar at 7, the median, is the shortest and highlighted. A dashed marker at 5.8 shows the mean.](figures/median.svg)

*Figure 6. Total distance for every target. The minimum, 16, is at the median 7; the mean 5.8 is a worse place to meet.*

The mean is a tempting wrong answer. Here it is $29/5 = 5.8$, and the nearest whole target, 6, costs 17. With an even number of points any target between the two middle values is optimal: for 1, 2, 9 and 10, every target from 2 to 9 costs 16.

```c id="median-fn"
/* total distance of all points to the target */
int total(const int a[], int n, int target)
{
    int i, s = 0;
    for (i = 0; i < n; i++)
        if (a[i] > target)
            s = s + a[i] - target;
        else
            s = s + target - a[i];
    return s;
}

/* the median (middle of the sorted order)
   minimises the total distance */
int meeting_cost(int a[], int n)
{
    sort(a, n);
    return total(a, n, a[n / 2]);
}
```

Sorting costs $O(n \log n)$ and the final sum $O(n)$. [Quickselect](/quick-sort#quickselect) finds the middle element in expected $O(n)$ time without sorting everything.

<details><summary>Full program</summary>

```c title="median.c"
#include <stdio.h>

/* insertion sort (small arrays) */
void sort(int a[], int n)
{
    int i, j, key;
    for (i = 1; i < n; i++) {
        key = a[i];
        for (j = i - 1; j >= 0 && a[j] > key; j--)
            a[j + 1] = a[j];
        a[j + 1] = key;
    }
}

/* total distance of all points to the target */
int total(const int a[], int n, int target)
{
    int i, s = 0;
    for (i = 0; i < n; i++)
        if (a[i] > target)
            s = s + a[i] - target;
        else
            s = s + target - a[i];
    return s;
}

/* the median (middle of the sorted order)
   minimises the total distance */
int meeting_cost(int a[], int n)
{
    sort(a, n);
    return total(a, n, a[n / 2]);
}

int main(void)
{
    int a[] = {1, 10, 2, 9, 7};
    int b[] = {1, 2, 9, 10};
    int n = 5, i, target;
    printf("meeting cost = %d\n", meeting_cost(a, n));
    printf("sorted:");
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf(", median a[%d] = %d\n", n / 2, a[n / 2]);
    for (target = 1; target <= 10; target++)
        printf("target %2d: total %d\n", target, total(a, n, target));
    printf("even n [1 2 9 10]: target 2 -> %d, 5 -> %d, 9 -> %d\n",
           total(b, 4, 2), total(b, 4, 5), total(b, 4, 9));
    return 0;
}
```

```text output-of="median"
meeting cost = 16
sorted: 1 2 7 9 10, median a[2] = 7
target  1: total 24
target  2: total 21
target  3: total 20
target  4: total 19
target  5: total 18
target  6: total 17
target  7: total 16
target  8: total 17
target  9: total 18
target 10: total 21
even n [1 2 9 10]: target 2 -> 16, 5 -> 16, 9 -> 16
```

</details>

> [!DEEPER] Going deeper
> The mean has its own optimality: it minimises the sum of squared distances $\sum_i (a_i - t)^2$, whose derivative $-2\sum_i (a_i - t)$ is zero exactly at the mean. Which centre is right depends on how the cost grows with distance. In two dimensions with grid (Manhattan) distance $|x - x'| + |y - y'|$, the two coordinates separate, so the best point takes the median of the $x$ values and the median of the $y$ values independently.

<Quiz id="q8" />

## Interview questions {#interview}

**How do you compute $\binom{n}{r} \bmod p$ for a prime $p$?** Use $\binom{n}{r} = n! / (r! \, (n-r)!)$ and replace both divisions by multiplications with inverses. Precompute $k! \bmod p$ for every $k$ up to $n$ in one pass, find the inverse of $n!$ with one fast power, and walk down with $(k-1)!^{-1} = k \cdot k!^{-1}$. After $O(n)$ preparation each query costs $O(1)$. For $\binom{5}{2} \bmod 7$: $5! = 120 \equiv 1$, the inverse of $2! = 2$ is 4, and the inverse of $3! = 6$ is 6, so the answer is $1 \cdot 4 \cdot 6 = 24 \equiv 3$, which matches $10 \bmod 7$. The method needs $n < p$, since otherwise $n!$ is a multiple of $p$ and has no inverse.

**How do you add two `int` values safely?** Test before adding: for $b > 0$ the sum overflows exactly when $a > \texttt{INT\_MAX} - b$, and for $b < 0$ exactly when $a < \texttt{INT\_MIN} - b$. Neither test can overflow itself. The same idea gave the digit guard, with a multiplication by 10 in place of the addition.

**What changes if the modulus is not prime?** Addition, subtraction and multiplication work exactly as before. Division does not: $a$ has an inverse only when $\gcd(a, m) = 1$, Fermat's theorem no longer applies, and extended Euclid takes its place.

**Why not test every number up to $n$ by trial division?** That costs up to $\sqrt{k}$ divisions for each $k$, so at most about $\tfrac{2}{3} n\sqrt{n}$ in total, while the sieve needs $O(n \log \log n)$. Composites stop at their smallest factor, so the primes dominate and the real count is closer to $n\sqrt{n}/\ln n$. For $n = 1{,}000{,}000$ the bound is about 665 million divisions and the real count is 67,740,404, still about 32 times the sieve's 2,122,048 writes.

## Choosing the right tool {#toolbox}

| Tool | Question it answers | Cost | Trap |
|---|---|---|---|
| Euclid | common factor, reduced fraction, lcm | $O(\log \min(a,b))$ | lcm: divide before multiplying |
| Trial division | is this one number prime | $O(\sqrt{n})$ | loop while $d^2 \le n$, and watch overflow |
| Sieve | all primes up to $n$ | $O(n \log \log n)$ | start at $p^2$, stop when $p^2 > n$ |
| Modular arithmetic | keep huge answers small | $O(1)$ per operation | negative `%`, widen before multiplying |
| Fast power | $a^n$ for huge $n$, inverses modulo a prime | $O(\log n)$ | multiply $r$ only on 1 bits, square every round |
| Digit loop | count, sum or reverse digits | $O(\log_{10} n)$ | guard before `rev * 10 + d` |
| Median | smallest total distance on a line | $O(n \log n)$, or $O(n)$ expected | the mean is a different answer |

**Problem.** Compute $2^{100} \bmod 13$ by hand, using Fermat's little theorem to shrink the exponent first, and check it against the number of rounds fast power would need without that shortcut.

> [!SOLUTION] Show solution
>
> 1. 13 is prime and does not divide 2, so Fermat gives $2^{12} \equiv 1 \pmod{13}$.
> 2. Divide the exponent by 12:
>
>    $$
>    100 = 8 \cdot 12 + 4.
>    $$
>
> 3. Replace each $2^{12}$ by 1:
>
>    $$
>    \begin{aligned}
>    2^{100} &= (2^{12})^{8} \cdot 2^{4}\\
>    &\equiv 1 \cdot 16 \equiv 3 \pmod{13}.
>    \end{aligned}
>    $$
>
> 4. Without the shortcut, fast power runs once per bit of 100, which is $1100100$ in binary: 7 rounds, with a multiplication of $r$ on each of the 3 one bits. Either way the answer is 3.

The next chapters apply these tools to interview problems: checking whether a number reads the same backwards without a string, summing digits down to one digit, finding perfect numbers through divisor pairs, and reversing digits under the overflow guard.

## Practice {#practice}

> [!NOTE] Practice
> - [Is the number a palindrome?](/math-and-number-theory-problems-1#lc9); [Add the digits down to one digit](/math-and-number-theory-problems-1#lc258); [Add two ints, or report overflow](/math-and-number-theory-problems-1#lc2235)
> - [Does n equal its divisor sum?](/math-and-number-theory-problems-2#lc507); [Only the factors 2, 3 and 5](/math-and-number-theory-problems-2#lc263)
> - [Reverse the digits of an int](/math-and-number-theory-problems-3#lc7); [x to the power n by squaring](/math-and-number-theory-problems-3#lc50)
> - Harder: [Primes below a limit with a sieve](/math-and-number-theory-problems-4#lc204); [Levelling by raising all but one](/math-and-number-theory-problems-5#lc453); [How far apart are the hands?](/math-and-number-theory-problems-6#lc1344); [Can One Pair Grow into Another?](/math-and-number-theory-problems-7#lc780); [Most Points on One Straight Line](/math-and-number-theory-problems-8#lc149); [The Best Meeting Cell on a Grid](/math-and-number-theory-problems-9#lc296)
