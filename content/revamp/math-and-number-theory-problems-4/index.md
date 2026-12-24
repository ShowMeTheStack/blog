---
title: "Math and Number Theory, Round 2, 4: Counting Primes with a Sieve and Toggling Lamps and Perfect Squares"
slug: "math-and-number-theory-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two number problems solved without testing every number: counting the primes below a limit with a sieve, and counting the lamps left on after a series of toggles, which turns out to be a square root."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 192
teaches: [lc204-count-primes, lc319-bulb-switcher]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-3]
merged_from: []
---

The chapter on [math and number theory](/math-and-number-theory) showed that many problems about whole numbers are solved by a property of the numbers themselves. Two of its tools are used here: the [sieve of Eratosthenes](/math-and-number-theory#sieve), which crosses out multiples instead of testing every number, and the [overflow rules for `int`](/math-and-number-theory#overflow), which tell us when a product such as `mid * mid` is unsafe. The two problems of this chapter are counting the primes below a limit and counting the lamps that stay on after a long series of toggles. The first uses the sieve directly. In the second, a short experiment on small inputs shows that the answer is a square root, and the code only has to compute that square root safely.

## How to recognise this pattern {#recognise}

Several signs in a problem statement point to the math and number theory pattern.

- The question asks how many numbers below $n$ have some property, and $n$ is in the millions. A sieve, which does a little work per number, beats testing each number separately.
- The question counts or lists the divisors, multiples or factors of a number. Divisors come in pairs $d$ and $k / d$, so only the range up to $\sqrt{k}$ needs to be looked at.
- Some operation is applied "for every multiple", such as toggling every $r$-th item. Then the number of times an item is touched equals its number of divisors.
- The input is huge, as large as the biggest `int`, yet a loop over it would be far too slow. Simulating small cases by hand or by program and looking for a pattern often reveals a formula.
- The answer is constant over a whole range of inputs and jumps at special values such as perfect squares. That points to a formula with a square root in it.
- Sums or products may overflow `int`. Compare with division instead, for example `mid <= n / mid` in place of `mid * mid <= n`.

When the answer depends on the order of the elements, as in arrays, two pointers or dynamic programming, another pattern is the better guess.

The chapter solves the problems in this order: counting primes with a sieve, then counting the lamps that remain on.

## Primes below a limit with a sieve {#lc204}

Practise it on LeetCode: 204. Count Primes.

Given a whole number $n$ with $0 \le n \le 5\,000\,000$, count the prime numbers that are strictly less than $n$. A prime is a number above 1 whose only divisors are 1 and itself.

Our example is $n = 30$. The primes below 30 are 2, 3, 5, 7, 11, 13, 17, 19, 23 and 29, so the answer is 10. The number 30 itself is not below 30 and is not prime anyway. For $n = 5$ the answer is 2, because 2 and 3 are below 5 and 5 is not.

### Brute force {#lc204-brute}

The direct method takes every number $k$ from 2 up to $n - 1$ and tries every divisor $d$ from 2 up to $k - 1$. The number $k$ is prime when no divisor works. A composite number stops early, at its smallest factor, but a prime needs $k - 2$ divisions before the loop can say that it is prime. For $n = 30$ the program makes 134 divisions. For $n = 1000$ it makes 78021 divisions, and the primes alone account for most of them. The cost grows roughly like $n^2 / (2 \ln n)$, which for $n = 5\,000\,000$ means hundreds of billions of divisions.

A first improvement stops each test at $\sqrt{k}$, because a composite number has a divisor of at most $\sqrt{k}$. That brings the cost to about $n \sqrt{n}$, which is still about $10^{10}$ divisions for the largest $n$ and too slow.

<details><summary>Brute force program</summary>

```c title="count_primes_brute.c"
#include <stdio.h>

/* Brute force: for every k below n, try every
   divisor d from 2 to k - 1. */
int count_primes_brute(int n)
{
    int k, d, count = 0;
    for (k = 2; k < n; k++) {
        int prime = 1;
        for (d = 2; d < k; d++)
            if (k % d == 0) {
                prime = 0;
                break;
            }
        count += prime;
    }
    return count;
}

int main(void)
{
    printf("primes below 30: %d\n",
           count_primes_brute(30));
    return 0;
}
```

```text output-of="count_primes_brute.c"
primes below 30: 10
```

</details>

### The key observation {#lc204-idea}

Asking of each number whether it has a divisor repeats a great deal of work. The sieve turns the question around. Each prime crosses out its own multiples, and whatever is never crossed out is prime.

Two observations make the sieve cheap.

1. A prime $p$ can start crossing out at $p \cdot p$. The multiples $2p, 3p, \dots, (p - 1)p$ each have a prime factor smaller than $p$, so a smaller prime has already crossed them out.
2. Only primes $p$ with $p \cdot p < n$ have anything to cross out, since the first number to cross out, $p \cdot p$, must be below $n$.

In the loop a number that has not been crossed out when the loop reaches it is prime, because every smaller prime has already had its turn. That number is counted, and then its multiples are crossed out.

### The solution in C {#lc204-code}

The function keeps one flag per number below $n$ in an array called `composite`. The call to `calloc` allocates $n$ bytes and sets them all to zero, which means that nothing is crossed out yet. For $n$ below 3 the answer is 0 and the function returns before allocating anything. The loop visits `i` from 2 to $n - 1$. A flag that is already set means that `i` is composite, so the loop skips it with `continue`. Otherwise `i` has survived and is prime, so `count` goes up by one. The guard `i <= (n - 1) / i` is the test `i * i < n` written with a division, so the product is never computed and cannot overflow. When the guard holds, the inner loop starts at `i * i` and sets every `i`-th flag after it. At the end `free` returns the memory.

```c id="lc204-core"
int count_primes(int n)
{
    char *composite;
    int i, j, count = 0;
    if (n < 3)
        return 0;
    composite = (char *)calloc((size_t)n, 1);
    if (composite == NULL)
        return -1;
    for (i = 2; i < n; i++) {
        if (composite[i])
            continue;
        count++;
        if (i <= (n - 1) / i)       /* i * i < n */
            for (j = i * i; j < n; j += i)
                composite[j] = 1;
    }
    free(composite);
    return count;
}
```

<details><summary>Full program</summary>

```c title="count_primes.c"
#include <stdio.h>
#include <stdlib.h>

/* Counts the primes below n (2, 3, 5, 7, ... that are
   less than n) with a sieve. For n up to 5000000. */
int count_primes(int n)
{
    char *composite;
    int i, j, count = 0;
    if (n < 3)
        return 0;
    composite = (char *)calloc((size_t)n, 1);
    if (composite == NULL)
        return -1;
    for (i = 2; i < n; i++) {
        if (composite[i])
            continue;
        count++;
        if (i <= (n - 1) / i)       /* i * i < n */
            for (j = i * i; j < n; j += i)
                composite[j] = 1;
    }
    free(composite);
    return count;
}

int main(void)
{
    printf("primes below 30: %d\n", count_primes(30));
    printf("primes below 1000000: %d\n",
           count_primes(1000000));
    return 0;
}
```

</details>

```text id="lc204-out" output-of="count_primes.c"
primes below 30: 10
primes below 1000000: 78498
```

<SeeLink src="verify/see/count_primes.c" output="lc204-out" label="Step through this in See" />

### Trace on our example {#lc204-trace}

The trace below prints one line for each `i`. For $i = 2$ the number 2 is prime, so the count becomes 1 and the multiples 4, 6, 8, up to 28 are crossed out: 13 writes. For $i = 3$ the count becomes 2 and the loop starts at 9, because 6 was already crossed out by 2. It writes 9, 12, 15, 18, 21, 24 and 27, which is 7 writes, and the numbers 12, 18 and 24 were already crossed out by 2, so those three writes change nothing. For $i = 4$ the flag is set, so 4 is skipped.

For $i = 5$ the count becomes 3 and the loop starts at 25, which is the only multiple of 5 that is below 30 and not a multiple of 2 or 3. The next numbers, 6, 8, 9 and 10, are skipped because they are crossed out. For $i = 7$ the count becomes 4, but the guard fails because $7 \cdot 7 = 49$ is not below 30, so nothing is crossed out. From here on every surviving number only increases the count: 11, 13, 17, 19, 23 and 29 bring it to 10. The whole run made 21 writes: 13 for the prime 2, 7 for the prime 3 and 1 for the prime 5.

<details><summary>Trace of the run</summary>

```text id="lc204-trace" output-of="count_primes_trace.c"
i=2 prime, count=1, cross out from 4 step 2: 4 6 8 10 12 14 16 18 20 22 24 26 28
i=3 prime, count=2, cross out from 9 step 3: 9 12(again) 15 18(again) 21 24(again) 27
i=4 composite, skip
i=5 prime, count=3, cross out from 25 step 5: 25
i=6 composite, skip
i=7 prime, count=4, 7 * 7 >= 30 so nothing to cross out
i=8 composite, skip
i=9 composite, skip
i=10 composite, skip
i=11 prime, count=5, 11 * 11 >= 30 so nothing to cross out
i=12 composite, skip
i=13 prime, count=6, 13 * 13 >= 30 so nothing to cross out
i=14 composite, skip
i=15 composite, skip
i=16 composite, skip
i=17 prime, count=7, 17 * 17 >= 30 so nothing to cross out
i=18 composite, skip
i=19 prime, count=8, 19 * 19 >= 30 so nothing to cross out
i=20 composite, skip
i=21 composite, skip
i=22 composite, skip
i=23 prime, count=9, 23 * 23 >= 30 so nothing to cross out
i=24 composite, skip
i=25 composite, skip
i=26 composite, skip
i=27 composite, skip
i=28 composite, skip
i=29 prime, count=10, 29 * 29 >= 30 so nothing to cross out
count=10, inner writes=21 (of which 3 already crossed)
```

</details>

### Cost and edge cases {#lc204-cost}

The prime $p$ crosses out about $n / p$ numbers, so the total work is
$$n\left(\frac12 + \frac13 + \frac15 + \frac17 + \cdots\right),$$
where the sum runs over the primes $p$ with $p \cdot p < n$. This sum grows like $\ln \ln n$, an extremely slow function. For $n = 5\,000\,000$ the program makes about 11 million writes, which is about 2.2 per number. The running time is therefore $O(n \log \log n)$, nearly linear. The extra space is one byte per number, $O(n)$, which is about 5 MB for the largest $n$. The sieve buys speed with memory: the brute force uses $O(1)$ space but takes hundreds of billions of steps.

In `j += i` the variable `j` can pass $n$ by at most `i`, so it stays below $2n$ and cannot overflow for $n \le 5\,000\,000$.

Edge cases:

- $n = 0$ and $n = 1$: there are no primes, and the guard `n < 3` returns 0. The numbers 0 and 1 are not prime, which is why the loop starts at 2.
- $n = 2$: the number 2 is not below 2, so the answer is 0.
- $n = 3$ gives 1 and $n = 5$ gives 2. The word "strictly" matters: $n = 998$ gives 168, one more than $n = 997$ gives, because the prime 997 is below 998 but not below 997.
- $n$ itself is never counted, so the array needs $n$ cells and index $n$ is never used.
- A failed `calloc` returns `NULL`, which the function reports as $-1$.

> [!NOTE] Interview corner
> **What to say aloud.** "Testing each number by trial division costs about $n \sqrt{n}$. Instead I let each prime cross out its multiples, starting at $p^2$, for $O(n \log \log n)$ time. I allocate $n$ zeroed flags, count a number when its flag is still zero, and cross out only for primes with $p^2 < n$. The limit is strictly less than $n$, so index $n$ is never used."
>
> **Usual follow-ups.** Counting primes up to and including $n$ needs $n + 1$ cells and the test `i <= n`. If memory is tight, keep one bit per number, or only the odd numbers, or sieve in blocks with the primes up to $\sqrt{n}$ found first. Listing the primes means saving `i` where the code does `count++`. To store the smallest prime factor of every number, write `i` into a cell the first time it is crossed out, which then allows factorising any number quickly. A single number is tested by trial division up to its square root, since a sieve would be a waste.
>
> **Classic mistakes.** Counting $n$ itself; starting the inner loop at `2 * i`, which still works and takes $O(n \log n)$; computing `i * i` in an `int` for a large $n$; treating 0 and 1 as prime; skipping the guard for small $n$; and forgetting to `free`.

<Quiz id="q1" />

<Quiz id="q2" />

## Lamps still on after every round {#lc319}

Practise it on LeetCode: 319. Bulb Switcher.

There are $n$ lamps in a row, numbered 1 to $n$, and all of them are off. In round 1 you flip every lamp, so on becomes off and off becomes on. In round 2 you flip every second lamp, which are lamps 2, 4, 6 and so on. In round $r$ you flip lamps $r$, $2r$, $3r$ and so on. After round $n$, how many lamps are on? Here $0 \le n \le 2\,147\,483\,647$, the range of a C `int`.

Our example is $n = 10$. The lamps that end up on are 1, 4 and 9, so the answer is 3.

### Brute force {#lc319-brute}

The brute force really flips. For each round $r$ from 1 to $n$ it flips lamps $r$, $2r$, $3r$ and so on up to $n$, and afterwards it counts the lamps that are on. Round $r$ makes about $n / r$ flips, so all rounds together make $n/1 + n/2 + \dots + n/n$ flips, which is about $n \ln n$. That is fine for $n = 5000$, where the program keeps one flag per lamp. For $n = 2\,147\,483\,647$ it would need an array of about two gigabytes and tens of billions of flips.

<details><summary>Brute force program</summary>

```c title="lamps_on_brute.c"
#include <stdio.h>

/* Brute force: really flip. Round r flips lamps
   r, 2r, 3r, ... up to n; then count the lamps on. */
int lamps_on_brute(int n)
{
    char lamp[5001];
    int r, k, on = 0;
    for (k = 1; k <= n; k++)
        lamp[k] = 0;
    for (r = 1; r <= n; r++)
        for (k = r; k <= n; k += r)
            lamp[k] = !lamp[k];
    for (k = 1; k <= n; k++)
        on += lamp[k];
    return on;
}

int main(void)
{
    printf("n = 10: %d lamps on\n",
           lamps_on_brute(10));
    return 0;
}
```

```text output-of="lamps_on_brute.c"
n = 10: 3 lamps on
```

</details>

### The key observation {#lc319-idea}

Lamp $k$ is flipped once in every round $r$ that divides $k$, so it is flipped exactly as many times as $k$ has divisors. A lamp that starts off is on at the end exactly when it was flipped an odd number of times, so lamp $k$ ends on exactly when $k$ has an odd number of divisors.

Divisors come in pairs. For each divisor $d$ of $k$ the number $k / d$ is also a divisor. Lamp 12 has the pairs 1 and 12, 2 and 6, 3 and 4, which makes six divisors, an even number, so lamp 12 ends off. Lamp 9 has the pairs 1 and 9 and then 3 and 3. The pair 3 and 3 is a single divisor, so lamp 9 has three divisors and ends on. A pair $d$ and $k / d$ contributes two divisors unless $d = k / d$, and that happens exactly when $k = d \cdot d$, a perfect square. So the lamps that end on are exactly the perfect squares 1, 4, 9, 16 and so on that are at most $n$.

The answer is the number of perfect squares in the range 1 to $n$. The squares are $1^2, 2^2, \dots, m^2$ where $m$ is the largest number with $m^2 \le n$, so the answer is $\lfloor \sqrt{n} \rfloor$.

### The solution in C {#lc319-code}

What remains is to compute $\lfloor \sqrt{n} \rfloor$ for an `int` without floating point and without overflow. The function uses a [binary search](/binary-search) for the largest `mid` with `mid * mid <= n`. The test is written as `mid <= n / mid`, which is the same condition for a positive `mid`, but no product is formed. For $n$ near the largest `int` a product such as `46341 * 46341` would not fit in an `int`.

The invariant is that the answer lies in `lo..hi`. Because `lo = mid` is used when the test passes, `mid` must be rounded up. With the usual rounding down, `mid` could equal `lo` and the loop would never move. The expression `lo + (hi - lo) / 2 + (hi - lo) % 2` is "round up" written without the `+ 1` that would overflow when `hi - lo` is $2^{31} - 1$. When `hi > lo`, `mid` is at least 1, so the division by `mid` is safe. For $n = 0$ the loop is skipped and the function returns 0. The loop condition is `lo < hi` and the function returns `lo`.

```c title="lamps_on.c"
#include <stdio.h>

/* n lamps, all off. Round r (r = 1, 2, ..., n)
   flips every r-th lamp. Returns how many lamps
   are on after round n: floor(sqrt(n)). */
int lamps_on(int n)
{
    int lo = 0, hi = n, mid;     /* answer is in lo..hi */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2 + (hi - lo) % 2;
        if (mid <= n / mid)         /* mid * mid <= n */
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

int main(void)
{
    printf("n = 10: %d lamps on\n", lamps_on(10));
    printf("n = 2147483647: %d lamps on\n",
           lamps_on(2147483647));
    return 0;
}
```

```text id="lc319-out" output-of="lamps_on.c"
n = 10: 3 lamps on
n = 2147483647: 46340 lamps on
```

<SeeLink src="verify/see/lamps_on.c" output="lc319-out" label="Step through this in See" />

### Trace on our example {#lc319-trace}

The trace starts with the experiment that revealed the pattern. Each row shows the ten lamps after one round. After round 1 all lamps are on. Round 2 turns off lamps 2, 4, 6, 8 and 10. Round 3 flips lamps 3, 6 and 9. After round 10 only lamps 1, 4 and 9 are on. The second part of the trace lists the divisor counts. Lamp 1 has one divisor, lamp 4 has three and lamp 9 has three, and these are the odd counts. Lamps 2, 3, 5 and 7 have two divisors each, and lamps 6, 8 and 10 have four, so all of them are off.

The binary search for $\lfloor \sqrt{10} \rfloor$ starts with `lo` equal to 0 and `hi` equal to 10. In round 1 `mid` is 5 and $10 / 5$ is 2, so the test $5 \le 2$ fails and `hi` becomes 4. In round 2 `mid` is 2 and $10 / 2$ is 5, so $2 \le 5$ holds and `lo` becomes 2. In round 3 `mid` is 3 and $10 / 3$ is 3, so $3 \le 3$ holds and `lo` becomes 3. In round 4 `mid` is 4 and $10 / 4$ is 2, so the test fails and `hi` becomes 3. Now `lo` and `hi` are both 3 and the answer is 3, which agrees with the lamps.

<details><summary>Trace of the run</summary>

```text id="lc319-trace" output-of="lamps_on_trace.c"
round  lamps 1..10 (1 = on)
    1  1 1 1 1 1 1 1 1 1 1 
    2  1 0 1 0 1 0 1 0 1 0 
    3  1 0 0 0 1 1 1 0 0 0 
    4  1 0 0 1 1 1 1 1 0 0 
    5  1 0 0 1 0 1 1 1 0 1 
    6  1 0 0 1 0 0 1 1 0 1 
    7  1 0 0 1 0 0 0 1 0 1 
    8  1 0 0 1 0 0 0 0 0 1 
    9  1 0 0 1 0 0 0 0 1 1 
   10  1 0 0 1 0 0 0 0 1 0 
lamp  1: 1 divisors, flipped 1 times, ON
lamp  2: 2 divisors, flipped 2 times, off
lamp  3: 2 divisors, flipped 2 times, off
lamp  4: 3 divisors, flipped 3 times, ON
lamp  5: 2 divisors, flipped 2 times, off
lamp  6: 4 divisors, flipped 4 times, off
lamp  7: 2 divisors, flipped 2 times, off
lamp  8: 4 divisors, flipped 4 times, off
lamp  9: 3 divisors, flipped 3 times, ON
lamp 10: 4 divisors, flipped 4 times, off
on = 3
binary search for floor(sqrt(10)): lo=0 hi=10
mid=5, n/mid=2, mid<=n/mid is 0 -> lo=0 hi=4
mid=2, n/mid=5, mid<=n/mid is 1 -> lo=2 hi=4
mid=3, n/mid=3, mid<=n/mid is 1 -> lo=3 hi=4
mid=4, n/mid=2, mid<=n/mid is 0 -> lo=3 hi=3
answer 3
```

</details>

### Cost and edge cases {#lc319-cost}

Each round of the search halves `hi - lo`, so starting from $2^{31}$ the range goes through $2^{30}, 2^{29}, \dots, 1$ and the loop makes about 31 rounds. In general the time is $O(\log n)$ and the space is $O(1)$. The brute force takes $O(n \log n)$ time and $O(n)$ space. For the largest `int`, $n = 2\,147\,483\,647$, the answer is 46340, because $46340^2 = 2\,147\,395\,600$ is at most $n$ while $46341^2 = 2\,147\,488\,281$ is more than the largest `int`. That second square does not fit in an `int`, which is the reason for dividing.

Edge cases:

- $n = 0$: no lamps, so the answer is 0, and the loop does not run.
- $n = 1$: the single lamp is flipped once, so it is on and the answer is 1. The values $n = 2$ and $n = 3$ also give 1.
- $n = 4$ gives 2, $n = 9$ gives 3 and $n = 16$ gives 4. The answer jumps exactly at the perfect squares, and $n = 15$ still gives 3.
- Largest `int`: the search must not form `mid * mid` and must not compute `hi - lo + 1`, since either one overflows.

> [!NOTE] Interview corner
> **What to say aloud.** "Lamp $k$ is flipped once for each divisor of $k$. Divisors pair up as $d$ and $k / d$, so the count is odd only when $d = k / d$, which means $k$ is a perfect square. The answer is $\lfloor \sqrt{n} \rfloor$. I first simulated $n$ up to 10, saw the lamps 1, 4 and 9 and then proved it with the divisor pairs. I compute the root by binary search with `mid <= n / mid` so that nothing overflows."
>
> **Usual follow-ups.** Why not simulate: $n$ goes up to $2^{31}$. If the lamps start on, the answer is $n - \lfloor \sqrt{n} \rfloor$. If only the rounds up to some $m$ are done, the question becomes how many divisors of each lamp are at most $m$, and the answer is no longer about squares. The fact that only squares have an odd number of divisors is itself a classic question. Computing the root with `sqrt` from `math.h` and a cast works for an `int`, and the justification is that a `double` represents every `int` exactly. Integer Newton iteration is another exact way.
>
> **Classic mistakes.** Computing `mid * mid` in an `int`; writing the rounded-up midpoint as `lo + (hi - lo + 1) / 2`, which overflows when the range has $2^{31}$ elements and makes the loop run forever; rounding the root instead of flooring it, since $\sqrt{10}$ is about 3.16 and the answer is 3; and forgetting $n = 0$ and $n = 1$.

<Quiz id="q3" />

<Quiz id="q4" />

## Two ways around testing every number {#ideas}

Both problems avoid the obvious loop. The sieve counts primes by letting every prime cross out its multiples, which takes $O(n \log \log n)$ steps instead of $n \sqrt{n}$, and it starts each prime at its square so that no number is crossed out by a prime larger than its smallest prime factor. The lamp problem is a count of divisors in disguise. Pairing the divisors of $k$ shows that only squares have an odd number of them, and the count of squares up to $n$ is a square root computed with a safe binary search.

As a last exercise, count the numbers below $n$ that have exactly three divisors. Try the numbers 4, 9 and 25 and find what they have in common, then use a sieve to count them for $n = 100$. Check the result against the primes below 10.

<Quiz id="q5" />
