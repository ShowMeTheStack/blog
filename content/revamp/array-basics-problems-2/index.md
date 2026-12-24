---
title: "Array Basics 2: Finding Missing Numbers by Marking, Checking a Rotated Sorted Array and More"
slug: "array-basics-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three array problems solved in one pass: finding the missing numbers from 1 to n by marking cells with a sign, deciding whether an array is a sorted array turned round the end by counting drops, and grouping a sorted array into stretches of consecutive values."
tags: [data-structures, algorithms, interview-problems, array-basics, c]
series: "Data Structures and Algorithms"
series_order: 7
teaches: [lc448-find-all-numbers-disappeared-in-an-array, lc1752-check-if-array-is-sorted-and-rotated, lc228-summary-ranges]
mentions: [dynamic-array, growth-by-doubling]
prerequisites: [dynamic-arrays-and-amortized-analysis, array-basics-problems-1]
merged_from: []
---

An array keeps its cells side by side, so the cell for index $i$ is found in one step (see [why access takes constant time](/dsa-arrays#random-access)). That fact does more than speed up reads. It lets the array's own layout carry information: a value can name the cell where it belongs, a sign can serve as a flag, and neighbouring cells hold neighbouring values when the data is sorted. The three problems below each use one of these ideas to replace a nested scan by a single pass, and the cost of a pass follows the counting rules of [dynamic arrays and amortized analysis](/dynamic-arrays-and-amortized-analysis).

The first problem finds the numbers from 1 to $n$ that are absent from an array of $n$ values, by using each value as an index and the sign of a cell as a flag. The second decides whether an array is a sorted array turned round the end, by counting the places where a value is larger than its successor. The third groups a sorted array of distinct integers into stretches of consecutive values.

## Numbers that never appear {#lc448}

Practise it on LeetCode: 448. Find All Numbers Disappeared in an Array.

An array $a$ holds $n$ integers, and every one of them lies between 1 and $n$. Some values appear more than once, so some values between 1 and $n$ must be absent. List the absent values in increasing order.

Our example has $n = 7$ and $a = 5, 3, 5, 1, 7, 3, 1$. The values 1, 3, 5 and 7 occur, some of them twice, and the values 2, 4 and 6 do not, so the answer is 2, 4, 6. The function should return the count of absent values, write them to an output array, and leave $a$ as it found it.

### Brute force {#lc448-brute}

The direct method takes each value $v$ from 1 to $n$ and scans the whole array to see whether $v$ occurs. Each scan reads $n$ cells and there are $n$ values, so the cost is $n \cdot n = n^2$ comparisons. For the example that is 49 comparisons, and for an array of a hundred thousand values it would be ten billion. The program is in the box below.

<details><summary>Brute force program</summary>

```c title="find_missing_brute.c"
#include <stdio.h>

/* brute force: for every v in 1..n scan the whole array */
int find_missing_brute(const int a[], int n,
                       int out[])
{
    int v, i, found, k = 0;
    for (v = 1; v <= n; v++) {
        found = 0;
        for (i = 0; i < n; i++)
            if (a[i] == v)
                found = 1;
        if (!found)
            out[k++] = v;
    }
    return k;
}

int main(void)
{
    int a[7] = {5, 3, 5, 1, 7, 3, 1};
    int out[7], k, i;
    k = find_missing_brute(a, 7, out);
    printf("missing:");
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="find_missing_brute.c"
missing: 2 4 6
```

</details>

### The key observation {#lc448-idea}

The brute force asks a membership question $n$ times and answers each one by searching. The array can answer all $n$ questions at once if it records presence as it is read.

Every value $v$ between 1 and $n$ has a natural home, the cell with index $v - 1$. Reading the array once, we can visit the home of each value we meet and leave a mark there. After the pass, a home cell without a mark belongs to a value that never appeared. No separate array of flags is needed, because the values in $a$ are positive, so the sign of a cell is free to serve as the flag: a negative cell means "the value $v = i + 1$ was seen".

Two details follow from this choice. A cell may already have been flipped to negative when we come to read it as data, so the value it holds is its absolute value. And a value that occurs twice must flip its home cell only once, so we flip only while the cell is still positive. The second pass reads the signs, reports every cell that is still positive, and flips every negative cell back, which restores the original array.

### The solution in C {#lc448-code}

The function has two loops. The first loop is the marking pass and the second is the reporting pass that also repairs the array.

```c id="lc448-core"
int find_missing(int a[], int n, int out[])
{
    int i, v, k = 0;
    for (i = 0; i < n; i++) {
        v = a[i] < 0 ? -a[i] : a[i];
        if (a[v - 1] > 0)  /* mark v */
            a[v - 1] = -a[v - 1];
    }
    for (i = 0; i < n; i++) {
        if (a[i] > 0)  /* never marked */
            out[k++] = i + 1;
        else  /* undo the mark */
            a[i] = -a[i];
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="find_missing.c"
#include <stdio.h>

/* a holds n values, each in 1..n. Writes the values of 1..n that
   do not occur into out (increasing) and returns how many.
   The array comes back as it was. */
int find_missing(int a[], int n, int out[])
{
    int i, v, k = 0;
    for (i = 0; i < n; i++) {
        v = a[i] < 0 ? -a[i] : a[i];
        if (a[v - 1] > 0)  /* mark v */
            a[v - 1] = -a[v - 1];
    }
    for (i = 0; i < n; i++) {
        if (a[i] > 0)  /* never marked */
            out[k++] = i + 1;
        else  /* undo the mark */
            a[i] = -a[i];
    }
    return k;
}

int main(void)
{
    int a[7] = {5, 3, 5, 1, 7, 3, 1};
    int out[7], k, i;
    k = find_missing(a, 7, out);
    printf("missing:");
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc448-out" output-of="find_missing.c"
missing: 2 4 6
```

<SeeLink src="verify/see/find_missing.c" output="lc448-out" label="Step through this in See" />

### Trace on our example {#lc448-trace}

Pass 1 reads each cell in turn. For $i = 0$ the value is 5, so cell $a[4]$ is flipped from 7 to $-7$. For $i = 1$ the value 3 flips $a[2]$ from 5 to $-5$. At $i = 2$ the cell holds $-5$, whose absolute value is 5, and the home cell $a[4]$ is already negative, so nothing changes: the second 5 is recognised as a repeat. The value 1 at $i = 3$ flips $a[0]$, the value 7 at $i = 4$ flips $a[6]$, and the last two reads, 3 and 1, find their home cells already negative.

After pass 1 the cells with indices 0, 2, 4 and 6 are negative. They are the homes of 1, 3, 5 and 7, the four distinct values in the array. Pass 2 walks over the cells again. A negative cell is flipped back to positive, which is the undo step. A positive cell at index $i$ means that the value $i + 1$ never appeared, so it is appended to the output. The positive cells are those at indices 1, 3 and 5, giving the missing values 2, 4 and 6, and the final line of the trace shows the original array again.

<details><summary>Trace of the run</summary>

```text id="lc448-trace" output-of="find_missing_trace.c"
start       a =  5  3  5  1  7  3  1
pass 1 i=0 v=5 slot a[4]=7 -> mark   a =  5  3  5  1 -7  3  1
pass 1 i=1 v=3 slot a[2]=5 -> mark   a =  5  3 -5  1 -7  3  1
pass 1 i=2 v=5 slot a[4]=-7 -> already marked   a =  5  3 -5  1 -7  3  1
pass 1 i=3 v=1 slot a[0]=5 -> mark   a = -5  3 -5  1 -7  3  1
pass 1 i=4 v=7 slot a[6]=1 -> mark   a = -5  3 -5  1 -7  3 -1
pass 1 i=5 v=3 slot a[2]=-5 -> already marked   a = -5  3 -5  1 -7  3 -1
pass 1 i=6 v=1 slot a[0]=-5 -> already marked   a = -5  3 -5  1 -7  3 -1
pass 2 i=0 a[i]=-5 -> 1 present, undo
pass 2 i=1 a[i]=3 -> 2 is missing (k=1)
pass 2 i=2 a[i]=-5 -> 3 present, undo
pass 2 i=3 a[i]=1 -> 4 is missing (k=2)
pass 2 i=4 a[i]=-7 -> 5 present, undo
pass 2 i=5 a[i]=3 -> 6 is missing (k=3)
pass 2 i=6 a[i]=-1 -> 7 present, undo
end         a =  5  3  5  1  7  3  1
missing: 2 4 6
```

</details>

### Cost and edge cases {#lc448-cost}

Each pass visits the $n$ cells exactly once and does a constant amount of work at each, so the running time is $n + n = 2n$ steps, which is $\Theta(n)$. For the example that is 14 steps against 49 for the brute force. Apart from the output array, the function uses a few integer variables, so the extra space is $\Theta(1)$.

Edge cases. An empty array has $n = 0$, neither loop runs and the function returns 0. With $n = 1$ the only possible array is a single 1 and nothing is missing. For $a = 2, 2$ the function returns the single value 1. A permutation such as $3, 1, 2$ has no missing value, and $1, 1, 1, 1$ misses 2, 3 and 4. The method relies on the promise that every value lies in 1 to $n$; a zero cannot be marked by a sign change and a value above $n$ would point outside the array.

> [!NOTE] Interview corner
> **What to say aloud.** "Scanning for each value is $n^2$. Each value $v$ has a home cell $v - 1$, so I mark presence by making that cell negative, taking absolute values when I read, and flip only a positive cell so repeats do no harm. A second pass reports the positive cells and restores the signs. That is $2n$ time and constant extra space."
>
> **Usual follow-ups.** Find the repeated values instead: a value is a repeat when its home cell is already negative at the moment it is read. If the input must not be touched at all, say so and use a separate array of $n$ flags, which costs $\Theta(n)$ extra space. If a value could be 0 or negative, shift the values or use a flag array.
>
> **Classic mistakes.** Using $a[i]$ as an index without the absolute value, which can give a negative index. Flipping a cell twice and erasing its mark. Forgetting the restoring pass. Writing $a[v]$ instead of $a[v - 1]$, which reaches past the end when $v = n$.

<Quiz id="q1" />

<Quiz id="q2" />

## A sorted array, turned round? {#lc1752}

Practise it on LeetCode: 1752. Check if Array Is Sorted and Rotated.

An array $a$ holds $n$ integers, repeats allowed. Could $a$ have come from a sorted (non-decreasing) array by turning it round the end, that is, by moving its last $k$ numbers to the front, for some $k$ from 0 to $n - 1$? Answer yes or no. The value $k = 0$ means the array is simply sorted, and that also counts as yes.

The array 6, 8, 8, 1, 3, 5 is a yes. It is 1, 3, 5, 6, 8, 8 with the last three numbers, 6, 8, 8, moved to the front, so $k = 3$. The array 4, 7, 2, 5, 9 is a no: none of its five turns gives a sorted array.

### Brute force {#lc1752-brute}

If $a$ came from a sorted array $s$ turned by $k$, then $s[j] = a[(j + k) \bmod n]$, and the modulo avoids building a copy. The brute force tries every $k$ from 0 to $n - 1$, walks $j$ from 1 to $n - 1$ and checks $s[j] \ge s[j - 1]$. A turn that passes means yes. There are $n$ turns and each needs up to $n - 1$ comparisons, so the cost is $\Theta(n^2)$; for the first example that is at most $6 \cdot 5 = 30$ comparisons. Typical problem limits keep $n$ small enough for this to pass, but at a hundred thousand values it would take about ten billion steps, and the interviewer expects the linear method.

<details><summary>Brute force program</summary>

```c title="sorted_rotated_brute.c"
#include <stdio.h>

/* brute force: try every turn k. If a came from a sorted array s
   turned right by k, then s[j] = a[(j + k) % n]; test s sorted. */
int sorted_rotated_brute(const int a[], int n)
{
    int k, j, ok;
    if (n == 0)
        return 1;
    for (k = 0; k < n; k++) {
        ok = 1;
        for (j = 1; j < n && ok; j++)
            if (a[(j + k) % n] < a[(j - 1 + k) % n])
                ok = 0;
        if (ok)
            return 1;
    }
    return 0;
}

int main(void)
{
    int a[6] = {6, 8, 8, 1, 3, 5};
    int b[5] = {4, 7, 2, 5, 9};
    printf("6 8 8 1 3 5: %s\n", sorted_rotated_brute(a, 6) ? "yes" : "no");
    printf("4 7 2 5 9: %s\n", sorted_rotated_brute(b, 5) ? "yes" : "no");
    return 0;
}
```

```text output-of="sorted_rotated_brute.c"
6 8 8 1 3 5: yes
4 7 2 5 9: no
```

</details>

### The key observation {#lc1752-idea}

Call a position $i$ a drop when $a[i] > a[i + 1]$, where the successor of the last cell is the first cell, so the array is read round a circle. A sorted array has no drop between neighbouring cells. Turning it moves the old end next to the old start, and that single junction is the only place where a drop can appear. So a turned sorted array has at most one drop on the circle, and the test is $\text{drops} \le 1$.

The converse holds as well. With no drop, going round the circle never decreases, so the last value is at most the first and every value lies between them: all values are equal and the array is sorted. With exactly one drop, at position $p$, start reading at cell $p + 1$. The values from there to the end of the circle never decrease because no other drop exists, so the array read from $p + 1$ is sorted, and $a$ is that sorted array turned round the end.

The wrap-around comparison matters. The array 1, 3, 2 has one inner drop, from 3 to 2, and a second drop from the last cell 2 back to the first cell 1, so it is correctly a no. Its three turns are 1, 2, 3 and 3, 1, 2 and 2, 3, 1, and none equals 1, 3, 2. Repeats need a strict comparison: 2, 1, 2, 2 is 1, 2, 2, 2 turned by one place, and a test with $\ge$ would count equal neighbours as drops and refuse it.

### The solution in C {#lc1752-code}

The loop counts drops and the function answers yes when there are at most one. The expression `(i + 1) % n` is the successor index: it equals $i + 1$ everywhere except at the last cell, where it wraps to 0.

```c title="sorted_rotated.c"
#include <stdio.h>

/* a holds n values. 1 if a is a non-decreasing array that was
   turned round the end by some number of places (0 allowed). */
int sorted_rotated(const int a[], int n)
{
    int i, drops = 0;
    for (i = 0; i < n; i++)
        if (a[i] > a[(i + 1) % n])
            drops++;
    return drops <= 1;
}

int main(void)
{
    int a[6] = {6, 8, 8, 1, 3, 5};
    int b[5] = {4, 7, 2, 5, 9};
    printf("6 8 8 1 3 5: %s\n", sorted_rotated(a, 6) ? "yes" : "no");
    printf("4 7 2 5 9: %s\n", sorted_rotated(b, 5) ? "yes" : "no");
    return 0;
}
```

```text id="lc1752-out" output-of="sorted_rotated.c"
6 8 8 1 3 5: yes
4 7 2 5 9: no
```

<SeeLink src="verify/see/sorted_rotated.c" output="lc1752-out" label="Step through this in See" />

### Trace on our example {#lc1752-trace}

The trace runs on both examples. For 6, 8, 8, 1, 3, 5 the comparisons at $i = 0$ and $i = 1$ show no drop, since 6 is below 8 and 8 equals 8. The pair 8 and 1 at $i = 2$ is the single drop. The next two pairs are increasing, and the wrap-around pair 5 and 6 is also increasing, so the total is one drop and the answer is yes.

For 4, 7, 2, 5, 9 the pair 7 and 2 at $i = 1$ is a drop, and the wrap-around pair 9 and 4 at $i = 4$ is a second drop. Two drops means no. The equal pair 8, 8 in the first array was not counted, which is why the comparison is strict.

<details><summary>Trace of the run</summary>

```text id="lc1752-trace" output-of="sorted_rotated_trace.c"
a = 6 8 8 1 3 5
i=0: a[0]=6 > a[1]=8 ? no  drops=0
i=1: a[1]=8 > a[2]=8 ? no  drops=0
i=2: a[2]=8 > a[3]=1 ? yes  drops=1
i=3: a[3]=1 > a[4]=3 ? no  drops=1
i=4: a[4]=3 > a[5]=5 ? no  drops=1
i=5: a[5]=5 > a[0]=6 ? no  drops=1
drops=1 -> yes
a = 4 7 2 5 9
i=0: a[0]=4 > a[1]=7 ? no  drops=0
i=1: a[1]=7 > a[2]=2 ? yes  drops=1
i=2: a[2]=2 > a[3]=5 ? no  drops=1
i=3: a[3]=5 > a[4]=9 ? no  drops=1
i=4: a[4]=9 > a[0]=4 ? yes  drops=2
drops=2 -> no
```

</details>

### Cost and edge cases {#lc1752-cost}

The loop makes one comparison per cell and each is constant work, so the time is $\Theta(n)$ and the extra space is $\Theta(1)$. For the first example that is 6 comparisons against up to 30 for the brute force.

Edge cases. An empty array has no iteration, so `% n` with $n = 0$ is never evaluated, and the answer is yes. A single value has no drop. Two values are always a yes, because there are at most two comparisons and they cannot both be drops unless the values are unequal in both directions, which is impossible. An array that is already sorted is a yes with $k = 0$. All values equal gives zero drops. Negative numbers behave like any others, and since only comparisons are made, nothing can overflow. The arrays 1, 2, 1, 2 and 1, 3, 2, 3 each have two drops and are both a no.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force undoes every possible turn and checks for sortedness, which is $n^2$. A sorted array turned once has at most one place where a value exceeds the next one, counting round the end. I count those drops in one pass and answer yes when there is at most one."
>
> **Usual follow-ups.** Return $k$ itself: with the single drop at position $p$, the sorted order starts at $p + 1$, so $k = n - (p + 1)$, and with no drop $k = 0$. Find the minimum of such an array: it is the value right after the drop. Ask what changes if the sorted original must be strictly increasing: two equal neighbours then already give a no.
>
> **Classic mistakes.** Leaving out the wrap-around comparison of the last cell with the first, which accepts 1, 3, 2. Writing $\ge$ instead of $>$, which rejects arrays with repeats. Returning early at the first drop without counting the rest. Treating the question as "is it sorted" and forgetting that a turn is allowed.

<Quiz id="q3" />

## Stretches of consecutive values {#lc228}

Practise it on LeetCode: 228. Summary Ranges.

An array $a$ holds $n$ distinct integers in increasing order. Describe it as the shortest list of stretches. A stretch lo..hi stands for every integer from lo to hi, all of which are in the array, and a value whose neighbours $lo - 1$ and $hi + 1$ are absent stands alone. List the stretches in order.

For 2, 3, 4, 7, 9, 10, 11, 15 the answer has four stretches: 2..4, then 7 alone, then 9..11, then 15 alone.

### Brute force {#lc228-brute}

A value $x$ starts a stretch when $x - 1$ is not in the array, and the stretch then grows while $x + 1$ is in the array. Each membership test is a scan of all $n$ cells. There are $n$ start tests and up to $n$ growth tests over the whole run, each a scan of $n$ cells, so the cost is about $2n^2$ comparisons, which is $\Theta(n^2)$. For the example that is 16 scans of 8 cells, 128 steps. The program uses `long` for $x - 1$ and $x + 1$ so that the ends of the `int` range are safe.

<details><summary>Brute force program</summary>

```c title="ranges_brute.c"
#include <stdio.h>

/* 1 if x is one of a[0..n-1]: a scan of the whole array */
static int has(const int a[], int n, long x)
{
    int j;
    for (j = 0; j < n; j++)
        if ((long)a[j] == x)
            return 1;
    return 0;
}

/* brute force: a value starts a stretch when x - 1 is not in the
   array; the stretch then grows while x + 1 is in the array */
int ranges_brute(const int a[], int n, int lo[], int hi[])
{
    int i, k = 0;
    long x;
    for (i = 0; i < n; i++) {
        if (has(a, n, (long)a[i] - 1))
            continue;
        x = a[i];
        while (has(a, n, x + 1))
            x++;
        lo[k] = a[i];
        hi[k] = (int)x;
        k++;
    }
    return k;
}

int main(void)
{
    int a[8] = {2, 3, 4, 7, 9, 10, 11, 15};
    int lo[8], hi[8], k, t;
    k = ranges_brute(a, 8, lo, hi);
    printf("%d ranges: ", k);
    for (t = 0; t < k; t++) {
        if (lo[t] == hi[t])
            printf("%d", lo[t]);
        else
            printf("%d..%d", lo[t], hi[t]);
        printf(t + 1 < k ? ", " : "\n");
    }
    return 0;
}
```

```text output-of="ranges_brute.c"
4 ranges: 2..4, 7, 9..11, 15
```

</details>

### The key observation {#lc228-idea}

The array is sorted and its values are distinct, so consecutive integers must sit in consecutive cells: if $a[i + 1]$ is the next integer after $a[i]$, they are neighbours, and there is no way for any other value to come between them. A stretch therefore continues exactly while $a[i + 1]$ equals $a[i] + 1$, and one pass with a start index finds every stretch. When the next cell breaks the chain, or the array ends, the stretch is $a[\text{start}]$ to $a[i]$.

The test is written as `a[i + 1] - 1 == a[i]` and not as `a[i] + 1 == a[i + 1]`. When $a[i]$ is the largest `int`, adding 1 overflows, which is undefined behaviour in C. Subtracting 1 from $a[i + 1]$ cannot overflow, because $a[i + 1]$ is larger than $a[i]$ and so is above the smallest `int`.

### The solution in C {#lc228-code}

The outer loop starts a stretch at index `start`. The inner loop moves `i` right while the next cell continues the chain, and the order of the two conditions matters: `i + 1 < n` is tested first, so `a[i + 1]` is never read past the end. When the inner loop stops, the stretch runs from `a[start]` to `a[i]`; it is stored, and `i` moves to the first cell of the next stretch.

```c id="lc228-core"
/* a holds n distinct values in increasing order. Writes the
   stretches of consecutive values as lo[t]..hi[t]; returns
   how many there are. */
int ranges(const int a[], int n, int lo[], int hi[])
{
    int i = 0, k = 0, start;
    while (i < n) {
        start = i;
        while (i + 1 < n && a[i + 1] - 1 == a[i])
            i++;
        lo[k] = a[start];
        hi[k] = a[i];
        k++;
        i++;
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="ranges.c"
#include <stdio.h>

/* print the k stretches as lo..hi, a single value on its own */
static void show(const int lo[], const int hi[], int k)
{
    int t;
    for (t = 0; t < k; t++) {
        if (lo[t] == hi[t])
            printf("%d", lo[t]);
        else
            printf("%d..%d", lo[t], hi[t]);
        printf(t + 1 < k ? ", " : "\n");
    }
}

/* a holds n distinct values in increasing order. Writes the
   stretches of consecutive values as lo[t]..hi[t]; returns
   how many there are. */
int ranges(const int a[], int n, int lo[], int hi[])
{
    int i = 0, k = 0, start;
    while (i < n) {
        start = i;
        while (i + 1 < n && a[i + 1] - 1 == a[i])
            i++;
        lo[k] = a[start];
        hi[k] = a[i];
        k++;
        i++;
    }
    return k;
}

int main(void)
{
    int a[8] = {2, 3, 4, 7, 9, 10, 11, 15};
    int lo[8], hi[8], k;
    k = ranges(a, 8, lo, hi);
    printf("%d ranges: ", k);
    show(lo, hi, k);
    return 0;
}
```

</details>

```text id="lc228-out" output-of="ranges.c"
4 ranges: 2..4, 7, 9..11, 15
```

<SeeLink src="verify/see/ranges.c" output="lc228-out" label="Step through this in See" />

### Trace on our example {#lc228-trace}

The trace starts at index 0, where the value is 2. The next cell holds 3, which is 2 plus 1, so `i` moves to 1. The next holds 4, so `i` moves to 2. The cell after that holds 7, which is not 4 plus 1, so the first stretch is 2..4 and the count becomes 1.

The next start is index 3, holding 7. The following value 9 is not 8, so 7 stands alone. The start at index 4 holds 9, and 10 and 11 extend it; 15 breaks the chain, so the third stretch is 9..11. The last start is index 7, holding 15, where the array ends, so 15 is a stretch of its own. The total is four stretches.

<details><summary>Trace of the run</summary>

```text id="lc228-trace" output-of="ranges_trace.c"
a = 2 3 4 7 9 10 11 15
start = 0 (a[0] = 2)
  a[1] = 3 is a[0] + 1, i -> 1
  a[2] = 4 is a[1] + 1, i -> 2
  a[3] = 7 is not a[2] + 1: stretch 2..4, k = 1
start = 3 (a[3] = 7)
  a[4] = 9 is not a[3] + 1: stretch 7, k = 2
start = 4 (a[4] = 9)
  a[5] = 10 is a[4] + 1, i -> 5
  a[6] = 11 is a[5] + 1, i -> 6
  a[7] = 15 is not a[6] + 1: stretch 9..11, k = 3
start = 7 (a[7] = 15)
  end of the array: stretch 15, k = 4
4 ranges: 2..4, 7, 9..11, 15
```

</details>

### Cost and edge cases {#lc228-cost}

The index `i` moves one cell to the right in every inner step and once more at the end of each stretch, and it never moves back. It therefore makes exactly $n$ moves, each with constant work, so the time is $\Theta(n)$. The extra space is a few integers, $\Theta(1)$, besides the output, which holds at most $n$ stretches. For the example that is 8 moves against 128 steps for the brute force.

Edge cases. An empty array gives no stretches because the outer loop never runs. A single value is a stretch on its own. The array 1, 2, 3 is one stretch, and 1, 3, 5 gives three stretches of one value each, which is the largest possible count, $n$. Negative values work in the same way: $-3, -2, -1, 2$ gives $-3..-1$ and then 2. At the ends of the `int` range, the array containing $-2147483648$, $-2147483647$, 0, 2147483646 and 2147483647 gives three stretches, and the second subtraction form avoids the overflow at the top.

> [!NOTE] Interview corner
> **What to say aloud.** "Testing membership by scanning is $n^2$. The array is sorted and distinct, so a run of consecutive integers sits in consecutive cells. One pass with a start index finds every stretch in $\Theta(n)$ time, and I compare $a[i + 1] - 1$ with $a[i]$ so that the largest `int` cannot overflow."
>
> **Usual follow-ups.** If duplicates are allowed, keep extending while the difference to the next value is 0 or 1. Print the gaps instead of the stretches by running the same scan on the breaks. Format each stretch as text, writing a single value without a range. Ask how many stretches there can be at most: $n$.
>
> **Classic mistakes.** Computing $a[i] + 1$ at the largest `int`. Printing a single value as $x..x$. Dropping the last stretch when the array ends inside it. Reading $a[i + 1]$ before checking $i + 1 < n$. Computing the length of a stretch as $hi - lo$ when it is $hi - lo + 1$.

<Quiz id="q4" />

## Where the three ideas meet {#habit}

The three problems share one habit: ask what the array's layout already tells us before searching it. In the first problem a value names its own cell, and the sign of that cell stores one bit of information without extra memory, at the price of an undo pass. In the second, the question about a turned array reduces to counting local comparisons round a circle, and the proof that at most one drop is both necessary and sufficient is the part worth saying aloud. In the third, sortedness and distinctness place consecutive integers in consecutive cells, so a single left-to-right pass with a start index replaces repeated scans.

In all three the brute force is quadratic and the improved solution is linear with constant extra space. The remaining question to ask in an interview is what the solution assumed: values in 1 to $n$, sorted order, or distinctness. Each follow-up above changes one of those assumptions, so checking them first shows which changes a solution can absorb.

<Quiz id="q5" />
