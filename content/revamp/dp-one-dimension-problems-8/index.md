---
title: "DP One Dimension, Round 2, 8: Two Stock Trades and Stock Trades with K Transactions"
slug: "dp-one-dimension-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two stock-trading problems are solved with a few running numbers per day: the best profit with at most 2 trades in one pass, and then with at most k trades using two small arrays."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 333
teaches: [lc123-best-time-to-buy-and-sell-stock-iii, lc188-best-time-to-buy-and-sell-stock-iv]
mentions: [overlapping-subproblems, optimal-substructure, memoization, tabulation]
prerequisites: [dynamic-programming, dp-one-dimension-problems-7]
merged_from: []
---

A [dynamic program](/dynamic-programming#state-design) is a table of answers to smaller questions, where each cell is computed from cells that were filled earlier. The easier one-dimensional problems of the earlier chapters, such as climbing stairs and robbing houses, have one cell per position. The [stock problem with a rest day](/dp-one-dimension-problems-6#lc309) showed a variation: on each day the trader is in one of a few situations, and the cells are those situations. This chapter extends that idea to two harder versions of share trading, where the number of trades is limited.

The roadmap: [at most 2 trades](#lc123) uses four situations and no table at all, and [at most k trades](#lc188) uses two situations for each trade count.

## Best profit with at most 2 trades {#lc123}

Practise it on LeetCode: 123. Best Time to Buy and Sell Stock III.

A share has a known price on each of $n$ days, and day $i$ has price $p[i]$, with days counted from 0. You may hold at most one share at a time. A trade is a buy on some day followed by a sell on the same or a later day, and you must sell before you buy again. You may make at most 2 trades. The task is to find the largest total profit, which is 0 when trading never helps.

Take the prices 5 2 8 1 6 3. The best plan buys at 2 on day 1 and sells at 8 on day 2, which earns 6, and then buys at 1 on day 3 and sells at 6 on day 4, which earns 5. The total is 11. With only one trade the best is 6, so the second trade adds value here.

### Brute force {#lc123-brute}

On each day there is a choice. If we hold a share we may sell it or keep it. If we hold nothing and a trade is still allowed, we may buy or wait. A recursive function `go(i, holding, left)` returns the best profit from day $i$ onwards and tries every choice. Waiting is always possible, so almost every day has at least two branches, and the number of paths grows like $2^n$. For 40 days that is already about a trillion paths, and real inputs have up to 100000 days.

A common stepping stone is to try every split day, taking the best single trade before it and the best single trade after it. With two sweeps this is also linear, but it does not extend to more trades, so we go straight to the state idea.

<details><summary>Brute force program</summary>

```c title="two_trades_brute.c"
#include <stdio.h>

/* Brute force: on every day decide freely. go() returns
   the best profit from day i on, when we hold a share
   (holding = 1) or not, with `left` trades still allowed
   to start. Each day branches 2 ways, so about 2 to the
   power n paths are tried. */
static int go(const int p[], int n, int i,
              int holding, int left)
{
    int best, t;
    if (i == n)
        return 0;
    /* do nothing today */
    best = go(p, n, i + 1, holding, left);
    if (holding) {
        /* sell today */
        t = p[i] + go(p, n, i + 1, 0, left);
        if (t > best)
            best = t;
    } else if (left > 0) {
        /* buy today */
        t = -p[i] + go(p, n, i + 1, 1, left - 1);
        if (t > best)
            best = t;
    }
    return best;
}

int two_trades_brute(const int p[], int n)
{
    return go(p, n, 0, 0, 2);
}

int main(void)
{
    int a[] = {5, 2, 8, 1, 6, 3};
    int b[] = {1, 2, 3, 4, 5};
    int c[] = {9, 7, 4};
    printf("5 2 8 1 6 3 -> %d\n", two_trades_brute(a, 6));
    printf("1 2 3 4 5   -> %d\n", two_trades_brute(b, 5));
    printf("9 7 4       -> %d\n", two_trades_brute(c, 3));
    return 0;
}
```

```text output-of="two_trades_brute.c"
5 2 8 1 6 3 -> 11
1 2 3 4 5   -> 4
9 7 4       -> 0
```

</details>

### The key observation {#lc123-idea}

At the end of any day the trader is in exactly one of four situations: the first share has been bought, the first share has been sold, the second share has been bought, or the second share has been sold. For each situation we keep only the best amount of money we can have, counting a share we hold as the money we paid for it, so a held share shows up as a negative number.

- `buy1` is the best money after the first buy, which is $\max(\text{buy1}, -p[i])$.
- `sell1` is the best money after the first sell, which is $\max(\text{sell1}, \text{buy1} + p[i])$.
- `buy2` is the best money after the second buy, which is $\max(\text{buy2}, \text{sell1} - p[i])$. The second buy can only use money that the first sell has already earned.
- `sell2` is the best money after the second sell, which is $\max(\text{sell2}, \text{buy2} + p[i])$.

Every number depends on the number above it, so one pass over the days with the four updates in that order is enough. It is safe to let `sell1` use today's `buy1`: buying and selling on the same day earns 0, so that case can only tie with an honest plan and never cheat.

### The solution in C {#lc123-code}

The function keeps the four numbers in local variables and updates them once per day. The constant `NEG` stands for "no share bought yet" and is a large negative number. `sell1` and `sell2` start at 0, because with no completed trade the profit is 0.

```c id="lc123-core"
#define NEG (-1000000000)

static int mx(int a, int b)
{
    return a > b ? a : b;
}

/* p[] holds the price of one share on each of n days.
   You may buy and sell at most 2 times, one share at a
   time, and you must sell before you buy again. Returns
   the largest total profit (0 if trading never helps). */
int two_trades(const int p[], int n)
{
    int buy1 = NEG, sell1 = 0;
    int buy2 = NEG, sell2 = 0, i;
    for (i = 0; i < n; i++) {
        buy1 = mx(buy1, -p[i]);
        sell1 = mx(sell1, buy1 + p[i]);
        buy2 = mx(buy2, sell1 - p[i]);
        sell2 = mx(sell2, buy2 + p[i]);
    }
    return sell2;
}
```

<details><summary>Full program</summary>

```c title="two_trades.c"
#include <stdio.h>

/* "no share bought yet": minus infinity */
#define NEG (-1000000000)

static int mx(int a, int b)
{
    return a > b ? a : b;
}

/* p[] holds the price of one share on each of n days.
   You may buy and sell at most 2 times, one share at a
   time, and you must sell before you buy again. Returns
   the largest total profit (0 if trading never helps). */
int two_trades(const int p[], int n)
{
    int buy1 = NEG, sell1 = 0;
    int buy2 = NEG, sell2 = 0, i;
    for (i = 0; i < n; i++) {
        buy1 = mx(buy1, -p[i]);
        sell1 = mx(sell1, buy1 + p[i]);
        buy2 = mx(buy2, sell1 - p[i]);
        sell2 = mx(sell2, buy2 + p[i]);
    }
    return sell2;
}

int main(void)
{
    int a[] = {5, 2, 8, 1, 6, 3};
    int b[] = {1, 2, 3, 4, 5};
    int c[] = {9, 7, 4};
    printf("5 2 8 1 6 3 -> %d\n", two_trades(a, 6));
    printf("1 2 3 4 5   -> %d\n", two_trades(b, 5));
    printf("9 7 4       -> %d\n", two_trades(c, 3));
    return 0;
}
```

</details>

```text id="lc123-out" output-of="two_trades.c"
5 2 8 1 6 3 -> 11
1 2 3 4 5   -> 4
9 7 4       -> 0
```

<SeeLink src="verify/see/two_trades.c" output="lc123-out" label="Step through this in See" />

The helper `mx` returns the larger of two values. In the loop, the first line lowers the cost of the first buy whenever today's price is cheaper than every earlier price. The second line asks whether selling the first share today beats the earlier best. The third line asks whether buying the second share today, with the profit of the first trade in hand, beats the earlier best. The fourth line asks the same about selling the second share. The answer is `sell2`. It is never smaller than `sell1`, because a second trade that buys and sells on the same day changes nothing.

The code never adds a price to `NEG`. On day 0 the first line replaces `NEG` by $-p[0]$, and the third line gives at least `sell1` minus a price, so no sum can overflow. Starting `buy1` and `buy2` at 0 would pretend that a share can be held for free, and falling prices would then report a profit.

### Trace on our example {#lc123-trace}

The trace below follows the first line of the output, prices 5 2 8 1 6 3. Read each row as the four numbers at the end of that day.

- Day 0, price 5. The first buy costs 5, so `buy1` is -5. Selling at once earns 0, so `sell1` stays 0. The second buy uses `sell1`, which is 0, so `buy2` is also -5, and `sell2` is 0.
- Day 1, price 2. A cheaper first buy exists, so `buy1` improves to -2, and `buy2` follows it to -2. The sells are still 0.
- Day 2, price 8. Selling the share bought for 2 gives -2 + 8 = 6, so `sell1` is 6. The second buy would cost 8 and leave 6 - 8 = -2, which ties with the old `buy2`. Selling that second share at once gives `sell2` as 6.
- Day 3, price 1. The first buy improves to -1. More importantly the second buy now costs 1 on top of the 6 already earned, so `buy2` is 6 - 1 = 5.
- Day 4, price 6. Selling the second share gives 5 + 6 = 11, so `sell2` is 11.
- Day 5, price 3. Nothing improves, and the answer stays 11.

The other two traces in the box show the cases of rising prices, where `sell1` and `sell2` both climb to 4 because one trade is enough, and of falling prices, where every sell stays at 0.

<details><summary>Trace of the run</summary>

```text id="lc123-trace" output-of="two_trades_trace.c"
== prices 5 2 8 1 6 3
start: buy1 = -inf, sell1 = 0, buy2 = -inf, sell2 = 0
day 0, price 5: buy1 = -5, sell1 = 0, buy2 = -5, sell2 = 0
day 1, price 2: buy1 = -2, sell1 = 0, buy2 = -2, sell2 = 0
day 2, price 8: buy1 = -2, sell1 = 6, buy2 = -2, sell2 = 6
day 3, price 1: buy1 = -1, sell1 = 6, buy2 = 5, sell2 = 6
day 4, price 6: buy1 = -1, sell1 = 6, buy2 = 5, sell2 = 11
day 5, price 3: buy1 = -1, sell1 = 6, buy2 = 5, sell2 = 11
answer sell2 = 11
== prices 1 2 3 4 5
start: buy1 = -inf, sell1 = 0, buy2 = -inf, sell2 = 0
day 0, price 1: buy1 = -1, sell1 = 0, buy2 = -1, sell2 = 0
day 1, price 2: buy1 = -1, sell1 = 1, buy2 = -1, sell2 = 1
day 2, price 3: buy1 = -1, sell1 = 2, buy2 = -1, sell2 = 2
day 3, price 4: buy1 = -1, sell1 = 3, buy2 = -1, sell2 = 3
day 4, price 5: buy1 = -1, sell1 = 4, buy2 = -1, sell2 = 4
answer sell2 = 4
== prices 9 7 4
start: buy1 = -inf, sell1 = 0, buy2 = -inf, sell2 = 0
day 0, price 9: buy1 = -9, sell1 = 0, buy2 = -9, sell2 = 0
day 1, price 7: buy1 = -7, sell1 = 0, buy2 = -7, sell2 = 0
day 2, price 4: buy1 = -4, sell1 = 0, buy2 = -4, sell2 = 0
answer sell2 = 0
```

</details>

### Cost and edge cases {#lc123-cost}

Each day does four comparisons, so $n$ days take $4n$ steps and the time is $O(n)$. Only four integers are stored, so the extra space is $O(1)$. For 100000 days that is about 400000 steps, compared with the $2^n$ paths of the brute force.

Edge cases:

- No days, one day, equal prices or falling prices: the answer is 0, because every sell stays at its start value.
- Rising prices such as 1 2 3 4 5: one trade is enough, and the answer 4 is reached by both `sell1` and `sell2`.
- Prices such as 1, 10000, 1, 10000: both trades are used, and the answer is 19998.
- Prices 10 1 10 1 10 contain two rises of 9 each, so both trades are used and the answer is 18.
- Prices go up to 100000, so every sum fits in an `int`.

> [!NOTE] Interview corner
> **What to say aloud.** Trying every choice on every day costs about $2^n$. At the end of a day I am in one of four situations, and for each I keep the best money. Each is a maximum of its old value and a value built from the situation before it, so one pass with four updates is enough: $O(n)$ time and $O(1)$ space.
>
> **Usual follow-ups.**
> - Unlimited trades: add every rise between neighbouring days, with no state at all.
> - A rest day after each sell: add a resting state, as in the [stock problem with a rest day](/dp-one-dimension-problems-6#lc309).
> - A fee per trade: subtract the fee when selling.
> - Printing the days of the trades: remember the day when each number last changed, or walk back through the days.
>
> **Classic mistakes.**
> - Starting `buy1` and `buy2` at 0, which gives a profit on falling prices.
> - Using the smallest `int` as minus infinity and then adding a price to it, which overflows.
> - Returning `sell1` or `buy2` instead of `sell2`.
> - Letting the two trades overlap, by computing `buy2` from 0 and not from `sell1`.

<Quiz id="q1" />

<Quiz id="q2" />

## Best profit with at most k trades {#lc188}

Practise it on LeetCode: 188. Best Time to Buy and Sell Stock IV.

The prices are the same kind of list, but now at most $k$ trades are allowed, where $k$ is part of the input. The code assumes at most 1000 days and $k$ at most 100.

Take the prices 1 5 2 6 3 7. With $k = 1$ the best plan buys at 1 and sells at 7, which earns 6. With $k = 2$ it buys at 1 and sells at 6 for 5, then buys at 3 and sells at 7 for 4, which gives 9. With $k = 3$ it takes the three rises 1 to 5, 2 to 6 and 3 to 7, each worth 4, which gives 12.

### Brute force {#lc188-brute}

The recursion is the same as before, with `left` starting at $k$ instead of 2. It still tries about $2^n$ paths, which is impossible for 1000 days. A first improvement fills a table over the trade count and the day, where the last trade buys on some day $j$ and sells on day $i$. That table takes $O(kn^2)$ time, which is already much better, and the next step removes the inner search over $j$.

<details><summary>Brute force program</summary>

```c title="k_trades_brute.c"
#include <stdio.h>

/* Brute force: on every day decide freely. go() returns
   the best profit from day i on, when we hold a share
   (holding = 1) or not, with `left` trades still allowed
   to start. About 2 to the power n paths. */
static int go(const int p[], int n, int i,
              int holding, int left)
{
    int best, t;
    if (i == n)
        return 0;
    /* do nothing today */
    best = go(p, n, i + 1, holding, left);
    if (holding) {
        /* sell today */
        t = p[i] + go(p, n, i + 1, 0, left);
        if (t > best)
            best = t;
    } else if (left > 0) {
        /* buy today */
        t = -p[i] + go(p, n, i + 1, 1, left - 1);
        if (t > best)
            best = t;
    }
    return best;
}

int k_trades_brute(const int p[], int n, int k)
{
    return go(p, n, 0, 0, k);
}

int main(void)
{
    int a[] = {1, 5, 2, 6, 3, 7};
    int k;
    for (k = 1; k <= 3; k++)
        printf("1 5 2 6 3 7, k = %d -> %d\n",
               k, k_trades_brute(a, 6, k));
    return 0;
}
```

```text output-of="k_trades_brute.c"
1 5 2 6 3 7, k = 1 -> 6
1 5 2 6 3 7, k = 2 -> 9
1 5 2 6 3 7, k = 3 -> 12
```

</details>

### The key observation {#lc188-idea}

With 2 trades there were 4 numbers. With $k$ trades there are $2k$ numbers: `buy[t]` and `sell[t]` for each trade count $t$ from 1 to $k$, and `sell[0]` is 0 because zero trades earn nothing. The update for one day is the same two lines for every $t$:

$$\text{buy}[t] = \max(\text{buy}[t],\ \text{sell}[t-1] - p[i]), \qquad \text{sell}[t] = \max(\text{sell}[t],\ \text{buy}[t] + p[i]).$$

The $t$-th buy uses the money left after the $(t-1)$-th sell. We do not store one column of numbers per day. A day needs only the previous values, so one pair of arrays that is updated in place is enough. In increasing $t$, `buy[t]` reads a `sell[t-1]` that was already updated today, which allows a sell and a buy on the same day. That case only ties with an honest plan, so the answer is the same.

There is also a shortcut. A trade needs at least 2 days, so more than $n/2$ trades can never be used. When $k \ge n/2$ the limit does not matter, and the best profit is the sum of all rises $p[i] - p[i-1]$ that are positive. This also keeps the arrays small when $k$ is huge.

### The solution in C {#lc188-code}

The function is long enough to show in two parts. The first part handles the shortcut for a large $k$.

```c id="lc188-core"
/* p[] holds the price of one share on each of n days (n at
   most 1000). You may buy and sell at most k times (k at
   most 100), one share at a time, selling before you buy
   again. Returns the largest total profit. */
int k_trades(const int p[], int n, int k)
{
    int buy[MAXK + 1], sell[MAXK + 1];
    int i, t, total = 0;
    /* the limit never binds: take every rise */
    if (k >= n / 2) {
        for (i = 1; i < n; i++)
            if (p[i] > p[i - 1])
                total += p[i] - p[i - 1];
        return total;
    }
```

The second part is the table: the start values and the double loop.

```c id="lc188-core2"
    /* 0 trades: profit 0 */
    sell[0] = 0;
    for (t = 1; t <= k; t++) {
        buy[t] = NEG;
        sell[t] = 0;
    }
    for (i = 0; i < n; i++)
        for (t = 1; t <= k; t++) {
            buy[t] = mx(buy[t], sell[t - 1] - p[i]);
            sell[t] = mx(sell[t], buy[t] + p[i]);
        }
    return sell[k];
}
```

<details><summary>Full program</summary>

```c title="k_trades.c"
#include <stdio.h>

/* "no share bought yet": minus infinity */
#define NEG (-1000000000)
/* at most 100 trades */
#define MAXK 100

static int mx(int a, int b)
{
    return a > b ? a : b;
}

/* p[] holds the price of one share on each of n days (n at
   most 1000). You may buy and sell at most k times (k at
   most 100), one share at a time, selling before you buy
   again. Returns the largest total profit. */
int k_trades(const int p[], int n, int k)
{
    int buy[MAXK + 1], sell[MAXK + 1];
    int i, t, total = 0;
    /* the limit never binds: take every rise */
    if (k >= n / 2) {
        for (i = 1; i < n; i++)
            if (p[i] > p[i - 1])
                total += p[i] - p[i - 1];
        return total;
    }
    /* 0 trades: profit 0 */
    sell[0] = 0;
    for (t = 1; t <= k; t++) {
        buy[t] = NEG;
        sell[t] = 0;
    }
    for (i = 0; i < n; i++)
        for (t = 1; t <= k; t++) {
            buy[t] = mx(buy[t], sell[t - 1] - p[i]);
            sell[t] = mx(sell[t], buy[t] + p[i]);
        }
    return sell[k];
}

int main(void)
{
    int a[] = {1, 5, 2, 6, 3, 7};
    int k;
    for (k = 1; k <= 3; k++)
        printf("1 5 2 6 3 7, k = %d -> %d\n",
               k, k_trades(a, 6, k));
    return 0;
}
```

</details>

```text id="lc188-out" output-of="k_trades.c"
1 5 2 6 3 7, k = 1 -> 6
1 5 2 6 3 7, k = 2 -> 9
1 5 2 6 3 7, k = 3 -> 12
```

<SeeLink src="verify/see/k_trades.c" output="lc188-out" label="Step through this in See" />

The first block opens the function. The check `k >= n / 2` returns the sum of the positive differences between neighbouring days, so the arrays are used only when $k$ is smaller than half the number of days. The arrays have $k+1$ entries and are declared with the size 101, which is why the contract caps $k$ at 100.

In the second block, `buy[t]` starts at `NEG` and `sell[t]` at 0 for every $t$ from 1 to $k$. For each day the inner loop applies the two updates for every trade count, and the function returns `sell[k]`, because the answer must be money in hand with no share held.

### Trace on our example {#lc188-trace}

The trace for $k = 2$ shows the two pairs of numbers. Each row is the state at the end of a day.

- Day 0, price 1. `buy1` is -1 and `buy2` is -1, because the second buy can start from the 0 earned by zero trades. The sells are 0.
- Day 1, price 5. Selling the first share gives -1 + 5 = 4, so `sell1` is 4, and `sell2` follows it to 4.
- Day 2, price 2. The second buy now has 4 in hand, so `buy2` is 4 - 2 = 2.
- Day 3, price 6. `sell1` improves to -1 + 6 = 5, and `sell2` is 2 + 6 = 8.
- Day 4, price 3. Nothing improves.
- Day 5, price 7. `sell1` becomes 6 and `sell2` becomes 2 + 7 = 9, which is the answer.

For $k = 1$ only the first pair exists, and `sell1` climbs 0, 4, 4, 5, 5, 6, so the answer is 6. For $k = 3$ the value of $n/2$ is 3, so the shortcut fires and the trace lists the rises: 1 to 5 adds 4, 2 to 6 adds 4 and 3 to 7 adds 4, a total of 12.

<details><summary>Trace of the run</summary>

```text id="lc188-trace" output-of="k_trades_trace.c"
== prices 1 5 2 6 3 7, k = 1, n / 2 = 3
k < n / 2: the table
day 0, price 1: buy1 = -1, sell1 = 0
day 1, price 5: buy1 = -1, sell1 = 4
day 2, price 2: buy1 = -1, sell1 = 4
day 3, price 6: buy1 = -1, sell1 = 5
day 4, price 3: buy1 = -1, sell1 = 5
day 5, price 7: buy1 = -1, sell1 = 6
answer sell1 = 6
== prices 1 5 2 6 3 7, k = 2, n / 2 = 3
k < n / 2: the table
day 0, price 1: buy1 = -1, sell1 = 0, buy2 = -1, sell2 = 0
day 1, price 5: buy1 = -1, sell1 = 4, buy2 = -1, sell2 = 4
day 2, price 2: buy1 = -1, sell1 = 4, buy2 = 2, sell2 = 4
day 3, price 6: buy1 = -1, sell1 = 5, buy2 = 2, sell2 = 8
day 4, price 3: buy1 = -1, sell1 = 5, buy2 = 2, sell2 = 8
day 5, price 7: buy1 = -1, sell1 = 6, buy2 = 2, sell2 = 9
answer sell2 = 9
== prices 1 5 2 6 3 7, k = 3, n / 2 = 3
k >= n / 2: the limit never binds, take every rise
day 1: 1 -> 5 rises by 4, total 4
day 2: 5 -> 2, no rise
day 3: 2 -> 6 rises by 4, total 8
day 4: 6 -> 3, no rise
day 5: 3 -> 7 rises by 4, total 12
answer 12
```

</details>

### Cost and edge cases {#lc188-cost}

The outer loop runs $n$ times and the inner loop runs $k$ times, with two maximum operations in each cell, so the time is $2nk$ steps, which is $O(nk)$. The two arrays hold $k+1$ values each, so the space is $O(k)$. When $k$ is at least $n/2$ the shortcut makes the time $O(n)$ and uses no arrays. For 1000 days and $k = 100$ the table needs at most 200000 steps, while the brute force needs about $2^n$.

Edge cases:

- $k = 0$, no days or one day: the answer is 0.
- Falling prices such as 3 2 1 with $k = 5$: the answer is 0.
- $k$ larger than $n/2$, such as 1 2 3 4 5 with $k = 100$: the shortcut gives 4, the sum of the rises.
- $k = 1$ is the classic single trade.
- Prices 1 9 1 9 1 9 1 9 give 16, 24 and 32 for $k$ equal to 2, 3 and 4. Each extra trade adds one rise of 8 until all four rises are used.

> [!NOTE] Interview corner
> **What to say aloud.** The two-trade solution had four numbers. For $k$ trades I keep `buy[t]` and `sell[t]` for each $t$ from 1 to $k$, each the best money in that situation, and the update is the same two lines inside a loop over $t$. The time is $O(nk)$ and the space is $O(k)$. When $k$ is at least $n/2$ the limit cannot matter, so the answer is the sum of all rises.
>
> **Usual follow-ups.**
> - Unlimited trades: the sum of the rises, which is the shortcut on its own.
> - A fee per trade, or a rest day after each sell: change the transition for `sell[t]` or add a resting state.
> - Returning the trades themselves: remember where each number last changed.
> - Holding many shares at once: a different problem, usually solved with a heap or a greedy rule.
>
> **Classic mistakes.**
> - An array too small for $k$. A robust version allocates the smaller of $k$ and $n/2$ plus 1 entries.
> - Skipping the shortcut, so that a huge $k$ asks for a huge array.
> - Starting `buy[t]` at 0 instead of a large negative number.
> - Returning `buy[k]` instead of `sell[k]`.

<Quiz id="q3" />

<Quiz id="q4" />

## What the two problems share {#summary}

Both problems describe a trader by the situation at the end of each day: how many trades have been started and whether a share is held. For each situation the program keeps the best money so far, and each number is computed from the numbers one step earlier in the chain buy, sell, buy, sell. With 2 trades the chain has four links and four variables. With $k$ trades it has $2k$ links and two arrays, and the limit on trades stops mattering once $k$ reaches half the number of days.

As an exercise, change the program so that every trade pays a fee, and check it by hand on the prices 1 5 2 6 3 7 with a fee of 1.

<Quiz id="q5" />
