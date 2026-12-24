---
title: "Prefix Sums 2: Best Contiguous Sum and Best Contiguous Sum on a Circle"
slug: "prefix-sums-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems solved with Kadane's one-pass idea: the largest sum of a stretch of neighbouring elements, and the same question when the array is read round a circle, where the best answer leaves out the smallest stretch."
tags: [data-structures, algorithms, interview-problems, prefix-sums, c]
series: "Data Structures and Algorithms"
series_order: 75
teaches: [lc53-maximum-subarray, lc918-maximum-sum-circular-subarray]
mentions: [range-sum-query, subarray-sum-problems, subarray-sum-equals-k-with-hashmap, kadane-maximum-subarray]
prerequisites: [prefix-sums-and-subarray-problems, prefix-sums-problems-1]
merged_from: []
---

[Prefix sums](/prefix-sums-and-subarray-problems#prefix-sums) turn any range sum into one subtraction, and [Kadane's algorithm](/prefix-sums-and-subarray-problems#kadane) uses the same idea to find the stretch with the largest sum in one pass. The [previous problem chapter](/prefix-sums-problems-1) used a running total to answer range sums, to find a balance point and to find a smallest safe starting value. Here the running total is replaced by a running best.

Two problems follow. The first asks for the largest sum of a stretch of neighbouring elements. The second asks the same question when the elements sit on a circle, so that a stretch may run off the right end and continue from the left.

## The stretch with the largest sum {#lc53}

Practise it on LeetCode: 53. Maximum Subarray.

Given a non-empty array of integers, which may be negative, find the largest sum that a non-empty stretch of neighbouring elements can have. A stretch $a[i..j]$ is the elements from index $i$ to index $j$ inclusive.

Our example is $a = 5, -9, 6, -2, 3, -8, 4$, with seven elements. The stretch $a[2..4] = 6, -2, 3$ has sum 7, and no other stretch does better, so the answer is 7. A second array, $-3, -1, -2$, has answer $-1$. The stretch must contain at least one element, so the empty stretch with sum 0 is not allowed, and when every element is negative the best choice is the single largest element.

### Brute force {#lc53-brute}

The direct method tries every start $i$ and extends the end $j$ one element at a time, keeping a running sum for the current stretch and remembering the largest sum seen. The variable holding the best starts at $a[0]$ and not at 0, because a start of 0 would let the empty stretch win on an all-negative array. A start $i$ has $n - i$ possible ends, so the total number of stretches is $n + (n-1) + \dots + 1 = n(n+1)/2$. For the example that is 28 sums. For an array of a hundred thousand elements it is about five billion, which is far too slow, so the cost is $\Theta(n^2)$.

<details><summary>Brute force program</summary>

```c title="max_sub_brute.c"
#include <stdio.h>

/* Every start i, extend the end j, keep a running sum. */
long max_sub_brute(const int a[], int n)
{
    long best = a[0];
    int i, j;
    for (i = 0; i < n; i++) {
        long s = 0;
        for (j = i; j < n; j++) {
            s += a[j];
            if (s > best)
                best = s;
        }
    }
    return best;
}

int main(void)
{
    int a[7] = {5, -9, 6, -2, 3, -8, 4};
    printf("best sum %ld\n", max_sub_brute(a, 7));
    return 0;
}
```

```text output-of="max_sub_brute.c"
best sum 7
```

</details>

### The key observation {#lc53-idea}

Two views of the same fact lead to the solution. The first uses prefix sums. Let $P[j]$ be the sum of the first $j$ elements, with $P[0] = 0$. For our example $P = 0, 5, -4, 2, 0, 3, -5, -1$. The stretch $a[i..j-1]$ has sum $P[j] - P[i]$, so the best stretch that ends at $a[j-1]$ is $P[j]$ minus the smallest earlier $P$. At $j = 5$ the value is $P[5] = 3$ and the smallest earlier value is $P[2] = -4$, which gives $3 - (-4) = 7$, the stretch $a[2..4]$.

The second view keeps that minimum implicitly. Let $cur$ be the best sum of a stretch that ends exactly at the current index $j$. Such a stretch is either the single element $a[j]$ or a stretch ending at $j-1$ extended by $a[j]$. Extending is worth it only when the stretch ending at $j-1$ has a positive sum, so

$$cur_j = a[j] + \max(cur_{j-1},\, 0).$$

A negative running sum can only make every later stretch smaller, so it is dropped and a new stretch starts at $a[j]$. The answer is the largest value of $cur$ seen during the pass. Every stretch ends somewhere, and $cur$ is the best stretch for each possible end, so the largest $cur$ is the best stretch overall.

### The solution in C {#lc53-code}

The function keeps four variables. `cur` is the best sum of a stretch ending at $j$, `best` is the largest `cur` so far, `start` is where the current stretch began, and `from` and `to` receive the range of the best stretch. Both `cur` and `best` start at $a[0]$, which is the only stretch that exists before the loop. In the loop, a negative `cur` is replaced by $a[j]$ and `start` moves to $j$; otherwise `a[j]` is added. A zero `cur` is added to, which changes nothing. Whenever `cur` beats `best`, the range is recorded. The sums are `long` so that many large `int` values cannot overflow.

```c id="lc53-core"
long max_sub(const int a[], int n, int *from, int *to)
{
    long cur = a[0];  /* best ending at j */
    long best = a[0]; /* best so far */
    int start = 0, j;
    *from = 0;
    *to = 0;
    for (j = 1; j < n; j++) {
        if (cur < 0) {  /* it only hurts */
            cur = a[j];
            start = j;
        } else {
            cur += a[j];
        }
        if (cur > best) {
            best = cur;
            *from = start;
            *to = j;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="max_sub.c"
#include <stdio.h>

/* Largest sum of a non-empty subarray of a[0..n-1], n >= 1.
   Stores one best range in *from and *to. */
long max_sub(const int a[], int n, int *from, int *to)
{
    long cur = a[0];  /* best ending at j */
    long best = a[0]; /* best so far */
    int start = 0, j;
    *from = 0;
    *to = 0;
    for (j = 1; j < n; j++) {
        if (cur < 0) {  /* it only hurts */
            cur = a[j];
            start = j;
        } else {
            cur += a[j];
        }
        if (cur > best) {
            best = cur;
            *from = start;
            *to = j;
        }
    }
    return best;
}

int main(void)
{
    int a[7] = {5, -9, 6, -2, 3, -8, 4};
    int b[3] = {-3, -1, -2};
    int f, t;
    long s = max_sub(a, 7, &f, &t);
    printf("best sum %ld in a[%d..%d]\n", s, f, t);
    s = max_sub(b, 3, &f, &t);
    printf("best sum %ld in a[%d..%d]\n", s, f, t);
    return 0;
}
```

</details>

```text id="lc53-out" output-of="max_sub.c"
best sum 7 in a[2..4]
best sum -1 in a[1..1]
```

<SeeLink src="verify/see/max_sub.c" output="lc53-out" label="Step through this in See" />

### Trace on our example {#lc53-trace}

The trace starts with `cur` and `best` both 5, and `start` at 0. At $j = 1$ the element is $-9$. The running sum 5 is not negative, so it is extended to $-4$. That is smaller than `best`, so nothing is recorded. At $j = 2$ the running sum $-4$ is negative, so it is dropped: `cur` becomes 6 and `start` moves to 2. This beats 5, so `best` is 6 with range $2..2$.

At $j = 3$ the element $-2$ is added to give 4, and at $j = 4$ the element 3 is added to give 7, a new best with range $2..4$. At $j = 5$ the element $-8$ brings `cur` to $-1$, which is a loss but not yet recorded anywhere. At $j = 6$ the sum $-1$ is negative, so it is dropped and `cur` restarts at 4. That is below 7, so the final answer is 7 over $a[2..4]$. The run shows two resets, at $j = 2$ and $j = 6$, and each time the old running sum was negative.

<details><summary>Trace of the run</summary>

```text id="lc53-trace" output-of="max_sub_trace.c"
start cur=5 best=5 start=0
j=1 a[j]=-9 extend cur=-4 start=0 best=5 range=0..0
j=2 a[j]=6 reset cur=6 start=2 best=6 range=2..2
j=3 a[j]=-2 extend cur=4 start=2 best=6 range=2..2
j=4 a[j]=3 extend cur=7 start=2 best=7 range=2..4
j=5 a[j]=-8 extend cur=-1 start=2 best=7 range=2..4
j=6 a[j]=4 reset cur=4 start=6 best=7 range=2..4
```

</details>

### Cost and edge cases {#lc53-cost}

The loop runs $n - 1$ times, six times for the example, and each round does a comparison, an addition and a second comparison. The time is therefore $\Theta(n)$, against $\Theta(n^2)$ for the brute force, and the extra space is a handful of variables, $\Theta(1)$.

Edge cases. With one element the loop does not run and the answer is that element. For $-3, -1, -2$ every running sum is negative, each step restarts, and the answer is $-1$ at $a[1..1]$, as the second output line shows. An array of zeros has answer 0. When two stretches tie, the code keeps the first one it found, because `best` changes only on a strictly larger value. Large values are safe in a `long`: three elements of one million give 3000000.

> [!NOTE] Interview corner
> **What to say aloud.** "Trying every stretch is quadratic. Let `cur` be the best sum of a stretch ending at $j$. It equals $a[j]$ plus `cur` of the previous index when that is positive, and otherwise just $a[j]$. The answer is the maximum of `cur`. One pass, constant space."
>
> **Usual follow-ups.** Return the range too, by remembering where the current stretch began. Handle the circular version, which is the next problem. Find the largest product of a stretch by keeping both the largest and the smallest product ending at $j$, since a negative factor swaps them.
>
> **Classic mistakes.** Starting `best` or `cur` at 0, which allows the empty stretch and gives 0 on an all-negative array. Writing `cur = max(cur + a[j], 0)`, which also allows the empty stretch. Losing track of the start index after a reset. Using `int` sums when the values are large.

<Quiz id="q1" />

<Quiz id="q2" />

## The largest sum on a circle {#lc918}

Practise it on LeetCode: 918. Maximum Sum Circular Subarray.

The array lies on a circle: after $a[n-1]$ comes $a[0]$ again. A stretch is a run of neighbours on the circle with at least 1 and at most $n$ elements, so it may run off the right end and continue from the left, but no element is used twice. Find the largest sum of such a stretch.

Our example is $a = 4, -2, -6, 3, 5, -1, 2$, with seven elements. Without wrapping, the best stretch is $a[3..6] = 3 + 5 - 1 + 2 = 9$. Wrapping does better: continuing from $a[6]$ round to $a[0]$ gives $3 + 5 - 1 + 2 + 4 = 13$, and 13 is the answer. For the all-negative array $-3, -1, -2$ the answer is $-1$ again, because the circle does not help and the empty stretch is not allowed.

### Brute force {#lc918-brute}

Start at each of the $n$ positions, take each length from 1 to $n$, and walk round the circle with the index $(i + len - 1) \bmod n$ while adding to a running sum. The remainder operator turns the circle into a straight walk. There are $n \cdot n$ sums, which is 49 for the example and ten billion for a hundred thousand elements, so the cost is $\Theta(n^2)$.

<details><summary>Brute force program</summary>

```c title="circ_max_brute.c"
#include <stdio.h>

/* Every start i, every length 1..n, walking round with % n:
   n * n steps. */
long circ_brute(const int a[], int n)
{
    long best = a[0];
    int i, len;
    for (i = 0; i < n; i++) {
        long s = 0;
        for (len = 1; len <= n; len++) {
            s += a[(i + len - 1) % n];
            if (s > best)
                best = s;
        }
    }
    return best;
}

int main(void)
{
    int a[7] = {4, -2, -6, 3, 5, -1, 2};
    printf("best sum on the circle %ld\n", circ_brute(a, 7));
    return 0;
}
```

```text output-of="circ_max_brute.c"
best sum on the circle 13
```

</details>

### The key observation {#lc918-idea}

A stretch on the circle is one of two kinds. If it does not wrap, it is an ordinary stretch of the array, and the previous problem finds the best one. If it wraps, look at what it leaves out. The elements not in the stretch form one ordinary stretch in the middle of the array. The wrapping stretch has sum equal to the total minus the sum of the left-out stretch, so to make it as large as possible, leave out the stretch with the smallest sum:

$$\text{best wrapping sum} = \text{total} - \text{smallest stretch sum}.$$

The smallest stretch is found by Kadane's algorithm with the signs flipped: $cur\_min_j = a[j] + \min(cur\_min_{j-1},\, 0)$, which drops a positive running sum. One pass therefore keeps five values, `cur_max`, `best_max`, `cur_min`, `best_min` and `total`. The answer is the larger of `best_max` and $\text{total} - \text{best\_min}$.

In our example the total is 5. The smallest stretch is $a[1..2] = -2 + (-6) = -8$, so leaving it out gives $5 - (-8) = 13$, and the straight best is 9.

There is one trap. If every element is negative, the smallest stretch is the whole array and $\text{total} - \text{best\_min}$ is 0, which is the empty stretch and is not allowed. When `best_max` is negative the function therefore returns `best_max` at once.

### The solution in C {#lc918-code}

The function starts all five values at $a[0]$ and then makes one pass. The two ternary lines are the two Kadane rules: the first drops a negative running maximum and the second drops a positive running minimum. Two `if` statements keep the best of each, and `total` accumulates the sum of the whole array. After the loop, the guard handles an all-negative array, then the wrapping candidate is compared with the straight one. The values are `long` for the same reason as before.

```c id="lc918-core"
long circ_max(const int a[], int n)
{
    long cur_max = a[0], best_max = a[0];
    long cur_min = a[0], best_min = a[0];
    long total = a[0];
    int j;
    for (j = 1; j < n; j++) {
        cur_max = (cur_max < 0 ? 0 : cur_max) + a[j];
        cur_min = (cur_min > 0 ? 0 : cur_min) + a[j];
        if (cur_max > best_max)
            best_max = cur_max;
        if (cur_min < best_min)
            best_min = cur_min;
        total += a[j];
    }
    if (best_max < 0)        /* all negative */
        return best_max;
    if (total - best_min > best_max)
        return total - best_min;    /* wraps */
    return best_max;
}
```

<details><summary>Full program</summary>

```c title="circ_max.c"
#include <stdio.h>

/* Largest sum of a non-empty stretch of a[0..n-1] laid on a circle
   (after a[n-1] comes a[0]), each element used at most once. n >= 1.
   cur_max / best_max: Kadane. cur_min / best_min: the same with the
   signs flipped, the stretch a wrapping answer leaves out. */
long circ_max(const int a[], int n)
{
    long cur_max = a[0], best_max = a[0];
    long cur_min = a[0], best_min = a[0];
    long total = a[0];
    int j;
    for (j = 1; j < n; j++) {
        cur_max = (cur_max < 0 ? 0 : cur_max) + a[j];
        cur_min = (cur_min > 0 ? 0 : cur_min) + a[j];
        if (cur_max > best_max)
            best_max = cur_max;
        if (cur_min < best_min)
            best_min = cur_min;
        total += a[j];
    }
    if (best_max < 0)        /* all negative */
        return best_max;
    if (total - best_min > best_max)
        return total - best_min;    /* wraps */
    return best_max;
}

int main(void)
{
    int a[7] = {4, -2, -6, 3, 5, -1, 2};
    int b[3] = {-3, -1, -2};
    printf("best sum on the circle %ld\n", circ_max(a, 7));
    printf("best sum on the circle %ld\n", circ_max(b, 3));
    return 0;
}
```

</details>

```text id="lc918-out" output-of="circ_max.c"
best sum on the circle 13
best sum on the circle -1
```

<SeeLink src="verify/see/circ_max.c" output="lc918-out" label="Step through this in See" />

### Trace on our example {#lc918-trace}

The trace starts with all five values at 4. At $j = 1$ the element is $-2$. The maximum side extends to 2, which is below `best_max` = 4, while the minimum side sees a positive running value 4, drops it and restarts at $-2$, which is a new `best_min`. At $j = 2$ the element $-6$ takes `cur_max` to $-4$ and `cur_min` to $-8$. Now `best_min` is $-8$ over $a[1..2]$, and it does not change again.

At $j = 3$ the running maximum $-4$ is negative, so it restarts at 3. At $j = 4$ it grows to 8, a new best with range $3..4$, and at $j = 5$ it is 7. At $j = 6$ it reaches 9 over $a[3..6]$. Meanwhile `total` runs 4, 2, $-4$, $-1$, 4, 3, 5. At the end the straight answer is 9 and the wrapping answer is $5 - (-8) = 13$, so the function returns 13, leaving out $a[1..2]$.

<details><summary>Trace of the run</summary>

```text id="lc918-trace" output-of="circ_max_trace.c"
start cur_max=4 best_max=4 cur_min=4 best_min=4 total=4
j=1 a[j]=-2 max:extend cur_max=2 best_max=4 range=0..0 min:reset cur_min=-2 best_min=-2 range=1..1 total=2
j=2 a[j]=-6 max:extend cur_max=-4 best_max=4 range=0..0 min:extend cur_min=-8 best_min=-8 range=1..2 total=-4
j=3 a[j]=3 max:reset cur_max=3 best_max=4 range=0..0 min:extend cur_min=-5 best_min=-8 range=1..2 total=-1
j=4 a[j]=5 max:extend cur_max=8 best_max=8 range=3..4 min:extend cur_min=0 best_min=-8 range=1..2 total=4
j=5 a[j]=-1 max:extend cur_max=7 best_max=8 range=3..4 min:extend cur_min=-1 best_min=-8 range=1..2 total=3
j=6 a[j]=2 max:extend cur_max=9 best_max=9 range=3..6 min:extend cur_min=1 best_min=-8 range=1..2 total=5
no wrap: best_max=9 (a[3..6])
wrap: total - best_min = 5 - (-8) = 13 (leave out a[1..2])
answer 13
```

</details>

### Cost and edge cases {#lc918-cost}

The loop runs $n - 1$ times with a fixed number of comparisons and additions in each round, so the time is $\Theta(n)$ and the space is $\Theta(1)$. Doubling the array and sliding a window of length $n$ over it also works, but it needs extra memory and a more delicate window, so the two-Kadane form is simpler.

Edge cases. One element gives that element. For $-3, -1, -2$ the total is $-6$ and the smallest stretch is the whole array, so $\text{total} - \text{best\_min}$ would be 0; the guard returns $-1$ instead. For $5, -3, 5$ the straight best is 7, while wrapping leaves out the middle $-3$ and gives $7 + 3 = 10$. For $8, -1, -3, 8$ the straight best is 12 and the wrapping answer is $12 + 4 = 16$. For $2, 2, 2, 2$ the smallest stretch is a single 2, so the wrapping value is $8 - 2 = 6$, and the whole array as a straight stretch gives 8, which wins. Zeros are real elements: $-2, 0, -3$ has answer 0.

> [!NOTE] Interview corner
> **What to say aloud.** "A stretch on the circle either does not wrap, which is the previous problem, or it wraps and leaves out one ordinary stretch in the middle. The best wrapping sum is the total minus the smallest stretch sum, and the smallest stretch is Kadane with the signs flipped. One pass, five variables, $\Theta(n)$ time, $\Theta(1)$ space. If everything is negative, return the best straight sum."
>
> **Usual follow-ups.** Return the range: keep the start index of each running stretch, and for a wrapping answer report the two pieces around the left-out middle. Explain why not to double the array: it works, but it costs extra memory and needs a window that keeps the smallest prefix sum in range. Ask what changes if a stretch may use at most $k$ elements: the wrap argument still holds, but the left-out stretch is then constrained too, and the one-pass method no longer applies directly.
>
> **Classic mistakes.** Returning $\text{total} - \text{best\_min}$ on an all-negative array, which is the empty stretch with sum 0. Starting `best_min` at 0, which allows the empty stretch on the minimum side. Forgetting that the straight answer can beat the wrapping one. Letting a stretch wrap round more than once.

<Quiz id="q3" />

<Quiz id="q4" />

## Dropping the bad run {#closing}

Both problems rest on one rule: a running sum that has turned against you is dropped and the stretch starts again. For a stretch with the largest sum the rule keeps a negative prefix out of the answer. On a circle the same rule runs a second time with the signs flipped, and the smallest stretch it finds is the part that a wrapping answer leaves out.

Each solution makes one pass in $\Theta(n)$ time with $\Theta(1)$ extra space, where the brute force needed $\Theta(n^2)$. The traps are also shared: starting the best at 0 admits the empty stretch, and the all-negative array is the input that exposes it. To practise, take $a = 3, -4, 2, -1, 5$ and find the answer on the line and on the circle by hand, then check the circle answer against the total minus the smallest stretch.

<Quiz id="q5" />
