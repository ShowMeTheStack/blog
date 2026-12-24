---
title: "Binary Search 2: Guessing a Number with Feedback, Integer Square Root by Halving and More"
slug: "binary-search-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three binary searches that run on numbers instead of an array: guessing a hidden number from a judge's answers, the whole-number square root, and the k-th positive number missing from a sorted array."
tags: [data-structures, algorithms, interview-problems, binary-search, c]
series: "Data Structures and Algorithms"
series_order: 16
teaches: [lc374-guess-number-higher-or-lower, lc69-sqrtx, lc1539-kth-missing-positive-number]
mentions: [lower-bound-upper-bound]
prerequisites: [binary-search, binary-search-problems-1]
merged_from: []
---

Binary search keeps a range that must contain the answer and halves it with one yes or no question per round. The chapter on [binary search](/binary-search#invariant) showed why the loop is correct, and [the previous problem chapter](/binary-search-problems-1) used it to find a value, a place and the first broken build. In each of those problems there was a list of positions to look at, or a function that tested one build.

In this chapter the array disappears. The range that gets halved is a range of numbers, and the question about the middle number is computed on the spot: a judge answers it, a product answers it, or a count of gaps answers it. The three problems are guessing a hidden number, finding the whole-number square root of a number, and finding the k-th positive number that is missing from a sorted array. The first two use the closed range of the classic search, which stops when it hits the answer or keeps the last yes it has seen, and the third uses the half-open range that looks for a first place.

## Guess the hidden number {#lc374}

Practise it on LeetCode: 374. Guess Number Higher or Lower.

A friend thinks of a whole number from 1 to $n$ and keeps it hidden. You may call `judge(x)` for any number `x`. The judge returns 0 when `x` is the hidden number, 1 when the hidden number is bigger than `x`, and $-1$ when it is smaller. Find the hidden number with as few calls as possible.

Our example has $n = 50$ and the hidden number 37, which is stored in a variable that only `main` sets. The function must return 37.

### Brute force {#lc374-brute}

The direct method asks about 1, then 2, then 3, and so on, until the judge answers 0. For the hidden number 37 this costs 37 questions, and in the worst case it costs $n$ questions. When $n$ is one million, a single unlucky game takes a million questions. The method uses only the answer 0, and it ignores the information in the answers 1 and $-1$.

<details><summary>Brute force program</summary>

```c title="guess_number_brute.c"
#include <stdio.h>

int secret_b;    /* the hidden number */

int judge_b(int x)
{
    if (x == secret_b)
        return 0;
    return secret_b > x ? 1 : -1;
}

/* brute force: try 1, 2, 3, ... */
int guess_number_brute(int n)
{
    int x;
    for (x = 1; x <= n; x++)
        if (judge_b(x) == 0)
            return x;
    return -1;
}

int main(void)
{
    secret_b = 37;
    printf("the secret is %d\n", guess_number_brute(50));
    return 0;
}
```

```text output-of="guess_number_brute.c"
the secret is 37
```

</details>

### The key observation {#lc374-idea}

Every answer other than 0 removes a whole side. If `judge(x)` returns 1, the hidden number is above `x`, so `x` and everything below it can be dropped. If it returns $-1$, the number is below `x`, so `x` and everything above it can be dropped. This is the situation of a binary search, with the numbers 1 to $n$ taking the place of the array positions and the judge taking the place of the comparison of `a[mid]` with the key. No array exists, and none is needed.

The invariant is the usual one: the hidden number lies in `lo..hi`. Asking about the middle of that range removes half of it whatever the answer is, and an answer of 0 ends the game early. The loop is the closed-range shape of the [first problem of the previous chapter](/binary-search-problems-1#lc704).

### The solution in C {#lc374-code}

The function starts with `lo = 1` and `hi = n`. Each round computes `mid` as `lo + (hi - lo) / 2`, which cannot overflow, and calls the judge once. The answer is stored in `r` so that the round costs exactly one question. When `r` is 0 the function returns `mid`. When `r` is positive the hidden number is above `mid` and `lo` becomes `mid + 1`; otherwise `hi` becomes `mid - 1`. The final `return -1` is reached only when the range becomes empty, which cannot happen when the hidden number really lies in 1 to $n$.

```c id="lc374-core"
/* the secret is in 1..n; find it */
int guess_number(int n)
{
    int lo = 1, hi = n, mid, r;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        r = judge(mid);
        if (r == 0)
            return mid;
        if (r > 0)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="guess_number.c"
#include <stdio.h>

int secret;       /* the hidden number */
int asked = 0;    /* how many questions we have asked */

/* 0 if x is the secret, 1 if the secret is bigger than x,
   -1 if the secret is smaller than x */
int judge(int x)
{
    asked++;
    if (x == secret)
        return 0;
    return secret > x ? 1 : -1;
}

/* the secret is in 1..n; find it */
int guess_number(int n)
{
    int lo = 1, hi = n, mid, r;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        r = judge(mid);
        if (r == 0)
            return mid;
        if (r > 0)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

int main(void)
{
    int r;
    secret = 37;
    r = guess_number(50);
    printf("the secret is %d, found with %d questions\n", r, asked);
    return 0;
}
```

</details>

```text id="lc374-out" output-of="guess_number.c"
the secret is 37, found with 6 questions
```

<SeeLink src="verify/see/guess_number.c" output="lc374-out" label="Step through this in See" />

### Trace on our example {#lc374-trace}

The six questions of our example go as follows. In question 1 the range is 1 to 50 and `mid` is 25. The judge answers 1, so `lo` becomes 26. In question 2 the range is 26 to 50 and `mid` is 38. The judge answers $-1$, so `hi` becomes 37. In question 3 the range is 26 to 37 and `mid` is 31; the answer 1 moves `lo` to 32. In question 4 the range is 32 to 37 and `mid` is 34; the answer 1 moves `lo` to 35. In question 5 the range is 35 to 37 and `mid` is 36; the answer 1 moves `lo` to 37. In question 6 the range is the single number 37, `mid` is 37 and the judge answers 0.

The sizes of the range before each question are 50, 25, 12, 6, 3 and 1, so each question removed about half of what was left. The program prints that it found 37 with 6 questions, against 37 for the brute force.

### Cost and edge cases {#lc374-cost}

A question that does not hit leaves at most half of the numbers. A range of $m$ numbers becomes a range of at most $\lfloor m/2 \rfloor$ numbers, because `mid` leaves together with one side and the larger side has at most $\lfloor m/2 \rfloor$ numbers. After $r$ questions at most $\lfloor n / 2^r \rfloor$ numbers remain, and the loop ends when none remain, so the number of questions is at most $\lfloor \log_2 n \rfloor + 1$. For $n = 50$ this is 6, which our example used. For $n = 1{,}000{,}000$ it is 20 and for $n = 2^{31} - 1$ it is 31. The time is $O(\log n)$ questions and the extra space is $O(1)$.

Edge cases follow from the same loop.

- One number: with $n = 1$ the range is 1 to 1, and the first question returns 0.
- The ends of the range: with $n = 100$, the hidden number 1 takes 6 questions and the hidden number 100 takes 7. The extreme numbers are found like any other, only the path leans to one side.
- A very large $n$: with $n = 2^{31} - 1$ the sum `lo + hi` would pass the largest `int`, so the midpoint has to be written as `lo + (hi - lo) / 2`.
- A hidden number outside 1 to $n$: the range empties and the function returns $-1$.

> [!NOTE] Interview corner
> **What to say aloud.** "This is a binary search over the numbers 1 to $n$, with the judge as the comparison. The invariant is that the hidden number lies in `lo..hi`. I ask about the middle, store the answer once, and move one bound past `mid`. It takes at most $\lfloor \log_2 n \rfloor + 1$ questions."
>
> **Usual follow-ups.** What to do when $n$ is unknown: ask about 1, 2, 4, 8 and so on until the judge says smaller, then search inside the last doubling, as in [exponential search](/binary-search#exponential). What to do when the judge may answer wrongly sometimes, which needs repeated questions. The exact worst case, which is $\lceil \log_2 (n+1) \rceil$ questions.
>
> **Classic mistakes.** Swapping the two directions, so that a positive answer moves `hi`; setting `lo = mid` or `hi = mid`, which can loop forever; calling the judge twice in one round and so paying for two questions; and computing `(lo + hi) / 2` for a large $n$.

<Quiz id="q1" />

## Whole-number square root {#lc69}

Practise it on LeetCode: 69. Sqrt(x).

Given a whole number $x$ with $0 \le x \le 2{,}147{,}483{,}647$, the largest value of an `int`, find the largest whole number $m$ with $m \cdot m \le x$. The function may not call `sqrt` or use floating point.

Our example is $x = 50$. Since $7 \cdot 7 = 49$ is at most 50 and $8 \cdot 8 = 64$ is above 50, the answer is 7.

### Brute force {#lc69-brute}

Try $m = 1, 2, 3, \dots$ and stop at the last $m$ whose square is still at most $x$. For $x = 50$ the loop looks at 8 candidates. The loop runs about $\sqrt{x}$ rounds, and for the largest `int` that is 46,340 rounds. One call is cheap, but a program that evaluates it for millions of values of $x$ pays that price every time. The brute force program writes its test as `m + 1 <= x / (m + 1)` so that no product is formed.

<details><summary>Brute force program</summary>

```c title="isqrt_brute.c"
#include <stdio.h>

/* x >= 0. Tries m = 1, 2, 3, ... until (m + 1) * (m + 1) > x. */
int isqrt_brute(int x)
{
    int m = 0;
    while (m + 1 <= x / (m + 1))
        m++;
    return m;
}

int main(void)
{
    int r;
    r = isqrt_brute(50);
    printf("isqrt_brute(50) = %d\n", r);
    return 0;
}
```

```text output-of="isqrt_brute.c"
isqrt_brute(50) = 7
```

</details>

### The key observation {#lc69-idea}

Ask the question "is $m \cdot m \le x$?" for $m = 1, 2, 3, \dots$. For $x = 50$ the answers are yes for 1 to 7 and no from 8 on: a run of yeses followed by a run of noes. The answer to the problem is the last yes, and a list of that shape can be searched by halving. The range is the numbers 1 to $x$, and each round tests the middle number. A yes means that `mid` may be the answer, so it is stored in `ans` and the search continues above it with `lo = mid + 1`. A no means that `mid` and everything above are too big, so `hi = mid - 1`. When the range is empty, `ans` holds the last yes.

The test needs care, because `mid * mid` does not fit in an `int` once `mid` is above 46,340. For $x$ near the largest `int` the first midpoint is about a billion, and its square overflows, which is undefined behaviour in C. The program therefore tests `mid <= x / mid`. The two tests agree: for a positive integer `mid`, the real number $x / mid$ is at least `mid` exactly when $mid \cdot mid \le x$, and since `mid` is a whole number it is at most the real quotient exactly when it is at most the rounded-down quotient that C computes. The division never overflows and never divides by zero, because `lo` starts at 1 and `mid` is never below `lo`.

### The solution in C {#lc69-code}

The function keeps `ans = 0`, which is also the answer for $x = 0$. The loop is the closed-range shape: it runs while `lo <= hi` and moves one bound past `mid` in every round. A yes records `mid` and raises `lo`; a no lowers `hi`. At the end every number below the final `lo` has answered yes or lies below a recorded yes, and every number above the final `hi` has answered no.

```c title="isqrt.c"
#include <stdio.h>

/* x >= 0. Returns the largest m with m * m <= x.
   m * m <= x is tested as m <= x / m, which cannot overflow. */
int isqrt(int x)
{
    int lo = 1, hi = x, mid, ans = 0;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (mid <= x / mid) {
            ans = mid;
            lo = mid + 1;
        } else
            hi = mid - 1;
    }
    return ans;
}

int main(void)
{
    int r;
    r = isqrt(50);
    printf("isqrt(50) = %d\n", r);
    return 0;
}
```

```text id="lc69-out" output-of="isqrt.c"
isqrt(50) = 7
```

<SeeLink src="verify/see/isqrt.c" output="lc69-out" label="Step through this in See" />

### Trace on our example {#lc69-trace}

The trace shows two runs. For $x = 50$ the range starts as 1 to 50. In step 1, `mid` is 25 and $50 / 25$ is 2, so 25 is not at most 2 and `hi` becomes 24. In step 2, `mid` is 12 and $50 / 12$ is 4, so `hi` becomes 11. In step 3, `mid` is 6 and $50 / 6$ is 8, so 6 passes: `ans` becomes 6 and `lo` becomes 7. In step 4 the range is 7 to 11 and `mid` is 9; the quotient 5 is smaller than 9, so `hi` becomes 8. In step 5 the range is 7 to 8 and `mid` is 7; the quotient is 7, so 7 passes, `ans` becomes 7 and `lo` becomes 8. In step 6 the range is the single number 8, the quotient is 6, so `hi` becomes 7. Now `lo` is 8 and `hi` is 7, the range is empty, and the answer is 7. The six steps were enough, against the eight candidates of the brute force.

The second run is a perfect square, $x = 16$. In step 2 the range is 1 to 7 and `mid` is 4; the quotient is 4, and 4 is at most 4, so `ans` becomes 4. The two remaining steps find that 6 and 5 are too big, and the answer is 4. A perfect square passes the test with equality, which is why the comparison is `<=`.

<details><summary>Trace of the run</summary>

```text id="lc69-trace"
isqrt(50): start lo=1 hi=50 ans=0
 step 1: lo=1 hi=50 mid=25 x/mid=2, mid <= x/mid is no -> hi=24
 step 2: lo=1 hi=24 mid=12 x/mid=4, mid <= x/mid is no -> hi=11
 step 3: lo=1 hi=11 mid=6 x/mid=8, mid <= x/mid is yes -> ans=6 lo=7
 step 4: lo=7 hi=11 mid=9 x/mid=5, mid <= x/mid is no -> hi=8
 step 5: lo=7 hi=8 mid=7 x/mid=7, mid <= x/mid is yes -> ans=7 lo=8
 step 6: lo=8 hi=8 mid=8 x/mid=6, mid <= x/mid is no -> hi=7
 stop: lo=8 > hi=7, answer 7
isqrt(16): start lo=1 hi=16 ans=0
 step 1: lo=1 hi=16 mid=8 x/mid=2, mid <= x/mid is no -> hi=7
 step 2: lo=1 hi=7 mid=4 x/mid=4, mid <= x/mid is yes -> ans=4 lo=5
 step 3: lo=5 hi=7 mid=6 x/mid=2, mid <= x/mid is no -> hi=5
 step 4: lo=5 hi=5 mid=5 x/mid=3, mid <= x/mid is no -> hi=4
 stop: lo=5 > hi=4, answer 4
```

</details>

### Cost and edge cases {#lc69-cost}

The range 1 to $x$ holds $x$ numbers and every round leaves at most half of them, so the loop runs at most $\lfloor \log_2 x \rfloor + 1$ rounds. For $x = 50$ that is 6, which the trace used. For the largest `int` it is 31 rounds, against 46,340 for the brute force. The time is $O(\log x)$ and the extra space is $O(1)$.

Edge cases:

- $x = 0$: `hi` is 0 and `lo` is 1, so the loop does not run and the function returns 0. This is also why the division is safe.
- $x = 1$: the range is 1 to 1, `mid` is 1, the test $1 \le 1$ passes and the answer is 1.
- $x = 15$ and $x = 16$: the answers are 3 and 4, so the answer jumps when $x$ reaches a perfect square.
- Largest inputs: $x = 2{,}147{,}395{,}600$, which is 46,340 times 46,340, and $x = 2{,}147{,}483{,}647$ both give 46,340. The next square, 46,341 times 46,341, is 2,147,488,281, which is above the largest `int`.

> [!NOTE] Interview corner
> **What to say aloud.** "The question $m \cdot m \le x$ is yes up to the answer and no after it, so the answer is the last yes and I can binary search. I keep the last yes in `ans`, and I write the test as `mid <= x / mid` so that nothing overflows."
>
> **Usual follow-ups.** A square root with decimals, which is a binary search on real numbers for a fixed number of rounds, or Newton's method $m \leftarrow (m + x/m)/2$, which converges in a few steps. The cube root and other roots. Starting `hi` at $\min(x, 46340)$ for 32-bit inputs, which shortens the search slightly.
>
> **Classic mistakes.** Writing `mid * mid <= x` and overflowing; returning `mid` or `lo` at the end instead of `ans`; starting `lo` at 0 and dividing by zero; and setting `hi = mid` after a no, which can loop forever.

<Quiz id="q2" />

<Quiz id="q3" />

## The k-th missing number {#lc1539}

Practise it on LeetCode: 1539. Kth Missing Positive Number.

An array `a` holds $n$ different positive whole numbers in increasing order. The positive whole numbers that do not appear in `a` form their own increasing list. Given $k \ge 1$, return the $k$-th number of that list.

Our array is 3, 5, 6, 10, 13 with $n = 5$. The numbers missing from it are 1, 2, 4, 7, 8, 9, 11, 12, 14, 15 and so on. The 4th missing number is 7 and the 10th is 15.

### Brute force {#lc1539-brute}

Walk through the numbers 1, 2, 3, ... and keep a counter of the ones that are not in the array. A pointer into the array tells whether the current number is present. Stop when the counter reaches $k$. For $k = 4$ the walk stops at 7, and for $k = 10$ it stops at 15. The answer is never more than $n + k$: among the numbers 1 up to the answer exactly $k$ are missing and the rest are array elements, of which there are at most $n$. The walk therefore takes up to $n + k$ steps, and for $k$ near a billion that is a billion steps.

<details><summary>Brute force program</summary>

```c title="kth_missing_brute.c"
#include <stdio.h>

/* brute force: walk 1, 2, 3, ... and count the
   numbers that are not in the array; stop at the k-th */
int kth_missing_brute(const int a[], int n, int k)
{
    int i = 0, x = 0, missed = 0;
    while (missed < k) {
        x++;
        if (i < n && a[i] == x)
            i++;
        else
            missed++;
    }
    return x;
}

int main(void)
{
    int a[5] = {3, 5, 6, 10, 13};
    int r;
    r = kth_missing_brute(a, 5, 4);
    printf("4th missing number: %d\n", r);
    r = kth_missing_brute(a, 5, 10);
    printf("10th missing number: %d\n", r);
    return 0;
}
```

```text output-of="kth_missing_brute.c"
4th missing number: 7
10th missing number: 15
```

</details>

### The key observation {#lc1539-idea}

Look at one array element, `a[i]`, with $i$ counting from 0. There are `a[i] - 1` positive numbers below it, and `i` of those are array elements. So `a[i] - (i + 1)` of them are missing. For our array these counts are 2, 3, 3, 6, 8: for example, below 10 the missing numbers are 1, 2, 4, 7, 8 and 9, which is 6 of them, and 10 - 4 = 6.

These counts never decrease as $i$ grows, because the array is strictly increasing, so `a[i+1]` is at least `a[i] + 1`. That makes "at least $k$ numbers are missing below `a[i]`" a question whose answer is no for small $i$ and yes from some index on. Let `lo` be the first index where the answer is yes, or $n$ when there is none. Then fewer than $k$ numbers are missing below `a[lo-1]`, so the answer lies above `a[lo-1]`, and at least $k$ are missing below `a[lo]`, so the answer lies below `a[lo]`. The array elements smaller than the answer are therefore exactly `a[0]` to `a[lo-1]`, which is `lo` of them. Among the numbers 1 up to the answer, $k$ are missing and `lo` are present, so the answer is `lo + k`.

The task has become the search for the first place where a test turns true, which is the half-open shape of [where a value belongs](/binary-search-problems-1#lc35).

### The solution in C {#lc1539-code}

The range of candidate answers for `lo` is the positions 0 to $n$, so `hi` starts at `n` and the loop runs while `lo < hi`. In a round, `mid` is always below $n$, so `a[mid]` exists. The count `miss` is computed as in the observation. If `miss < k`, fewer than $k$ numbers are missing below `a[mid]`, so the first yes is further right and `lo = mid + 1`. Otherwise `mid` may be the first yes, so `hi = mid`. When the loop ends `lo` is the first index with `miss >= k`, and the function returns `lo + k`.

```c id="lc1539-core"
int kth_missing(const int a[], int n, int k)
{
    int lo = 0, hi = n, mid, miss;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        miss = a[mid] - (mid + 1);
        if (miss < k)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo + k;
}
```

<details><summary>Full program</summary>

```c title="kth_missing.c"
#include <stdio.h>

/* a[0..n-1]: different positive whole numbers in
   increasing order. Returns the k-th positive whole
   number (k >= 1) that is not in the array.
   miss = a[mid] - (mid + 1) is how many positive
   numbers below a[mid] are missing from the array. */
int kth_missing(const int a[], int n, int k)
{
    int lo = 0, hi = n, mid, miss;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        miss = a[mid] - (mid + 1);
        if (miss < k)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo + k;
}

int main(void)
{
    int a[5] = {3, 5, 6, 10, 13};
    int r;
    r = kth_missing(a, 5, 4);
    printf("4th missing number: %d\n", r);
    r = kth_missing(a, 5, 10);
    printf("10th missing number: %d\n", r);
    return 0;
}
```

</details>

```text id="lc1539-out" output-of="kth_missing.c"
4th missing number: 7
10th missing number: 15
```

<SeeLink src="verify/see/kth_missing.c" output="lc1539-out" label="Step through this in See" />

### Trace on our example {#lc1539-trace}

For $k = 4$ the range starts as `lo = 0`, `hi = 5`. In step 1, `mid` is 2, `a[mid]` is 6 and `miss` is $6 - 3 = 3$. Since 3 is below 4, `lo` becomes 3. In step 2, `mid` is 4, `a[mid]` is 13 and `miss` is 8, which is not below 4, so `hi` becomes 4. In step 3, `mid` is 3, `a[mid]` is 10 and `miss` is 6, so `hi` becomes 3. Now `lo` and `hi` are both 3, and the answer is $3 + 4 = 7$.

For $k = 10$ the first step is the same and `lo` becomes 3. In step 2, `miss` is 8, which is below 10, so `lo` becomes 5. The range is empty at `lo = hi = 5`, and the answer is $5 + 10 = 15$. Every count in the array was below 10, so the answer lies beyond the last element.

For $k = 2$ the three steps keep lowering `hi` until `lo = hi = 0`, and the answer is $0 + 2 = 2$. The smallest count, 2 at `a[0]`, already reaches $k$, so the answer is below the first element.

<details><summary>Trace of the run</summary>

```text id="lc1539-trace"
kth_missing(k=4): start lo=0 hi=5
 step 1: lo=0 hi=5 mid=2 a[mid]=6 miss=3, miss < k is yes -> lo=3
 step 2: lo=3 hi=5 mid=4 a[mid]=13 miss=8, miss < k is no -> hi=4
 step 3: lo=3 hi=4 mid=3 a[mid]=10 miss=6, miss < k is no -> hi=3
 stop: lo=hi=3, answer lo + k = 7
kth_missing(k=10): start lo=0 hi=5
 step 1: lo=0 hi=5 mid=2 a[mid]=6 miss=3, miss < k is yes -> lo=3
 step 2: lo=3 hi=5 mid=4 a[mid]=13 miss=8, miss < k is yes -> lo=5
 stop: lo=hi=5, answer lo + k = 15
kth_missing(k=2): start lo=0 hi=5
 step 1: lo=0 hi=5 mid=2 a[mid]=6 miss=3, miss < k is no -> hi=2
 step 2: lo=0 hi=2 mid=1 a[mid]=5 miss=3, miss < k is no -> hi=1
 step 3: lo=0 hi=1 mid=0 a[mid]=3 miss=2, miss < k is no -> hi=0
 stop: lo=hi=0, answer lo + k = 2
trace matches the real functions: yes
```

</details>

### Cost and edge cases {#lc1539-cost}

The loop searches the $n + 1$ positions 0 to $n$. A round with a range of $m$ positions leaves at most $\lfloor m/2 \rfloor$ positions, since `lo = mid + 1` leaves $m - \lfloor m/2 \rfloor - 1$ and `hi = mid` leaves $\lfloor m/2 \rfloor$. The range starts at size $n$, so there are at most $\lfloor \log_2 n \rfloor + 1$ rounds. For $n = 5$ that is 3, which the run for $k = 4$ used. The time is $O(\log n)$, independent of $k$, and the extra space is $O(1)$. The brute force takes up to $n + k$ steps.

Edge cases:

- Empty array: $n = 0$, the loop does not run and the answer is `lo + k`, which is $k$.
- $k$ below the first element: the answer is $k$ itself, as for $k = 2$ above.
- $k$ beyond the array: the answer is $n + k$, as for $k = 10$ above. The array 1, 2, 3 with $k = 1$ gives 4.
- An array that starts at 1 and has no gaps: every count is 0, so the answer is always $n + k$.
- Overflow: `a[mid] - (mid + 1)` is a difference of values that fit in an `int`, so it does not overflow. The final `lo + k` stays in range when the answer itself does.

> [!NOTE] Interview corner
> **What to say aloud.** "For each index, `a[i] - (i + 1)` counts the missing numbers below `a[i]`, and that count never decreases. I find the first index where it reaches $k$ with a half-open binary search. The elements below the answer are exactly the ones before that index, so the answer is `lo + k`."
>
> **Usual follow-ups.** The same count gives the single missing number in a sorted array. A start value other than 1. The case where the array may contain repeated values, which needs the count of distinct elements instead of the index. A linear solution as a first answer, then the logarithmic one.
>
> **Classic mistakes.** Using `miss <= k`, which returns a number that is in the array; returning `lo + k - 1`; forgetting that `hi` must start at $n$ so that answers beyond the last element are possible; and writing `a[mid] - mid`, which counts from 0 instead of from 1.

<Quiz id="q4" />

## Three questions that are computed {#computed}

All three problems halve a range of numbers and answer the middle question by calculation. The judge in the first problem returns a direction, the second problem compares `mid` with $x / mid$, and the third compares a count of gaps with $k$. In the first two the range is closed and the loop stops on a hit or records the last yes. In the third the range is half-open and the loop looks for the first yes. In every case the number of rounds is at most $\lfloor \log_2 n \rfloor + 1$ for a range of $n$ candidates, and the extra space is constant.

As a last exercise, run the third problem by hand on the array 2, 4, 7, 9 with $k = 5$. Write down the four counts `a[i] - (i + 1)`, find the first one that is at least $k$, and check the answer against the list of missing numbers 1, 3, 5, 6, 8.

<Quiz id="q5" />
