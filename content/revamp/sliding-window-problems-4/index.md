---
title: "Sliding Window 4: Windows with Product Below a Limit and Longest Window with Two Kinds"
slug: "sliding-window-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two sliding-window problems: counting the windows whose product stays below a limit, and finding the longest window that holds at most two kinds. Each is solved in linear time and traced on a small example."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 37
teaches: [lc713-subarray-product-less-than-k, lc904-fruit-into-baskets]
mentions: [two-pointers, two-sum-sorted, sliding-window-fixed, sliding-window-variable]
prerequisites: [array-problem-patterns, sliding-window-problems-3]
merged_from: []
---

A window is a run of neighbouring elements $a[lo..hi]$. The [variable-size window](/array-problem-patterns#variable-window) grows on the right, because $hi$ moves and $a[hi]$ enters, and it shrinks on the left, because $lo$ moves and $a[lo]$ leaves, for as long as the window breaks a rule. Both ends only move to the right. Every element therefore enters the window once and leaves it at most once, and the whole scan costs at most $2n$ pointer moves whatever the inner loop does on a single step. The [earlier chapters of this pattern](/sliding-window-problems-3) used it to find the longest window that stays within a budget of repaints or flips.

This chapter adds two ideas to the pattern. The first problem asks for a count of windows instead of a length, and the count comes from one observation: when the window $a[lo..hi]$ is valid, exactly $hi - lo + 1$ valid windows end at $hi$. The second problem keeps a counter of how many different kinds are in the window next to the frequency array, and updates that counter only at the moments a kind appears or disappears.

## Counting the windows whose product stays below a limit {#lc713}

Practise it on LeetCode: 713. Subarray Product Less Than K.

You are given an array $a$ of positive integers and a limit $k$. A window is a run of neighbouring elements, with at least one element. The task is to count the windows whose product is strictly below $k$. We assume $a[i] \le 1000$ and $k \le 10^6$, which the overflow discussion below uses.

Our example is $a = \{4, 2, 3, 6, 1, 5\}$ with $k = 40$. An array of 6 elements has $6 \cdot 7 / 2 = 21$ windows. Five of them have a product of 40 or more: $a[0..3]$ with product 144, $a[0..4]$ with 144, $a[0..5]$ with 720, $a[1..5]$ with 180 and $a[2..5]$ with 90. The other 16 are below 40, so the answer is 16. The window $a[1..4] = 2 \cdot 3 \cdot 6 \cdot 1$ has product 36 and counts.

### Brute force {#lc713-brute}

The direct method fixes the start $lo$, extends $hi$ to the right and multiplies as it goes. Because every number is positive, the product can only grow when the window grows, so the inner loop may stop as soon as the product reaches $k$. Every window below the limit is counted once. The cost is still quadratic in the worst case. When $k$ is large, no inner loop stops early, and an array of $n = 1000$ elements has $1000 \cdot 1001 / 2 = 500500$ windows to multiply out.

<details><summary>Brute force program</summary>

```c title="prod_windows_brute.c"
#include <stdio.h>

/* Every start lo, then every end hi: multiply on,
   stop as soon as the product reaches k. */
int prod_windows_brute(const int a[], int n,
                       int k)
{
    int lo, hi, count = 0;
    for (lo = 0; lo < n; lo++) {
        long prod = 1;
        for (hi = lo; hi < n; hi++) {
            prod *= a[hi];
            if (prod >= k)
                break;
            count++;
        }
    }
    return count;
}

int main(void)
{
    int a[] = {4, 2, 3, 6, 1, 5};
    printf("windows below 40: %d\n", prod_windows_brute(a, 6, 40));
    return 0;
}
```

```text output-of="prod_windows_brute.c"
windows below 40: 16
```

</details>

### The key observation {#lc713-idea}

Positive numbers make the product monotonic: adding an element to a window multiplies the product by at least 1, and removing one divides it. Suppose we keep a window $a[lo..hi]$ whose product is below $k$. When the next element $a[hi]$ enters and the product reaches $k$, we drop elements from the left, one at a time, until the product is below $k$ again.

Now count the new windows. Every window that ends at $hi$ and starts at $lo$ or later lies inside the current valid window, so its product is at most the window's product, and it is valid. A window that ends at $hi$ and starts before $lo$ contains the window $a[lo-1..hi]$, which was seen to have product at least $k$, so it is invalid. The valid windows ending at $hi$ are therefore $a[hi..hi]$, $a[hi-1..hi]$, and so on up to $a[lo..hi]$, which makes $hi - lo + 1$ of them. Adding this number for every $hi$ counts each valid window exactly once, because a window is identified by its right end.

### The solution in C {#lc713-code}

The code keeps the product of the current window in `prod` and follows the argument line by line. The guard `k <= 1` comes first, since every product of positive integers is at least 1 and no window can be below 1. The loop then runs over `hi`. The line `prod *= a[hi]` lets the new element enter. The `while` loop divides by `a[lo]` and advances `lo` until the product is below `k` again, and each division is exact because `a[lo]` is one of the factors of `prod`. Finally `count += hi - lo + 1` adds the windows that end at `hi`.

If a single element `a[hi]` is already at least `k`, the loop removes everything, including `a[hi]` itself, and leaves `lo = hi + 1`. The product is then the empty product 1, which is below `k` because of the guard, so the loop stops and `hi - lo + 1` adds 0. Without the guard and with `k = 1`, the product 1 would never drop below the limit, and `lo` would run past the end of the array.

```c title="prod_windows.c"
#include <stdio.h>

/* a[] holds positive numbers. Counts the windows (runs of
   neighbours) whose product is below the limit k. */
int prod_windows(const int a[], int n, int k)
{
    int lo = 0, hi, count = 0;
    long prod = 1;
    if (k <= 1)
        return 0;
    for (hi = 0; hi < n; hi++) {
        prod *= a[hi];  /* a[hi] enters */
        while (prod >= k) {  /* shrink */
            prod /= a[lo];  /* leaves */
            lo++;
        }
        count += hi - lo + 1;
    }
    return count;
}

int main(void)
{
    int a[] = {4, 2, 3, 6, 1, 5};
    printf("windows below 40: %d\n", prod_windows(a, 6, 40));
    return 0;
}
```

```text id="lc713-out" output-of="prod_windows.c"
windows below 40: 16
```

<SeeLink src="verify/see/prod_windows.c" output="lc713-out" label="Step through this in See" />

### Trace on our example {#lc713-trace}

The table shows one row per value of `hi`. The shrink column lists each division as the leaving element and the product that results.

For `hi` from 0 to 2 the product grows from 4 to 8 to 24, all below 40, so nothing leaves. The windows ending at these positions number 1, 2 and 3, and the count reaches 6. At `hi = 3` the element 6 enters and the product becomes $24 \cdot 6 = 144$. Dividing by $a[0] = 4$ gives 36, which is below 40, so `lo` becomes 1. The valid windows ending at index 3 are $a[3..3]$, $a[2..3]$ and $a[1..3]$, three in all, and the count is 9.

At `hi = 4` the element 1 enters and leaves the product at 36. The window $a[1..4]$ is valid and 4 windows end here, so the count becomes 13. At `hi = 5` the element 5 enters and the product is $36 \cdot 5 = 180$. Dividing by 2 gives 90, which is still too large, and dividing by 3 gives 30, which is below 40. Now `lo` is 3, three windows end at index 5, and the final count is 16. Over the whole run `hi` moved 6 times and `lo` moved 3 times.

<details><summary>Trace of the run</summary>

```text id="lc713-trace" output-of="prod_windows_trace.c"
limit k = 40
hi enters  prod   shrink (leaves)        lo  window   add  count
 0      4     4   none                    0  a[0..0]    1      1
 1      2     8   none                    0  a[0..1]    2      3
 2      3    24   none                    0  a[0..2]    3      6
 3      6   144   /4=36                   1  a[1..3]    3      9
 4      1    36   none                    1  a[1..4]    4     13
 5      5   180   /2=90 /3=30             3  a[3..5]    3     16
windows below 40: 16
```

</details>

### Cost and edge cases {#lc713-cost}

The pointer `hi` moves $n$ times. The pointer `lo` only moves right and never passes `hi + 1`, so it moves at most $n$ times in total. Each move costs one multiplication or one division. The inner `while` loop can run many times on a single step of `hi`, as it did twice at `hi = 5` above, but the total number of its iterations over the whole scan is bounded by the total movement of `lo`. The running time is $\Theta(n)$ and the extra space is $\Theta(1)$, against $\Theta(n^2)$ for the brute force.

Several edge cases follow from the code.

- A limit of 1 or 0 gives 0, which is the guard.
- The comparison is strict. For the single element 5, the limit 6 gives 1 and the limit 5 gives 0.
- Three elements equal to 1000 with the limit $10^6$ give 3: only the single elements count, because $1000 \cdot 1000 = 10^6$ is not below the limit.
- An array of 1s with a limit of 2 counts every window. Four 1s give $4 \cdot 5 / 2 = 10$.
- An empty array gives 0.
- Zeros and negative numbers are outside the problem. A 0 makes every window that contains it valid and makes the division by `a[lo]` fail, and negative numbers break the rule that the product grows with the window.

On overflow, the product is below `k` before each multiplication, so after it the product is below $k \cdot a[hi]$, which is at most $10^6 \cdot 1000 = 10^9$ under our limits. That fits an `int`, and the program keeps a `long` for extra room. The count itself is at most $n(n+1)/2$, so for $n$ of about $10^5$ it needs a `long` too.

> [!NOTE] Interview corner
> **What to say aloud.** "The numbers are positive, so the product is monotonic in the window. I grow with `hi`, shrink with `lo` while the product is at least `k`, and add `hi - lo + 1` windows at each step. That is linear time and constant space, and I guard the case `k <= 1`."
>
> **Usual follow-ups.**
> - Why add `hi - lo + 1` and not 1? Every window that ends at `hi` and starts at or after `lo` sits inside a valid window, so it is valid too.
> - What if the numbers may be 0? Every window containing a 0 is valid, so the window must be handled separately around the zeros, for example by resetting at each 0 and counting the windows that contain it directly.
> - What if the numbers may be negative? The product no longer grows with the window, so the shrinking rule fails and a different method is needed.
> - Count the windows with sum below `k` instead? The same loop works with `+=` and `-=`.
>
> **Classic mistakes.** Leaving out the `k <= 1` guard, adding 1 instead of `hi - lo + 1`, using `>` where the problem says strictly below, shrinking with `if` instead of `while`, and multiplying in a type that is too small without stating the bound.

<Quiz id="q1" />
<Quiz id="q2" />

## The longest window with at most 2 kinds {#lc904}

Practise it on LeetCode: 904. Fruit Into Baskets.

A row of positions is given as an array $t$ of kind numbers, small integers from 0 to 99 that say which kind sits at each position. Equal numbers are the same kind, and repeats are allowed. The task is to find the length of the longest window that contains at most 2 different kinds.

Our example is $t = \{2, 1, 1, 2, 3, 3, 1, 3, 3, 3, 2\}$ with $n = 11$ positions. The longest window with at most 2 kinds is $t[4..9] = 3, 3, 1, 3, 3, 3$, which has length 6. Extending it to the left adds a 3 next to a 3 and then the kind 2, giving 3 kinds. Extending it to the right adds the kind 2, which also gives 3 kinds.

### Brute force {#lc904-brute}

The direct method looks at every window and counts its kinds from scratch. For each of the $n(n+1)/2$ windows it scans the window with a fresh `seen` array, so the cost is cubic in $n$ with a small clearing cost for the array on top. Counting the kinds incrementally while `hi` extends would bring this to $\Theta(n^2)$, but that is still too slow for large arrays.

<details><summary>Brute force program</summary>

```c title="two_kinds_brute.c"
#include <stdio.h>

#define MAXK 100   /* kinds are numbered 0 .. MAXK-1 */

/* Every window t[lo..hi]: count its kinds from scratch,
   keep the longest window with at most 2. */
int two_kinds_brute(const int t[], int n)
{
    int lo, hi, i, len, best = 0;
    for (lo = 0; lo < n; lo++) {
        for (hi = lo; hi < n; hi++) {
            int seen[MAXK] = {0}, kinds = 0;
            for (i = lo; i <= hi; i++) {
                if (!seen[t[i]])
                    kinds++;
                seen[t[i]] = 1;
            }
            len = hi - lo + 1;
            if (kinds <= 2 && len > best)
                best = len;
        }
    }
    return best;
}

int main(void)
{
    int t[] = {2, 1, 1, 2, 3, 3, 1, 3, 3, 3, 2};
    printf("longest with 2 kinds: %d\n", two_kinds_brute(t, 11));
    return 0;
}
```

```text output-of="two_kinds_brute.c"
longest with 2 kinds: 6
```

</details>

### The key observation {#lc904-idea}

The rule "at most 2 kinds" survives shrinking: if a window has at most 2 kinds, so does every window inside it. This is the same property that made the earlier problems of the pattern work. It has two consequences.

First, for each right end `hi` there is a smallest start `lo` such that $t[lo..hi]$ is valid, and every start from `lo` to `hi` is valid as well. Second, when `hi` moves one step right, the smallest valid start cannot move left. A valid window $t[lo'..hi+1]$ contains the valid window $t[lo'..hi]$, so $lo'$ is at least the old `lo`. The left end only moves right, which is what the grow-and-shrink loop needs.

To test the rule quickly, we keep `count[kind]`, the number of times each kind occurs in the window, and a counter `kinds` of how many entries are above 0. The counter changes only at two moments. When an element enters and its count goes from 0 to 1, a new kind appeared. When an element leaves and its count goes from 1 to 0, a kind disappeared. Every other change to a count leaves `kinds` alone.

### The solution in C {#lc904-code}

The core function is shown first, and the complete program with its `main` is in the box below it. The loop over `hi` first lets `t[hi]` enter. If `count[t[hi]]` is 0, the kind is new and `kinds` goes up, and the count is increased in either case. While `kinds` is above 2, the `while` loop removes `t[lo]` by decreasing its count, lowers `kinds` if that count reached 0, and advances `lo`. A window of one kind or two kinds passes through without shrinking. The last lines record the window length `hi - lo + 1` if it is a new best. The array `count` has one slot for each possible kind, so the kind numbers must stay below `MAXK`.

```c id="lc904-core"
#define MAXK 100   /* kinds are numbered 0 .. MAXK-1 */

/* Length of the longest window of t[] that holds
   at most 2 different kinds. */
int two_kinds(const int t[], int n)
{
    int count[MAXK] = {0};  /* per kind */
    int lo = 0, hi, kinds = 0, best = 0;
    for (hi = 0; hi < n; hi++) {
        if (count[t[hi]] == 0)
            kinds++;  /* new kind */
        count[t[hi]]++;
        while (kinds > 2) {  /* shrink */
            count[t[lo]]--;
            if (count[t[lo]] == 0)
                kinds--;  /* kind gone */
            lo++;
        }
        if (hi - lo + 1 > best)
            best = hi - lo + 1;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="two_kinds.c"
#include <stdio.h>

#define MAXK 100   /* kinds are numbered 0 .. MAXK-1 */

/* Length of the longest window of t[] that holds
   at most 2 different kinds. */
int two_kinds(const int t[], int n)
{
    int count[MAXK] = {0};  /* per kind */
    int lo = 0, hi, kinds = 0, best = 0;
    for (hi = 0; hi < n; hi++) {
        if (count[t[hi]] == 0)
            kinds++;  /* new kind */
        count[t[hi]]++;
        while (kinds > 2) {  /* shrink */
            count[t[lo]]--;
            if (count[t[lo]] == 0)
                kinds--;  /* kind gone */
            lo++;
        }
        if (hi - lo + 1 > best)
            best = hi - lo + 1;
    }
    return best;
}

int main(void)
{
    int t[] = {2, 1, 1, 2, 3, 3, 1, 3, 3, 3, 2};
    printf("longest with 2 kinds: %d\n", two_kinds(t, 11));
    return 0;
}
```

</details>

```text id="lc904-out" output-of="two_kinds.c"
longest with 2 kinds: 6
```

<SeeLink src="verify/see/two_kinds.c" output="lc904-out" label="Step through this in See" />

### Trace on our example {#lc904-trace}

Each row shows the entering kind, the value of `kinds` right after it entered, the kinds that leave during the shrink, and the state after the shrink.

For `hi` from 0 to 3 the window grows over the kinds 2, 1, 1, 2. It never has more than 2 kinds, so nothing leaves, and the best length rises to 4 with the window $t[0..3]$. At `hi = 4` the kind 3 enters and `kinds` becomes 3. The shrink removes $t[0] = 2$, whose count drops from 2 to 1, so `kinds` stays 3. It then removes $t[1] = 1$, count 2 to 1, and $t[2] = 1$, count 1 to 0. Now the kind 1 is gone, `kinds` is 2 and `lo` is 3. The window $t[3..4]$ has length 2.

At `hi = 5` another 3 enters, giving length 3. At `hi = 6` the kind 1 enters and `kinds` is 3 again. The element $t[3] = 2$ is the only copy of kind 2 left, so removing it ends that kind, and `lo` becomes 4. From `hi = 7` to `hi = 9` three more 3s enter without any shrink, and the window $t[4..9]$ grows to length 6, a new best. At `hi = 10` the kind 2 enters and `kinds` is 3. The shrink removes the elements 3, 3 and 1 from the left, and when the single 1 goes the kind 1 is gone. The window is $t[7..10]$ of length 4, and the answer stays 6. In all, `hi` moved 11 times and `lo` moved 7 times.

<details><summary>Trace of the run</summary>

```text id="lc904-trace" output-of="two_kinds_trace.c"
hi t[hi] kinds  shrink (leaves)  lo  window    count[1] count[2] count[3]  len  best
 0    2     1   none             0  t[0..0]      0        1        0    1     1
 1    1     2   none             0  t[0..1]      1        1        0    2     2
 2    1     2   none             0  t[0..2]      2        1        0    3     3
 3    2     2   none             0  t[0..3]      2        2        0    4     4
 4    3     3   2 1 1            3  t[3..4]      0        1        1    2     4
 5    3     2   none             3  t[3..5]      0        1        2    3     4
 6    1     3   2                4  t[4..6]      1        0        2    3     4
 7    3     2   none             4  t[4..7]      1        0        3    4     4
 8    3     2   none             4  t[4..8]      1        0        4    5     5
 9    3     2   none             4  t[4..9]      1        0        5    6     6
10    2     3   3 3 1            7  t[7..10]     0        1        3    4     6
longest with 2 kinds: 6
```

</details>

### Cost and edge cases {#lc904-cost}

As in the first problem, `hi` moves $n$ times and `lo` moves at most $n$ times, and each move updates one entry of `count` and possibly `kinds`. The time is $\Theta(n)$. The extra space is $\Theta(K)$ for the `count` array, where $K$ is the number of possible kinds, which is 100 here. The window itself is never copied.

The edge cases are these.

- One element gives 1.
- When all elements are equal, for example four 4s, the answer is 4, because one kind is at most 2 kinds.
- Exactly 2 kinds in all, such as $\{1, 2\}$, gives 2.
- When all elements differ, such as $\{1, 2, 3, 4, 5\}$, any two neighbours form the best window, so the answer is 2.
- A third kind at the very end, as in $\{0, 1, 0, 1, 0, 99\}$, gives 5.
- An empty array gives 0.
- A kind number of 100 or more would index outside `count`, so the program is limited to kinds below `MAXK`.

> [!NOTE] Interview corner
> **What to say aloud.** "I want the longest window with a property that survives shrinking, so I use the grow-and-shrink loop. The property is at most 2 distinct values. I keep a frequency array and a distinct counter that changes only when a count goes from 0 to 1 or from 1 to 0. Both pointers move right only, so it is linear."
>
> **Usual follow-ups.**
> - At most $k$ kinds? Replace the constant 2 by $k$ in the `while` test.
> - Kinds that are large numbers or strings? Replace the array by a dictionary from kind to count, with the same counter logic.
> - Return the window itself? Store `lo` whenever `best` improves.
> - Exactly 2 kinds? Compute the answer for at most 2 kinds and check that the best window holds both kinds, or combine the at-most results for 2 and for 1.
> - Why is it linear when the `while` loop can run many times? `lo` moves at most $n$ times in total, so the iterations add up to at most $n$.
>
> **Classic mistakes.** Counting the kinds by scanning the window at each step, which brings back the quadratic cost. Updating `kinds` on every change of a count and not only at 0 and 1. Shrinking with `if`, which leaves the window with too many kinds. Forgetting that a single kind also satisfies "at most 2". Making the `count` array smaller than the largest kind number.

<Quiz id="q3" />
<Quiz id="q4" />

## Counting windows and counting kinds {#closing}

The first problem turned a validity test on the window into a count: once the shortest valid start `lo` is known for the right end `hi`, all the starts between `lo` and `hi` are valid, and they contribute $hi - lo + 1$ windows. The second problem showed how to test a property such as "at most 2 kinds" in constant time per step, by keeping a frequency array and a counter that moves only at 0 and 1.

Both programs rely on the same argument: a monotonic property, the product below $k$ or at most 2 kinds, which holds for every window inside a valid window. When a problem has that property, the left end never needs to go back, and the scan costs $\Theta(n)$.

As an exercise, change the first program to count the windows whose sum is below the limit, and decide which line changes. Then change the second program to allow at most 3 kinds, and check on the example $t$ what the answer becomes.

<Quiz id="q5" />
