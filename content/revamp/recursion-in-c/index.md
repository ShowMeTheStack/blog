---
title: "Recursion: How Self-Calls Use the Stack"
slug: "recursion-in-c"
date: "2024-02-02T00:58:42.553Z"
updated: "2026-12-13"
description: "A recursive function solves a problem by calling itself on a smaller version of it. This chapter follows those calls frame by frame on the stack, measures what they cost, and shows when a loop, a memo table or a smarter split does better."
tags: [c-programming, recursion, call-stack, stack-overflow, fibonacci, memoization, backtracking, interview-preparation]
series: "c-programming"
series_order: 17
teaches: [base-case, recursive-case, recursion-stack-trace, stack-unwinding, linear-vs-tree-recursion, fibonacci-call-tree, exponential-blowup, fast-exponentiation, recursion-on-arrays, stack-overflow, recursion-vs-iteration]
mentions: [mutual-recursion, mathematical-induction, memoization, exponentiation-by-squaring, tail-call, tail-call-elimination, divide-and-conquer, backtracking, permutations, subset-sum, partition-problem, n-queens, word-search, address-sanitizer, unsigned-wraparound, signed-overflow-ub, remainder-sign-rule, golden-ratio]
prerequisites: [a-very-gentle-introduction-to-c, how-do-functions-work-in-c, type-promotion-in-c, what-handles-operations-in-c]
merged_from: [recursion-in-c, recursion-can-make-your-head-spin, dsa-basics-of-recursion-pointers-and-dynamic-allocation, dsa-problems-on-recursion-pointers-and-dynamic-allocation]
---

Some problems contain smaller copies of themselves. The factorial of 5 is 5 times the factorial of 4; the sum of an array is its last element plus the sum of the rest. A function that solves such a problem can call itself on the smaller copy, and C allows this without any special syntax. A function that calls itself is called recursive.

