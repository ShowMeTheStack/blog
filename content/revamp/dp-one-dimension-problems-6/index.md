---
title: "DP One Dimension, Round 2, 6: Stock Trades with a Cooldown"
slug: "dp-one-dimension-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Maximum profit from buying and selling one share when every sale must be followed by a day of rest, solved with three running values that describe the state of the trader."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 331
teaches: [lc309-best-time-to-buy-and-sell-stock-with-cooldown]
mentions: [overlapping-subproblems, optimal-substructure, memoization, tabulation]
prerequisites: [dynamic-programming, dp-one-dimension-problems-5]
merged_from: []
---

Every one-dimensional dynamic programming problem in this series has the same outline: decide what a state is, write how a state follows from earlier ones, fix the base case, and choose an order that fills states before they are needed. The [chapter on dynamic programming](/dynamic-programming#state-design) describes that design step, and the [previous chapter](/dp-one-dimension-problems-5) used a state of two numbers (the largest and the smallest product ending at a position). In this chapter the state is a small machine with three numbers, and the single problem is a stock-trading puzzle with a rest rule.

Without the rest rule, the puzzle is a greedy problem: collect every rise in price, as in [the many-trades stock problem](/greedy-problems-3). The rest rule makes today's choice depend on what happened yesterday, and that dependence is what dynamic programming handles.

## Buying and selling shares with a rest day {#lc309}

Practise it on LeetCode: 309. Best Time to Buy and Sell Stock with Cooldown.

The array `p` holds the price of one share on each of `n` days. You may own at most one share at a time. You may buy on some day, sell on a later day, and repeat as often as you like. One rule applies: after a sale you must rest for one day, so you cannot buy on the day right after you sell. The task is to find the largest total profit. Doing nothing is allowed, so the answer is never negative.

Our example is the prices 2, 1, 4, 5, 2, 9, 7 on days 0 to 6. The best plan buys at 1 on day 1 and sells at 4 on day 2. Day 3 is the rest day. It buys at 2 on day 4 and sells at 9 on day 5. The profit is 3 + 7 = 10.

A tempting plan sells at 5 on day 3, which gains 4 from the first trade instead of 3. Then day 4 is the rest day, so the cheap price 2 cannot be used, and the prices that remain, 9 and 7, offer no profit. That plan ends with 4. A single trade from 1 to 9 gives 8. Both are below 10.

### Brute force {#lc309-brute}

The direct approach tries every plan. On each day the trader is in one of three situations: free (no share, allowed to buy), holding a share, or resting (sold yesterday, so only waiting is allowed). The function `day(i, st)` returns the best future profit from day `i` in situation `st`. A resting trader can only wait. A free trader can wait or buy, which costs `p[i]`. A holding trader can wait or sell, which earns `p[i]`. The function takes the better of the options.

Most days offer two choices, so the number of calls multiplies by a constant factor with every extra day. On our seven prices the function is entered 149 times. The program also counts the calls on longer price lists, and the table in the output shows how fast the count grows: each further 5 days multiplies it by about 16. For 5000 days the brute force would never finish. It also repeats work, because the same pair (day, situation) is reached by many different plans, and there are only three situations per day.

<details><summary>Brute force program</summary>

```c title="cooldown_brute.c"
#include <stdio.h>

static long calls;    /* how many times day() was entered */

/* day i in state st: 0 free (may buy), 1 holding (may sell), 2 resting
   (sold yesterday, may not buy); try every action, keep the best */
static int day(const int p[], int n, int i, int st)
{
    int wait, act;

    calls++;
    if (i == n)
        return 0;
    if (st == 2)                               /* resting: only wait */
        return day(p, n, i + 1, 0);
    wait = day(p, n, i + 1, st);               /* do nothing today */
    if (st == 0)
        act = -p[i] + day(p, n, i + 1, 1);     /* buy today */
    else
        act = p[i] + day(p, n, i + 1, 2);      /* sell today */
    return act > wait ? act : wait;
}

int cooldown_brute(const int p[], int n)
{
    return day(p, n, 0, 0);
}

int main(void)
{
    int p[] = {2, 1, 4, 5, 2, 9, 7};
    int many[30], n, i, got;

    got = cooldown_brute(p, 7);
    printf("cooldown_brute = %d, %ld calls\n", got, calls);
    for (n = 10; n <= 25; n += 5) {
        for (i = 0; i < n; i++)
            many[i] = (i * 7) % 10;
        calls = 0;
        cooldown_brute(many, n);
        printf("%d days: %ld calls\n", n, calls);
    }
    return 0;
}
```

```text output-of="cooldown_brute.c"
cooldown_brute = 10, 149 calls
10 days: 814 calls
15 days: 13579 calls
20 days: 226028 calls
25 days: 3761838 calls
```

</details>

### The key observation {#lc309-idea}

The three situations are the state, and for each of them we keep the best profit so far.

- `hold`: the best profit so far if we end today owning a share.
- `sold`: the best profit so far if we sold a share today. Tomorrow must then be a rest day.
- `rest`: the best profit so far if we own nothing and are allowed to buy tomorrow.

Each value for today depends only on the three values from yesterday.

- We hold today if we already held yesterday, or if we were free yesterday and bought at today's price. So `hold = max(hold, rest - p[i])`.
- We sold today only if we held yesterday, so `sold = hold + p[i]`.
- We are free today if we were free yesterday, or if yesterday was the rest day that followed a sale. So `rest = max(rest, sold)`.

The rest rule appears in the third line: money from a sale at day `i` reaches `rest` only on day `i + 1`, and can buy only on day `i + 2`. Buying reads `rest` from yesterday, never `sold`, which is exactly what forbids buying right after a sale.

Because each day reads only yesterday's three numbers, no table is needed, and three variables are enough. This is the same idea as keeping two variables for the stairs problem, now with three.

<Quiz id="q1" />

### The solution in C {#lc309-code}

The function starts with day 0. The only way to hold a share on day 0 is to buy it, so `hold` is `-p[0]`. Nothing has been sold, and the trader is free, so `sold` and `rest` are 0. The value 0 for `sold` is harmless: it only ever flows into `rest` through a maximum with `rest`, which is also 0.

The loop computes the three new values `nh`, `ns` and `nr` from the old three and only then assigns them. If `hold` were overwritten before `rest` was computed, or `rest` before it is used by `hold`, the update would mix days. At the end the answer is the larger of `sold` and `rest`. A plan that ends while holding a share has paid for a share it never sold, so `hold` is not a candidate.

```c id="lc309-core"
static int big(int a, int b)
{
    return a > b ? a : b;
}

/* p[0..n-1] are the prices by day; hold at most 1 share; after a
   sell, 1 day of rest before the next buy. The most profit. */
int cooldown(const int p[], int n)
{
    int hold, sold, rest, i, nh, ns, nr;

    if (n < 2)
        return 0;
    hold = -p[0];       /* holding, bought on day 0 */
    sold = 0;           /* sold today (nothing yet) */
    rest = 0;           /* free, no share, may buy */
    for (i = 1; i < n; i++) {
        nh = big(hold, rest - p[i]);  /* keep, or buy */
        ns = hold + p[i];             /* sell today */
        nr = big(rest, sold);         /* free, or rested */
        hold = nh;
        sold = ns;
        rest = nr;
    }
    return big(sold, rest);
}
```

<details><summary>Full program</summary>

```c title="cooldown.c"
#include <stdio.h>

static int big(int a, int b)
{
    return a > b ? a : b;
}

/* p[0..n-1] are the prices by day; hold at most 1 share; after a
   sell, 1 day of rest before the next buy. The most profit. */
int cooldown(const int p[], int n)
{
    int hold, sold, rest, i, nh, ns, nr;

    if (n < 2)
        return 0;
    hold = -p[0];       /* holding, bought on day 0 */
    sold = 0;           /* sold today (nothing yet) */
    rest = 0;           /* free, no share, may buy */
    for (i = 1; i < n; i++) {
        nh = big(hold, rest - p[i]);  /* keep, or buy */
        ns = hold + p[i];             /* sell today */
        nr = big(rest, sold);         /* free, or rested */
        hold = nh;
        sold = ns;
        rest = nr;
    }
    return big(sold, rest);
}

int main(void)
{
    int p[] = {2, 1, 4, 5, 2, 9, 7};

    printf("cooldown = %d\n", cooldown(p, 7));
    return 0;
}
```

</details>

```text id="lc309-out" output-of="cooldown.c"
cooldown = 10
```

<SeeLink src="verify/see/cooldown.c" output="lc309-out" label="Step through this in See" />

### Trace on our example {#lc309-trace}

The trace prints the three values after each day on our example. Day 0 sets `hold` to -2, with `sold` and `rest` at 0.

- Day 1, price 1: buying now beats keeping the share bought at 2, so `hold` becomes -1. Selling the day-0 share loses money, `sold` is -1, and `rest` stays 0.
- Day 2, price 4: `sold` is -1 + 4 = 3, the trade from 1 to 4. The money is not available for buying yet, because `rest` is still 0.
- Day 3, price 5: `rest` becomes 3, the sale of day 2 is now rested. `sold` is 4, which corresponds to selling at 5 instead of 4.
- Day 4, price 2: this is the day that explains the rule. `hold` becomes 3 - 2 = 1, because the rested money from the sale at 4 buys at 2. The sale at 5 only reaches `rest` on this day, with value 4, and cannot buy until the next day.
- Day 5, price 9: `sold` is 1 + 9 = 10.
- Day 6, price 7: `rest` collects yesterday's sale and becomes 10, while `sold` is 8.

The answer is the larger of 8 and 10, which is 10.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc309-trace" output-of="cooldown_trace.c"
day 0 p=2: hold=-2 sold=0 rest=0
day 1 p=1: hold=max(-2, 0-1)=-1 sold=-2+1=-1 rest=max(0, 0)=0
day 2 p=4: hold=max(-1, 0-4)=-1 sold=-1+4=3 rest=max(0, -1)=0
day 3 p=5: hold=max(-1, 0-5)=-1 sold=-1+5=4 rest=max(0, 3)=3
day 4 p=2: hold=max(-1, 3-2)=1 sold=-1+2=1 rest=max(3, 4)=4
day 5 p=9: hold=max(1, 4-9)=1 sold=1+9=10 rest=max(4, 1)=4
day 6 p=7: hold=max(1, 4-7)=1 sold=1+7=8 rest=max(4, 10)=10
answer: max(sold 8, rest 10) = 10
cooldown = 10
```

</details>

### Cost and edge cases {#lc309-cost}

The loop runs once for each of the n - 1 days after the first and does a fixed number of additions and comparisons in each pass, so the time is $O(n)$. Only the three state variables and three temporaries are stored, so the extra memory is $O(1)$. For 5000 days that is about 5000 steps. A table with three rows and n columns gives the same time with $O(n)$ memory, and the three variables are that table with only the last column kept.

Prices up to 1000 over 5000 days give a profit of at most 2.5 million, far below the limit of an `int`.

Edge cases to check:

- No days or one day: no trade is possible and the function returns 0.
- Two rising days such as 1, 2: one trade, profit 1.
- Falling prices such as 5, 4, 3, 2, 1, or equal prices such as 3, 3, 3: the answer is 0, since doing nothing is allowed.
- The prices 1, 2, 3, 0, 2: the answer is 3. Buy at 1, sell at 2, rest on the day of price 3, buy at 0, sell at 2, which gives 1 + 2 = 3. Selling at 3 earns 2 on the first trade, but then the day with price 0 is the rest day, the cheap buy is lost, and the total is only 2.
- The prices 0, 1000, 0, 1000: after selling at 1000 the second 0 falls on the rest day, so only one trade is possible and the answer is 1000.
- The prices 1, 10, 1, 10, 1, 10: the answer is 18, from two trades of 9 each. After the first sale on day 1, day 2 is the rest day, so the next buy is on day 4 and the 10 on day 3 is skipped.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** "On every day I am in one of three states: holding a share, having sold today, or free to buy. Each state keeps the best profit so far. Holding is the larger of holding already and buying from the free state. Sold is holding plus today's price. Free is the larger of free and sold. The answer is the larger of sold and free on the last day. One pass, constant memory."
>
> **Follow-ups.**
> - Without the rest rule, the sold state disappears: `rest = max(rest, hold + p[i])`, which is the many-trades problem.
> - With a transaction fee f, use `sold = hold + p[i] - f`.
> - With a rest of k days, `rest` reads the value of `sold` from k days earlier, so the last k values of `sold` are kept.
> - With at most k trades, the state also records how many trades are used.
> - Why can `sold` start at 0? It only reaches `rest` through a maximum with a `rest` of 0.
>
> **Classic mistakes.** Letting `hold` read the new `rest` allows buying right after a sale. Letting `rest` read the `sold` of the same day removes the rest day. Starting `hold` at 0 gives a free share. Including `hold` in the final answer counts a share that was bought and never sold.

## What the three numbers carry {#closing}

The profit problem with a rest day is solved by naming the situations the trader can be in and keeping the best profit for each. The rest rule is encoded in which situation feeds which: a sale feeds only the rest state, and only the rest state can buy. The same method extends to fees, longer rests and a limit on the number of trades by adding or lengthening the states.

<Quiz id="q4" />
