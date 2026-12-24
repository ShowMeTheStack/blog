---
title: "DP Knapsack 1: Fewest Coins for an Amount and Fewest Perfect Squares"
slug: "dp-knapsack-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "The fewest coins that pay an amount and the fewest perfect squares that add up to a number, solved with one table filled from small targets to large ones."
tags: [data-structures, algorithms, interview-problems, dp-knapsack, c]
series: "Data Structures and Algorithms"
series_order: 161
teaches: [lc322-coin-change, lc279-perfect-squares]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns]
merged_from: []
---

The [unbounded knapsack](/dynamic-programming-patterns#unbounded) of the dynamic programming chapter has items with a size, unlimited copies of each, and a target. The table is indexed by the target, and the loop over the targets goes upward because an item may be used again. The [knapsack section](/dynamic-programming-patterns#knapsack) of that chapter explains the two-index version with items and capacity, and the [recognition section](/dynamic-programming-patterns#recognise) lists the general signs of a dynamic programming problem. This chapter uses the same idea with a small change: the question asks for a count of items to minimise, so every cell holds a count and the combining step takes a minimum.

## How to recognise this pattern {#recognise}

Knapsack-style problems share a shape, and four signals identify it.

- Items have sizes and a target is given. The items may be coins and an amount, squares and a number, or weights and a capacity.
- The question is about the target: the fewest items, the most value, the number of ways, or whether the target can be reached at all. The items are the choices that lead there.
- The last item chosen is a decision. The answer for a target comes from the answer for the target minus the size of that item. A plain recursion asks for the same remaining amount many times over.
- Each item may be used once or any number of times. Once means the target loop runs downward in a single row, and unlimited copies mean it runs upward. Both problems here allow unlimited copies.

Greedy choice looks tempting in these problems and is correct only when a proof says that the biggest item is always safe. Both problems below have small examples where it fails. If the order of the items matters, the problem counts sequences rather than sets, and the two loops of the table change places. A very large target, such as a billion, makes a table of that size impossible, and then another idea is needed.

The two problems below are the fewest coins for an amount and the fewest perfect squares that add up to a number.

## Fewest coins for an amount {#lc322}

Practise it on LeetCode: 322. Coin Change.

A shop has coins of the values 1, 5, 6 and 9, and as many coins of each value as needed. The task is to pay exactly 11 using as few coins as possible, and to report -1 when the amount cannot be paid. Here 5 + 6 pays 11 with 2 coins.

A tempting rule is to take the biggest coin that fits, again and again. That rule takes 9, then 1, then 1: 3 coins, which is worse than 2. The same rule is also right for many real coin systems, so a counter-example matters.

### Brute force {#lc322-brute}

Try every number of copies of the first coin, and for each choice try every number of copies of the second coin, and so on. When all coins have been decided, the remaining amount must be 0 for the choice to count. For the four coins above and the amount 11 the recursion makes 93 calls. For the amount 60 it makes 5959 calls and finds 7 coins. With $k$ different coins and amount $A$ the number of calls grows roughly like $A^k$, since each coin multiplies the choices by up to $A$ divided by its value plus one.

The same remaining amount occurs again and again in this recursion. One 1 and one 5 leave 5 to pay with the remaining coins, and six 1s and no 5 leave 5 as well, and the recursion solves that question afresh each time. The greedy function in the same program is shown beside the brute force for comparison, and it answers 3 for the amount 11.

<details><summary>Brute force program</summary>

```c title="fewest_coins_brute.c"
#include <stdio.h>

#define INF 1000000

static unsigned long calls;

/* try 0, 1, 2 ... copies of coin j, then the next coin */
static int rec(const int coin[], int k, int j, int left)
{
    int c, r, best = INF;

    calls++;
    if (j == k)
        return left == 0 ? 0 : INF;
    for (c = 0; c * coin[j] <= left; c++) {
        r = rec(coin, k, j + 1, left - c * coin[j])
            + c;
        if (r < best)
            best = r;
    }
    return best;
}

int fewest_coins_brute(const int coin[], int k, int amount)
{
    int r = rec(coin, k, 0, amount);

    return r >= INF ? -1 : r;
}

/* the greedy idea: biggest coin first (coins sorted ascending) */
int greedy_coins(const int coin[], int k, int amount)
{
    int j, count = 0;

    for (j = k - 1; j >= 0; j--) {
        count += amount / coin[j];
        amount %= coin[j];
    }
    return amount == 0 ? count : -1;
}

int main(void)
{
    int coin[] = {1, 5, 6, 9};
    int r;

    calls = 0;
    r = fewest_coins_brute(coin, 4, 11);
    printf("brute: %d coins for 11, %lu calls\n", r, calls);
    printf("greedy: %d coins for 11\n", greedy_coins(coin, 4, 11));
    calls = 0;
    r = fewest_coins_brute(coin, 4, 60);
    printf("brute: %d coins for 60, %lu calls\n", r, calls);
    return 0;
}
```

```text output-of="fewest_coins_brute.c"
brute: 2 coins for 11, 93 calls
greedy: 3 coins for 11
brute: 7 coins for 60, 5959 calls
```

</details>

### The key observation {#lc322-idea}

Let `best[a]` be the fewest coins that add up to exactly `a`. Then `best[0] = 0`, since paying nothing takes no coins. For a larger `a`, look at the last coin of an optimal payment. It is one of the coins, call its value `c`, and the other coins pay `a - c` with as few coins as possible. Hence

```text
best[a] = 1 + min of best[a - c] over the coins c <= a
```

The recurrence reads smaller indices, so the table is filled for `a = 1, 2, 3, ...` in increasing order, and each coin may be used again because `best[a - c]` may itself end with the same coin. If no coin gives a finite answer, the amount cannot be paid. That case is stored as a large value `INF`. The constant is 1000000, which is far below the largest `int`, so `INF + 1` cannot overflow before it is compared.

### The solution in C {#lc322-code}

The function fills the table once and returns the last cell. The outer loop visits the amounts in increasing order, and every amount starts at `INF`. The inner loop tries each coin as the last coin. The test `coin[j] <= a` comes first, so `best[a - coin[j]]` is read only for a valid index. At the end, `INF` is turned into -1. The program prints these lines for the four test calls: 2 coins for the amount 11, 0 coins for the amount 0, and for the coins 2 and 4 the amount 7 gives -1 and the amount 8 gives 2.

```c id="lc322-core"
#define MAXA 64
#define INF 1000000

/* fewest coins that add up to amount, or -1 */
int fewest_coins(const int coin[], int k, int amount)
{
    int best[MAXA + 1], a, j;

    best[0] = 0;
    for (a = 1; a <= amount; a++) {
        best[a] = INF;
        for (j = 0; j < k; j++)    /* last coin */
            if (coin[j] <= a
                && best[a - coin[j]] + 1 < best[a])
                best[a] = best[a - coin[j]] + 1;
    }
    return best[amount] >= INF ? -1 : best[amount];
}
```

<details><summary>Full program</summary>

```c title="fewest_coins.c"
#include <stdio.h>

#define MAXA 64
#define INF 1000000

/* fewest coins that add up to amount, or -1 */
int fewest_coins(const int coin[], int k, int amount)
{
    int best[MAXA + 1], a, j;

    best[0] = 0;
    for (a = 1; a <= amount; a++) {
        best[a] = INF;
        for (j = 0; j < k; j++)    /* last coin */
            if (coin[j] <= a
                && best[a - coin[j]] + 1 < best[a])
                best[a] = best[a - coin[j]] + 1;
    }
    return best[amount] >= INF ? -1 : best[amount];
}

int main(void)
{
    int coin[] = {1, 5, 6, 9};
    int odd[] = {2, 4};

    printf("fewest_coins(11) = %d\n", fewest_coins(coin, 4, 11));
    printf("fewest_coins(0) = %d\n", fewest_coins(coin, 4, 0));
    printf("coins 2 4, amount 7: %d\n", fewest_coins(odd, 2, 7));
    printf("coins 2 4, amount 8: %d\n", fewest_coins(odd, 2, 8));
    return 0;
}
```

</details>

```text id="lc322-out" output-of="fewest_coins.c"
fewest_coins(11) = 2
fewest_coins(0) = 0
coins 2 4, amount 7: -1
coins 2 4, amount 8: 2
```

<SeeLink src="verify/see/fewest_coins.c" output="lc322-out" label="Step through this in See" />

### Trace on our example {#lc322-trace}

Each line of the trace shows one amount `a`, the candidates from the coins that fit, and the value stored. The amounts 1 to 4 can be paid only with 1-coins, so `best` is 1, 2, 3 and 4. At `a = 5` the coin 5 gives `best[0] + 1 = 1`, which beats the 1-coin candidate 5. At 6 the coin 6 gives 1 in the same way. At 7 the coin 1 gives `best[6] + 1 = 2` and the coin 6 gives `best[1] + 1 = 2`. At 8 the best is 3, for instance 6 + 1 + 1. At 9 the coin 9 gives 1. At 10 there are two ways of paying with 2 coins, 1 + 9 and 5 + 5.

The last line is the one that matters. For `a = 11` the four candidates are 3 from the coin 1, 2 from the coin 5, 2 from the coin 6 and 3 from the coin 9. The minimum is 2, so `best[11] = 2`. The candidate from the coin 5 reads `best[6] = 1`, which is the single coin 6, so the payment is 6 + 5. The greedy rule would have started with 9 and needed `best[2] = 2` more coins, which gives the 3.

<details><summary>Trace of the run</summary>

```text id="lc322-trace" output-of="fewest_coins_trace.c"
best[0]=0
a= 1:  coin 1: best[0]+1=1;  coin 5 too big;  coin 6 too big;  coin 9 too big;  -> best[1]=1
a= 2:  coin 1: best[1]+1=2;  coin 5 too big;  coin 6 too big;  coin 9 too big;  -> best[2]=2
a= 3:  coin 1: best[2]+1=3;  coin 5 too big;  coin 6 too big;  coin 9 too big;  -> best[3]=3
a= 4:  coin 1: best[3]+1=4;  coin 5 too big;  coin 6 too big;  coin 9 too big;  -> best[4]=4
a= 5:  coin 1: best[4]+1=5;  coin 5: best[0]+1=1;  coin 6 too big;  coin 9 too big;  -> best[5]=1
a= 6:  coin 1: best[5]+1=2;  coin 5: best[1]+1=2;  coin 6: best[0]+1=1;  coin 9 too big;  -> best[6]=1
a= 7:  coin 1: best[6]+1=2;  coin 5: best[2]+1=3;  coin 6: best[1]+1=2;  coin 9 too big;  -> best[7]=2
a= 8:  coin 1: best[7]+1=3;  coin 5: best[3]+1=4;  coin 6: best[2]+1=3;  coin 9 too big;  -> best[8]=3
a= 9:  coin 1: best[8]+1=4;  coin 5: best[4]+1=5;  coin 6: best[3]+1=4;  coin 9: best[0]+1=1;  -> best[9]=1
a=10:  coin 1: best[9]+1=2;  coin 5: best[5]+1=2;  coin 6: best[4]+1=5;  coin 9: best[1]+1=2;  -> best[10]=2
a=11:  coin 1: best[10]+1=3;  coin 5: best[6]+1=2;  coin 6: best[5]+1=2;  coin 9: best[2]+1=3;  -> best[11]=2
answer: 2
```

</details>

### Cost and edge cases {#lc322-cost}

The outer loop runs $A$ times for amount $A$ and the inner loop runs $k$ times for $k$ coins, and each step is a comparison and an assignment. The time is therefore $O(A \cdot k)$, which is 11 × 4 = 44 candidate checks here, at most, against 93 calls for the brute force. The table has $A + 1$ cells, so the space is $O(A)$. The cost depends on the value of the amount and not on the number of digits needed to write it, so it is called pseudo-polynomial.

Edge cases: the amount 0 needs 0 coins because `best[0]` is set before the loop. With the coins 2 and 4 every odd amount stays at `INF` and the result is -1, while an amount that matches a coin value works as usual. A coin larger than the amount is skipped by the first test. Duplicate coin values do no harm. If the list of coins is empty, every positive amount gives -1. The array in this program has room for amounts up to 64, so a bigger amount needs a bigger `MAXA`.

> [!NOTE] Interview corner
> **What to say aloud.** Greedy fails on the coins 1, 5, 6, 9 for the amount 11, where it gives 3 and the answer is 2. The last coin of an optimal payment is one of the coins, so `best[a] = 1 + min best[a - c]` with `best[0] = 0`, filled from small amounts to large ones. The time is $O(A \cdot k)$ and the space is $O(A)$.
>
> **Follow-ups.** To report which coins are used, store the last coin chosen for each amount and walk back from the target. If each coin may be used only once, it becomes the 0/1 knapsack, and the amounts are scanned from large to small. If the question asks for the number of ways to pay, the same table is used with sums in place of minimums, and the order of the loops matters.
>
> **Classic mistakes.** Setting `INF` to the largest `int` makes `INF + 1` overflow. Reading `best[a - coin]` before checking that `coin <= a` reads outside the array. Forgetting `best[0] = 0` leaves every answer at `INF`. Forgetting to turn `INF` into -1 at the end returns a huge number for amounts that cannot be paid.

<Quiz id="q1" />
<Quiz id="q2" />

## Fewest perfect squares that add up to a number {#lc279}

Practise it on LeetCode: 279. Perfect Squares.

Given a positive whole number $n$, write it as a sum of perfect squares such as 1, 4, 9 and 16, using as few squares as possible. A square may be used again and again. How many squares are needed?

Our example is $n = 18$. The greedy rule takes the biggest square that fits, 16, and then 2 is left, which needs 1 + 1. That is 3 squares. A better choice is 9 + 9, which needs only 2. The answer always exists, since 1 is a square, so no -1 case occurs.

This problem is the previous one with the squares as the coins. The only difference is that the list of coins is not given. It consists of all squares up to $a$ for each amount $a$ and grows as the amount grows.

### Brute force {#lc279-brute}

The brute force decides how many copies to use of the biggest square that fits, then how many of the next smaller square, and so on down to 1. The recursion makes 94 calls for $n = 18$, and the answer 2 comes out. For $n = 60$ it makes 3154 calls to find 4 squares. The number of different squares grows as $\sqrt{n}$, and each of them multiplies the number of choices, so the cost is exponential in the number of squares. The same remaining amount is asked many times, for instance the amount 2 is left after taking 16 and also after other choices of larger squares. The program also holds a greedy function, and it reports 3 squares for 18.

<details><summary>Brute force program</summary>

```c title="fewest_squares_brute.c"
#include <stdio.h>

#define INF 1000000

static unsigned long calls_sq;

/* try 0, 1, 2 ... copies of the square s * s,
   then the next smaller square */
static int rec_sq(int s, int left)
{
    int c, r, best = INF;

    calls_sq++;
    if (s == 0)
        return left == 0 ? 0 : INF;
    for (c = 0; c * s * s <= left; c++) {
        r = rec_sq(s - 1, left - c * s * s) + c;
        if (r < best)
            best = r;
    }
    return best;
}

int fewest_squares_brute(int n)
{
    int s = 0;

    while ((s + 1) * (s + 1) <= n)    /* biggest fit */
        s++;
    return rec_sq(s, n);
}

/* the greedy idea: the biggest square first */
int greedy_squares(int n)
{
    int s, count = 0;

    while (n > 0) {
        s = 1;
        while ((s + 1) * (s + 1) <= n)
            s++;
        n -= s * s;
        count++;
    }
    return count;
}

int main(void)
{
    int r;

    calls_sq = 0;
    r = fewest_squares_brute(18);
    printf("brute: %d squares for 18, %lu calls\n", r, calls_sq);
    printf("greedy: %d squares for 18\n", greedy_squares(18));
    calls_sq = 0;
    r = fewest_squares_brute(60);
    printf("brute: %d squares for 60, %lu calls\n", r, calls_sq);
    return 0;
}
```

```text output-of="fewest_squares_brute.c"
brute: 2 squares for 18, 94 calls
greedy: 3 squares for 18
brute: 4 squares for 60, 3154 calls
```

</details>

### The key observation {#lc279-idea}

Let `best[a]` be the fewest squares that add up to `a`, with `best[0] = 0`. The last square of an optimal answer for `a` is some $s^2 \le a$, and the remaining squares form an optimal answer for $a - s^2$. Hence

```text
best[a] = 1 + min of best[a - s*s] over the s with s*s <= a
```

The structure is the coin table with one change. The coin list is produced by the loop `s = 1, 2, 3, ...` while `s * s <= a`, and the condition also keeps the index `a - s * s` from falling below 0. Since 1 is a square, every amount can be made, so `INF` never survives and the function needs no -1 case.

### The solution in C {#lc279-code}

The array `best` has room for `MAXN` + 1 values, with `MAXN` set to 10000. The outer loop visits the amounts in increasing order, and each amount starts at `INF`. The inner loop tries every square that fits as the last square. The function returns `best[n]` directly. The program prints 2 squares for 18, 4 for 7, 1 for 16 and 0 for 0. The amount 7 is the smallest that needs 4 squares, namely 4 + 1 + 1 + 1.

```c title="fewest_squares.c"
#include <stdio.h>

#define MAXN 10000
#define INF 1000000

/* fewest perfect squares that add up to n */
int fewest_squares(int n)
{
    int best[MAXN + 1], a, s;

    best[0] = 0;
    for (a = 1; a <= n; a++) {
        best[a] = INF;
        for (s = 1; s * s <= a; s++)    /* last square */
            if (best[a - s * s] + 1 < best[a])
                best[a] = best[a - s * s] + 1;
    }
    return best[n];
}

int main(void)
{
    int n = 18;

    printf("fewest_squares(%d) = %d\n", n, fewest_squares(n));
    printf("fewest_squares(7) = %d\n", fewest_squares(7));
    printf("fewest_squares(16) = %d\n", fewest_squares(16));
    printf("fewest_squares(0) = %d\n", fewest_squares(0));
    return 0;
}
```

```text id="lc279-out" output-of="fewest_squares.c"
fewest_squares(18) = 2
fewest_squares(7) = 4
fewest_squares(16) = 1
fewest_squares(0) = 0
```

<SeeLink src="verify/see/fewest_squares.c" output="lc279-out" label="Step through this in See" />

### Trace on our example {#lc279-trace}

Only squares that fit are listed, so the early lines are short. For `a = 1`, `2` and `3` only the square 1 fits and `best` is 1, 2 and 3. At `a = 4` the square 4 enters and gives `best[0] + 1 = 1`. The values 5 to 8 are 2, 3, 4 and 2: for 7 both candidates give 4, and for 8 the square 4 gives `best[4] + 1 = 2`, that is 4 + 4. At `a = 9` the square 9 enters and gives 1. The values 10 to 15 are 2, 3, 3, 2, 3 and 4. For instance 12 gives 3 as 4 + 4 + 4, and 13 gives 2 as 9 + 4. At `a = 16` the square 16 enters and gives 1, and 17 gives 2 as 16 + 1.

For `a = 18` four squares fit and the candidates are 3 from the square 1, 4 from the square 4, 2 from the square 9 and 3 from the square 16. The minimum is 2 through the square 9, since `best[9] = 1`. The greedy square 16 leads to `best[2] = 2` and a total of 3.

<details><summary>Trace of the run</summary>

```text id="lc279-trace" output-of="fewest_squares_trace.c"
best[0]=0
a= 1:  sq 1: best[0]+1=1;  -> best[1]=1
a= 2:  sq 1: best[1]+1=2;  -> best[2]=2
a= 3:  sq 1: best[2]+1=3;  -> best[3]=3
a= 4:  sq 1: best[3]+1=4;  sq 4: best[0]+1=1;  -> best[4]=1
a= 5:  sq 1: best[4]+1=2;  sq 4: best[1]+1=2;  -> best[5]=2
a= 6:  sq 1: best[5]+1=3;  sq 4: best[2]+1=3;  -> best[6]=3
a= 7:  sq 1: best[6]+1=4;  sq 4: best[3]+1=4;  -> best[7]=4
a= 8:  sq 1: best[7]+1=5;  sq 4: best[4]+1=2;  -> best[8]=2
a= 9:  sq 1: best[8]+1=3;  sq 4: best[5]+1=3;  sq 9: best[0]+1=1;  -> best[9]=1
a=10:  sq 1: best[9]+1=2;  sq 4: best[6]+1=4;  sq 9: best[1]+1=2;  -> best[10]=2
a=11:  sq 1: best[10]+1=3;  sq 4: best[7]+1=5;  sq 9: best[2]+1=3;  -> best[11]=3
a=12:  sq 1: best[11]+1=4;  sq 4: best[8]+1=3;  sq 9: best[3]+1=4;  -> best[12]=3
a=13:  sq 1: best[12]+1=4;  sq 4: best[9]+1=2;  sq 9: best[4]+1=2;  -> best[13]=2
a=14:  sq 1: best[13]+1=3;  sq 4: best[10]+1=3;  sq 9: best[5]+1=3;  -> best[14]=3
a=15:  sq 1: best[14]+1=4;  sq 4: best[11]+1=4;  sq 9: best[6]+1=4;  -> best[15]=4
a=16:  sq 1: best[15]+1=5;  sq 4: best[12]+1=4;  sq 9: best[7]+1=5;  sq 16: best[0]+1=1;  -> best[16]=1
a=17:  sq 1: best[16]+1=2;  sq 4: best[13]+1=3;  sq 9: best[8]+1=3;  sq 16: best[1]+1=2;  -> best[17]=2
a=18:  sq 1: best[17]+1=3;  sq 4: best[14]+1=4;  sq 9: best[9]+1=2;  sq 16: best[2]+1=3;  -> best[18]=2
answer: 2
```

</details>

### Cost and edge cases {#lc279-cost}

For amount $a$ the inner loop runs $\lfloor \sqrt{a} \rfloor$ times. Adding this over $a = 1, \dots, n$ gives about $\tfrac{2}{3} n \sqrt{n}$, so the time is $O(n\sqrt{n})$. The coin version had $O(A \cdot k)$ with a fixed $k$, and here the number of squares to try grows with $a$. For $n = 18$ the trace holds 46 candidate checks, against 94 calls for the brute force. For $n = 10000$ the count is about 660000. The space is $O(n)$ for the table.

Edge cases: $n = 0$ needs 0 squares. The values 1, 2 and 3 need 1, 2 and 3 squares, all of them 1s. The value 7 is the first that needs 4. A perfect square such as 16 needs 1. The value 12 needs 3, as 4 + 4 + 4, while greedy would give 9 + 1 + 1 + 1, which is 4 squares. A bound on the answer is known: every positive whole number is a sum of at most 4 squares, a theorem of Lagrange, so the table values never exceed 4. The array limits $n$ to 10000 here.

> [!NOTE] Interview corner
> **What to say aloud.** Greedy fails, since 16 + 1 + 1 uses 3 squares and 9 + 9 uses 2. This is the coin problem with the squares as coins, so `best[a] = 1 + min best[a - s * s]` with `best[0] = 0`. The time is $O(n\sqrt{n})$, the space is $O(n)$, and every $n$ can be made since 1 is a square.
>
> **Follow-ups.** Is there a bound? Lagrange's theorem says 4 squares always suffice, so the answer is 1, 2, 3 or 4. Is there a faster method than the table? A number-theory test can decide between these four values in about $\sqrt{n}$ steps, though it is harder to explain. To print the squares, remember the winning `s` for each `a` and walk back. A breadth-first search over amounts, one level per square, also works.
>
> **Classic mistakes.** Writing `s * s < a` in the loop misses the case where `a` is itself a square, and the answers become wrong. Using a fixed list of squares that is too short for large `n`, or a floating-point square root that rounds the wrong way, gives wrong values for large inputs. Setting `INF` to the largest `int` overflows, and rebuilding the table for every query wastes time when one table up to the largest `n` serves all queries.

<Quiz id="q3" />

## One table for both problems {#same-table}

Both problems fill `best` from small targets to large ones and take the minimum over the choices of the last item. The coin problem has a fixed list of items, so some amounts cannot be paid and the result can be -1. The squares problem builds its list from the amount, and the square 1 guarantees an answer. The greedy rule fails in both examples, which is why the table is needed.

As practice, change each problem a little. Print the coins or squares used, by remembering the last item for each amount. Let each coin be used once and see which loop direction is needed. Replace the minimum by a sum to count the ways. Write each version and compare it with a brute force on random small inputs.

<Quiz id="q4" />