[The previous chapter](/how-do-functions-work-in-c#call-stack) showed that every call gets its own stack frame. This chapter follows those frames through recursive calls, counts how many calls a recursive function makes and how deep it goes, and shows when that cost becomes a crash or an exponential running time.

**Prerequisites:** [Functions and the Call Stack](/how-do-functions-work-in-c#stack-frame) for stack frames and return addresses; [A Gentle Tour of C](/a-very-gentle-introduction-to-c#arrays) for arrays and strings; [Conversions](/type-promotion-in-c#overflow) for what happens when an integer result does not fit.

## A function that calls itself {#base-and-recursive-case}

The factorial of a non-negative integer $n$, written $n!$, is the product $1 \times 2 \times \cdots \times n$, and $0!$ is defined to be 1. Every factorial after the first contains the previous one:

$$
\begin{aligned}
0! &= 1\\
n! &= n \times (n-1)! \quad (n \ge 1)
\end{aligned}
$$

This definition translates line for line into C.

```c title="fact.c"
#include <stdio.h>

unsigned long long fact(int n) {
    if (n == 0)                  /* base case */
        return 1;
    return n * fact(n - 1);      /* recursive case */
}

int main(void) {
    for (int n = 0; n <= 5; n++)
        printf("%d! = %llu\n", n, fact(n));
    printf("20! = %llu\n", fact(20));
    printf("21! = %llu\n", fact(21));
    return 0;
}
```

The loop prints 1, 1, 2, 6, 24 and 120, then `20! = 2432902008176640000`. The last line, `21! = 14197454024290336768`, is wrong: the true value, about $5.1 \times 10^{19}$, does not fit in 64 bits, so the unsigned multiplication wrapped around modulo $2^{64}$. A 32-bit `int` return type would already fail at $13!$, as [Problem 2 of the functions chapter](/how-do-functions-work-in-c#practice) worked out, and since signed overflow is undefined behaviour, with no guaranteed result. Switching to `long` does not help portably, because it is 32 bits on 64-bit Windows.

> [!DEFINITION] Base case and recursive case
> A recursive function has at least one **base case**, an input it answers directly without calling itself, and at least one **recursive case**, which calls the function on a smaller input and builds its own answer from the result. In `fact`, `n == 0` is the base case and `n * fact(n - 1)` is the recursive case.

Two conditions make a recursive function finish. Every chain of calls must reach a base case, and every recursive call must move closer to one. `fact` meets both for $n \ge 0$, because each call subtracts 1 and the chain stops at 0. For $n = -1$ it fails the first condition: the argument goes to -2, -3 and so on, away from 0, until the program runs out of stack, as [a later section](#stack-overflow) shows. A function that must accept any `int` should reject a negative `n` before recursing.

> [!DEEPER] Going deeper: indirect recursion
> A function can also reach itself through other functions. If `is_even` calls `is_odd` and `is_odd` calls `is_even`, each is recursive through the other, which is called mutual or indirect recursion. One of the two must be declared with a prototype before the other's body uses it, as [Functions and the Call Stack](/how-do-functions-work-in-c#prototypes) explains for any function called before its definition.
>
> <details><summary>Full program</summary>
>
> ```c title="mutual.c"
> #include <stdio.h>
>
> int is_odd(unsigned n);              /* prototype: is_even calls it */
>
> int is_even(unsigned n) {
>     return n == 0 ? 1 : is_odd(n - 1);
> }
>
> int is_odd(unsigned n) {
>     return n == 0 ? 0 : is_even(n - 1);
> }
>
> int main(void) {
>     printf("is_even(10) = %d, is_odd(7) = %d\n", is_even(10), is_odd(7));
>     return 0;
> }
> ```
>
> </details>
>
> It prints `is_even(10) = 1, is_odd(7) = 1`. Each call uses one frame, so `is_even(n)` keeps $n + 1$ frames alive at its deepest point.

## Every call gets its own frame {#frames}

When `fact(3)` calls `fact(2)`, `fact(3)` stops in the middle of `3 * fact(2)` and waits. It needs its `n` to still be 3 when the value arrives, although `fact(2)` has its own `n` equal to 2. The [call stack](/how-do-functions-work-in-c#stack-frame) provides this. A recursive call is an ordinary call that happens to name the function it is in, so it gets a new frame with its own parameters, its own local variables and a return address, and the name `n` refers to a different object in each frame.

![Five stacked frames: main, fact(3) with n = 3 at 960, fact(2) with n = 2 at 928, fact(1) with n = 1 at 896, and the base case fact(0) with n = 0 at 864. Arrows on the right carry the return values 1, 1, 2 and 6 upward.](figures/stack-frames.svg)

*Figure 1. The frames of fact(3) at the deepest point, with friendly addresses 32 bytes apart.*

The stack grows toward lower addresses, so in Figure 1 each new frame sits 32 bytes below the one that called it. At this moment there are four frames of `fact` besides `main`, and three of them are waiting on a pending multiplication.

To see real addresses, add one line at the start of `fact` that prints the address of `n` with `&` and `%p` ([A Gentle Tour of C](/a-very-gentle-introduction-to-c#pointers); [Pointers in C](/an-introduction-to-pointers#printing-addresses) explains the `(void *)` cast).

> [!REALRUN] On a real machine
> The line, as the first statement of `fact`:
>
> ```c
>     printf("fact(%d): n is at %p\n", n, (void *)&n);
> ```
>
> Two runs of `fact(3)`, built with gcc without optimisation on x86-64 Linux:
>
> ```text
> $ ./frames
> fact(3): n is at 0x7ffdbc4c6ccc
> fact(2): n is at 0x7ffdbc4c6c9c
> fact(1): n is at 0x7ffdbc4c6c6c
> fact(0): n is at 0x7ffdbc4c6c3c
> result 6
> $ ./frames
> fact(3): n is at 0x7ffc95191fac
> fact(2): n is at 0x7ffc95191f7c
> fact(1): n is at 0x7ffc95191f4c
> fact(0): n is at 0x7ffc95191f1c
> result 6
> ```
>
> The addresses fall by $\texttt{0x30} = 48$ bytes per call, so each frame of this `fact` takes 48 bytes. The starting address changes between runs because the system places the stack at a random position each time; the 48-byte step does not change, and a clang build also used 48 bytes per frame.

<Quiz id="q1" />

## Winding and unwinding {#unwinding}

A recursive computation has two phases. While the calls go deeper, each frame stops at its recursive call and waits; this is the winding phase. Once a base case returns, the frames finish one by one in the reverse order of their creation and are removed from the stack; this is the unwinding phase. Any work written after the recursive call, such as the multiplication in `fact`, happens during unwinding.

The program below makes both phases visible. A second argument carries the depth of each call, and the `%*s` field width from [printf](/basic-inputoutput-channels#width-precision) indents the output by two spaces per level.

```c title="fact_trace.c"
#include <stdio.h>

unsigned long long fact(int n, int depth) {
    printf("%*sfact(%d) called\n", 2 * depth, "", n);
    if (n == 0) {
        printf("%*sfact(0) returns 1\n", 2 * depth, "");
        return 1;
    }
    unsigned long long r = n * fact(n - 1, depth + 1);
    printf("%*sfact(%d) returns %llu\n", 2 * depth, "", n, r);
    return r;
}

int main(void) {
    unsigned long long r = fact(3, 0);
    printf("result %llu\n", r);
    return 0;
}
```

```text output-of="fact_trace.c"
fact(3) called
  fact(2) called
    fact(1) called
      fact(0) called
      fact(0) returns 1
    fact(1) returns 1
  fact(2) returns 2
fact(3) returns 6
result 6
```

<SeeLink src="verify/see/fact_trace.c" label="Step through this in See" />

Stepping shows the same four frames in the memory view: each one holds its own `n` and `depth`, and the frame of `fact(3)` is still there, waiting, when the frame of `fact(0)` is created.

The first four lines are the winding phase and the next four the unwinding phase, which runs last-in, first-out: `fact(0)` was called last and returns first. Each return line comes from a frame that has multiplied the value from below by its own `n` and is about to be removed; the `backtrace` command of [gdb](/simple-debugging-with-gdb#backtrace) lists the same frames, newest first.

**Question.** Two functions differ only in where the `printf` sits relative to the recursive call. Both return at once when `n` is 0. Otherwise `down(n)` runs `printf("%d ", n);` and then `down(n - 1);`, while `up(n)` runs `up(n - 1);` and then `printf("%d ", n);`. What does `down(3)` print, and what does `up(3)` print?

> [!SOLUTION] Show solution
> 1. `down` prints before it recurses, so its output happens during winding, in the order the calls are made: `down(3)` prints 3, then `down(2)` prints 2, then `down(1)` prints 1. The output is `3 2 1`.
> 2. `up` recurses first, so no call prints anything until `up(0)` returns. The prints then happen during unwinding, starting with the most recent frame: `up(1)` prints 1, then `up(2)` prints 2, then `up(3)` prints 3. The output is `1 2 3`.
> 3. Each call to either function keeps a frame alive while it recurses, from `n = 3` down to `n = 0`, so at the deepest point both have
>
>    $$
>    3 + 1 = 4 \text{ frames}
>    $$
>
>    Only the timing of the work differs.

<Quiz id="q2" />

> [!SEE] Practice in See
> - [Recursion: many frames](see:lesson/recursion-frames) pushes and pops a whole column of frames, one for each pending call.
> - [Towers of Hanoi](see:example/recursion/towers-of-hanoi) shows the order of the calls in a recursion that makes two calls per level.

## Trusting the smaller call {#recursive-thinking}

Tracing every frame does not scale to writing or checking a recursive function. Instead, assume that the recursive call works for the smaller input and check that the current call builds a correct answer from it. This is mathematical induction, and it is a complete argument.

> [!THEOREM] fact is correct
> For every integer $n$ with $0 \le n \le 20$, `fact(n)` returns $n!$.

> [!PROOF]
> For $n = 0$ the base case returns 1, which is $0!$. Now take $1 \le n \le 20$ and assume that `fact(n - 1)` returns $(n-1)!$. Then `fact(n)` returns $n \times (n-1)!$, which is $n!$ by definition, and since $n! \le 20! < 2^{64}$ the product fits in an `unsigned long long`. By induction the claim holds for every $n$ from 0 to 20.

The checklist for any recursive function is: the base case is right, the recursive case is right if the smaller call is right, and every chain of calls reaches a base case. Apply it to the sum of the decimal digits of an integer. For a positive `n` the last digit is `n % 10` and the rest form `n / 10`, so the digits of 12345 sum to 5 plus the digit sum of 1234.

A tempting version stops when `n < 10` and returns `n`. That base case fails for negative numbers: every negative `n` is less than 10, so `-472` comes back unchanged. The version below handles every `int`, including `INT_MIN`.

<details><summary>Full program</summary>

```c title="digits.c"
#include <stdio.h>
#include <limits.h>

int sum_digits(int n) {
    int d = n % 10;              /* last digit, from -9 to 9 */
    if (d < 0)
        d = -d;
    if (n / 10 == 0)             /* base case: one digit */
        return d;
    return d + sum_digits(n / 10);
}

int main(void) {
    printf("%d\n", sum_digits(12345));
    printf("%d\n", sum_digits(-472));
    printf("%d\n", sum_digits(0));
    printf("%d\n", sum_digits(INT_MIN));
    return 0;
}
```

</details>

It prints 15, 13, 0 and 47. Integer division truncates toward zero and the remainder takes the sign of the dividend, as [Arithmetic and Assignment](/what-handles-operations-in-c#remainder) explains. So `-472 % 10` is -2 and `-472 / 10` is -47, and the function negates the digit instead of the number. Negating `INT_MIN` itself would overflow, but this version never negates anything larger than 9 in size. Each call divides by 10, so a 32-bit `int` needs at most 10 frames.

<Quiz id="q3" />

## Recursion on arrays {#arrays}

An array of $n$ elements is its first $n - 1$ elements followed by one more element. That gives a recursive definition of its sum: the sum of no elements is 0, and the sum of $n$ elements is the sum of the first $n - 1$ plus the last one. The largest element has the same shape, with a base case of one element.

<details><summary>Full program</summary>

```c title="arrays.c"
#include <stdio.h>

int sum(int a[], int n) {
    if (n == 0)                       /* empty array */
        return 0;
    return sum(a, n - 1) + a[n - 1];
}

int largest(int a[], int n) {         /* requires n >= 1 */
    if (n == 1)
        return a[0];
    int best = largest(a, n - 1);
    return a[n - 1] > best ? a[n - 1] : best;
}

int main(void) {
    int a[] = {34, 15, 88, 2, 23};
    int n = sizeof a / sizeof a[0];
    printf("sum = %d\n", sum(a, n));
    printf("largest = %d\n", largest(a, n));
    return 0;
}
```

</details>

It prints `sum = 162` and `largest = 88`. An array parameter does not copy the array: the call passes the address of the first element, as [Arrays](/introduction-to-arrays#passing) explains, so every frame of `sum` refers to the same five integers in `main`'s frame and only `n` differs between frames. A frame of `sum` has the same size whether the array holds 5 elements or 5 million.

The table traces `largest(a, 5)` during unwinding. Each row is one frame, listed in the order in which the frames return.

| Frame | Compares | Returns |
|---|---|---|
| `largest(a, 1)` | base case | 34 |
| `largest(a, 2)` | `a[1]` = 15 with 34 | 34 |
| `largest(a, 3)` | `a[2]` = 88 with 34 | 88 |
| `largest(a, 4)` | `a[3]` = 2 with 88 | 88 |
| `largest(a, 5)` | `a[4]` = 23 with 88 | 88 |

The comment on `largest` states a precondition. An empty array has no largest element, and `largest(a, 0)` skips the base case and calls itself with $n = -1, -2, \ldots$ before it reaches the read of `a[n - 1]`, so it runs out of stack. Even if it returned, `a[-1]` would be an out-of-bounds read, which is undefined behaviour. `sum` has no such problem because its base case is the empty array.

**Question.** `sum` uses one frame per element plus one for the empty array. Suppose each frame takes 48 bytes and the stack has 8 MiB. Can `sum` add up an array of one million `int`s?

> [!SOLUTION] Show solution
> 1. `sum(a, 1000000)` calls `sum(a, 999999)` and so on down to `sum(a, 0)`, and none of them returns before `sum(a, 0)` does. At the deepest point there are $1{,}000{,}001$ frames.
> 2. The frames need
>
>    $$
>    \begin{aligned}
>    1{,}000{,}001 \times 48 &\approx 4.8 \times 10^{7} \text{ bytes}\\
>    &\approx 46 \text{ MiB}
>    \end{aligned}
>    $$
>
> 3. That is far more than 8 MiB, which holds only $8 \times 2^{20} / 48 \approx 174{,}762$ frames. The call crashes. A loop adds the same elements with one frame.

## Linear and tree recursion: the Fibonacci numbers {#tree-recursion}

Every function so far makes at most one recursive call each time it runs. This is called linear recursion: the calls form a chain, and the number of calls equals the depth. A function that makes two or more recursive calls produces tree recursion, where the calls branch, and the number of calls can grow much faster than the depth.

The Fibonacci numbers are the standard example. They start with $F(0) = 0$ and $F(1) = 1$, and each later one is the sum of the two before it, so the sequence runs 0, 1, 1, 2, 3, 5, 8, 13. The program below computes them straight from the definition. A second function, `calls`, has the same shape and counts how many calls `fib(n)` makes: one for itself, plus those made by its two recursive calls.

```c title="fib.c"
#include <stdio.h>

long long fib(int n) {
    if (n <= 1)
        return n;
    return fib(n - 1) + fib(n - 2);
}

long long calls(int n) {            /* calls made by fib(n) */
    if (n <= 1)
        return 1;
    return 1 + calls(n - 1) + calls(n - 2);
}

int main(void) {
    for (int n = 5; n <= 30; n += 5)
        printf("fib(%d) = %lld, calls = %lld\n", n, fib(n), calls(n));
    return 0;
}
```

```text output-of="fib.c"
fib(5) = 5, calls = 15
fib(10) = 55, calls = 177
fib(15) = 610, calls = 1973
fib(20) = 6765, calls = 21891
fib(25) = 75025, calls = 242785
fib(30) = 832040, calls = 2692537
```

<SeeLink src="verify/see/fib.c" label="Step through this in See" />

The button runs the same functions with `long` and stops at `n = 15` to keep the stepping short; stepping into `fib(5)` shows the frames of one root-to-leaf path at a time.

Figure 2 draws the 15 calls of `fib(5)`. Every call with $n \ge 2$ has two children, and the same subproblems appear again and again: `fib(3)` is computed twice, `fib(2)` three times, `fib(1)` five times and `fib(0)` three times.

![The call tree of fib(5): fib(5) calls fib(4) and fib(3); the two fib(3) calls are shaded amber and the three fib(2) calls are shaded blue.](figures/fib-tree.svg)

*Figure 2. The 15 calls made by fib(5). Repeated subproblems are shaded.*

Only one path from the root to a leaf is active at a time. The two calls in `fib(n - 1) + fib(n - 2)` run one after the other: C does not say which of them runs first, but one finishes and its frames are removed before the other starts. The deepest path, `fib(5)`, `fib(4)`, `fib(3)`, `fib(2)`, `fib(1)`, holds 5 frames, and in general `fib(n)` needs at most $n$ frames of `fib` for $n \ge 1$. Stack use grows linearly while the number of calls grows exponentially: `fib(30)` needs 30 frames and 2,692,537 calls.

**Question.** Let $C(n)$ be the number of calls made by `fib(n)`. Show that $C(n) = 2F(n+1) - 1$, and explain why each step of 5 in the table multiplies the number of calls by about 11.

> [!SOLUTION] Show solution
> 1. The program's `calls` function states the recurrence. A base case makes one call, and any other call makes itself plus the calls of its two children:
>
>    $$
>    \begin{aligned}
>    C(0) &= C(1) = 1\\
>    C(n) &= 1 + C(n-1) + C(n-2)
>    \end{aligned}
>    $$
>
> 2. Check the formula for the base cases: $2F(1) - 1 = 1$ and $2F(2) - 1 = 1$.
> 3. Assume it holds for $n - 1$ and $n - 2$. Then
>
>    $$
>    \begin{aligned}
>    C(n) &= 1 + 2F(n) - 1\\
>    &\quad {} + 2F(n-1) - 1\\
>    &= 2\bigl(F(n) + F(n-1)\bigr) - 1\\
>    &= 2F(n+1) - 1
>    \end{aligned}
>    $$
>
>    For $n = 30$ this gives $2 \times 1{,}346{,}269 - 1 = 2{,}692{,}537$, the number in the output.
> 4. The ratio $F(n+1)/F(n)$ approaches the golden ratio $\varphi = (1 + \sqrt{5})/2 \approx 1.618$, so $C(n)$ grows like $\varphi^n$. Five more steps multiply it by $\varphi^5 \approx 11.09$, and indeed $2{,}692{,}537 / 242{,}785 \approx 11.09$.

> [!NOTE]
> In interviews, the complexity of naive Fibonacci is $O(\varphi^n)$, about $O(1.618^n)$, in time; $O(2^n)$ is a correct but loose upper bound. The stack space is $O(n)$.

<Quiz id="q4" />

## Remembering answers: memoization {#memoization}

The tree in Figure 2 is large only because it recomputes the same values. If each `fib(k)` is computed once and stored, every later request for it can return the stored value. Keeping a table of results that a function has already computed is called memoization.

The table below is an array `memo` owned by `main`, with -1 meaning "not computed yet". Every Fibonacci number is at least 0, so -1 cannot be mistaken for a real result. Array index $k$ holds $F(k)$.

```c title="memo.c"
#include <stdio.h>

long long fib_memo(int n, long long memo[]) {
    if (n <= 1)
        return n;
    if (memo[n] == -1)                     /* not computed yet */
        memo[n] = fib_memo(n - 1, memo) + fib_memo(n - 2, memo);
    return memo[n];
}

int main(void) {
    long long memo[93];
    for (int i = 0; i < 93; i++)
        memo[i] = -1;
    printf("fib(50) = %lld\n", fib_memo(50, memo));
    printf("fib(92) = %lld\n", fib_memo(92, memo));
    return 0;
}
```

The program above prints `fib(50) = 12586269025` and `fib(92) = 7540113804746346429`. The request for `fib(50)` makes 99 calls in total, where the naive function would need more than 40 billion for $n = 50$. With a fresh table, `fib_memo(n - 1)` fills every entry up to $n - 1$, so the second call, `fib_memo(n - 2)`, returns at once; each level adds two calls, and `fib_memo(n)` makes $2n - 1$ calls for $n \ge 1$. The depth is still about $n$ frames.

The array has 93 entries because $F(92)$ is the largest Fibonacci number that fits in a 64-bit `long long`; $F(93)$ would overflow. With a 32-bit `int` the limit is $F(46)$, as [Problem 4 of the functions chapter](/how-do-functions-work-in-c#practice) found.

<SeeLink src="verify/see/memo.c" label="Step through this in See" />

In See, a 32-bit machine where `long` is 4 bytes, the button runs this program with `long` in place of `long long` and asks for `fib(10)` and `fib(46)`. Watch the table `memo` fill from the bottom as the first call returns, and the second request stop descending as soon as it reaches the entries the first one stored.

> [!DEEPER] Going deeper: memoization and its relatives
> - The base cases return before the table is consulted, so `memo[0]` and `memo[1]` are never written and stay -1. That is harmless here, but a trace of the table must show it.
> - Memoization keeps the recursive shape and adds a table. Filling the same table from index 2 upward in a loop, with no recursion, is called tabulation or bottom-up dynamic programming. Both turn the exponential tree into linear work.
> - The table could also live inside the function, in a `static` array that keeps its contents between calls. [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#static-locals) explains static local variables.

<Quiz id="q5" />

> [!SEE] Practice in See
> - [Naive Fibonacci and its explosion of calls](see:example/recursion/fibonacci-naive) is the call tree of Figure 2 as a program; watch how often the same argument returns.
> - [Fibonacci with a memo table](see:example/recursion/fibonacci-memo) fills the table once and then answers from it.
> - [Pascal's triangle by recursion](see:example/recursion/pascal-binomial) is another tree recursion that repeats subproblems.

## Fast exponentiation by squaring {#fast-power}

Computing $x^n$ by multiplying $x$ by $x^{n-1}$ is linear recursion with $n + 1$ calls. A better split uses the identity $x^n = (x^{n/2})^2$ for even $n$, with one extra factor of $x$ when $n$ is odd. With C's truncating division, `n / 2` covers both cases:

$$
x^n =
\begin{cases}
1 & n = 0\\
(x^{n/2})^2 & n \text{ even}\\
x \cdot (x^{\lfloor n/2 \rfloor})^2 & n \text{ odd}
\end{cases}
$$

The way the code computes $(x^{n/2})^2$ decides the cost. The function `power_twice` below writes the square as two calls; `power_fast` makes one call and multiplies its result by itself. Both count their calls through a pointer, the technique used by `swap` in [A Gentle Tour of C](/a-very-gentle-introduction-to-c#pointers).

```c title="power.c"
#include <stdio.h>

double power_twice(double x, int n, long *calls) {
    (*calls)++;
    if (n == 0)
        return 1.0;
    double r = power_twice(x, n / 2, calls)
             * power_twice(x, n / 2, calls);
    return n % 2 == 1 ? x * r : r;
}

double power_fast(double x, int n, long *calls) {
    (*calls)++;
    if (n == 0)
        return 1.0;
    double half = power_fast(x, n / 2, calls);
    return n % 2 == 1 ? x * half * half : half * half;
}

int main(void) {
    for (int n = 10; n <= 1000; n *= 10) {
        long c1 = 0, c2 = 0;
        double a = power_twice(2.0, n, &c1);
        double b = power_fast(2.0, n, &c2);
        printf("2^%d: %g %g, calls %ld and %ld\n", n, a, b, c1, c2);
    }
    return 0;
}
```

```text output-of="power.c"
2^10: 1024 1024, calls 31 and 5
2^100: 1.26765e+30 1.26765e+30, calls 255 and 8
2^1000: 1.07151e+301 1.07151e+301, calls 2047 and 11
```

Both functions return the same values, but `power_twice` makes 2047 calls for $n = 1000$, more than the 1001 of the plain linear version, while `power_fast` makes 11. Figure 3 shows why for $n = 4$.

![Top: power_twice(x, 4) branches into a binary tree of 15 calls. Bottom: power_fast(x, 4) is a chain of 4 calls, p(4), p(2), p(1), p(0).](figures/power-calls.svg)

*Figure 3. Calling the half-size problem twice builds a tree; calling it once builds a chain.*

Both functions halve $n$ at every level, and it takes $k = \lfloor \log_2 n \rfloor + 1$ halvings to go from $n$ down to 0 ($1000 \to 500 \to \cdots \to 1 \to 0$ is 10 steps). `power_fast` makes one call per level, so its count is

$$
k + 1 = \lfloor \log_2 n \rfloor + 2
$$

which is 11 for $n = 1000$. `power_twice` doubles the number of calls at each level, so it makes

$$
1 + 2 + 4 + \cdots + 2^k = 2^{k+1} - 1
$$

calls, which is 2047 for $n = 1000$. Since $2^{k-1} \le n < 2^k$, this lies between $2n$ and $4n - 1$: the doubled call turns a logarithmic algorithm back into a linear one.

Computing the half power once and storing it in a variable is called exponentiation by squaring. It is sometimes described as memoization, but no table of earlier results is involved: the two calls in `power_twice` were identical, so the second one never needed to happen.

**Question.** Trace `power_fast(x, 13)`. How many calls does it make, and how many multiplications?

> [!SOLUTION] Show solution
> 1. The exponent goes $13 \to 6 \to 3 \to 1 \to 0$, so there are 5 calls, matching $\lfloor \log_2 13 \rfloor + 2 = 3 + 2$.
> 2. Unwinding from the base case, with $h$ the value returned by the call below:
>
>    $$
>    \begin{aligned}
>    p(0) &= 1\\
>    p(1) &= x \cdot 1 \cdot 1 = x\\
>    p(3) &= x \cdot x \cdot x = x^3\\
>    p(6) &= x^3 \cdot x^3 = x^6\\
>    p(13) &= x \cdot x^6 \cdot x^6 = x^{13}
>    \end{aligned}
>    $$
>
> 3. The odd levels (1, 3 and 13) use two multiplications each and level 6 uses one, so the total is $2 + 2 + 1 + 2 = 7$, of which two multiply by 1. Multiplying $x$ by itself repeatedly would take 12.

> [!DEEPER] Going deeper: exponents that are negative or exact
> - For a negative exponent, $x^{-n} = 1 / x^n$. Writing `1.0 / power_fast(x, -n, ...)` fails for `n == INT_MIN`, because `-n` overflows. Negating `(long long)n` at the call site is not enough while the parameter is an `int`: the value does not fit, and converting it back gives an implementation-defined result, on common machines `INT_MIN` again. The exponent has to travel in a wider type all the way down, so give `power_fast` a `long long` exponent parameter and call `power_fast(x, -(long long)n, ...)`.
> - With `double`, each multiplication rounds, so for a non-integer $x$ the result can differ in the last digits from `pow(x, n)`. The powers of 2 above are exact. The same recursion on `unsigned long long` computes exact integer powers, and reducing modulo $m$ after each multiplication gives $x^n \bmod m$, a frequent interview question.

<Quiz id="q6" />

## When the stack runs out {#stack-overflow}

The stack is a fixed-size region of the process's memory ([Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#memory-layout) draws the whole layout). On Linux the main thread typically gets 8 MiB, and a program built with Microsoft's tools on Windows gets 1 MiB by default. With 48-byte frames, 8 MiB holds

$$
\frac{8 \times 2^{20}}{48} \approx 174{,}762
$$

frames. The C standard does not describe a stack at all, so it promises nothing about a recursion that goes deeper than the stack allows, and a program has no portable way to detect the problem beforehand or recover from it afterwards. On Linux the next frame lands in a protected guard area below the stack, and the operating system kills the program with a segmentation fault.

The program below calls `fact(-1)`, which never reaches its base case. It reports its depth on `stderr` every 50,000 calls. `stderr` is never fully buffered (on Linux it is unbuffered), and each message ends with a newline, so the lines appear even though the program crashes.

<details><summary>Full program</summary>

```c title="overflow.c"
#include <stdio.h>

unsigned long long fact(int n, long depth) {
    if (depth % 50000 == 0)
        fprintf(stderr, "depth %ld, n = %d\n", depth, n);
    if (n == 0)
        return 1;
    return n * fact(n - 1, depth + 1);
}

int main(void) {
    printf("%llu\n", fact(-1, 0));
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> Built with gcc without optimisation on x86-64 Linux with an 8 MiB stack:
>
> ```text
> $ ./overflow
> depth 0, n = -1
> depth 50000, n = -50001
> depth 100000, n = -100001
> depth 150000, n = -150001
> ```
>
> The process was killed with exit status 139, which is $128 + 11$, for signal 11, `SIGSEGV`. Printing every 1000 calls instead showed that the last completed thousand was 174,000, and each frame took 48 bytes, close to the estimate above. Built with `-fsanitize=address` ([Debugging with gdb](/simple-debugging-with-gdb#sanitizers) introduces it), the program stops at about the same depth with a diagnosis (directory names removed, repeated lines omitted):
>
> ```text
> ==2==ERROR: AddressSanitizer: stack-overflow on address 0x7fffd184affc (pc 0x58c51bcb8216 bp 0x7fffd184b010 sp 0x7fffd184aff0 T0)
>     #0 0x58c51bcb8216 in fact overflow.c:3
>     #1 0x58c51bcb82c4 in fact overflow.c:8
>     #2 0x58c51bcb82c4 in fact overflow.c:8
> SUMMARY: AddressSanitizer: stack-overflow overflow.c:3 in fact
> ```
>
> The backtrace shows line 8, the recursive call, in frame after frame, the signature of runaway recursion.

Deep recursion with a correct base case fails the same way: `sum` from the [arrays section](#arrays) needs a frame per element, so an array of a million elements overflows an 8 MiB stack. The standard remedies are:

1. Validate the input before recursing, for example by rejecting a negative `n` in `fact`.
2. Use a loop when the recursion is linear ([next section](#recursion-vs-iteration)).
3. Split the problem into halves, so that the depth is about $\log_2 n$ (the [exercise](#exercise-halving) at the end does this for `largest`).
4. Keep the pending work on a stack that the program manages itself in memory, such as the growable array of [Dynamic Memory](/dynamic-memory-in-c#growable-array).

> [!DEEPER] Going deeper: the same program with optimisation
> Built with `-O2`, gcc turned this `fact` into a loop, so no frames piled up and the program did not crash. The call is not a tail call as written (the [next section](#recursion-vs-iteration) defines the term), but unsigned multiplication is associative, so gcc moved the pending multiplication into an accumulator, which made the call a tail call, and then eliminated that call. The loop counted down until `n` reached `INT_MIN`, where `n - 1` is signed overflow and therefore undefined behaviour. In that build `n` wrapped around to large positive values and reached 0 after more than four billion steps, and the program printed 0. The bug in both builds is the missing check for negative `n`.

<Quiz id="q7" />

> [!SEE] Practice in See
> - [Stack overflow](see:lesson/stack-overflow) shows the frames piling up until the stack is full.
> - [Double factorial that never stops](see:example/bugs/infinite-recursion) has the missing base-case problem of this section; watch how `n` moves away from the stopping value.

## Recursion or a loop? {#recursion-vs-iteration}

Any recursive function can be rewritten without recursion, and a linear recursion usually becomes a simple loop.

A call is a tail call when it is the last thing a function does, so its result is returned unchanged. The call in `fact` is not one, because the multiplication waits for it. Moving the pending work into an extra parameter, an accumulator, makes it one: `fact_acc(n, acc)` returns `acc` when `n` is 0 and otherwise returns `fact_acc(n - 1, n * acc)`, so `fact_acc(n, 1)` carries the partial product down instead of leaving it in the frames.

A frame whose only remaining job is to return the callee's result is not needed, so a compiler may reuse it, which turns the recursion into a loop. This is tail-call elimination. gcc and clang do it at `-O2`: a tail-recursive sum of 1 to 10,000,000 printed 50000005000000 with either compiler at `-O2`, while the unoptimised gcc build crashed. The C standard does not require the optimisation, so code that must not overflow the stack should use a loop.

| Problem | Calls | Frames at once | Better choice |
|---|---|---|---|
| `fact(n)`, `sum(a, n)` | $n + 1$ | $n + 1$ | loop |
| naive `fib(n)` | $2F(n+1) - 1$ | $n$ | loop or memo |
| `power_fast(x, n)` | $\lfloor \log_2 n \rfloor + 2$ | same | either |
| permutations of $n$ items | more than $n!$ | $n + 1$ | recursion |

Recursion suits problems that branch while the depth stays small: walking a tree structure, generating permutations or subsets, and backtracking searches like the problems below. A loop version of those needs a hand-made stack. When the recursion is linear and the depth can be large, a loop uses one frame and cannot overflow.

**Question.** Rewrite `fib` as a loop that keeps only the two most recent values, as [Problem 4 of the functions chapter](/how-do-functions-work-in-c#practice) did. How many additions does it perform for `fib(n)`?

> [!SOLUTION] Show solution
> 1. Keep `prev` $= F(i-1)$ and `cur` $= F(i)$. One step computes $F(i+1) = F(i) + F(i-1)$ and shifts the pair along.
> 2. Start with $F(0)$ and $F(1)$ and repeat for $i = 2, \ldots, n$, which is $n - 1$ additions for $n \ge 1$. For $n = 92$:
>
>    $$
>    92 - 1 = 91 \text{ additions}
>    $$
>
>    The loop never computes $F(n+1)$, so `fib_loop(92)` does not overflow.
> 3. The program prints the first eleven values, `0 1 1 2 3 5 8 13 21 34 55`, and then `fib(92) = 7540113804746346429`, the same value as the memoized version, with one frame instead of 92.
>
> <details><summary>Full program</summary>
>
> ```c title="loop.c"
> #include <stdio.h>
>
> long long fib_loop(int n) {
>     if (n == 0)
>         return 0;
>     long long prev = 0, cur = 1;          /* fib(0), fib(1) */
>     for (int i = 2; i <= n; i++) {
>         long long next = prev + cur;      /* fib(i) */
>         prev = cur;
>         cur = next;
>     }
>     return cur;
> }
>
> int main(void) {
>     for (int n = 0; n <= 10; n++)
>         printf("%lld ", fib_loop(n));
>     printf("\nfib(92) = %lld\n", fib_loop(92));
>     return 0;
> }
> ```
>
> </details>

<Quiz id="q8" />

## Challenge problems: recursion with backtracking {#challenge-problems}

The problems below are classic interview questions. Most use backtracking: at each level the function makes a choice, recurses on the rest, and then undoes the choice so that the next alternative starts from the same state. The recursion is the part to study; [Arrays](/introduction-to-arrays) and [Strings](/strings-in-c-are-special) cover the rest. Try each one before opening the solution.

### Reverse a string in place {#reverse-string}

Write `reverse(s, lo, hi)`, which reverses the characters `s[lo]` to `s[hi]` of a string recursively without a second array.

> [!SOLUTION] Show solution
> 1. Swap the outermost pair, `s[lo]` and `s[hi]`, then reverse the inside, `s[lo + 1]` to `s[hi - 1]`.
> 2. The base case is `lo >= hi`: zero or one character is already reversed. This also handles the empty string, where `hi` is -1.
> 3. For "ABCDEF" the swaps are A with F, B with E, and C with D; the next call has `lo = 3` and `hi = 2` and returns. A string of length $L$ needs $\lfloor L/2 \rfloor + 1$ calls, so here
>
>    $$
>    \lfloor 6/2 \rfloor + 1 = 4 \text{ calls}
>    $$
>
> 4. The program prints `FEDCBA level []`.
>
> <details><summary>Full program</summary>
>
> ```c title="reverse.c"
> #include <stdio.h>
> #include <string.h>
>
> void reverse(char s[], int lo, int hi) {
>     if (lo >= hi)                  /* zero or one character left */
>         return;
>     char t = s[lo];
>     s[lo] = s[hi];
>     s[hi] = t;
>     reverse(s, lo + 1, hi - 1);
> }
>
> int main(void) {
>     char s[] = "ABCDEF", t[] = "level", e[] = "";
>     reverse(s, 0, (int)strlen(s) - 1);
>     reverse(t, 0, (int)strlen(t) - 1);
>     reverse(e, 0, (int)strlen(e) - 1);
>     printf("%s %s [%s]\n", s, t, e);
>     return 0;
> }
> ```
>
> </details>

### All permutations of an array {#permutations}

Print every ordering of the distinct integers `{1, 2, 3}`, and leave the array in its original order afterwards.

> [!SOLUTION] Show solution
> 1. `permute(a, k, n)` assumes that slots 0 to $k - 1$ are already fixed. For slot $k$ it tries each remaining element in turn: swap `a[i]` into slot $k$, recurse with $k + 1$, then swap back.
> 2. When $k = n$ every slot is fixed, so the function prints the array. Slot 0 has 3 choices, slot 1 has 2 and slot 2 has 1, so there are
>
>    $$
>    3! = 3 \times 2 \times 1 = 6
>    $$
>
>    leaves, and Figure 4 shows them.
> 3. The swap back is the backtracking step. Without it, the next iteration would start from a scrambled array and some orderings would repeat while others were missed. Because of it, the program ends with `after: 1 2 3`.
>
> <details><summary>Full program</summary>
>
> ```c title="perms.c"
> #include <stdio.h>
>
> void swap(int *a, int *b) {
>     int t = *a;
>     *a = *b;
>     *b = t;
> }
>
> void permute(int a[], int k, int n) {    /* a[0..k-1] are fixed */
>     if (k == n) {
>         for (int i = 0; i < n; i++)
>             printf("%d ", a[i]);
>         printf("\n");
>         return;
>     }
>     for (int i = k; i < n; i++) {
>         swap(&a[k], &a[i]);              /* choose a[i] for slot k */
>         permute(a, k + 1, n);
>         swap(&a[k], &a[i]);              /* undo the choice */
>     }
> }
>
> int main(void) {
>     int a[] = {1, 2, 3};
>     permute(a, 0, 3);
>     printf("after: %d %d %d\n", a[0], a[1], a[2]);
>     return 0;
> }
> ```
>
> </details>

![A tree with root 1 2 3, three children 1 2 3, 2 1 3 and 3 2 1, and six leaves 1 2 3, 1 3 2, 2 1 3, 2 3 1, 3 2 1, 3 1 2 numbered #1 to #6.](figures/perm-tree.svg)

*Figure 4. The recursion tree of permute on {1, 2, 3}. Each level fixes one more slot.*

The program prints the six leaves from left to right. The third branch starts by swapping 1 and 3, which leaves 2 in the middle, so it prints `3 2 1` before `3 1 2`.

### Subset sum and equal partition {#subset-sum}

Given non-negative integers, decide whether some of them add up to a target. Then use that function to decide whether an array can be split into two parts with equal sums. Test with `{3, 34, 4, 12, 5, 2}` and targets 9 and 30, and with `{1, 5, 11, 5}` and `{1, 2, 5}` for the partition.

> [!SOLUTION] Show solution
> 1. Look at the last element. Either it is left out, and the first $n - 1$ elements must reach the target, or it is put in, and they must reach the target minus that element. The answer is yes if either branch says yes.
> 2. Base cases: a target of 0 is reached by the empty subset, and with no elements left any other target fails. An element larger than the remaining target can only be left out; this pruning is valid only because all elements are non-negative. With negative numbers it gives wrong answers: for `{-2, 5}` and target 3 it skips 5 and says no, although $-2 + 5 = 3$.
> 3. For target 9 the search first leaves out 2, then 5, and fails; it then puts 5 in and finds 4, so the first subset it reaches is $\{5, 4\}$, after 19 calls. No subset reaches 30: without 34 the total is only 26, and 34 alone is too big.
> 4. An array splits into two equal halves exactly when its total is even and some subset reaches half of it. `{1, 5, 11, 5}` has total 22 and the subset $\{11\}$ reaches 11. `{1, 2, 5}` has total 8, and no subset reaches 4. The program prints `1 0` twice.
> 5. Each element is either in or out, so the worst case explores $2^n$ subsets; for the six-element set that is
>
>    $$
>    2^6 = 64 \text{ subsets}
>    $$
>
>    Memoizing on the pair (n, target) reduces the work to about $n \times \text{target}$ calls.
>
> <details><summary>Full program</summary>
>
> ```c title="subset.c"
> #include <stdio.h>
> #include <stdbool.h>
>
> bool subset_sum(int a[], int n, int target) {   /* all a[i] >= 0 */
>     if (target == 0)
>         return true;                            /* empty subset */
>     if (n == 0)
>         return false;
>     if (a[n - 1] > target)                      /* too big: leave it out */
>         return subset_sum(a, n - 1, target);
>     return subset_sum(a, n - 1, target)         /* leave a[n-1] out */
>         || subset_sum(a, n - 1, target - a[n - 1]);   /* put it in */
> }
>
> bool can_partition(int a[], int n) {
>     int total = 0;
>     for (int i = 0; i < n; i++)
>         total += a[i];
>     return total % 2 == 0 && subset_sum(a, n, total / 2);
> }
>
> int main(void) {
>     int s[] = {3, 34, 4, 12, 5, 2}, p[] = {1, 5, 11, 5}, q[] = {1, 2, 5};
>     printf("%d %d\n", subset_sum(s, 6, 9), subset_sum(s, 6, 30));
>     printf("%d %d\n", can_partition(p, 4), can_partition(q, 3));
>     return 0;
> }
> ```
>
> </details>

### N queens {#n-queens}

Place $n$ queens on an $n \times n$ chessboard so that no two share a row, a column or a diagonal. Count the solutions for $n = 1$ to 8.

> [!SOLUTION] Show solution
> 1. Each row holds exactly one queen, so store the board as `col[r]`, the column of the queen in row `r`, and place queens row by row.
> 2. A new queen at row `row`, column `c` conflicts with the queen in an earlier row `r` if the columns are equal or if it lies on a diagonal, which means the column distance equals the row distance:
>
>    $$
>    |\text{col}[r] - c| = \text{row} - r
>    $$
>
>    The function `abs` is declared in `<stdlib.h>`.
> 3. `solve` tries every safe column in the current row and recurses to the next row. Reaching `row == n` means all queens are placed, which counts as one solution. Overwriting `col[row]` on the next try undoes the previous choice, so no explicit undo is needed.
> 4. For $n = 4$ the search places row 0 at column 0, finds row 1 at column 2 a dead end, tries column 3, reaches row 2 at column 1, and then finds no safe square in row 3. It backtracks to row 0 and finds the first solution, columns 1, 3, 0, 2. The program prints 1, 0, 0, 2, 10, 4, 40 and 92 solutions for $n = 1$ to 8.
> 5. The depth is only $n + 1$ frames; the cost is in the breadth of the search.
>
> <details><summary>Full program</summary>
>
> ```c title="nqueens.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> /* col[r] is the column of the queen in row r */
> int safe(int col[], int row, int c) {
>     for (int r = 0; r < row; r++)
>         if (col[r] == c || abs(col[r] - c) == row - r)
>             return 0;               /* same column or same diagonal */
>     return 1;
> }
>
> int solve(int col[], int row, int n) {   /* counts the solutions */
>     if (row == n)
>         return 1;                   /* every row has a queen */
>     int count = 0;
>     for (int c = 0; c < n; c++)
>         if (safe(col, row, c)) {
>             col[row] = c;
>             count += solve(col, row + 1, n);
>         }
>     return count;
> }
>
> int main(void) {
>     int col[8];
>     for (int n = 1; n <= 8; n++)
>         printf("%d queens: %d solutions\n", n, solve(col, 0, n));
>     return 0;
> }
> ```
>
> </details>

### Word search in a grid {#word-search}

A grid of letters and a word are given. Decide whether the word can be spelled by moving between horizontally or vertically adjacent cells, using each cell at most once. Use this grid and the words ABCCED, SEE, ABCB and ADA. The solution sets the grid size with `#define` ([The C Preprocessor](/the-c-preprocessor#object-like-macros)) and passes the grid as a [two-dimensional array](/introduction-to-arrays#multidimensional).

| | col 0 | col 1 | col 2 | col 3 |
|---|---|---|---|---|
| **row 0** | A | B | C | E |
| **row 1** | S | F | C | S |
| **row 2** | A | D | E | E |
| **row 3** | A | B | E | E |

> [!SOLUTION] Show solution
> 1. `search(r, c, w)` asks whether the rest of the word, `w`, can be spelled starting at cell (r, c). If `w` is empty, every letter has been matched. If the cell is off the grid, already used, or holds a different letter, this path fails.
> 2. Otherwise mark the cell as used, try the four neighbours with the rest of the word, and unmark the cell before returning. The unmarking is the backtracking step: another path may need this cell.
> 3. ABCCED is found along (0,0), (0,1), (0,2), (1,2), (2,2), (2,1). SEE is found starting at (1,3). ABCB fails because the only B next to that C is the one already used. ADA fails because D has only one neighbouring A, which is already used. The program prints yes, yes, no, no.
> 4. The depth is the word length plus one, so ABCCED needs at most
>
>    $$
>    6 + 1 = 7 \text{ frames}
>    $$
>
>    and the outer function tries every starting cell. The key function is below; the full program adds the outer loop over starting cells and the grid.
>
> <details><summary>Key function</summary>
>
> ```c title="wordsearch.c" id="search-key"
> bool search(char g[ROWS][COLS], bool used[ROWS][COLS],
>             int r, int c, const char *w) {
>     if (*w == '\0')
>         return true;                       /* every letter matched */
>     if (r < 0 || r >= ROWS || c < 0 || c >= COLS)
>         return false;                      /* off the grid */
>     if (used[r][c] || g[r][c] != *w)
>         return false;
>     used[r][c] = true;                     /* choose this cell */
>     bool found = search(g, used, r - 1, c, w + 1)
>               || search(g, used, r + 1, c, w + 1)
>               || search(g, used, r, c - 1, w + 1)
>               || search(g, used, r, c + 1, w + 1);
>     used[r][c] = false;                    /* undo the choice */
>     return found;
> }
> ```
>
> </details>

<details><summary>Full program</summary>

```c title="wordsearch.c"
#include <stdio.h>
#include <stdbool.h>

#define ROWS 4
#define COLS 4

bool search(char g[ROWS][COLS], bool used[ROWS][COLS],
            int r, int c, const char *w) {
    if (*w == '\0')
        return true;                       /* every letter matched */
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS)
        return false;                      /* off the grid */
    if (used[r][c] || g[r][c] != *w)
        return false;
    used[r][c] = true;                     /* choose this cell */
    bool found = search(g, used, r - 1, c, w + 1)
              || search(g, used, r + 1, c, w + 1)
              || search(g, used, r, c - 1, w + 1)
              || search(g, used, r, c + 1, w + 1);
    used[r][c] = false;                    /* undo the choice */
    return found;
}

bool exists(char g[ROWS][COLS], const char *w) {
    bool used[ROWS][COLS] = {{false}};
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (search(g, used, r, c, w))
                return true;
    return false;
}

int main(void) {
    char g[ROWS][COLS] = {{'A', 'B', 'C', 'E'}, {'S', 'F', 'C', 'S'},
                          {'A', 'D', 'E', 'E'}, {'A', 'B', 'E', 'E'}};
    const char *words[] = {"ABCCED", "SEE", "ABCB", "ADA"};
    for (int i = 0; i < 4; i++)
        printf("%s: %s\n", words[i], exists(g, words[i]) ? "yes" : "no");
    return 0;
}
```

</details>

### Exercise: the largest element by halving {#exercise-halving}

`largest(a, n)` from the [arrays section](#arrays) keeps $n$ frames alive. Write `largest_dc(a, lo, hi)`, which returns the largest of `a[lo]` to `a[hi - 1]` by splitting the range into two halves and returning the larger of their two answers. For $n = 1000$, how many calls does it make, and how many of its frames are alive at the deepest point?

> [!SOLUTION] Show solution
> 1. The base case is a range of one element, `hi - lo == 1`, which returns `a[lo]`. Otherwise compute `mid = lo + (hi - lo) / 2`, call `largest_dc(a, lo, mid)` and `largest_dc(a, mid, hi)`, and return the larger result. Writing `mid` this way keeps `lo + hi` from overflowing on huge ranges.
> 2. Every call either is a leaf holding one element or splits its range into two non-empty parts, so the calls form a tree with $n$ leaves in which every inner call has two children. Such a tree has $n - 1$ inner calls, so the total is
>
>    $$
>    n + (n - 1) = 2n - 1 = 1999
>    $$
>
> 3. Each level halves the range, rounding up in the worst case, so the deepest path has $\lceil \log_2 n \rceil + 1$ frames. For $n = 1000$, $2^{10} = 1024$ is the first power of 2 that is at least 1000, so the depth is
>
>    $$
>    10 + 1 = 11 \text{ frames}
>    $$
>
> 4. The halving version makes about twice as many calls as `largest`, 1999 against 1000, but it needs 11 frames instead of 1000, and a million elements need only 21. A version instrumented to count gives exactly these numbers, and on `{34, 15, 88, 2, 23}` it returns 88 after 9 calls with 4 frames.

The memo table and the counters in this chapter had to be passed down as parameters, because a function's local variables disappear when its frame does. [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#static-storage) shows variables that outlive a single call.
