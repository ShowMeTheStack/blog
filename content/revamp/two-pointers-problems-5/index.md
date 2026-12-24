---
title: "Two Pointers 5: Keeping Two Copies of Each Value and Pair with Target in a Sorted Array"
slug: "two-pointers-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Keep at most two copies of each value in a sorted array using a read and a write pointer, and find the pair that adds up to a target using one pointer at each end. Each problem gets a brute force, the key observation, a trace and the interview points."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 33
teaches: [lc80-remove-duplicates-from-sorted-array-ii, lc167-two-sum-ii-input-array-is-sorted]
mentions: [two-pointers, two-sum-sorted, remove-duplicates-sorted, three-sum]
prerequisites: [array-problem-patterns, two-pointers-problems-4]
merged_from: []
---

Two problems that sit between the easy and the hard end of the two-pointer pattern. A sorted array can be handled with [two pointers that start at both ends](/array-problem-patterns#two-sum-sorted) and move inward, or with [a read pointer and a write pointer](/array-problem-patterns#read-write) that both move forward with the writer never ahead of the reader. The earlier chapters of this group, from [Two Pointers 1](/two-pointers-problems-1) to [Two Pointers 4](/two-pointers-problems-4), practised both shapes. Here each shape gets a medium problem.

The first problem uses read and write pointers on a sorted array and keeps at most two copies of every value. The second uses both ends of a sorted array to find the two numbers that add up to a target.

## Keep at most two copies {#lc80}

Practise it on LeetCode: 80. Remove Duplicates from Sorted Array II.

A sorted array may hold the same value many times. Change the array in place so that each value appears at most twice. Extra copies are dropped, the kept values stay in their original order, and the function returns the new length. What sits after the new length does not matter.

Take a = {0, 0, 1, 1, 1, 1, 2, 3, 3, 3}, ten values. The value 0 appears twice, 1 appears four times, 2 once and 3 three times. After the change the first seven slots must read 0 0 1 1 2 3 3, and the function returns 7.

### Brute force {#lc80-brute}

For every element, count how many equal values are already in the kept part, and copy the element only when that count is below two. The kept part has at most $r$ elements when the element at index $r$ is examined, so the count costs up to $r$ comparisons, and over the whole array the work adds up to $0 + 1 + \dots + (n-1) = n(n-1)/2$ comparisons in the worst case. For $n = 30000$ distinct values that is about 450 million comparisons. The method also ignores that the array is sorted, which is the property that should make the check cheap.

<details><summary>Brute force program</summary>

```c title="dedup2_brute.c"
#include <stdio.h>

/* Brute force: copy an element only if fewer than 2 equal
   values are already in the kept part (a scan each time). */
int dedup2_brute(int a[], int n)
{
    int w = 0, r, c, t;
    for (r = 0; r < n; r++) {
        c = 0;
        for (t = 0; t < w; t++)
            if (a[t] == a[r])
                c++;
        if (c < 2)
            a[w++] = a[r];
    }
    return w;
}

int main(void)
{
    int a[] = {0, 0, 1, 1, 1, 1, 2, 3, 3, 3};
    int n = dedup2_brute(a, 10), i;
    printf("n = %d:", n);
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

```text output-of="dedup2_brute.c"
n = 7: 0 0 1 1 2 3 3
```

</details>

### The key observation {#lc80-idea}

Because the array is sorted, equal values sit next to each other, and the kept part is sorted as well, so the copies of a value inside it are also neighbours. The last two kept elements are $a[w-2]$ and $a[w-1]$, where $w$ is the number of elements kept so far. A new element $a[r]$ may be kept unless both of them already equal it. Since the kept part is sorted, $a[w-2] = a[r]$ forces $a[w-1] = a[r]$ as well, because $a[w-1]$ lies between the two. One comparison, $a[r]$ against $a[w-2]$, therefore decides the whole question.

The first two elements are always kept, since no value can have two copies before it. That is the test $w < 2$ in the code. The idea from the one-copy version of this problem carries over: with one copy allowed the comparison is against $a[w-1]$, and with $k$ copies allowed it is against $a[w-k]$.

### The solution in C {#lc80-code}

The reader pointer r visits every element once, and the writer pointer w marks the end of the kept part. An element is copied to a[w] when fewer than two elements are kept, or when it differs from a[w - 2]. The test uses a[w - 2] and not a[r - 2] because the slot r - 2 may already have been overwritten by a kept element, while a[w - 2] always belongs to the kept part.

```c title="dedup2.c"
#include <stdio.h>

/* a is sorted. Keeps each value at most twice, in place,
   and returns the new count. */
int dedup2(int a[], int n)
{
    int w = 0, r;
    for (r = 0; r < n; r++)
        if (w < 2 || a[r] != a[w - 2])
            a[w++] = a[r];
    return w;
}

int main(void)
{
    int a[] = {0, 0, 1, 1, 1, 1, 2, 3, 3, 3};
    int n = dedup2(a, 10), i;
    printf("n = %d:", n);
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
    return 0;
}
```

```text id="lc80-out" output-of="dedup2.c"
n = 7: 0 0 1 1 2 3 3
```

### Trace on our example {#lc80-trace}

Each row of the trace shows the index r, the value a[r], the current w, the value a[w-2] it is compared with, whether the element is kept, and the array. A bar separates the kept part from the rest.

- Rows 0 and 1: w is below 2, so both 0s are kept. Now w is 2.
- Row 2: a[r] is 1 and a[w-2] is 0. They differ, so the 1 is kept and w becomes 3.
- Row 3: a[r] is 1 and a[w-2] is again 0, since w is 3 and a[1] is 0. The second 1 is kept and w becomes 4. The kept part is 0 0 1 1.
- Rows 4 and 5: a[w-2] is now 1, which equals a[r]. Both remaining 1s are dropped and w stays 4. Dropping is free, as r moves on and nothing is written.
- Row 6: the 2 differs from a[w-2], which is 1, so it is copied to a[4] and w becomes 5. The array shows the slot a[5] still holding the old 1, which no longer counts.
- Rows 7 and 8: the first two 3s differ from a[w-2], which is 1 and then 2, so both are kept and w reaches 7.
- Row 9: the third 3 is compared with a[5], which is 3, so it is dropped.

The loop ends with w equal to 7 and the first seven slots read 0 0 1 1 2 3 3, which is the output of the program.

<details><summary>Trace of the run</summary>

```text id="lc80-trace" output-of="trace_dedup2.c"
 r a[r] w a[w-2] keep  array a (kept part is a[0..w-1])
 0    0  0    -  yes  0 | 0 1 1 1 1 2 3 3 3 
 1    0  1    -  yes  0 0 | 1 1 1 1 2 3 3 3 
 2    1  2    0  yes  0 0 1 | 1 1 1 2 3 3 3 
 3    1  3    0  yes  0 0 1 1 | 1 1 2 3 3 3 
 4    1  4    1  no   0 0 1 1 | 1 1 2 3 3 3 
 5    1  4    1  no   0 0 1 1 | 1 1 2 3 3 3 
 6    2  4    1  yes  0 0 1 1 2 | 1 2 3 3 3 
 7    3  5    1  yes  0 0 1 1 2 3 | 2 3 3 3 
 8    3  6    2  yes  0 0 1 1 2 3 3 | 3 3 3 
 9    3  7    3  no   0 0 1 1 2 3 3 | 3 3 3 
n = 7
```

</details>

### Cost and edge cases {#lc80-cost}

The loop runs once for each of the $n$ elements and does a constant amount of work in each pass, so the time is $\Theta(n)$. The pointer w moves forward at most once per pass, so it never passes r. Only the two indices are stored, so the extra memory is $\Theta(1)$. For $n = 30000$ the brute force does about 450 million comparisons and this solution does 30000 steps.

Cases worth checking by hand:

- An array of one element stays as it is, because w is below 2 and the element is kept.
- An empty array returns 0 and the loop never runs.
- An array with all values equal, such as five 7s, keeps the first two and returns 2.
- An array without repeated values, such as 1 2 3, is left alone and returns 3.
- Negative values need no special care, since the code only compares for equality. The array -2 -2 -2 0 0 0 0 4 becomes -2 -2 0 0 4, with length 5.
- Two equal elements, as in 1 1, are both kept.

Nothing is added or multiplied, so nothing can overflow.

> [!NOTE] Interview corner
> **What to say aloud.** "The array is sorted, so equal values are neighbours and the kept part is sorted too. I keep a write index w for the end of the kept part. The first two elements are always kept. After that I copy a[r] only if it differs from a[w - 2], because if it equals a[w - 2] it equals a[w - 1] as well, and two copies are already kept. One pass, constant extra space."
>
> **Follow-ups.** At most $k$ copies: compare with $a[w-k]$ and keep the first $k$ unconditionally. The array is not sorted: sorting first changes the order, so the usual answer is a hash map of counts and a second array. Why not compare with a[r - 2]? Earlier writes may have changed that slot.
>
> **Classic mistakes.** Comparing with a[r - 2]. Dropping the w < 2 test, which reads a[-1] on the first element. Returning r instead of w. Spending time cleaning the tail, which the problem does not ask for.

<Quiz id="q1" />

<Quiz id="q2" />

## A pair with the target sum {#lc167}

Practise it on LeetCode: 167. Two Sum II - Input Array Is Sorted.

Given an array of numbers in increasing order, repeated values allowed, and a target, find the two numbers that add up to the target. Exactly one pair of different positions has this sum. Report the two positions counted from 1, the smaller one first, and use only a constant amount of extra memory.

Take a = {-6, -5, 3, 9, 11, 16, 22, 25} and target 14. The numbers 3 and 11 add up to 14, and they sit at positions 3 and 5, so the answer is positions 3 and 5.

### Brute force {#lc167-brute}

The direct method tries every pair of positions i < j and checks the sum. An array of $n$ elements has $n(n-1)/2$ pairs, which is 28 for our 8 elements and about 450 million for $n = 30000$. The time is $\Theta(n^2)$.

A middle step uses the order. For each element a[i], binary search the rest of the array for target - a[i]. That costs $\Theta(\log n)$ per element and $\Theta(n \log n)$ in all, which is better but still more than the solution below.

<details><summary>Brute force program</summary>

```c title="pair_sum_brute.c"
#include <stdio.h>

/* Brute force: tries every pair i < j. Positions counted from 1. */
int pair_sum_brute(const int a[], int n,
                   int target, int *p, int *q)
{
    int i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (a[i] + a[j] == target) {
                *p = i + 1;
                *q = j + 1;
                return 1;
            }
    return 0;
}

int main(void)
{
    int a[] = {-6, -5, 3, 9, 11, 16, 22, 25};
    int p, q;
    if (pair_sum_brute(a, 8, 14, &p, &q))
        printf("positions %d and %d\n", p, q);
    else
        printf("no pair\n");
    return 0;
}
```

```text output-of="pair_sum_brute.c"
positions 3 and 5
```

</details>

### The key observation {#lc167-idea}

Look at the smallest and the largest value together. If their sum is below the target, the smallest value cannot be in the answer: its best possible partner is the largest value, and even that pair falls short. So the smallest value can be dropped for good. If the sum is above the target, the largest value cannot be in the answer: its best chance is the smallest value, and even that pair overshoots, so the largest value can be dropped. If the sum equals the target, the pair is found.

Every comparison therefore removes one value from the search for good, and the same argument applies again to the values that remain. Two pointers, one at each end, carry this out: i marks the smallest value still in play and j the largest.

### The solution in C {#lc167-code}

The function keeps i at the left end and j at the right end. While i < j it computes the sum s. When s equals the target it stores the positions i + 1 and j + 1, counted from 1, and returns 1. When s is smaller it moves i right, and when s is larger it moves j left. If the pointers meet without a hit, it returns 0. The condition i < j keeps a value from pairing with itself.

The listing shows the function. The full program, with the main function that runs our example, is in the box below it.

```c id="lc167-core"
int pair_sum(const int a[], int n,
             int target, int *p, int *q)
{
    int i = 0, j = n - 1;
    while (i < j) {
        int s = a[i] + a[j];
        if (s == target) {
            *p = i + 1;
            *q = j + 1;
            return 1;
        }
        if (s < target)
            i++;
        else
            j--;
    }
    return 0;
}
```

<details><summary>Full program</summary>

```c title="pair_sum.c"
#include <stdio.h>

/* a is sorted. Finds i < j with a[i] + a[j] == target and
   stores the positions, counted from 1, in *p and *q.
   Returns 1, or 0 if there is no such pair. */
int pair_sum(const int a[], int n,
             int target, int *p, int *q)
{
    int i = 0, j = n - 1;
    while (i < j) {
        int s = a[i] + a[j];
        if (s == target) {
            *p = i + 1;
            *q = j + 1;
            return 1;
        }
        if (s < target)
            i++;
        else
            j--;
    }
    return 0;
}

int main(void)
{
    int a[] = {-6, -5, 3, 9, 11, 16, 22, 25};
    int p, q;
    if (pair_sum(a, 8, 14, &p, &q))
        printf("positions %d and %d\n", p, q);
    else
        printf("no pair\n");
    return 0;
}
```

</details>

```text id="lc167-out" output-of="pair_sum.c"
positions 3 and 5
```

### Trace on our example {#lc167-trace}

The trace starts with i = 0 and j = 7, the values -6 and 25, and the target is 14.

1. The sum is -6 + 25 = 19. It is above 14, so 25 cannot be part of the answer, and j moves to 6.
2. The sum is -6 + 22 = 16, again above 14, so j moves to 5.
3. The sum is -6 + 16 = 10. It is below 14, so -6 cannot be part of the answer, and i moves to 1.
4. The sum is -5 + 16 = 11, still below 14, so i moves to 2.
5. The sum is 3 + 16 = 19, above 14, so j moves to 4.
6. The sum is 3 + 11 = 14, which equals the target. The positions are i + 1 = 3 and j + 1 = 5.

Six sums were enough, where the brute force might have to try all 28 pairs.

<details><summary>Trace of the run</summary>

```text id="lc167-trace" output-of="trace_pair_sum.c"
target 14
step i j a[i] a[j]   s  action
   1 0 7   -6   25   19  > target, j--
   2 0 6   -6   22   16  > target, j--
   3 0 5   -6   16   10  < target, i++
   4 1 5   -5   16   11  < target, i++
   5 2 5    3   16   19  > target, j--
   6 2 4    3   11   14  == target: positions 3 and 5
```

</details>

### Cost and edge cases {#lc167-cost}

Before each round the gap j - i is at least 1. Every round that does not return moves one pointer by one place, so the gap shrinks by exactly 1. It starts at $n - 1$, so there are at most $n - 1$ rounds, each doing one addition and one or two comparisons. The time is $\Theta(n)$ and the extra memory is $\Theta(1)$. In our run $n - 1$ is 7 and only 6 rounds were needed.

Cases worth checking by hand:

- Two equal numbers, such as 3 3 with target 6, give positions 1 and 2.
- Negative numbers and a negative target work unchanged: -5 -2 0 4 with target -7 gives positions 1 and 2.
- All values equal, such as 7 7 7 7 with target 14, give positions 1 and 4. Any two positions are a valid answer here, and the brute force would report 1 and 2.
- When no pair has the target sum, as in 1 2 with target 4, the pointers meet and the function returns 0.
- Values at both extremes, such as -1000 -999 999 1000 with target 0, give positions 1 and 4.
- An empty array, or an array of one element, never enters the loop and returns 0.

The sum a[i] + a[j] can overflow when the values are near the limit of int. With values up to a few thousand it fits; with large values compute the sum in a wider type such as long long.

> [!NOTE] Interview corner
> **What to say aloud.** "The array is sorted, so I put one pointer at each end and look at the sum. If it is too small, the smallest value cannot be in any pair, because its largest possible partner already falls short, so I move the left pointer. If it is too large, I move the right pointer for the mirror reason. Each step discards one value for good, so it is $O(n)$ time and $O(1)$ space."
>
> **Follow-ups.** The array is not sorted and the original positions are needed: use a hash map from value to position. Count every pair with the target sum when values repeat: count the copies at both ends when the sum matches. Count the pairs with sum below the target: when the sum is below it, all the pairs from i with partners between i + 1 and j qualify, so add j - i.
>
> **Classic mistakes.** Reporting positions from 0 when the problem counts from 1. Writing i <= j, which can pair a value with itself. Moving both pointers after a mismatch. Forgetting that the method needs the array to be sorted.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

Both problems made one pass over a sorted array and relied on the order to settle many candidates with one comparison. In the first problem the comparison of a[r] with a[w - 2] settles whether a value already has two copies in the kept part. In the second, the sum of the two ends settles which end can never be part of the answer.

Both ideas extend. At most $k$ copies uses a[w - k], and a pair problem with a different condition on the sum, such as a sum below the target, only changes what the two pointers do after each comparison. A third shape of the pattern, in which the two pointers move in the same direction and the stretch between them is a window, is covered by [sliding windows](/array-problem-patterns#fixed-window).
