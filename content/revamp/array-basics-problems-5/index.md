---
title: "Array Basics, Round 2, 5: Next Lexicographic Arrangement and Next Larger Number from the Same Digits"
slug: "array-basics-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems on the next arrangement in dictionary order: rearranging an array in place into its successor, and finding the next bigger number written with the same digits. Both use one method: find the first drop from the right, swap, reverse the tail."
tags: [data-structures, algorithms, interview-problems, array-basics, c]
series: "Data Structures and Algorithms"
series_order: 176
teaches: [lc31-next-permutation, lc556-next-greater-element-iii]
mentions: [dynamic-array, growth-by-doubling, amortized-analysis, aggregate-method]
prerequisites: [dynamic-arrays-and-amortized-analysis, array-basics-problems-4]
merged_from: []
---

Two earlier ideas carry this chapter. An array is a block of cells that a program can rearrange where it lies, using a few extra variables, as [dynamic arrays and amortized analysis](/dynamic-arrays-and-amortized-analysis#size-and-capacity) describes for the block behind a growing array. A two-pointer loop that swaps the cells at both ends and moves inward reverses a stretch of an array in time proportional to its length, and [rotating an array by reversals](/array-basics-problems-4#lc189) used that loop three times.

Both problems here ask for the next arrangement of some values in dictionary order. To compare two arrangements, look at the first cell where they differ: the arrangement with the smaller value in that cell comes first. A run of cells is **falling** when each cell is at least as large as the one after it, and **rising** when each cell is at most as large as the one after it. The first problem rearranges an array into its successor, and the second applies the same method to the digits of a number.

## The next arrangement in dictionary order {#lc31}

Practise it on LeetCode: 31. Next Permutation.

An array holds $n$ numbers, and repeats are allowed. Rearrange it in place into the arrangement of the same numbers that comes right after it in dictionary order. If the array is already the last arrangement, wrap round to the first one, which is the sorted order. The extra memory should be a fixed number of variables.

Our example is the array 1 3 5 4 2, and its successor is 1 4 2 3 5. A second example is 3 2 1, which is the last arrangement of its values and wraps to 1 2 3. A tempting answer for the first example is 1 3 5 2 4. It uses the same numbers, but it is smaller than the original, because the arrays agree up to index 2 and then 2 is less than 4 at index 3. The successor has to be larger, and among the larger arrangements it has to be the smallest.

### Brute force {#lc31-brute}

The direct approach writes out every arrangement. A recursion fills position 0 with each unused cell in turn, then position 1, and so on. When all positions are filled, the program compares the arrangement with the original and keeps the smallest one that is larger. It also keeps the smallest arrangement overall, which is the answer when nothing is larger.

Values in $n$ cells can be arranged in $n!$ ways, and each arrangement is compared in up to $n$ steps, so the cost is $\Theta(n! \cdot n)$. For 5 cells there are 120 arrangements, which is nothing. For 10 cells there are 3628800, and 20 cells cannot be finished at all. The program below prints the same answers as the solution further down, and it helps to see why no search should be needed: the answer is decided by the shape of the array.

<details><summary>Brute force program</summary>

```c title="next_arrange_brute.c"
#include <stdio.h>
#include <string.h>

/* brute force: try every arrangement of the values; keep the smallest
   one that is bigger than the original, and the smallest one overall
   for the wrap round. n at most MAXB. */
#define MAXB 8
static int B_orig[MAXB], B_cur[MAXB], B_best[MAXB], B_least[MAXB], B_used[MAXB], B_have, B_n;

static int cmp_arr(const int x[], const int y[], int n)   /* dictionary order */
{
    int i;
    for (i = 0; i < n; i++)
        if (x[i] != y[i])
            return x[i] < y[i] ? -1 : 1;
    return 0;
}

static void try_all(int pos)
{
    int i;
    if (pos == B_n) {
        if (cmp_arr(B_cur, B_least, B_n) < 0)
            memcpy(B_least, B_cur, sizeof(int) * (size_t)B_n);
        if (cmp_arr(B_cur, B_orig, B_n) > 0 &&
            (!B_have || cmp_arr(B_cur, B_best, B_n) < 0)) {
            memcpy(B_best, B_cur, sizeof(int) * (size_t)B_n);
            B_have = 1;
        }
        return;
    }
    for (i = 0; i < B_n; i++)
        if (!B_used[i]) {
            B_used[i] = 1;
            B_cur[pos] = B_orig[i];
            try_all(pos + 1);
            B_used[i] = 0;
        }
}

int next_arrange_brute(int a[], int n)
{
    int i;
    B_n = n;
    B_have = 0;
    for (i = 0; i < n; i++) {
        B_orig[i] = B_least[i] = a[i];
        B_used[i] = 0;
    }
    try_all(0);
    memcpy(a, B_have ? B_best : B_least, sizeof(int) * (size_t)n);
    return B_have;
}

static void show(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void)
{
    int a[5] = {1, 3, 5, 4, 2};
    int b[3] = {3, 2, 1};
    next_arrange_brute(a, 5);
    printf("next of 1 3 5 4 2:");
    show(a, 5);
    printf("next of 3 2 1 wraps to:");
    next_arrange_brute(b, 3);
    show(b, 3);
    return 0;
}
```

```text output-of="next_arrange_brute.c"
next of 1 3 5 4 2: 1 4 2 3 5
next of 3 2 1 wraps to: 1 2 3
```

</details>

### The key observation {#lc31-idea}

Read the array from the right. The longest falling tail is already the largest arrangement of its own values, so no rearrangement inside the tail can make the array larger. In 1 3 5 4 2 the tail 5 4 2 is falling. The cell just before it, 3, is smaller than the first cell of the tail, and that cell is the first one that has room to grow. Everything to its left stays, because changing a cell further left would skip over many arrangements that share a longer prefix with the original.

Call the index of that cell $i$. The new value of the cell should be as small as possible while still larger than the old one, so it is the smallest value in the tail that exceeds `a[i]`. The tail is falling, so the values larger than `a[i]` form its left part, and the smallest of them is the rightmost one. Call its index $j$. Swapping `a[i]` and `a[j]` keeps the tail falling: the cell to the left of $j$ is at least the old `a[j]`, which is larger than `a[i]`, and the cell to the right of $j$ is at most `a[i]`, because $j$ is the rightmost cell above it.

Now the cells to the right of $i$ should be as small as possible, and the smallest arrangement of a set of values is the rising one. A falling tail becomes a rising tail when it is reversed. This gives four steps: find $i$, find $j$, swap, reverse the tail. When no $i$ exists, the whole array is falling, so it is the last arrangement, and reversing all of it gives the sorted first arrangement.

### The solution in C {#lc31-code}

The solution has the reversal helper, which is the same two-pointer loop as in the rotation chapter, and the function with the four steps. The first scan stops at the first cell that is smaller than its right neighbour. The comparisons use `>=` and `<=`, so that equal values count as falling and the code works with repeats. If the scan runs off the left end, `i` is -1, the swap is skipped, and `reverse(a, 0, n - 1)` turns the whole array round. The function returns 1 when a successor existed and 0 when it wrapped.

```c id="lc31-core"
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
```

The function with the four steps follows.

```c id="lc31-main"
/* rearranges a into the next arrangement in dictionary order;
   after the last arrangement it wraps round to the first (sorted).
   Returns 1 when a next one existed, 0 when it wrapped round. */
int next_arrange(int a[], int n)
{
    int i, j, t;
    i = n - 2;
    while (i >= 0 && a[i] >= a[i + 1])   /* the tail a[i+1..] falls */
        i--;
    if (i >= 0) {
        j = n - 1;
        while (a[j] <= a[i])              /* the smallest value above a[i] */
            j--;
        t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
    reverse(a, i + 1, n - 1);             /* the tail becomes rising */
    return i >= 0;
}
```

<details><summary>Full program</summary>

```c title="next_arrange.c"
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

/* rearranges a into the next arrangement in dictionary order;
   after the last arrangement it wraps round to the first (sorted).
   Returns 1 when a next one existed, 0 when it wrapped round. */
int next_arrange(int a[], int n)
{
    int i, j, t;
    i = n - 2;
    while (i >= 0 && a[i] >= a[i + 1])   /* the tail a[i+1..] falls */
        i--;
    if (i >= 0) {
        j = n - 1;
        while (a[j] <= a[i])              /* the smallest value above a[i] */
            j--;
        t = a[i];
        a[i] = a[j];
        a[j] = t;
    }
    reverse(a, i + 1, n - 1);             /* the tail becomes rising */
    return i >= 0;
}

static void show(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\n");
}

int main(void)
{
    int a[5] = {1, 3, 5, 4, 2};
    int b[3] = {3, 2, 1};
    next_arrange(a, 5);
    printf("next of 1 3 5 4 2:");
    show(a, 5);
    printf("next of 3 2 1 wraps to:");
    next_arrange(b, 3);
    show(b, 3);
    return 0;
}
```

</details>

```text id="lc31-out" output-of="next_arrange.c"
next of 1 3 5 4 2: 1 4 2 3 5
next of 3 2 1 wraps to: 1 2 3
```

<SeeLink src="verify/see/next_arrange.c" output="lc31-out" label="Step through this in See" />

### Trace on our example {#lc31-trace}

The trace follows the four steps on 1 3 5 4 2. The first scan compares the last two cells and finds 4 at least as large as 2, so it moves left. It finds 5 at least as large as 4 and moves left again. At index 1 the cell 3 is smaller than the cell 5 to its right, so the scan stops with $i$ = 1. The tail is 5 4 2.

The second scan starts at the right end and looks for the first cell larger than 3. The cell 2 is not larger, so it moves left, and the cell 4 is larger, so $j$ = 3. Swapping the cells at indices 1 and 3 gives 1 4 5 3 2. The tail 5 3 2 is still falling. The reversal swaps the cells at indices 2 and 4 and stops when the two pointers meet, which gives 1 4 2 3 5. The returned value is 1 because a successor existed.

<details><summary>Trace of the run</summary>

```text id="lc31-trace" output-of="next_arrange_trace.c"
start  a = 1 3 5 4 2
step 1: from the right, find the first i with a[i] < a[i + 1]
  a[3] = 4 >= a[4] = 2, go left
  a[2] = 5 >= a[3] = 4, go left
  a[1] = 3 < a[2] = 5, stop: i = 1
step 2: from the right, find the first j with a[j] > a[1] = 3
  a[4] = 2 <= 3, go left
  a[3] = 4 > 3, stop: j = 3
step 3: swap a[1] and a[3]  a = 1 4 5 3 2
step 4: reverse the tail a[2..4]
  swap a[2] and a[4]  a = 1 4 2 3 5
result: 1 4 2 3 5  returned 1
```

</details>

### Cost and edge cases {#lc31-cost}

Each scan visits each cell at most once. The first scan makes at most $n - 1$ comparisons, the second at most $n - 1$, and the reversal at most $n/2$ swaps, so the total is under $2.5n$ steps and the time is $\Theta(n)$. The extra memory is the variables `i`, `j` and `t`, which is $\Theta(1)$. On our example the work is 3 comparisons in the first scan, 2 in the second and 1 swap in the reversal, plus the swap of $i$ and $j$. The brute force needed $n! \cdot n$ steps for the same answer.

Edge cases that apply:

- The last arrangement, such as 3 2 1 or 5 1 1. No $i$ exists, the whole array is reversed, and the result is the sorted array. For 5 1 1 this gives 1 1 5.
- The first arrangement, such as 1 2 3. The scan stops at once with $i$ = 1, the swap exchanges the last two cells, and the result is 1 3 2.
- Repeats. For 1 1 5 5 the answer is 1 5 1 5. For 1 5 1 the answer is 5 1 1, so the cell that moves is the 1 at index 0, and it swaps with the 5. If all cells are equal, as in 2 2 2, the array counts as falling and the result is the same array.
- One element or none. The loop condition `i >= 0` is false at once, `reverse` does nothing, and the array stays as it is.
- Two cells, such as 1 2. The successor is 2 1.

> [!NOTE] Interview corner
> **What to say aloud.** Trying every arrangement is $n!$ work. A falling tail cannot grow, so I find the first drop from the right, swap that cell with the smallest larger value in the tail, and reverse the tail. That is $O(n)$ time and $O(1)$ space, and the last arrangement wraps to the sorted array.
>
> **Usual follow-ups.**
> - The previous arrangement: mirror the steps. Find the first rise from the right, swap with the largest smaller value in the tail, and reverse the tail.
> - All arrangements: start from the sorted array and call the function until it wraps. Each call is cheap on average, because the scans usually stop after a few cells.
> - Why reverse and not sort: the tail is falling, so a reversal sorts it in $O(n)$.
>
> **Classic mistakes.**
> - Using `>` instead of `>=` in the first scan, so that equal neighbours stop it and repeats break the result.
> - Swapping with the first larger cell from the left instead of the smallest larger cell.
> - Sorting the tail with a library call. The answer is correct and the time becomes $O(n \log n)$.
> - Forgetting the wrap when no drop exists.

<Quiz id="q1" />

<Quiz id="q2" />

## The next bigger number from the same digits {#lc556}

Practise it on LeetCode: 556. Next Greater Element III.

Given a positive number that fits in a 32-bit `int`, find the smallest number that is larger than it and is written with exactly the same digits. Return -1 when no such number exists, and also when the answer is larger than 2147483647, the largest `int`.

Our example is 435762, whose answer is 436257. Two more inputs show the -1 cases. The number 54321 has digits that only fall, so every rearrangement is smaller. The number 1999999999 has a larger rearrangement, 9199999999, but it is too big for an `int`.

### Brute force {#lc556-brute}

One way is to write out every arrangement of the digits as a string and keep the smallest string that is larger than the original. All the strings have the same length, so they compare like numbers. With $d$ digits this tries $d!$ arrangements. For 10 digits that is 3628800 arrangements of 10 characters each, about 36 million steps for a single number.

Another way counts upward from the number plus 1 and checks the digits of each candidate. For 435762 this stops after 495 steps, which is acceptable. For 54321 it would count past two billion numbers before giving up. The program below uses the first method and prints the same answers as the solution further down.

<details><summary>Brute force program</summary>

```c title="next_digits_brute.c"
#include <stdio.h>
#include <string.h>

/* brute force: write out every arrangement of the digits and keep the
   smallest one that is bigger than the original (same length, so the
   digit strings compare like numbers) */
static char D_orig[12], D_cur[12], D_best[12];
static int D_used[12], D_len, D_have;

static void try_all(int pos)
{
    int i;
    if (pos == D_len) {
        D_cur[pos] = '\0';
        if (strcmp(D_cur, D_orig) > 0 &&
            (!D_have || strcmp(D_cur, D_best) < 0)) {
            strcpy(D_best, D_cur);
            D_have = 1;
        }
        return;
    }
    for (i = 0; i < D_len; i++)
        if (!D_used[i]) {
            D_used[i] = 1;
            D_cur[pos] = D_orig[i];
            try_all(pos + 1);
            D_used[i] = 0;
        }
}

int next_digits_brute(int n)
{
    int i, m;
    char t;
    D_len = 0;
    while (n > 0) {
        D_orig[D_len++] = (char)('0' + n % 10);
        n /= 10;
    }
    for (i = 0; i < D_len / 2; i++) {    /* first digit first */
        t = D_orig[i];
        D_orig[i] = D_orig[D_len - 1 - i];
        D_orig[D_len - 1 - i] = t;
    }
    D_orig[D_len] = '\0';
    for (i = 0; i < D_len; i++)
        D_used[i] = 0;
    D_have = 0;
    try_all(0);
    if (!D_have)
        return -1;
    if (D_len == 10 && strcmp(D_best, "2147483647") > 0)
        return -1;
    m = 0;
    for (i = 0; i < D_len; i++)
        m = m * 10 + (D_best[i] - '0');
    return m;
}

int main(void)
{
    printf("%d -> %d\n", 435762, next_digits_brute(435762));
    printf("%d -> %d\n", 54321, next_digits_brute(54321));
    printf("%d -> %d\n", 1999999999, next_digits_brute(1999999999));
    return 0;
}
```

```text output-of="next_digits_brute.c"
435762 -> 436257
54321 -> -1
1999999999 -> -1
```

</details>

### The key observation {#lc556-idea}

A number is an array of its digits, and a larger number with the same digits is a later arrangement of that array in dictionary order. The smallest larger one is the next arrangement, so the four steps of the previous problem apply to the digits: find the first drop from the right, swap with the smallest larger digit in the tail, reverse the tail, and rebuild the number.

Two details differ. When no drop exists, the answer is -1 and there is no wrap to the sorted number. With 10 digits, the rearranged number may exceed the largest `int`. Building the number first and testing afterwards is wrong, because the multiplication by 10 overflows a signed `int`, which is undefined behaviour in C. The program compares the digit string with "2147483647" before building the number. Both strings have 10 characters, so string order is number order, and nothing can overflow on the way.

### The solution in C {#lc556-code}

The first block pulls the digits off the number, last digit first, and puts them in order with the same `reverse` loop as before, written for `char` cells. The loop `while (n > 0)` takes `n % 10` as the next digit and drops it with `n /= 10`.

```c id="lc556-core"
/* the smallest number bigger than n that uses exactly the digits of n;
   -1 when there is none, or when it does not fit in a 32 bit int */
int next_digits(int n)
{
    char d[12], t;
    int len = 0, i, j, m;
    while (n > 0) {                      /* digits, last digit first */
        d[len++] = (char)('0' + n % 10);
        n /= 10;
    }
    reverse(d, 0, len - 1);              /* first digit first */
    d[len] = '\0';
```

The second block runs the four steps on the characters. The comparisons between characters work because the digit characters are in increasing order. The overflow test sits between the reversal and the rebuild, and the last loop builds the number from the first digit.

```c id="lc556-core2"
    i = len - 2;
    while (i >= 0 && d[i] >= d[i + 1])   /* the tail d[i+1..] falls */
        i--;
    if (i < 0)
        return -1;                       /* already the largest arrangement */
    j = len - 1;
    while (d[j] <= d[i])                 /* the smallest digit above d[i] */
        j--;
    t = d[i];
    d[i] = d[j];
    d[j] = t;
    reverse(d, i + 1, len - 1);          /* the tail becomes rising */
    if (len == 10 && strcmp(d, "2147483647") > 0)
        return -1;                       /* too big for a 32 bit int */
    m = 0;
    for (i = 0; i < len; i++)
        m = m * 10 + (d[i] - '0');
    return m;
}
```

<details><summary>Full program</summary>

```c title="next_digits.c"
#include <stdio.h>
#include <string.h>

static void reverse(char d[], int lo, int hi)
{
    char t;
    while (lo < hi) {
        t = d[lo];
        d[lo] = d[hi];
        d[hi] = t;
        lo++;
        hi--;
    }
}

/* the smallest number bigger than n that uses exactly the digits of n;
   -1 when there is none, or when it does not fit in a 32 bit int */
int next_digits(int n)
{
    char d[12], t;
    int len = 0, i, j, m;
    while (n > 0) {                      /* digits, last digit first */
        d[len++] = (char)('0' + n % 10);
        n /= 10;
    }
    reverse(d, 0, len - 1);              /* first digit first */
    d[len] = '\0';
    i = len - 2;
    while (i >= 0 && d[i] >= d[i + 1])   /* the tail d[i+1..] falls */
        i--;
    if (i < 0)
        return -1;                       /* already the largest arrangement */
    j = len - 1;
    while (d[j] <= d[i])                 /* the smallest digit above d[i] */
        j--;
    t = d[i];
    d[i] = d[j];
    d[j] = t;
    reverse(d, i + 1, len - 1);          /* the tail becomes rising */
    if (len == 10 && strcmp(d, "2147483647") > 0)
        return -1;                       /* too big for a 32 bit int */
    m = 0;
    for (i = 0; i < len; i++)
        m = m * 10 + (d[i] - '0');
    return m;
}

int main(void)
{
    printf("%d -> %d\n", 435762, next_digits(435762));
    printf("%d -> %d\n", 54321, next_digits(54321));
    printf("%d -> %d\n", 1999999999, next_digits(1999999999));
    return 0;
}
```

</details>

```text id="lc556-out" output-of="next_digits.c"
435762 -> 436257
54321 -> -1
1999999999 -> -1
```

<SeeLink src="verify/see/next_digits.c" output="lc556-out" label="Step through this in See" />

### Trace on our example {#lc556-trace}

The trace starts with n = 435762. The digits come off the end first, giving 267534, and three swaps of the reversal put them in order as 435762. The first scan compares from the right. The digit 6 is at least 2 and the digit 7 is at least 6, so the scan moves left twice, and it stops at the digit 5, which is smaller than the 7 to its right. This gives $i$ = 2, and the tail is 762.

The second scan finds the first digit from the right that is larger than 5. The digit 2 is not larger and the digit 6 is, so $j$ = 4. Swapping gives 436752. The tail 752 is reversed with one swap of its two ends, and the number becomes 436257. The number has 6 digits, fewer than 10, so it fits in an `int` and no comparison with the largest `int` is needed. The rebuild multiplies the running value by 10 and adds a digit, which gives 4, 43, 436, 4362, 43625 and finally 436257.

<details><summary>Trace of the run</summary>

```text id="lc556-trace" output-of="next_digits_trace.c"
n = 435762
digits pulled off the end, last digit first: d = 267534, len = 6
  swap d[0] and d[5]  d = 467532
  swap d[1] and d[4]  d = 437562
  swap d[2] and d[3]  d = 435762
after the reverse, first digit first: d = 435762
step 1: from the right, find the first i with d[i] < d[i + 1]
  d[4] = 6 >= d[5] = 2, go left
  d[3] = 7 >= d[4] = 6, go left
  d[2] = 5 < d[3] = 7, stop: i = 2
step 2: from the right, find the first j with d[j] > d[2] = 5
  d[5] = 2 <= 5, go left
  d[4] = 6 > 5, stop: j = 4
step 3: swap d[2] and d[4]  d = 436752
step 4: reverse the tail d[3..5]
  swap d[3] and d[5]  d = 436257
step 5: len = 6, fewer than 10 digits, so it fits in 32 bits
  m = 4
  m = 43
  m = 436
  m = 4362
  m = 43625
  m = 436257
result: 436257
```

</details>

### Cost and edge cases {#lc556-cost}

With $d$ digits, pulling them off costs $d$ steps, the four steps cost under $2.5d$, and the rebuild costs $d$. The time is $\Theta(d)$, and since an `int` has at most 10 digits this is a constant, below about 40 steps. The extra memory is a 12-cell array and a handful of variables. The brute force needed $d!$ arrangements.

Edge cases that apply:

- Digits that only fall, such as 54321, 21 and 10, and equal digits, such as 11. The answer is -1. The function must not return the wrapped number, because that one is smaller.
- The largest `int`, 2147483647. Its next arrangement is 2147483674, which does not fit, so the answer is -1.
- A result that equals the largest `int`. For 2147483476 the answer is 2147483647, which fits. The test must be `>` and not `>=`, or this answer is rejected.
- A 10-digit number whose answer fits, such as 1234567890, whose answer is 1234567908.
- A single digit, such as 1. The loop for $i$ stops at once and the answer is -1.
- A zero inside the number. For 101 the answer is 110 and for 120 the answer is 201. A zero can move to the right, and it never moves to the front, because a leading zero would give a smaller number.

> [!NOTE] Interview corner
> **What to say aloud.** A larger number with the same digits is a later arrangement of the digit array, so this is the previous problem again. I put the digits in a `char` array, find the first drop from the right, swap, reverse the tail and rebuild. If there is no drop the answer is -1. With 10 digits I compare the digit string with "2147483647" before rebuilding, so that no overflow can happen.
>
> **Usual follow-ups.**
> - Why compare strings and not numbers: strings of equal length order like numbers, and the number itself might not fit.
> - The next smaller number with the same digits: the mirror steps, using the first rise from the right and the largest smaller digit.
> - A number given as a string of any length: the same steps work without the final rebuild.
>
> **Classic mistakes.**
> - Building the number first and checking for overflow afterwards.
> - Using `>=` in the overflow test, which rejects the answer 2147483647.
> - Returning the sorted digits when no drop exists, instead of -1.

<Quiz id="q3" />

<Quiz id="q4" />

## Find the drop, swap, reverse the tail {#shared}

Both problems used one method. Scan from the right while the cells fall, because a falling tail is the largest arrangement of its values. The cell just before it must grow by the smallest possible amount, which means a swap with the smallest larger value in the tail. The tail then becomes as small as possible by being reversed. The method takes $O(n)$ time and no extra array, and it replaces a search over $n!$ arrangements. The second problem added a conversion between a number and its digits and a test that stops an `int` from overflowing.

As a last exercise, write the function that produces the previous arrangement and check it on 1 4 2 3 5, which should give back 1 3 5 4 2. Which comparisons change in the two scans?

<Quiz id="q5" />
