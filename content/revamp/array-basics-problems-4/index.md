---
title: "Array Basics, Round 2, 4: Rotating an Array by Reversals and Finding Duplicates by Marking"
slug: "array-basics-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two in-place array problems: rotating an array to the right by three reversals, and finding the values that occur twice by turning signs negative in the array itself. Both use constant extra memory."
tags: [data-structures, algorithms, interview-problems, array-basics, c]
series: "Data Structures and Algorithms"
series_order: 175
teaches: [lc189-rotate-array, lc442-find-all-duplicates-in-an-array]
mentions: [dynamic-array, growth-by-doubling]
prerequisites: [dynamic-arrays-and-amortized-analysis, array-basics-problems-3]
merged_from: []
---

An array keeps its values in neighbouring cells, so the cell with a given index is reached in constant time, while moving values from cell to cell costs time proportional to how many of them move. The chapters on [arrays](/dsa-arrays#insert-delete) and on [dynamic arrays](/dynamic-arrays-and-amortized-analysis#size-and-capacity) develop this, and the [first](/array-basics-problems-1) and [second](/array-basics-problems-2#lc448) practice chapters used it for single scans and for sign marks. The second round of array problems starts here. Two more ideas from the array chapter come back. Reversing a stretch of cells in place is the building block of [rotation by reversals](/dsa-arrays#rotate), and a value that is also an index lets the array serve as its own scratch space.

## How to recognise this pattern {#recognise}

Array problems at this level usually ask for an answer that fits into the array itself, without a second array of the same size. These signals point to the tools of this chapter.

- The statement asks for an in-place rearrangement with $O(1)$ extra memory. Reversing the whole array and then reversing blocks of it often produces the rearrangement.
- The values lie between 1 and $n$. Each value $v$ then names a cell, the cell with index $v - 1$, and the array can hold one bit of information per value by changing the sign of the number stored there.
- A shift by $k$ places is requested and $k$ may be larger than $n$. Taking $k \bmod n$ first removes the whole turns.
- Repeats must be found without a counting array. The sign of the cell that belongs to a value tells whether the value has been seen before.

Two situations look similar and need other tools. A sorted input with a search question belongs to [binary search](/binary-search). Values that are not bounded by $n$ cannot be used as indexes, so the sign trick does not apply to them.

The chapter has two problems. The first rotates an array to the right by $k$ places with three reversals, and the second lists the values that occur twice in an array of values from 1 to $n$.

## Shift k places round the end {#lc189}

Practise it on LeetCode: 189. Rotate Array.

An array holds $n$ integers, and a number $k \ge 0$ is given. Every element moves $k$ places to the right, and the elements pushed off the right end come back in at the left end. The value of $k$ may be larger than $n$, and the extra memory must stay constant.

Take the array 10 20 30 40 50 60 70 80, so $n = 8$, and $k = 3$. The last three values, 60 70 80, come round to the front, and the result is 60 70 80 10 20 30 40 50.

### Brute force {#lc189-brute}

The direct method shifts everything one place to the right and repeats this $k$ times. One round saves the last value, moves each of the other $n - 1$ values one cell to the right, and writes the saved value into cell 0. A round therefore writes $n$ cells, and $k$ rounds write $n \cdot k$ cells. Our example needs $8 \cdot 3 = 24$ writes. For an array with $n = k = 100000$ the count is $10^{10}$, which takes several seconds even for a fast machine.

Copying into a second array of $n$ cells brings the time down to $\Theta(n)$ but breaks the memory limit of the statement. The program below shows the shifting version and prints the expected result.

<details><summary>Brute force program</summary>

```c title="rotate_right_brute.c"
#include <stdio.h>

/* brute force: shift everything one place right, k times */
void rotate_right_brute(int a[], int n, int k)
{
    int r, i, last;
    for (r = 0; r < k; r++) {
        last = a[n - 1];
        for (i = n - 1; i > 0; i--)
            a[i] = a[i - 1];
        a[0] = last;
    }
}

int main(void)
{
    int a[8] = {10, 20, 30, 40, 50, 60, 70, 80};
    int i;
    rotate_right_brute(a, 8, 3);
    for (i = 0; i < 8; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
```

```text output-of="rotate_right_brute.c"
60 70 80 10 20 30 40 50 
```

</details>

### The key observation {#lc189-idea}

Cut the array after position $n - k$. The first part is a block $A$ of $n - k$ values and the last part is a block $B$ of $k$ values, so the array reads $AB$. A rotation to the right by $k$ places turns $AB$ into $BA$. In our example $A$ is 10 20 30 40 50 and $B$ is 60 70 80.

Reversing a sequence written as two blocks reverses the order of the blocks and also the order inside each block. Writing $A^R$ for $A$ reversed, $(AB)^R = B^R A^R$. Reversing the whole array gives $B^R A^R$. Reversing the first $k$ cells turns $B^R$ into $B$, and reversing the remaining cells turns $A^R$ into $A$. The array then reads $BA$. Each step is an in-place reversal that needs one temporary variable.

The remainder $k \bmod n$ is taken first, because rotating by $n$ places returns every value to its own cell. Rotating 5 values by 12 places gives the same array as rotating them by 2 places.

### The solution in C {#lc189-code}

The helper `reverse` swaps the cells at `lo` and `hi`, moves both ends towards each other and stops when they meet or cross. A block of $m$ cells needs $\lfloor m/2 \rfloor$ swaps, and a block of length 0 or 1 needs none.

In `rotate_right`, the test `n == 0` comes first because `k % n` divides by $n$. After `k = k % n` the variable `k` lies between 0 and $n - 1$. The three calls follow the idea above: the whole array, then the first `k` cells, then the remaining `n - k` cells. When `k` is 0, the second call is `reverse(a, 0, -1)`, which does nothing, and the first and third calls undo each other.

```c id="lc189-core"
static void reverse(int a[], int lo, int hi)
{
    int t;
    while (lo < hi) {
        t = a[lo];
        a[lo] = a[hi];
        a[hi] = t;
        lo++;
        hi--;
    }
}

/* move every element k places to the right, the last k come
   round to the front; k >= 0 may be bigger than n */
void rotate_right(int a[], int n, int k)
{
    if (n == 0)
        return;
    k = k % n;
    reverse(a, 0, n - 1);
    reverse(a, 0, k - 1);
    reverse(a, k, n - 1);
}
```

<details><summary>Full program</summary>

```c title="rotate_right.c"
#include <stdio.h>

static void reverse(int a[], int lo, int hi)
{
    int t;
    while (lo < hi) {
        t = a[lo];
        a[lo] = a[hi];
        a[hi] = t;
        lo++;
        hi--;
    }
}

/* move every element k places to the right, the last k come
   round to the front; k >= 0 may be bigger than n */
void rotate_right(int a[], int n, int k)
{
    if (n == 0)
        return;
    k = k % n;
    reverse(a, 0, n - 1);
    reverse(a, 0, k - 1);
    reverse(a, k, n - 1);
}

int main(void)
{
    int a[8] = {10, 20, 30, 40, 50, 60, 70, 80};
    int i;
    rotate_right(a, 8, 3);
    for (i = 0; i < 8; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc189-out" output-of="rotate_right.c"
60 70 80 10 20 30 40 50 
```

<SeeLink src="verify/see/rotate_right.c" output="lc189-out" label="Step through this in See" />

### Trace on our example {#lc189-trace}

The trace follows our example with $k = 3$. The first reversal swaps the ends of the array and moves inwards: the values 10 and 80 trade places, then 20 and 70, then 30 and 60, then 40 and 50. That is four swaps, and the array reads 80 70 60 50 40 30 20 10. The block $B^R$ is now at the front.

The second call reverses the first three cells. Only one swap is needed, because the middle cell stays: 80 and 60 trade places, giving 60 70 80 at the front. The third call reverses the five cells from index 3 to index 7, and it uses two swaps: 50 with 10, then 40 with 20. The array reads 60 70 80 10 20 30 40 50, which matches the output of the program. The three calls used $4 + 1 + 2 = 7$ swaps in total.

<details><summary>Trace of the run</summary>

```text id="lc189-trace" output-of="rotate_right_trace.c"
k = 3  a = 10 20 30 40 50 60 70 80
reverse all, a[0..7]
  swap a[0] and a[7]  a = 80 20 30 40 50 60 70 10
  swap a[1] and a[6]  a = 80 70 30 40 50 60 20 10
  swap a[2] and a[5]  a = 80 70 60 40 50 30 20 10
  swap a[3] and a[4]  a = 80 70 60 50 40 30 20 10
reverse the first k, a[0..2]
  swap a[0] and a[2]  a = 60 70 80 50 40 30 20 10
reverse the rest, a[3..7]
  swap a[3] and a[7]  a = 60 70 80 10 40 30 20 50
  swap a[4] and a[6]  a = 60 70 80 10 20 30 40 50
result: 60 70 80 10 20 30 40 50
```

</details>

### Cost and edge cases {#lc189-cost}

A reversal of $m$ cells makes $\lfloor m/2 \rfloor$ swaps, and each swap is a constant amount of work. The three calls have lengths $n$, $k$ and $n - k$, so the number of swaps is at most
$$\frac{n}{2} + \frac{k}{2} + \frac{n-k}{2} = n.$$
Our example has $n = 8$ and used 7 swaps, one fewer than $n$ because the block lengths 3 and 5 are odd. The time is $\Theta(n)$ whatever the value of $k$, against $\Theta(nk)$ for the brute force. The extra memory is the variables `t`, `lo`, `hi` and `k`, which is $\Theta(1)$.

Edge cases:

- $k = 0$, as in 1 2 3 4 5 rotated by 0. The array stays as it is.
- $k = n$, as in 1 2 3 4 5 rotated by 5. Now $k \bmod n = 0$ and the array stays as it is.
- $k > n$, as in 1 2 3 4 5 rotated by 12. Since $12 \bmod 5 = 2$, the result is 4 5 1 2 3.
- $k = n - 1$, as in 1 2 3 4 5 rotated by 4. The result is 2 3 4 5 1.
- One element, such as 1 rotated by 9. The result is the same array.
- An empty array. The function returns before the division by $n$.
- A negative $k$ is outside the statement. The remainder operator would give a negative result in C, so a caller must fix $k$ first.

> [!NOTE] Interview corner
> **What to say aloud.** Shifting one place $k$ times costs $n \cdot k$ steps, and a second array costs $n$ extra cells. The array reads $AB$ and I want $BA$. I reverse the whole array, which gives $B^R A^R$, and then reverse each block back. I take $k \bmod n$ first. That is about $n$ swaps and $O(1)$ extra memory.
>
> **Usual follow-ups.**
> - Rotate to the left by $k$: rotate to the right by $n - k$, or reverse the first $k$ cells, then the rest, then the whole array.
> - Why does it work: the reversal of two blocks swaps their order and flips each of them, so a second flip of each block repairs it.
> - Can the swaps be reduced: a cycle-following method moves every value straight to its final cell with $n$ writes, but it is harder to write correctly.
>
> **Classic mistakes.**
> - Not reducing $k$ modulo $n$, so that the second call reaches beyond the array.
> - Dividing by zero for an empty array.
> - Reversing the blocks in the wrong order, for example reversing the first $n - k$ cells where the first $k$ are meant.
> - Reversing the first $k$ cells before the whole array, which gives a different arrangement.

<Quiz id="q1" />

<Quiz id="q2" />

## Numbers that appear twice {#lc442}

Practise it on LeetCode: 442. Find All Duplicates in an Array.

An array `a` holds $n$ numbers. Every number lies between 1 and $n$, and every number occurs once or twice, although some may not occur at all. The task is to list the numbers that occur twice, in $O(n)$ time and without a second array, and to leave `a` as it was found.

Take $n = 8$ and the array 5 2 6 2 3 6 1 4. The numbers 2 and 6 occur twice, and 7 and 8 do not occur at all. The answer is 2 and 6, listed in the order in which the second copies are met.

### Brute force {#lc442-brute}

The direct method checks each value against all values before it. If an equal value sits earlier, the current value is a repeat. The cell with index $i$ is compared with at most $i$ earlier cells, so the number of comparisons is at most $1 + 2 + \dots + (n-1) = n(n-1)/2$. For $n = 8$ that is 28 comparisons. For $n = 100000$ it is about $5 \times 10^9$, so the cost grows as $\Theta(n^2)$.

A table with $n + 1$ counters, indexed by the value, finds the repeats in $\Theta(n)$ time, but it is the extra array that the statement forbids. Sorting a copy costs $\Theta(n \log n)$ and also needs a copy. Sorting the array itself destroys its order.

<details><summary>Brute force program</summary>

```c title="find_twice_brute.c"
#include <stdio.h>

/* brute force: a value appears twice when an equal value sits
   somewhere before it; every value is checked against every earlier one */
int find_twice_brute(const int a[], int n,
                     int out[])
{
    int i, j, k = 0;
    for (i = 0; i < n; i++)
        for (j = 0; j < i; j++)
            if (a[j] == a[i]) {
                out[k++] = a[i];
                break;
            }
    return k;
}

int main(void)
{
    int a[8] = {5, 2, 6, 2, 3, 6, 1, 4};
    int out[8], k, i;
    k = find_twice_brute(a, 8, out);
    printf("appear twice:");
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="find_twice_brute.c"
appear twice: 2 6
```

</details>

### The key observation {#lc442-idea}

The values lie between 1 and $n$, and the array has cells with indexes 0 to $n - 1$. The value $v$ therefore has a home cell, the cell with index $v - 1$. The value 5 has the home cell `a[4]`, and the value 2 has the home cell `a[1]`.

The array can keep one bit per value if the sign of the home cell records whether the value has been seen. On the first visit of $v$, the home cell is made negative. If the home cell is already negative when $v$ arrives, an earlier visit has marked it, so $v$ occurs twice. Every number in the array is positive at the start, so a negative sign can only come from a mark, and the size of a number stays readable as its absolute value. This is the same idea as in [the problem of missing numbers](/array-basics-problems-2#lc448), where the cells that stayed positive at the end named the values that never appeared. A last pass flips every negative cell back, which restores the array.

### The solution in C {#lc442-code}

The first loop reads the cell `a[i]` and takes its absolute value into `v`, because an earlier visit may have turned that cell negative. The variable `h` is the home cell `v - 1`. The test `a[h] < 0` asks whether the value has been seen before. If it has, `v` goes into `out`, and `k` counts the entries. Otherwise the sign of `a[h]` is flipped and the value stays readable in absolute form. The second loop flips every negative cell back.

```c id="lc442-core"
int find_twice(int a[], int n, int out[])
{
    int i, v, h, k = 0;
    for (i = 0; i < n; i++) {
        v = a[i] < 0 ? -a[i] : a[i];
        h = v - 1;             /* the home cell of value v */
        if (a[h] < 0)          /* home already marked: second visit */
            out[k++] = v;
        else                   /* first visit: mark the home */
            a[h] = -a[h];
    }
    for (i = 0; i < n; i++)    /* undo the marks */
        if (a[i] < 0)
            a[i] = -a[i];
    return k;
}
```

<details><summary>Full program</summary>

```c title="find_twice.c"
#include <stdio.h>

/* a holds n values, each in 1..n, and each value occurs once or twice.
   Writes the values that occur twice into out, in the order they are
   found, and returns how many. The array comes back as it was. */
int find_twice(int a[], int n, int out[])
{
    int i, v, h, k = 0;
    for (i = 0; i < n; i++) {
        v = a[i] < 0 ? -a[i] : a[i];
        h = v - 1;             /* the home cell of value v */
        if (a[h] < 0)          /* home already marked: second visit */
            out[k++] = v;
        else                   /* first visit: mark the home */
            a[h] = -a[h];
    }
    for (i = 0; i < n; i++)    /* undo the marks */
        if (a[i] < 0)
            a[i] = -a[i];
    return k;
}

int main(void)
{
    int a[8] = {5, 2, 6, 2, 3, 6, 1, 4};
    int out[8], k, i;
    k = find_twice(a, 8, out);
    printf("appear twice:");
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc442-out" output-of="find_twice.c"
appear twice: 2 6
```

<SeeLink src="verify/see/find_twice.c" output="lc442-out" label="Step through this in See" />

### Trace on our example {#lc442-trace}

The trace follows the array 5 2 6 2 3 6 1 4. Each line shows the position `i`, the value `v` and the home cell.

At the positions 0, 1 and 2 the values 5, 2 and 6 are new. Their home cells `a[4]`, `a[1]` and `a[5]` hold 3, 2 and 6, and each of them turns negative. The value 2 at position 1 marks its own cell, which is allowed, because the cell is read before it is changed. At position 3 the value 2 arrives again. Its home `a[1]` reads $-2$, which is negative, so 2 occurs twice and goes into `out`.

At position 4 the cell holds $-3$, so `v` is its absolute value 3, and the home cell `a[2]` turns negative. At position 5 the cell holds $-6$, since the first 6 marked this very cell, and `v` is 6. The home `a[5]` is negative, so 6 is a repeat and `out` is 2 6. The positions 6 and 7 hold 1 and 4, both new, so `a[0]` and `a[3]` turn negative. The final loop turns the marks back, and the array reads 5 2 6 2 3 6 1 4 again.

<details><summary>Trace of the run</summary>

```text id="lc442-trace" output-of="find_twice_trace.c"
start  a = 5 2 6 2 3 6 1 4
i = 0  v = 5  home a[4] = 3 is positive, mark it  a = 5 2 6 2 -3 6 1 4
i = 1  v = 2  home a[1] = 2 is positive, mark it  a = 5 -2 6 2 -3 6 1 4
i = 2  v = 6  home a[5] = 6 is positive, mark it  a = 5 -2 6 2 -3 -6 1 4
i = 3  v = 2  home a[1] = -2 is negative: 2 appears twice, out = 2
i = 4  v = 3  home a[2] = 6 is positive, mark it  a = 5 -2 -6 2 -3 -6 1 4
i = 5  v = 6  home a[5] = -6 is negative: 6 appears twice, out = 2 6
i = 6  v = 1  home a[0] = 5 is positive, mark it  a = -5 -2 -6 2 -3 -6 1 4
i = 7  v = 4  home a[3] = 2 is positive, mark it  a = -5 -2 -6 -2 -3 -6 1 4
undo the marks  a = 5 2 6 2 3 6 1 4
appear twice: 2 6
```

</details>

### Cost and edge cases {#lc442-cost}

Each of the two loops makes $n$ rounds, and each round does a constant amount of work: one absolute value, one comparison and either a write or a sign flip. The whole function takes $2n$ steps, which is $\Theta(n)$. Our example needs 16 steps, against 28 comparisons of the brute force. For $n = 100000$ the function needs 200000 steps against about $5 \times 10^9$. The extra memory is `i`, `v`, `h` and `k`, so $\Theta(1)$ beyond the output list.

Edge cases:

- One value, 1. Nothing can occur twice, and the answer is empty.
- The array 2 2. The value 1 does not occur, which the statement allows, and the answer is 2.
- A permutation, such as 3 1 2. No home cell is met twice, so the answer is empty.
- Every value twice, such as 1 1 2 2. The answer is 1 2.
- The second copy before the first one is finished with, such as 3 3 1. The repeat 3 is found at position 1.
- An empty array. Both loops make no rounds.
- A value that occurs three times, such as 4 4 4 4, breaks the statement. The code reports the value once for each extra copy, three times in this array, because the sign only separates one visit from two or more. A count would be needed to handle this input.
- A value outside 1 to $n$ makes `h` point outside the array, so the input must be checked first if it is not trusted.

> [!NOTE] Interview corner
> **What to say aloud.** Comparing every pair costs $n^2$, and a counting array costs $n$ extra cells. Every value is between 1 and $n$, so `a[v - 1]` is the home cell of $v$. On the first visit I flip the sign of the home cell, and a negative home cell on arrival means a repeat. I read values through their absolute value and restore the signs at the end. That is $O(n)$ time and $O(1)$ extra memory.
>
> **Usual follow-ups.**
> - The numbers that never appear: use the same marks and report the homes that stayed positive.
> - One repeated and one missing number: the repeat is found on arrival and the missing number is the home that stays positive.
> - The input must not change: the marks are not allowed, so use a counting array or sort a copy.
> - A value may occur three times: the sign cannot count, so a counter per value is required.
>
> **Classic mistakes.**
> - Reading `a[i]` without the absolute value after some marks are made.
> - Marking the home cell before testing it, so the first visit looks like a repeat.
> - Using `a[v]` instead of `a[v - 1]`.
> - Forgetting the restore pass.

<Quiz id="q3" />

<Quiz id="q4" />

## Reversals and sign marks {#shared}

Both problems changed the array itself instead of building a second one. The rotation used reversals, which are cheap in place because a swap needs one temporary variable. The repeats used the sign of each cell as a flag, which works because the values were small positive numbers that name their own cell. In each solution the cost is about $n$ steps and the extra memory is constant. The brute force of each needed $\Theta(nk)$ or $\Theta(n^2)$ steps, or a second array.

As a last exercise, change `find_twice` so that it also reports the values from 1 to $n$ that do not occur, using the same marks. After the first loop, the cells that are still positive are the homes of the missing values.

<Quiz id="q5" />
