---
title: "Array Basics 1: Best Single Buy and Sell Profit, Adding One to a Digit Array and More"
slug: "array-basics-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four easy array problems solved with one well-chosen pass: the best single buy-and-sell profit, adding one to a digit array, the rows of Pascal's triangle and merging into spare room at the back."
tags: [data-structures, algorithms, interview-problems, array-basics, c]
series: "Data Structures and Algorithms"
series_order: 6
teaches: [lc121-best-time-to-buy-and-sell-stock, lc66-plus-one, lc118-pascals-triangle, lc88-merge-sorted-array]
mentions: [dynamic-array]
prerequisites: [dynamic-arrays-and-amortized-analysis]
merged_from: []
---

Arrays give constant-time access to any cell, which is why `a[i]` costs the same wherever `i` points ([why access is constant time](/dsa-arrays#random-access)). Two further habits from the earlier chapters matter here. Some loops should run from the far end of the array, the way [insertion by shifting](/dsa-arrays#insert-delete) moves cells from the right and the [merge of two sorted arrays](/dsa-arrays#merge) can be organised. And the cost of a loop is the total work over the whole run, as in the [amortized analysis](/dynamic-arrays-and-amortized-analysis#loop-counting) of a growing array.

This chapter solves four easy array problems with those habits: the best single buy-and-sell profit, adding one to a number stored digit by digit, the rows of Pascal's triangle, and merging a sorted array into the spare room at the end of another.

## How to recognise this pattern {#recognise}

Array-basics problems have a small statement and one well-chosen pass over the data. Four signals tell which pass to choose.

- The question asks for a past day and a later day, such as a best buy followed by a best sell. Keep a running summary of what has been seen so far, here the lowest value, and finish in one pass. A request for a pair with an exact sum is a different problem.
- A number is stored with one digit per slot and something must be added to it. The loop runs from the least significant end and carries.
- Each cell depends on cells that were built earlier. Fill the table row by row from the previous row.
- Two sorted inputs are given and the output array has spare room at its end. Fill the output from the back, largest value first. Without spare room the problem needs a new array or shifting.

## The best single trade {#lc121}

Practise it on LeetCode: 121. Best Time to Buy and Sell Stock.

Prices of a share are listed for `n` days in order, and no price is negative. You may buy on one day and sell on a later day, once. The task is to find the largest profit, which is 0 when no trade gains anything or when there are fewer than two days.

Our example has eight days with prices 12, 9, 11, 5, 8, 14, 10, 13. Counting days from 0, the best trade buys on day 3 at price 5 and sells on day 5 at price 14, a profit of 9. For the falling prices 9, 7, 5, 3 every trade loses money, so the answer is 0.

### Brute force {#lc121-brute}

Try every buy day `i` and every sell day `j` after it, and keep the largest `p[j] - p[i]`. Starting the best value at 0 means a losing trade is never returned. For each buy day there are fewer sell days to try as `i` grows: 7, 6, 5 and so on down to 1 for our eight days, so the number of pairs is $n(n-1)/2$, which is 28 here. The cost is $\Theta(n^2)$. For 100000 days that is about 5 billion pairs, too many for a quick answer. The program below prints 9 on our example, so it can serve as a reference.

<details><summary>Brute force program</summary>

```c title="best_trade_brute.c"
#include <stdio.h>

/* every pair of days (buy i, sell j > i): n (n - 1) / 2 pairs */
int best_trade_brute(const int p[], int n)
{
    int best = 0, i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (p[j] - p[i] > best)
                best = p[j] - p[i];
    return best;
}

int main(void)
{
    int p[] = {12, 9, 11, 5, 8, 14, 10, 13};
    printf("best profit %d\n", best_trade_brute(p, 8));
    return 0;
}
```

```text output-of="best_trade_brute.c"
best profit 9
```

</details>

### The key observation {#lc121-idea}

Fix the selling day first and ask which buying day is best for it. The best buy is the cheapest price among the days before it. If we sell on day 5, the cheapest earlier price is 5, so the best profit for that selling day is the price on day 5 minus 5.

This means the program has to remember only the lowest price seen so far. The day on which it occurred is not needed. A single pass does the job: at each day compute the profit of selling today with the lowest price so far, then update the lowest price. In an interview this is the sentence to say: for each selling day the best buy is the minimum before it, so I keep a running minimum.

### The solution in C {#lc121-code}

The function returns 0 at once for fewer than two days, so that `p[0]` is never read from an empty array. Then `lowest` starts as the first price and `best` as 0. In every pass the profit of selling today is compared with `best` before `lowest` is updated, so a day never buys and sells on itself. The full program also runs the falling prices.

```c id="lc121-core"
int best_trade(const int p[], int n)
{
    int lowest, best, i;
    if (n < 2)
        return 0;
    lowest = p[0];
    best = 0;
    for (i = 1; i < n; i++) {
        if (p[i] - lowest > best)
            best = p[i] - lowest;  /* sell today */
        if (p[i] < lowest)
            lowest = p[i];  /* cheaper day to buy */
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="best_trade.c"
#include <stdio.h>

/* p[0..n-1] are the prices on n days (never negative). Buy on one day
   and sell on a later day; returns the largest profit, 0 if none. */
int best_trade(const int p[], int n)
{
    int lowest, best, i;
    if (n < 2)
        return 0;
    lowest = p[0];
    best = 0;
    for (i = 1; i < n; i++) {
        if (p[i] - lowest > best)
            best = p[i] - lowest;  /* sell today */
        if (p[i] < lowest)
            lowest = p[i];  /* cheaper day to buy */
    }
    return best;
}

int main(void)
{
    int p[] = {12, 9, 11, 5, 8, 14, 10, 13};
    int q[] = {9, 7, 5, 3};
    printf("best profit %d\n", best_trade(p, 8));
    printf("falling prices: %d\n", best_trade(q, 4));
    return 0;
}
```

</details>

```text id="lc121-out" output-of="best_trade.c"
best profit 9
falling prices: 0
```

<SeeLink src="verify/see/best_trade.c" output="lc121-out" label="Step through this in See" />

### Trace on our example {#lc121-trace}

Start with `lowest = 12` and `best = 0`. On day 1 the price is 9, and 9 - 12 = -3 does not beat `best`, but 9 becomes the new lowest price. On day 2 the price 11 gives 11 - 9 = 2, so `best` becomes 2. Day 3 has price 5, which gives -4 and becomes the new lowest. Day 4 gives 8 - 5 = 3 and day 5 gives 14 - 5 = 9, the best so far. Day 6 gives 10 - 5 = 5 and day 7 gives 13 - 5 = 8, and both are below 9, so the answer stays 9. The profit 9 comes from the buy at 5 on day 3 and the sell at 14 on day 5, as predicted.

<details><summary>Trace of the run</summary>

```text id="lc121-trace" output-of="best_trade_trace.c"
start: lowest = 12, best = 0
 i  p[i]  p[i]-lowest  best  lowest
 1     9           -3     0       9
 2    11            2     2       9
 3     5           -4     2       5
 4     8            3     3       5
 5    14            9     9       5
 6    10            5     9       5
 7    13            8     9       5
answer 9
```

</details>

### Cost and edge cases {#lc121-cost}

The loop makes `n - 1` passes, and each pass does two comparisons and at most two assignments, a constant amount of work. The time is $\Theta(n)$. The extra memory is `lowest`, `best` and `i`, so the space is $\Theta(1)$. For 100000 days the loop makes 99999 passes, against about 5 billion pairs for the brute force.

Edge cases: an empty array and a single day return 0 because of the first test. Equal prices give 0. Rising prices give the last price minus the first. Falling prices give 0, never a negative number, since `best` starts at 0. Because prices are not negative, `p[i] - lowest` cannot overflow even when prices reach the largest `int`.

> [!NOTE] Interview corner
> **What to say aloud.** Checking every pair is quadratic. For a fixed selling day the best buying day is the cheapest one before it, so one pass with a running minimum solves the problem in linear time and constant space. I compute today's profit first and update the minimum afterwards.
>
> **Follow-ups.** To report the two days, keep the index of the lowest price and save the pair whenever `best` improves. If any number of trades is allowed, add every rise from one day to the next.
>
> **Classic mistakes.** Taking the global minimum and the global maximum can put the maximum before the minimum: on 9, 7, 5, 3 it reports 6 instead of 0. Reading `p[1]` or `p[0]` when there are fewer than two days, returning a negative profit, and forgetting the empty input are the other usual slips.

<Quiz id="q1" />

## Add one to a number held in a digit array {#lc66}

Practise it on LeetCode: 66. Plus One.

A number is stored in an array with one decimal digit per cell, the most significant digit first and no leading zero. The task is to add 1 to it, in place. The array has one spare cell at the end, because the result can be one digit longer.

Our first example is 3, 9, 9, the number 399, which becomes 4, 0, 0. The second is 9, 9, 9, which becomes 1, 0, 0, 0 and needs the extra cell.

### Brute force {#lc66-brute}

Turn the digits into an integer with `v = v * 10 + digit`, add 1, and split the result back into digits by taking `v % 10` repeatedly. This takes time proportional to the number of digits, but it works only when the number fits in the integer type. An unsigned long on a 64-bit machine holds every number of up to 19 digits, and a number of 40 digits gives a wrong answer without any warning. Digit arrays exist exactly because the numbers are too long for a machine word.

<details><summary>Brute force program</summary>

```c title="plus_one_brute.c"
#include <stdio.h>

/* the idea that fails for long numbers: build the number, add 1, split it
   again. Here n <= 18 digits, so the number fits in an unsigned long. */
int plus_one_brute(int d[], int n)
{
    unsigned long v = 0;
    int i, len = 0;
    int tmp[24];
    for (i = 0; i < n; i++)
        v = v * 10 + (unsigned long)d[i];
    v = v + 1;
    while (v > 0) {
        tmp[len++] = (int)(v % 10);
        v = v / 10;
    }
    for (i = 0; i < len; i++)
        d[i] = tmp[len - 1 - i];
    return len;
}

int main(void)
{
    int a[4] = {3, 9, 9};
    int len = plus_one_brute(a, 3), i;
    for (i = 0; i < len; i++)
        printf("%d", a[i]);
    printf("\n");
    return 0;
}
```

```text output-of="plus_one_brute.c"
400
```

</details>

### The key observation {#lc66-idea}

Add 1 the way it is done on paper, from the last digit. Take 52799. The last digit 9 plus 1 is 10, so write 0 and carry 1. The next digit is also 9, so write 0 and carry again. The next digit is 7, which is below 9, so it becomes 8 and the work stops, giving 52800.

Only the trailing 9s change, plus the first digit that is not 9. If the loop runs off the left end, every digit was 9, the digits are now all 0, and the answer is a 1 followed by those zeros.

### The solution in C {#lc66-code}

The loop starts at the last index and moves left. A digit below 9 is incremented and the function returns the unchanged length. A 9 is replaced by 0 and the carry continues. After the loop every digit is 0, so the function writes a 1 in front and a 0 at the end, which needs the spare cell, and returns the length plus one. The caller must pass an array with room for `n + 1` digits.

```c id="lc66-core"
int plus_one(int d[], int n)
{
    int i;
    for (i = n - 1; i >= 0; i--) {
        if (d[i] < 9) {
            d[i]++;
            return n;   /* no carry left */
        }
        d[i] = 0;   /* 9 + 1: write 0, carry */
    }
    d[0] = 1;   /* all were 9: now all 0 */
    d[n] = 0;
    return n + 1;
}

static void show_digits(const int d[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf("%d", d[i]);
    printf("\n");
}
```

<details><summary>Full program</summary>

```c title="plus_one.c"
#include <stdio.h>

/* d[0..n-1] are the digits of a number, most significant first (no
   leading zero, n >= 1). Adds 1 in place and returns the new length:
   n, or n + 1 when every digit was 9. d must have room for n + 1. */
int plus_one(int d[], int n)
{
    int i;
    for (i = n - 1; i >= 0; i--) {
        if (d[i] < 9) {
            d[i]++;
            return n;   /* no carry left */
        }
        d[i] = 0;   /* 9 + 1: write 0, carry */
    }
    d[0] = 1;   /* all were 9: now all 0 */
    d[n] = 0;
    return n + 1;
}

static void show_digits(const int d[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        printf("%d", d[i]);
    printf("\n");
}

int main(void)
{
    int a[4] = {3, 9, 9};
    int b[4] = {9, 9, 9};
    int len;
    len = plus_one(a, 3);
    show_digits(a, len);
    len = plus_one(b, 3);
    show_digits(b, len);
    return 0;
}
```

</details>

```text id="lc66-out" output-of="plus_one.c"
400
1000
```

<SeeLink src="verify/see/plus_one.c" output="lc66-out" label="Step through this in See" />

### Trace on our example {#lc66-trace}

For 3, 9, 9 the loop starts at `i = 2`. The digit is 9, so it becomes 0. At `i = 1` the digit is 9 again and becomes 0. At `i = 0` the digit 3 is below 9, so it becomes 4 and the function returns. The result is 4, 0, 0.

For 9, 9, 9 the loop writes 0 at indices 2, 1 and 0 and then leaves the array. Now `d[0]` is set to 1 and `d[3]` to 0, and the length is 4, so the result is 1, 0, 0, 0.

<details><summary>Trace of the run</summary>

```text id="lc66-trace" output-of="plus_one_trace.c"
input  3 9 9
i = 2: d[2] is 9, write 0, carry on
i = 1: d[1] is 9, write 0, carry on
i = 0: d[0] < 9, add 1, stop
result 4 0 0
input  9 9 9
i = 2: d[2] is 9, write 0, carry on
i = 1: d[1] is 9, write 0, carry on
i = 0: d[0] is 9, write 0, carry on
all were 9: d[0] = 1, d[3] = 0
result 1 0 0 0
```

</details>

### Cost and edge cases {#lc66-cost}

The loop stops at the first digit that is not 9. In the best case the last digit is below 9 and one step is enough, $\Theta(1)$. In the worst case every digit is 9 and the loop takes `n` steps, $\Theta(n)$. The extra space is $\Theta(1)$.

Edge cases: 0 becomes 1. A single 9 becomes 1, 0. In 1, 0, 9 the loop stops at the middle digit and gives 1, 1, 0. In 8, 9, 9, 9 there are carries, yet the length stays at 4. Only an all-9 number lengthens the array. A number with 18 digits works as well as one with 3, because no integer is built.

> [!NOTE] Interview corner
> **What to say aloud.** I do not convert to an integer, since the array may hold hundreds of digits. I walk from the last digit, turn each 9 into 0 and carry, and stop at the first digit below 9 by adding 1. If I leave the left end, the answer is a 1 followed by zeros.
>
> **Follow-ups.** To add two digit arrays, run the same loop with a carry variable that can be 0 or 1. To subtract 1, borrow instead of carrying and remove a leading zero. If the digits were stored least significant first, the carry would move forward through the array.
>
> **Classic mistakes.** Converting to `int` or `long` overflows. Forgetting the extra digit for 9, 9, 9, or forgetting to return the new length, which the caller needs, are the other usual slips.

<Quiz id="q2" />

## The sum triangle, row by row {#lc118}

Practise it on LeetCode: 118. Pascal's Triangle.

Print the first rows of a triangle that starts with a single 1 at the top. Each row has one more number than the one above, the first and last numbers of every row are 1, and every other number is the sum of the two numbers just above it.

Our example prints 6 rows. Row 2 is 1, 2, 1, because the middle number is 1 + 1. Try rows 3, 4 and 5 yourself before reading on. The last row is 1, 5, 10, 10, 5, 1.

### Brute force {#lc118-brute}

Compute every entry from its own formula, the number of ways to choose `j` items out of `i`. The program multiplies and divides step by step, `j` steps for the entry in column `j`, and dividing after each multiplication keeps every intermediate value a whole number. Summed over all rows the work is about the cube of the number of rows divided by 6, so it is $\Theta(r^3)$ for `r` rows. The output has only about `r` squared entries, so most of this work repeats what earlier entries already know.

<details><summary>Brute force program</summary>

```c title="pascal_rows_brute.c"
#include <stdio.h>

#define MAXR 30

/* every entry from its own formula: choose(i, j) by the product
   (i - j + 1) / 1 * (i - j + 2) / 2 * ... , j steps for each entry */
void pascal_rows_brute(int rows, int t[][MAXR])
{
    int i, j, k;
    unsigned long v;
    for (i = 0; i < rows; i++)
        for (j = 0; j <= i; j++) {
            v = 1;
            for (k = 1; k <= j; k++)
                v = v * (unsigned long)(i - j + k)
                    / (unsigned long)k;
            t[i][j] = (int)v;
        }
}

int main(void)
{
    static int t[MAXR][MAXR];
    int i, j;
    pascal_rows_brute(6, t);
    for (i = 0; i < 6; i++) {
        for (j = 0; j <= i; j++)
            printf(j ? " %d" : "%d", t[i][j]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="pascal_rows_brute.c"
1
1 1
1 2 1
1 3 3 1
1 4 6 4 1
1 5 10 10 5 1
```

</details>

### The key observation {#lc118-idea}

Each entry is the sum of two entries of the row above, and that row has already been computed. Every entry therefore costs one addition. The code sets the first entry of row `i` to 1, fills the columns 1 to `i - 1` with `t[i-1][j-1] + t[i-1][j]`, and sets the last entry to 1. For row 0 the last statement writes `t[0][0]` again, which is harmless. The number of columns is a fixed constant, so the array parameter can leave out its first dimension.

### The solution in C {#lc118-code}

The array `t` has `MAXR` columns, so the function can address `t[i][j]` directly. The program below prints the 6 rows of our example, and the brute force prints the same rows.

```c id="lc118-core"
#define MAXR 30

/* fills t[i][0..i] for i < rows (rows <= MAXR): each row starts and
   ends with 1, every other entry is the sum of the two above it */
void pascal_rows(int rows, int t[][MAXR])
{
    int i, j;
    for (i = 0; i < rows; i++) {
        t[i][0] = 1;
        for (j = 1; j < i; j++)
            t[i][j] = t[i - 1][j - 1] + t[i - 1][j];
        t[i][i] = 1;
    }
}
```

<details><summary>Full program</summary>

```c title="pascal_rows.c"
#include <stdio.h>

#define MAXR 30

/* fills t[i][0..i] for i < rows (rows <= MAXR): each row starts and
   ends with 1, every other entry is the sum of the two above it */
void pascal_rows(int rows, int t[][MAXR])
{
    int i, j;
    for (i = 0; i < rows; i++) {
        t[i][0] = 1;
        for (j = 1; j < i; j++)
            t[i][j] = t[i - 1][j - 1] + t[i - 1][j];
        t[i][i] = 1;
    }
}

int main(void)
{
    static int t[MAXR][MAXR];
    int i, j;
    pascal_rows(6, t);
    for (i = 0; i < 6; i++) {
        for (j = 0; j <= i; j++)
            printf(j ? " %d" : "%d", t[i][j]);
        printf("\n");
    }
    return 0;
}
```

</details>

```text id="lc118-out" output-of="pascal_rows.c"
1
1 1
1 2 1
1 3 3 1
1 4 6 4 1
1 5 10 10 5 1
```

<SeeLink src="verify/see/pascal_rows.c" output="lc118-out" label="Step through this in See" />

### Trace on our example {#lc118-trace}

Rows 0 and 1 contain only edge ones. In row 2 the middle entry is 1 + 1 = 2. Row 3 has 1 + 2 = 3 and 2 + 1 = 3 in the middle. Row 4 has 1 + 3 = 4, 3 + 3 = 6 and 3 + 1 = 4. Row 5 has 1 + 4 = 5, 4 + 6 = 10, 6 + 4 = 10 and 4 + 1 = 5. Every sum uses two neighbouring entries of the row above, which is exactly what the trace shows.

<details><summary>Trace of the run</summary>

```text id="lc118-trace" output-of="pascal_rows_trace.c"
row 0: t[0][0] = 1
row 1: t[1][0] = 1, t[1][1] = 1
row 2: t[2][0] = 1, t[2][1] = 1 + 1 = 2, t[2][2] = 1
row 3: t[3][0] = 1, t[3][1] = 1 + 2 = 3, t[3][2] = 2 + 1 = 3, t[3][3] = 1
row 4: t[4][0] = 1, t[4][1] = 1 + 3 = 4, t[4][2] = 3 + 3 = 6, t[4][3] = 3 + 1 = 4, t[4][4] = 1
row 5: t[5][0] = 1, t[5][1] = 1 + 4 = 5, t[5][2] = 4 + 6 = 10, t[5][3] = 6 + 4 = 10, t[5][4] = 4 + 1 = 5, t[5][5] = 1
```

</details>

### Cost and edge cases {#lc118-cost}

Row `i` has `i + 1` entries and each costs at most one addition, so for `r` rows there are $r(r+1)/2$ entries, 21 for our 6 rows. The time is $\Theta(r^2)$. This equals the size of the output, so no algorithm can be faster. The table itself takes $\Theta(r^2)$ space.

Edge cases: 0 rows print nothing, 1 row prints a single 1, and 2 rows consist of edges only. The sum of row `i` is $2^i$, which gives a free check: row 5 adds up to 32. The largest entry of row 34, counted from row 0, is 2333606220, which is above the largest `int` 2147483647, so a larger integer type is needed beyond that row. With the 30 rows of this program every entry fits.

> [!NOTE] Interview corner
> **What to say aloud.** Each row depends only on the row above. The edges are 1 and each middle entry is the sum of the two entries above it. That is $r(r+1)/2$ additions, the size of the output. The sum of row `i` is $2^i$, which I use as a check.
>
> **Follow-ups.** If only row `k` is wanted in $O(k)$ space, keep one array and update it from right to left, so that the old value to the left is still available when it is needed. If only one entry is wanted, multiply and divide `k` times, dividing after each multiplication. Updating the single array from left to right overwrites a value that is needed a moment later.
>
> **Classic mistakes.** Reading `t[i-1][i]`, which lies outside the row above, forgetting the last 1, an off-by-one error in the row count, and overflow for large rows.

<Quiz id="q3" />

## Merge into the spare room {#lc88}

Practise it on LeetCode: 88. Merge Sorted Array.

Array `a` has `m` sorted numbers in its first cells and `n` spare cells after them. Array `b` has `n` sorted numbers. The task is to put all the numbers into `a` in sorted order, without a third array.

In our example `m` and `n` are both 3, `a` is 2, 5, 9 followed by three spare cells, and `b` is 1, 6, 7. The answer is `a` = 1, 2, 5, 6, 7, 9. The values in the spare cells do not matter.

### Brute force {#lc88-brute}

Copy `b` into the spare cells and sort the whole array by insertion sort: take each value and slide it left past every larger value before it. Because `b` is sorted, a value of `b` slides only past values of `a`, of which there are at most `m`. With `n` values to place the work is at most `m * n` slides. In the worst case every value of `b` is smaller than every value of `a`. For `m` and `n` equal to 50000 that is 2.5 billion slides. The program prints 1, 2, 5, 6, 7, 9 on our example.

<details><summary>Brute force program</summary>

```c title="merge_back_brute.c"
#include <stdio.h>

/* brute force: copy b after the m values, then insertion sort */
void merge_back_brute(int a[], int m,
                      const int b[], int n)
{
    int i, j, t;
    for (i = 0; i < n; i++)
        a[m + i] = b[i];
    for (i = 1; i < m + n; i++) {
        t = a[i];
        for (j = i - 1; j >= 0 && a[j] > t; j--)
            a[j + 1] = a[j];
        a[j + 1] = t;
    }
}

int main(void)
{
    int a[6] = {2, 5, 9, 0, 0, 0};
    int b[3] = {1, 6, 7};
    int i;
    merge_back_brute(a, 3, b, 3);
    for (i = 0; i < 6; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
```

```text output-of="merge_back_brute.c"
1 2 5 6 7 9 
```

</details>

### The key observation {#lc88-idea}

Merging from the front puts 1 into `a[0]`, and the value 2 that was there is overwritten before it was read. Merging from the back avoids this. The largest of all values is either `a[i]` or `b[j]`, the last unused value of each array, and its final position is the last cell `a[k]`.

The write is safe, because `k = i + j + 1`. While `j` is at least 0, `k` is larger than `i`, so `a[k]` never holds an `a` value that is still waiting to be used. When `b` is used up, the values of `a` that remain are already in their final cells, so the loop runs only while `j >= 0`.

### The solution in C {#lc88-code}

The loop compares `a[i]` with `b[j]` and writes the larger one to `a[k]`. When `a` is used up (`i` is -1), the test `i >= 0` fails and `b[j]` is taken. For equal values the one from `b` is written first, which places it behind the equal value of `a` and keeps the merge stable. The program fills `a` from `i = m - 1`, `j = n - 1` and `k = m + n - 1`.

```c title="merge_back.c"
#include <stdio.h>

/* a holds m sorted values followed by room for n more,
   b holds n sorted values; merge b into a, filling from the back */
void merge_back(int a[], int m,
                const int b[], int n)
{
    int i = m - 1, j = n - 1, k = m + n - 1;
    while (j >= 0) {
        if (i >= 0 && a[i] > b[j])
            a[k--] = a[i--];
        else
            a[k--] = b[j--];
    }
}

int main(void)
{
    int a[6] = {2, 5, 9, 0, 0, 0};
    int b[3] = {1, 6, 7};
    int i;
    merge_back(a, 3, b, 3);
    for (i = 0; i < 6; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
```

```text id="lc88-out" output-of="merge_back.c"
1 2 5 6 7 9 
```

<SeeLink src="verify/see/merge_back.c" output="lc88-out" label="Step through this in See" />

### Trace on our example {#lc88-trace}

Start with `i = 2`, `j = 2` and `k = 5`. Round 1 compares 9 and 7, so 9 goes to `a[5]`. Round 2 compares 5 and 7. Now 7 goes to `a[4]`. Round 3 compares 5 and 6, so 6 goes to `a[3]`. Round 4 compares 5 and 1, so 5 goes to `a[2]`. Round 5 compares 2 and 1, so 2 goes to `a[1]`. In round 6 `i` is -1, so `b[0]` = 1 goes to `a[0]`. Now `j` is -1 and the loop stops, with `a` equal to 1, 2, 5, 6, 7, 9.

<details><summary>Trace of the run</summary>

```text id="lc88-trace" output-of="merge_back_trace.c"
start: i=2 j=2 k=5  a = 2 5 9 0 0 0
round 1: i=2 j=2 k=5 a[i]=9 b[j]=7 -> a[i] is bigger, a[5] = 9  a = 2 5 9 0 0 9
round 2: i=1 j=2 k=4 a[i]=5 b[j]=7 -> b[j] is bigger or equal, a[4] = 7  a = 2 5 9 0 7 9
round 3: i=1 j=1 k=3 a[i]=5 b[j]=6 -> b[j] is bigger or equal, a[3] = 6  a = 2 5 9 6 7 9
round 4: i=1 j=0 k=2 a[i]=5 b[j]=1 -> a[i] is bigger, a[2] = 5  a = 2 5 5 6 7 9
round 5: i=0 j=0 k=1 a[i]=2 b[j]=1 -> a[i] is bigger, a[1] = 2  a = 2 2 5 6 7 9
round 6: i=-1 j=0 k=0 a[i]=none b[j]=1 -> b[j] is bigger or equal, a[0] = 1  a = 1 2 5 6 7 9
end: j=-1, the rest of a is already in place
 1 2 5 6 7 9
```

</details>

### Cost and edge cases {#lc88-cost}

Each round writes one cell and `k` goes down by one, so there are at most `m + n` rounds, and the work per round is constant. The time is $\Theta(m + n)$ and the extra space is $\Theta(1)$, only `i`, `j` and `k`. For `m` and `n` equal to 50000 that is at most 100000 rounds.

Edge cases: when `a` has no values, all of `b` is copied. When `b` is empty the loop never runs. When every value of `b` is smaller, all values of `a` shift to the right, and when every value of `b` is larger, none of them moves. Equal values, repeated values and negative values all work.

> [!NOTE] Interview corner
> **What to say aloud.** Appending and sorting works, but both inputs are already sorted. Merging from the front would overwrite values of `a` that are not yet read, so I fill from the back, writing the larger of `a[i]` and `b[j]` to `a[k]`. The time is $O(m + n)$ and the space is $O(1)$.
>
> **Follow-ups.** If `a` has no spare room, a new array is needed, or the values must be shifted, which costs $O(mn)$. The merge is stable because on a tie the value of `b` goes behind.
>
> **Classic mistakes.** Running the loop while both `i` and `j` are at least 0 leaves the rest of `b` uncopied. Starting `k` at `m + n` is one cell too far. Reading `b[j]` after `j` has reached -1 is also wrong.

<Quiz id="q4" />

## What the four problems share {#shared}

In each problem the work becomes a single pass once the direction and the thing to remember are chosen. The trade problem keeps the lowest price, the digit problem walks from the end and carries, the triangle builds each row from the previous one, and the merge fills the array from the back so that nothing is overwritten before it is read. Each brute force repeats work that the better solution avoids.

As practice, change each problem a little. Return the buy and sell days as well. Add two digit arrays of different lengths. Compute only row `k` of the triangle in `k + 1` cells. Merge when `a` has no spare room. Write each version and compare it with the brute force on random inputs.

<Quiz id="q5" />
