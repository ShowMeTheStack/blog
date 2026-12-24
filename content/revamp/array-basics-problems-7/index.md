---
title: "Array Basics, Round 2, 7: First Missing Positive by Index Placement"
slug: "array-basics-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to find the smallest positive whole number missing from an unsorted array in linear time and constant extra space, by sending every value to its home cell with swaps."
tags: [data-structures, algorithms, interview-problems, array-basics, c]
series: "Data Structures and Algorithms"
series_order: 178
teaches: [lc41-first-missing-positive]
mentions: [growth-by-doubling]
prerequisites: [dynamic-arrays-and-amortized-analysis, array-basics-problems-6]
merged_from: []
---

Earlier chapters on array basics used the array itself as working memory instead of a second array. The values were treated as indices, as in [marking the numbers that never appear](/array-basics-problems-2#lc448) and [finding the numbers that appear twice](/array-basics-problems-4#lc442), and elements were rearranged in place. The loop-counting argument from [dynamic arrays and amortized analysis](/dynamic-arrays-and-amortized-analysis#loop-counting) shows how to count work in a loop that contains another loop. This chapter combines the three ideas in one hard problem: instead of flagging the cell that belongs to a value, the program moves the value into that cell.

## The smallest positive number that is missing {#lc41}

Practise it on LeetCode: 41. First Missing Positive.

An array `a` holds `n` whole numbers of any kind: negative, zero, repeated or huge. The task is to return the smallest positive whole number, among 1, 2, 3 and so on, that does not occur in `a`. The array may be rearranged, and the intended solution uses $O(n)$ time and $O(1)$ extra space.

Our example is `a = {5, 3, -1, 8, 1, 3, 2}` with `n = 7`. The positive values present are 1, 2, 3, 5 and 8. The numbers 1, 2 and 3 all occur and 4 does not, so the answer is 4. Try three small cases before reading on: `1 2 0` gives 3, `7 8 9` gives 1 and `1 1` gives 2.

### Brute force {#lc41-brute}

The direct method tries the candidates 1, 2, 3 and so on in order, and for each candidate scans the whole array to see whether it is there. The first candidate that is not found is the answer. The loop must stop, because `n` cells hold at most `n` different positive numbers, so at least one of 1, 2, ..., `n + 1` is missing.

In the worst case the program makes `n + 1` scans of `n` cells each, which is $\Theta(n^2)$ comparisons. For 100000 numbers that is about 10 billion comparisons. On our example it makes 4 scans and stops at the fourth.

Three easy improvements each break one of the requirements. Sorting a copy and looking for the first gap costs $\Theta(n \log n)$. A second array of `n + 1` flags, or a hash set, gives $O(n)$ time but uses $O(n)$ extra space. The statement asks for constant extra space, and the fact stated above points the way: only the values 1 to `n` can matter.

<details><summary>Brute force program</summary>

```c title="first_missing_brute.c"
#include <stdio.h>

/* Tries v = 1, 2, 3 ... and scans the whole array for each
   one. The first v that is not found is the answer. Some v
   in 1..n+1 is always missing, so the loop ends. */
int first_missing_brute(const int a[], int n)
{
    int v, i, found;
    for (v = 1; ; v++) {
        found = 0;
        for (i = 0; i < n; i++)
            if (a[i] == v)
                found = 1;
        if (!found)
            return v;
    }
}

int main(void)
{
    int a[] = {5, 3, -1, 8, 1, 3, 2};
    int r;
    r = first_missing_brute(a, 7);
    printf("smallest missing positive %d\n", r);
    return 0;
}
```

```text output-of="first_missing_brute.c"
smallest missing positive 4
```

</details>

<Quiz id="q1" />

### The key observation {#lc41-idea}

The answer always lies in the range 1 to `n + 1`, so every value outside 1 to `n` cannot change the answer and can be treated as noise. Each value `v` between 1 and `n` has a natural home cell, the index `v - 1`. If every such value sat in its home cell, the array would begin 1, 2, 3, ... and the first cell `i` that does not hold `i + 1` would show that `i + 1` is missing. If every cell were right, the answer would be `n + 1`.

To get there, the first pass walks along the array and sends each value home with a swap. The value in hand is `v = a[i]`. If `v` is noise, or its home cell already holds a copy of `v`, the program moves on. Otherwise it swaps `v` into `a[v - 1]`, takes the value that was displaced as the new value in hand, and repeats. The second pass scans for the first cell that holds the wrong number.

The test uses the value in the home cell, `a[v - 1] != v`, and does not compare the cell `a[i]` with `i + 1`. With `a = {3, 3, ...}` and `i = 0`, the home cell of 3 already holds a 3, so the test stops the loop. A test by position would swap two equal values forever.

The loop inside the loop does not make the pass quadratic. Every swap puts one value into its home cell, and a value that is home never moves again, because the test `a[v - 1] != v` is false for it. At most `n` values can be placed, so the whole run makes at most `n` swaps, however they are spread over the outer loop. This is the aggregate argument from the [amortized counting section](/dynamic-arrays-and-amortized-analysis#loop-counting). It can also be read as the [accounting method](/dynamic-arrays-and-amortized-analysis#accounting): put one coin on every cell at the start, and let each swap spend the coin of the cell it fills.

<Quiz id="q2" />

### The solution in C {#lc41-code}

The function below follows the description directly. In the first pass, `v = a[i]` is the value in hand. The `while` condition says that `v` is in range and not yet at home. Because `v >= 1 && v <= n` is evaluated first, the expression `a[v - 1]` is never read outside the array. The three lines in the body swap `a[i]` with `a[v - 1]`: the displaced value moves into `a[i]`, and `v = a[i]` makes it the new value in hand. Forgetting that last line is a classic bug, because the displaced value would then never be examined. The second loop finds the first cell that is out of place, and the final `return` covers the case where all `n` cells are right.

```c id="lc41-core"
int first_missing(int a[], int n)
{
    int i, v;
    for (i = 0; i < n; i++) {
        v = a[i];
        while (v >= 1 && v <= n
               && a[v - 1] != v) {
            /* swap a[i] and a[v - 1] */
            a[i] = a[v - 1];
            a[v - 1] = v;
            v = a[i];
        }
    }
    for (i = 0; i < n; i++)
        if (a[i] != i + 1)
            return i + 1;
    return n + 1;
}
```

<details><summary>Full program</summary>

```c title="first_missing.c"
#include <stdio.h>

/* Returns the smallest positive whole number (1, 2, 3 ...)
   that is not in a[0..n-1]. Rearranges a: every value v in
   1..n is sent to its home cell a[v - 1]; everything else
   stays where the swaps leave it. */
int first_missing(int a[], int n)
{
    int i, v;
    for (i = 0; i < n; i++) {
        v = a[i];
        while (v >= 1 && v <= n
               && a[v - 1] != v) {
            /* swap a[i] and a[v - 1] */
            a[i] = a[v - 1];
            a[v - 1] = v;
            v = a[i];
        }
    }
    for (i = 0; i < n; i++)
        if (a[i] != i + 1)
            return i + 1;
    return n + 1;
}

int main(void)
{
    int a[] = {5, 3, -1, 8, 1, 3, 2};
    int r, i;
    r = first_missing(a, 7);
    printf("smallest missing positive %d\n", r);
    printf("array after placement:");
    for (i = 0; i < 7; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc41-out" output-of="first_missing.c"
smallest missing positive 4
array after placement: 1 2 3 8 5 3 -1
```

<SeeLink src="verify/see/first_missing.c" output="lc41-out" label="Step through this in See" />

### Trace on our example {#lc41-trace}

The array starts as `5 3 -1 8 1 3 2`. At `i = 0` the value in hand is 5, whose home is index 4. That cell holds 1, so after the first swap the array is `1 3 -1 8 5 3 2`. The new value in hand is 1, which is already at home in cell 0, so this step ends.

At `i = 1` the value is 3 with home index 2, which holds -1. The second swap gives `1 -1 3 8 5 3 2`, and the value in hand becomes -1. That is outside 1 to 7, so the step ends. Cells 2, 3 and 4 need no swaps: the 3 and the 5 are at home, and 8 is noise.

The step at `i = 5` shows the duplicate guard. The value there is a second 3, whose home cell, index 2, already holds a 3. The program leaves this copy where it is. At `i = 6` the value 2 has home index 1, which holds -1. The third swap puts 2 at home and brings -1 back into cell 6. After the pass the array is `1 2 3 8 5 3 -1`, and 3 swaps were made in all.

The second pass compares each cell with its index plus one. Cells 0, 1 and 2 hold 1, 2 and 3, which is right. Cell 3 holds 8 instead of 4, so the answer is 4. This agrees with the brute force, and with the output above.

<details><summary>Trace of the run</summary>

```text id="lc41-trace" output-of="first_missing_trace.c"
first_missing: start a=[5 3 -1 8 1 3 2] n=7
 i=0: v=a[0]=5
  swap 1: a[0]=5 goes home to a[4] (held 1): [1 3 -1 8 5 3 2]
  now v=a[0]=1 -> home a[0] already holds 1, stop
 i=1: v=a[1]=3
  swap 2: a[1]=3 goes home to a[2] (held -1): [1 -1 3 8 5 3 2]
  now v=a[1]=-1 -> out of 1..7, stop
 i=2: v=a[2]=3 -> home a[2] already holds 3, skip
 i=3: v=a[3]=8 -> out of 1..7, skip
 i=4: v=a[4]=5 -> home a[4] already holds 5, skip
 i=5: v=a[5]=3 -> home a[2] already holds 3, skip
 i=6: v=a[6]=2
  swap 3: a[6]=2 goes home to a[1] (held -1): [1 2 3 8 5 3 -1]
  now v=a[6]=-1 -> out of 1..7, stop
 placed: [1 2 3 8 5 3 -1], 3 swaps in all
 scan: a[0]=1 ok
 scan: a[1]=2 ok
 scan: a[2]=3 ok
 scan: a[3]=8 is not 4 -> answer 4
trace matches the real function: yes
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc41-cost}

The first pass takes `n` steps of the outer loop plus at most `n` swaps in total, as shown above. The second pass takes at most `n` steps. The total is at most $3n$ steps, so the time is $\Theta(n)$. The extra memory is the two variables `i` and `v`, so the space is $\Theta(1)$. For 100000 numbers this is at most 300000 steps, against about 10 billion for the brute force. Sorting takes $\Theta(n \log n)$ and the flag array takes $\Theta(n)$ extra space.

Edge cases:

- An empty array makes both loops skip, and the function returns `n + 1 = 1`.
- A single element 1 gives 2, and a single element 2 gives 1, because 2 is noise when `n = 1`.
- An array of negative numbers, such as `-4 -1 -9`, gives 1.
- A full permutation such as `5 4 3 2 1` is placed with 2 swaps, and the answer is `n + 1 = 6`.
- With all elements equal, as in `3 3 3 3`, the duplicate guard stops every swap, nothing moves and the answer is 1.
- The extreme values of `int` cause no overflow, since no arithmetic is done on a value. The index `v - 1` is computed only after `1 <= v <= n` has been checked.

> [!NOTE] Interview corner
> **What to say aloud.** The answer lies between 1 and `n + 1`, so values outside 1 to `n` are noise. Every value `v` in 1 to `n` belongs at index `v - 1`, and I swap each value home. Every swap fixes one cell for good, so there are at most `n` swaps in all, giving $O(n)$ time with no extra array. Then the first cell that does not hold its own number names the answer.
>
> **Follow-ups.** If the array must not be changed, copy it, which costs $O(n)$ extra space. A version without swaps replaces every noise value by `n + 1`, then makes `a[|v| - 1]` negative for each value, and the first positive cell gives the answer. Listing every missing number of 1 to `n` works the same way. The range 1 to `n` is what matters, so 64-bit values change nothing.
>
> **Classic mistakes.** Testing `a[i] != i + 1` in the `while` condition loops forever on duplicates such as `1 1`. Forgetting `v = a[i]` after the swap leaves the new value unexamined. Reading `a[v - 1]` before checking the range reads outside the array for 8 or -1. Writing `v < n` instead of `v <= n` loses the value `n`. Returning `i` instead of `i + 1` and forgetting the `n + 1` case are the remaining slips.

<Quiz id="q4" />

## Variations to try {#practice}

The chapter's idea is that a value can serve as an address, and that moving a value to its address is cheaper to reason about than flagging it. To practise, write the sign-marking version described in the interview box and compare it with the swap version on random arrays. After that, change the function so that it returns every number of 1 to `n` that is missing, using the placed array. Finally, run `3 4 -1 1` through the swap loop on paper, record the array after each swap, and compare your final array with the output of the program.

<Quiz id="q5" />
