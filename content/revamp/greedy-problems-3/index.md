---
title: "Greedy 3: Collecting Every Rise and Circular Gas Route"
slug: "greedy-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two greedy walks with a running total: adding up every price rise to get the best trading profit, and finding the stop from which a circular road can be driven in full."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 142
teaches: [lc122-best-time-to-buy-and-sell-stock-ii, lc134-gas-station]
mentions: [circular-tour-gas-station]
prerequisites: [greedy-algorithms, greedy-problems-2]
merged_from: []
---

Greedy algorithms build an answer one decision at a time and keep every decision they make. The [theory chapter](/greedy-algorithms#greedy-idea) explains when that is safe: some best answer must agree with the greedy choice, and an exchange argument shows it. The [previous chapter](/greedy-problems-2#lc55) used a single number, the furthest reachable stone, as the whole state of the walk.

Both problems here also walk once from left to right, and the state is a running total that is updated by adding one value at a time, in the spirit of [prefix sums](/prefix-sums-and-subarray-problems). The first problem asks for the largest profit from trading a share as often as you like, and the answer is the sum of every price rise. The second asks which stop of a circular road can start a full round trip, and the answer comes from watching where a running fuel total first drops below zero.

## Collect every price rise {#lc122}

Practise it on LeetCode: 122. Best Time to Buy and Sell Stock II.

You are given the price of one share on $n$ consecutive days, `p[0]` to `p[n - 1]`. You may hold at most one share at a time. You can buy on some day, sell on a later day, and then buy again, as often as you like. What is the largest total profit? With no days or one day there is nothing to trade, so the answer is 0.

Our example is the row of prices 3, 8, 2, 5, 5, 9, 1 on 7 days. One good plan buys at 3 and sells at 8, which gains 5, then buys at 2 and sells at 9, which gains 7. The total is 12. A second row, 9, 7, 4, 4, 1, only falls, so the best plan is to trade never and the profit is 0.

### Brute force {#lc122-brute}

Brute force looks at every day and chooses between two actions: do nothing, or trade. A trade means buy when we hold nothing and sell when we hold a share. The recursive function `go` follows both choices on each day, so it tries every plan and returns the best total. There are 2 choices on each of $n$ days, which gives $2^n$ plans. For our 7 days that is 128 plans, and for 30 days it is about a billion. A price list with 30000 days, a common limit in practice, is far out of reach.

One could remember the best profit for each pair of day and holding status, which is $2n$ values and brings the work down to a linear amount. The observation below shows that even this table is more than we need.

<details><summary>Brute force program</summary>

```c title="sum_rises_brute.c"
#include <stdio.h>

/* Brute force: on every day either do nothing, or
   trade: buy if we hold nothing, sell if we hold a
   share. Tries every such plan: 2 to the power n. */
static int go(const int p[], int n,
              int i, int hold)
{
    int best, t;
    if (i == n)
        return 0;
    best = go(p, n, i + 1, hold);
    if (hold)
        t = p[i] + go(p, n, i + 1, 0);
    else
        t = go(p, n, i + 1, 1) - p[i];
    return t > best ? t : best;
}

int sum_rises_brute(const int p[], int n)
{
    return go(p, n, 0, 0);
}

int main(void)
{
    int a[] = {3, 8, 2, 5, 5, 9, 1};
    int b[] = {9, 7, 4, 4, 1};
    int r1, r2;
    r1 = sum_rises_brute(a, 7);
    r2 = sum_rises_brute(b, 5);
    printf("first row: profit %d\n", r1);
    printf("second row: profit %d\n", r2);
    return 0;
}
```

```text output-of="sum_rises_brute.c"
first row: profit 12
second row: profit 0
```

</details>

### The key observation {#lc122-idea}

Buying on day $b$ and selling on day $s$ earns $p[s] - p[b]$. That amount equals the sum of the day-to-day changes in between:

$$p[s] - p[b] = \sum_{k=b+1}^{s} \bigl(p[k] - p[k-1]\bigr)$$

So the profit of any plan is a sum of daily changes, and each daily change is counted at most once because we hold at most one share. A plan can never collect more than the sum of all the positive daily changes. The plan "buy at the start of every rise and sell at its end" collects exactly that sum and skips every drop, so it is optimal.

For our example the daily changes are +5, -6, +3, 0, +4 and -8. The rises add up to $5 + 3 + 4 = 12$, which is the answer found before. A flat day adds nothing whether it is counted or skipped.

The same fact answers a natural doubt. From the price 2 the prices run 2, 5, 5, 9. Holding from 2 to 9 earns 7. Selling at 5 and buying again at 5 earns $3 + 0 + 4 = 7$ as well, so a long hold is worth the same as its daily steps and we never need to look for peaks and valleys.

### The solution in C {#lc122-code}

The function adds up the positive daily changes. The loop starts at `i = 1` so that `p[i - 1]` always exists. When `p[i]` is larger than `p[i - 1]`, the difference goes into `profit`. Nothing is done on a drop or a flat day. The function needs no array of its own and no record of which days are used to buy or sell.

```c title="sum_rises.c"
#include <stdio.h>

/* p[i] is the price on day i. You may hold at most
   1 share at a time, and buy and sell as often as
   you like. Returns the largest total profit. */
int sum_rises(const int p[], int n)
{
    int profit = 0, i;
    for (i = 1; i < n; i++)
        if (p[i] > p[i - 1])
            profit += p[i] - p[i - 1];
    return profit;
}

int main(void)
{
    int a[] = {3, 8, 2, 5, 5, 9, 1};
    int b[] = {9, 7, 4, 4, 1};
    int r1, r2;
    r1 = sum_rises(a, 7);
    r2 = sum_rises(b, 5);
    printf("first row: profit %d\n", r1);
    printf("second row: profit %d\n", r2);
    return 0;
}
```

```text id="lc122-out" output-of="sum_rises.c"
first row: profit 12
second row: profit 0
```

<SeeLink src="verify/see/sum_rises.c" output="lc122-out" label="Step through this in See" />

### Trace on our example {#lc122-trace}

Each line of the trace is one round of the loop, with `profit` shown before the round. On the first row, day 1 goes from 3 to 8, a rise of 5, so the profit becomes 5. Day 2 goes from 8 down to 2 and adds nothing. Day 3 rises from 2 to 5 and adds 3, giving 8. Day 4 stays at 5 and adds nothing. Day 5 rises from 5 to 9 and adds 4, giving 12. Day 6 falls to 1, and the answer is 12. On the second row every step is a drop or a flat day, so the profit stays 0.

<details><summary>Trace of the run</summary>

```text id="lc122-trace" output-of="sum_rises_trace.c"
== first row, n = 7
i = 1, p[i - 1] = 3, p[i] = 8, profit = 0: a rise of 5, profit becomes 5
i = 2, p[i - 1] = 8, p[i] = 2, profit = 5: no rise, profit stays 5
i = 3, p[i - 1] = 2, p[i] = 5, profit = 5: a rise of 3, profit becomes 8
i = 4, p[i - 1] = 5, p[i] = 5, profit = 8: no rise, profit stays 8
i = 5, p[i - 1] = 5, p[i] = 9, profit = 8: a rise of 4, profit becomes 12
i = 6, p[i - 1] = 9, p[i] = 1, profit = 12: no rise, profit stays 12
answer 12
== second row, n = 5
i = 1, p[i - 1] = 9, p[i] = 7, profit = 0: no rise, profit stays 0
i = 2, p[i - 1] = 7, p[i] = 4, profit = 0: no rise, profit stays 0
i = 3, p[i - 1] = 4, p[i] = 4, profit = 0: no rise, profit stays 0
i = 4, p[i - 1] = 4, p[i] = 1, profit = 0: no rise, profit stays 0
answer 0
```

</details>

### Cost and edge cases {#lc122-cost}

The loop runs $n - 1$ times, and each round does one comparison and at most one subtraction and one addition. The time is $O(n)$. The only variables are `profit` and `i`, so the extra space is $O(1)$. The brute force takes $2^n$ steps, so for 30000 days the comparison is 30000 steps against $2^{30000}$.

Edge cases follow from the loop. With no days or one day the loop never runs and the answer is 0, and the same holds when all prices are equal, such as 4, 4, 4. A strictly rising row such as 1, 2, 3, 4, 5 gives 4, which is the last price minus the first, because one long hold equals its steps. A zig-zag row 1, 10, 1, 10, 1, 10 gives 27 from three separate trades. The row 10000, 0, 10000 gives 10000 because the fall is skipped. Overflow is not a worry under the usual limits of prices up to 10000 and 30000 days, since the profit is at most $3 \times 10^8$, and a 32-bit `int` holds values past two billion.

> [!NOTE] Interview corner
> **What to say aloud.** "A buy followed by a sell equals the sum of the daily changes between the two days. So I add every positive daily change and skip every drop. Holding through a rise is the same as selling and buying back each day, so I do not need to find peaks and valleys. It is one pass, $O(n)$ time and $O(1)$ space."
>
> **Usual follow-ups.** Only one trade allowed: keep the lowest price seen so far and take the best difference, which is also linear. At most two trades, or at most $k$ trades: keep a best profit for each trade count. A fee on every trade: a rise is worth taking only when it beats the fee, which needs a state for holding and not holding. A cool-down day after each sale: the same two states with one extra rule. Printing the trades: merge each run of rises into one buy at its start and one sell at its end, for example 3 to 8 and 2 to 9 here.
>
> **Classic mistakes.** Hunting for peaks and valleys with index juggling and making an off-by-one error at the ends. Believing that one long hold can beat the sum of its rises. Starting the loop at `i = 0` and reading `p[-1]`. Forgetting the empty and single-day rows. Adding the price itself instead of the difference.

<Quiz id="q1" />

<Quiz id="q2" />

## Which stop starts the trip? {#lc134}

Practise it on LeetCode: 134. Gas Station.

There are $n$ stops on a circular road, numbered 0 to $n - 1$, and after stop $n - 1$ comes stop 0 again. At stop $i$ you can load `gain[i]` units of fuel, and driving from stop $i$ to the next stop uses `cost[i]` units. The tank starts empty and has no size limit. Find a stop where you can start and drive once around the whole circle, or report -1 if no stop works. We return the smallest working stop.

Our example has 6 stops with gain 3, 1, 2, 5, 1, 4 and cost 4, 2, 1, 3, 3, 2. The answer is stop 2. A second circle with gain 2, 3, 1 and cost 3, 3, 2 has no working start, so its answer is -1.

Stop 0 gives 3 units, but the road to stop 1 needs 4, so the car cannot even reach stop 1 from there. Stop 0 can never be the start.

### Brute force {#lc134-brute}

Brute force tries every start. From each start it drives stop by stop with a tank and stops as soon as the tank goes below 0. A start that survives all $n$ stops is the answer. That is $n$ starts with up to $n$ steps each, which is $n^2$ steps: 36 for our 6 stops, and $10^{10}$ for $10^5$ stops, which is too slow.

<details><summary>Brute force program</summary>

```c title="gas_start_brute.c"
#include <stdio.h>

/* Brute force: try every start, drive the whole circle with a tank.
   O(n * n). Returns the smallest working start, or -1. */
int gas_start_brute(const int gain[],
                    const int cost[], int n)
{
    int s, k, tank, stop;
    for (s = 0; s < n; s++) {
        tank = 0;
        for (k = 0; k < n; k++) {
            stop = (s + k) % n;
            tank += gain[stop];
            tank -= cost[stop];
            if (tank < 0)
                break;
        }
        if (k == n)
            return s;
    }
    return -1;
}

int main(void)
{
    int gain[] = {3, 1, 2, 5, 1, 4};
    int cost[] = {4, 2, 1, 3, 3, 2};
    printf("start at stop %d\n", gas_start_brute(gain, cost, 6));
    return 0;
}
```

```text output-of="gas_start_brute.c"
start at stop 2
```

</details>

### The key observation {#lc134-idea}

Define the change at stop $i$ as `gain[i] - cost[i]`. For our example the changes are -1, -1, +1, +2, -2, +2. Two facts about these changes give the whole algorithm.

**Fact 1.** If the total fuel of the whole circle is at least the total cost, some start works. If it is smaller, no start can work. So the sum of all changes decides whether the answer exists, and a single running total, `total`, is enough to check it.

**Fact 2.** Suppose we start at stop $s$ and the tank first goes below 0 at stop $i$. Then no stop from $s$ to $i$ can be a start. To see why, take any stop $k$ in that range. We reached $k$ from $s$ with a tank of at least 0, so starting empty at $k$ is no better, and starting at $k$ would fail at $i$ as well. All those stops are ruled out together, and the next candidate is stop $i + 1$ with an empty tank.

Putting the facts together gives one pass with two counters. The counter `tank` holds the fuel since the current candidate start, and `total` holds the sum over all stops. When `tank` drops below 0 the candidate moves to `i + 1` and `tank` resets to 0. At the end, if `total` is not negative, the final candidate works. Its stretch from the candidate to stop $n - 1$ never fails, and the surplus of that stretch covers the deficit of the part before it, because the whole total is at least 0. Every earlier stop was rejected on the way, so the answer is also the smallest working start.

### The solution in C {#lc134-code}

The code below is the function. The complete program with `main` is in the box under it.

```c id="lc134-core"
int gas_start(const int gain[], const int cost[], int n)
{
    int start = 0, tank = 0, total = 0, i;
    for (i = 0; i < n; i++) {
        tank += gain[i] - cost[i];
        total += gain[i] - cost[i];
        if (tank < 0) {
            start = i + 1;
            tank = 0;
        }
    }
    return total >= 0 ? start : -1;
}
```

<details><summary>Full program</summary>

```c title="gas_start.c"
#include <stdio.h>

/* gain[i] = fuel you can load at stop i, cost[i] = fuel needed to drive from
   stop i to the next stop (stop n - 1 is followed by stop 0).
   Returns the smallest stop from which a full round is possible, or -1. */
int gas_start(const int gain[], const int cost[], int n)
{
    int start = 0, tank = 0, total = 0, i;
    for (i = 0; i < n; i++) {
        tank += gain[i] - cost[i];
        total += gain[i] - cost[i];
        if (tank < 0) {
            start = i + 1;
            tank = 0;
        }
    }
    return total >= 0 ? start : -1;
}

int main(void)
{
    int gain[] = {3, 1, 2, 5, 1, 4};
    int cost[] = {4, 2, 1, 3, 3, 2};
    int s = gas_start(gain, cost, 6);
    if (s >= 0)
        printf("start at stop %d\n", s);
    else
        printf("no start works\n");
    return 0;
}
```

</details>

```text id="lc134-out" output-of="gas_start.c"
start at stop 2
```

<SeeLink src="verify/see/gas_start.c" output="lc134-out" label="Step through this in See" />

### Trace on our example {#lc134-trace}

On the first circle the first stop has a change of -1, so `tank` is -1 and the candidate moves to stop 1 with an empty tank. Stop 1 also has a change of -1, so the candidate moves to stop 2. From stop 2 the tank reads 1, 3, 1 and 3 after stops 2, 3, 4 and 5, and it never goes below 0. The running total over all six stops ends at 1, so the answer is stop 2.

To see that it really works, drive from stop 2. The tank after stops 2 to 5 is 1, 3, 1, 3. Wrapping around, stop 0 changes it by -1 to 2 and stop 1 changes it by -1 to 1, so the whole circle is finished. On the second circle the total is -2 after three stops, which is negative, so the function returns -1 even though its last candidate is stop 3.

<details><summary>Trace of the run</summary>

```text id="lc134-trace" output-of="gas_start_trace.c"
== first circle, n = 6
i = 0, gain 3, cost 4, change -1: tank = -1, total = -1, tank below 0: start = 1, tank = 0
i = 1, gain 1, cost 2, change -1: tank = -1, total = -2, tank below 0: start = 2, tank = 0
i = 2, gain 2, cost 1, change 1: tank = 1, total = -1
i = 3, gain 5, cost 3, change 2: tank = 3, total = 1
i = 4, gain 1, cost 3, change -2: tank = 1, total = -1
i = 5, gain 4, cost 2, change 2: tank = 3, total = 1
total = 1, start = 2, answer 2
== second circle, n = 3
i = 0, gain 2, cost 3, change -1: tank = -1, total = -1, tank below 0: start = 1, tank = 0
i = 1, gain 3, cost 3, change 0: tank = 0, total = -1
i = 2, gain 1, cost 2, change -1: tank = -1, total = -2, tank below 0: start = 3, tank = 0
total = -2, start = 3, answer -1
```

</details>

### Cost and edge cases {#lc134-cost}

The loop does $n$ rounds of constant work. The candidate start only moves forward and each stop is looked at once, so the time is $O(n)$ and the extra space is $O(1)$. The brute force takes $O(n^2)$.

For the edge cases, one stop with gain equal to cost gives start 0. One stop with gain below cost gives -1. If gain equals cost everywhere, every stop works and we return 0. For gain 1, 2, 3 and cost 3, 2, 1 the total is exactly 0 and the answer is stop 1, so a total of exactly 0 is still a success. A tank of exactly 0 is also fine, which is why the reset test is `tank < 0` and not `tank <= 0`. If the sums can be large, for example $10^5$ stops with values up to $10^5$, the totals need a 64-bit type.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force tries every start and drives the circle, which is $O(n^2)$. If I start at $s$ and fail at stop $i$, every stop between $s$ and $i$ fails too, so I jump the start to $i + 1$ and reset the tank. The total over all stops decides whether any start exists. One pass, $O(n)$ time, $O(1)$ space."
>
> **Usual follow-ups.** Why the answer is unique when it exists: the original statement promises it, and when gain equals cost everywhere every stop works, so we return the smallest. A cleaner proof with prefix sums: the start is the stop right after the lowest running total. A limit on the tank size is a different problem. Printing the route, or the tank after every stop, only needs a second loop from the start found.
>
> **Classic mistakes.** Forgetting to reset `tank` to 0 after the candidate moves. Returning the candidate without checking `total`. Walking round again from stop 0 to handle the wrap-around, which the single pass makes unnecessary. Checking `tank < 0` only at the end. Mixing up gain and cost.

<Quiz id="q3" />

<Quiz id="q4" />

## Two running totals, two decisions {#running-totals}

Both problems read the input once from left to right and keep a running total. In the price problem the total is the profit, and the decision at each day is to add the change only when it is positive. A long hold equals the sum of its steps, so the greedy sum is the best possible. In the gas problem the total is the tank, and the decision is where it first goes below zero. A failure rules out every stop since the candidate start, so the candidate jumps ahead and nothing needs to be checked twice.

When a problem is about a trip, a trade or a walk, look for the quantity that is added up as you go and ask which step adds to it for sure. Try two extra exercises: the price problem with only one trade allowed, and the gas problem printing the tank after every stop of the working trip.

<Quiz id="q5" />
