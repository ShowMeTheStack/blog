---
title: "Bit Manipulation, Round 2, 4: Fewest Power-of-Two Steps to Zero"
slug: "bit-manipulation-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to get a number down to 0 with the fewest additions and subtractions of powers of two. A lone one in the binary form costs one step, a run of ones costs two, and a short loop over the bits finds the answer."
tags: [data-structures, algorithms, interview-problems, bit-manipulation, c]
series: "Data Structures and Algorithms"
series_order: 320
teaches: [lc2571-minimum-operations-to-reduce-an-integer-to-0]
mentions: [power-of-two-test]
prerequisites: [bit-manipulation, bit-manipulation-problems-3]
merged_from: []
---

The chapters on [bit manipulation](/bit-manipulation) and its practice problems ([the first set](/bit-manipulation-problems-1), [the second](/bit-manipulation-problems-2) and [the third](/bit-manipulation-problems-3)) used bits in two ways: reading them with `n & p`, `n & (n - 1)` and XOR, and rebuilding arithmetic from them. This chapter adds one more idea from the section on [subtracting 1](/bit-manipulation#lowest-set-bit). Adding a power of two to a number whose bit at that power is already 1 produces a carry, and the carry turns a whole run of ones into zeros and puts a single one just above the run. The one problem below is about using that carry on purpose.

## How to recognise this pattern {#recognise}

A problem is probably a bit manipulation problem when most of these signals appear.

1. The operations are about powers of two: add or subtract $2^k$, flip a bit, count the ones, test parity, combine with XOR, or choose a subset of a small set.
2. The answer depends on the binary form of the number, such as its runs of ones, its lowest set bit or its carries, and hardly at all on its size.
3. The number is small enough to think about one bit at a time (17 bits for a value up to 100000), but an exhaustive search over all values looks expensive.

The usual tools are `n & p` to test one bit, `p << 1` to move to the next power, `n & (n - 1)` to clear the lowest one, `n & -n` to isolate it, XOR to cancel equal pairs, and a carry to merge a run of ones into one one.

Some problems look similar and belong elsewhere. Sums of decimal digits are handled digit by digit in base 10, a target reached by adding arbitrary coin values is a coin-change problem, and a fewest-steps question whose step is not a power of two is a search over values.

The roadmap is short: one problem, in which a search over numbers turns into a loop over bits.

## Fewest power-of-2 steps to 0 {#lc2571}

Practise it on LeetCode: 2571. Minimum Operations to Reduce an Integer to 0.

You are given a positive integer $n$, at most 100000. One step either adds a power of two to the current number or subtracts a power of two from it, and the powers allowed are 1, 2, 4, 8, 16 and so on. What is the fewest number of steps that turn $n$ into 0?

Take $n = 39$, which is `100111` in binary, or $32 + 4 + 2 + 1$. Subtracting each power in turn takes 4 steps: removing 32, 4, 2 and 1 in turn leaves 7, 3, 1 and 0. A better game is 39 + 1 = 40, then 40 - 8 = 32, then 32 - 32 = 0, which is 3 steps. The first step adds 1 to a number that ends in three ones, and the carry clears all three at once.

Smaller cases show the same effect. For 5 (`101`) the answer is 2 and nothing can be merged. For 3 (`11`) it is 2 either way, since 3 - 1 = 2 and 2 - 2 = 0, or 3 + 1 = 4 and 4 - 4 = 0. For 7 (`111`) subtracting 1, 2 and 4 takes 3 steps, while 7 + 1 = 8 and 8 - 8 = 0 takes 2.

### Brute force {#lc2571-brute}

The question asks for a shortest sequence of moves, which suggests a search. Treat every number as a vertex and every addition or subtraction of a power of two as an edge between two numbers. The answer for $n$ is the length of the shortest path from $n$ to 0, and breadth-first search finds shortest paths. A step can be undone by the opposite step, so the distance from $n$ to 0 equals the distance from 0 to $n$. The program therefore runs one search from 0 and records the distance of every number it reaches, so that all answers are available after a single pass.

The search cannot visit all integers, so it needs a limit. A best path for $n$ never climbs above twice the highest power of two in $n$, which means the numbers up to about $4n$ are enough. For $n = 100000$ that is a few hundred thousand numbers, and each has about forty neighbours, because a number up to $4n$ has an add edge and a subtract edge for each of the 19 powers of two that matter. The time is $\Theta(n \log n)$ and the memory is $\Theta(n)$. This is correct, and it is useful later as a reference that the faster method can be compared against, but it explains nothing about why the answer is what it is. For a 32-bit $n$ it would need billions of table entries.

<details><summary>Brute force program</summary>

```c title="fewest_steps_brute.c"
#include <stdio.h>

/* Brute force: try every sequence of steps, shortest first.
   The numbers 0..LIMIT are the vertices of a graph, every
   add or subtract of a power of 2 is an edge, and the
   answer for n is the length of the shortest path from n
   to 0. One breadth-first search from 0 (the steps are
   reversible, so the distance is the same both ways)
   fills the table for every n up to LIMIT at once. Valid
   for n up to LIMIT / 4: a best path never climbs above
   twice the highest power of 2 in n. */

#define LIMIT (1 << 22)

static int dist[LIMIT + 1];
static int queue[LIMIT + 1];
static int filled;

static void fill(void)
{
    int head = 0, tail = 0, v, p, w;
    for (v = 0; v <= LIMIT; v++)
        dist[v] = -1;
    dist[0] = 0;
    queue[tail++] = 0;
    while (head < tail) {
        v = queue[head++];
        for (p = 1; p <= LIMIT; p <<= 1) {
            w = v + p;
            if (w <= LIMIT && dist[w] < 0) {
                dist[w] = dist[v] + 1;
                queue[tail++] = w;
            }
            w = v - p;
            if (w >= 0 && dist[w] < 0) {
                dist[w] = dist[v] + 1;
                queue[tail++] = w;
            }
        }
    }
    filled = 1;
}

int fewest_steps_brute(int n)
{
    if (!filled)
        fill();
    return dist[n];
}

int main(void)
{
    int n = 39;
    printf("%d needs %d steps\n", n, fewest_steps_brute(n));
    return 0;
}
```

```text output-of="fewest_steps_brute.c"
39 needs 3 steps
```

</details>

### The key observation {#lc2571-idea}

Write $n$ in binary and look at the ones from the lowest one upwards.

**A lone one costs one step.** If the bit above a one is clear, subtract that power of two and the one disappears.

**A run of ones costs two steps.** Suppose a run has $r \ge 2$ ones. Add the lowest power of two in the run. The carry travels through the run, turns all $r$ ones into zeros and sets the bit just above the run. That bit is now a lone one, unless it joins a further run, and it is removed by one subtraction. Subtracting the ones of the run separately would take $r$ steps, which is never less than 2, so the carry is at least as good and is better for $r \ge 3$.

**The lowest one decides the first step.** Let $2^k$ be the lowest one of $n$. The bits below it are all zero. A step with a power smaller than $2^k$ writes a one into a position where a zero must end up, so that position needs another step to be cleaned. A step with a power larger than $2^k$ leaves bit $k$ alone. So some step must use exactly $2^k$, and it may as well be the first one. If the bit above is clear, subtract. If it is set, add.

**The carry can merge runs.** After an addition the new one can land directly under another one and form a longer run. Take 27, which is `11011`. Adding 1 gives 28 (`11100`), adding 4 gives 32 (`100000`) and subtracting 32 gives 0, so 3 steps. Counting the two runs of the original number separately would suggest $2 + 2 = 4$ steps, which is wrong. A loop that always looks at the current value of $n$ handles this without any special case.

So a problem that looks like a search over numbers becomes a greedy scan over bits, and the scan is allowed to change $n$ as it goes.

<Quiz id="q1" />

### The solution in C {#lc2571-code}

The variable `p` is the power of two under study and climbs 1, 2, 4, 8 and so on. The variable `n` keeps its real value, so every number it takes is a number that the game really passes through. At each power the loop asks whether bit `p` of `n` is set, using `n & p`. If it is, one step is spent. When the next bit up is also set (`n & (p << 1)`), `n += p` starts a carry. Otherwise `n -= p` removes the lone one. The loop ends when `n` reaches 0.

```c id="lc2571-core"
int fewest_steps(int n)
{
    int steps = 0, p = 1;
    while (n > 0) {
        if (n & p) {
            steps++;
            if (n & (p << 1))
                n += p;
            else
                n -= p;
        }
        p <<= 1;
    }
    return steps;
}
```

<details><summary>Full program</summary>

```c title="fewest_steps.c"
#include <stdio.h>

/* One step adds or subtracts a power of 2. Returns the
   fewest steps that turn n (n >= 1) into 0. Look at the
   bits from the lowest: a lone 1 is subtracted; a run
   of 1s gets the lowest power added, which carries the
   whole run into a single 1 above it. */
int fewest_steps(int n)
{
    int steps = 0, p = 1;
    while (n > 0) {
        if (n & p) {
            steps++;
            if (n & (p << 1))
                n += p;
            else
                n -= p;
        }
        p <<= 1;
    }
    return steps;
}

int main(void)
{
    int n = 39;
    printf("%d needs %d steps\n", n, fewest_steps(n));
    return 0;
}
```

</details>

```text id="lc2571-out" output-of="fewest_steps.c"
39 needs 3 steps
```

<SeeLink src="verify/see/fewest_steps.c" output="lc2571-out" label="Step through this in See" />

### Trace on our example {#lc2571-trace}

The trace prints `n` in 8 bits, the power `p` and the decision at each turn. At the start `n` is 39, which is `00100111`.

1. At `p = 1` bit 0 is set and bit 1 is set too, so the low 1s form a run. The loop adds 1. The carry clears bits 0, 1 and 2 and sets bit 3, so `n` becomes 40, which is `00101000`, and `steps` is 1.
2. At `p = 2` and `p = 4` the bits are 0, so nothing happens. The carry has already done the work of those two bits.
3. At `p = 8` bit 3 is set and bit 4 is 0, so it is a lone one. The loop subtracts 8, `n` becomes 32 (`00100000`) and `steps` is 2.
4. At `p = 16` the bit is 0 and nothing happens.
5. At `p = 32` bit 5 is a lone one. The loop subtracts 32, `n` becomes 0 and `steps` is 3.

The loop condition `n > 0` is now false, so the function returns 3. The numbers that `n` passed through are 39, 40, 32 and 0, which is exactly the game from the start of the chapter.

The same loop on 27 shows the merge. At `p = 1` the bits 0 and 1 are set, so `n` becomes 28. Bits 0 and 1 are now 0, and at `p = 4` the run of bits 2, 3 and 4 is found, so `n` becomes 32. At `p = 32` a lone one is subtracted. The total is 3 steps, as in the previous section.

<details><summary>Trace of the run</summary>

```text id="lc2571-trace" output-of="fewest_steps_trace.c"
start: n = 39 = 00100111, steps = 0
p =  1: bit set, the bit above is set too (a run): n + 1 = 40 = 00101000, steps = 1
p =  2: bit 0, nothing to do
p =  4: bit 0, nothing to do
p =  8: bit set, the bit above is 0 (a lone 1): n - 8 = 32 = 00100000, steps = 2
p = 16: bit 0, nothing to do
p = 32: bit set, the bit above is 0 (a lone 1): n - 32 = 0 = 00000000, steps = 3
n = 0, return 3
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc2571-cost}

**Time.** The power `p` doubles at every turn, and a turn that adds can raise the highest set bit by at most one position. Every number of at most 100000 has 17 bits, so the loop runs at most 18 turns, and each turn does a constant amount of work. In general the loop takes $O(\log n)$ time. It needs only the three variables `n`, `p` and `steps`, so the space is $O(1)$. The search above takes $\Theta(n \log n)$ time and $\Theta(n)$ space.

**Edge cases.**

- A power of two (1, 2, 4, 8 and so on) has one set bit, so the answer is 1.
- A run of any length costs 2 steps. The numbers 3, 7, 15, 63 and 65535 all need 2 steps, although they have 2, 3, 4, 6 and 16 set bits.
- Numbers with only lone ones, such as 21 (`10101`) with 3 steps and 85 (`1010101`) with 4, cost one step per set bit.
- The top of the range gives 6 steps for 100000 and 7 steps for 99999.
- The loop must not stop at the old highest bit, because a carry can create a new bit above it. For 7 the carry produces 8, which has a higher bit than 7 had.
- For $n$ near $2^{31}$ the addition `n += p` can exceed the largest `int`, which is undefined behaviour in C. With 32-bit values the function should use `unsigned` or a 64-bit type. The value $2^{31} - 1$ needs 2 steps.

> [!NOTE] Interview corner
> **Say aloud.** "I read n in binary. A lone one costs one step, so I subtract it. A run of ones costs two steps: I add the lowest power, the carry turns the run into a single one above it, and that 1 costs one more. I scan from the lowest bit with a power p and always look at the current n, so a carry that merges with the next run is handled by the same loop. It takes logarithmic time and constant space, and a breadth-first search over the numbers is my check."
>
> **Follow-ups.**
> - Why can a run not be cleared in one step? One step changes the number by a single power of two, and a number with two or more set bits is not a power of two, so it cannot reach 0 in one step.
> - Is there a closed form? The answer equals the number of ones in `n ^ (3 * n)`. The product `3 * n` is `n + 2n`, and its carries mark the boundaries of the runs.
> - What if only subtraction is allowed? Then every 1 costs a step and the answer is the number of set bits.
> - What if the steps are powers of 3? The same kind of scan works on base 3 digits with values -1, 0 and 1, and the greedy rule changes accordingly.
>
> **Classic mistakes.** Charging one step per set bit, which is wrong at 7. Counting the runs of the original bits once each, which is wrong at 27 because carries merge runs. Testing `p << 2` instead of `p << 1`. Shifting `n` to the right while tracing and losing the real values. Ending the loop when `n < p` instead of when `n` is 0. Bounding the loop by the original bit length.

<Quiz id="q3" />

## The carry as a tool {#remember}

The problem asks for a shortest sequence of moves, and a breadth-first search over the numbers answers it with a lot of memory and no explanation. The binary form explains it. Each lone one costs one step, each run of ones costs two, the lowest one can always be handled first, and a loop over the current value of $n$ takes care of runs that merge after a carry. The method is $O(\log n)$ time and $O(1)$ space.

A good exercise is to extend the function so that it prints the steps themselves, such as +1, -8 and -32 for 39. Another is to compare its answers with the count of ones in `n ^ (3 * n)` for every $n$ up to 1000, and then to explain why the two agree.

<Quiz id="q4" />
