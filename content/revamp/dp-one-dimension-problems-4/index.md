---
title: "DP One Dimension, Round 2, 4: Cheapest Travel Passes and Painting Houses with Colour Rules"
slug: "dp-one-dimension-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two one-dimension dynamic programming problems: the cheapest set of travel passes that covers a list of days, and the cheapest way to paint a row of houses so that neighbouring houses differ."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 329
teaches: [lc983-minimum-cost-for-tickets, lc256-paint-house]
mentions: [house-robber]
prerequisites: [dynamic-programming, dp-one-dimension-problems-3]
merged_from: []
---

Every one-dimension dynamic programming problem is solved by the same four decisions: what one cell of the table means (the state), how a cell follows from smaller cells (the recurrence), which cells are known at the start (the base case) and in which order the rest are filled. The [chapter on dynamic programming](/dynamic-programming#state-design) works through these decisions, and the [house robber](/dynamic-programming#house-robber) problem shows the shortcut that applies when a cell reads only the last one or two cells: keep just those. The [previous problem chapter](/dp-one-dimension-problems-3) used that shortcut twice. In the problems here the state needs a little more thought, because a cell has to remember something extra about the choice that led to it.

## How to recognise this pattern {#recognise}

Three signals suggest a one-dimension table.

1. **The input is a line of things in order, and the question asks for a minimum, a maximum or a count over the whole line.** The days of a trip and the houses of a street are examples. The answer for the first `i` things, or for the last `n - i` of them, is a smaller copy of the same question. If the question asks for every answer to be written out, backtracking is the better tool, and if it asks for a yes or no that sorting settles, a greedy method may be enough.
2. **A choice at position `i` changes only what the next few positions may do.** A pass covers the next few days, and a colour forbids one colour for the next house. The state is then the position together with a small extra fact, such as the colour just used. If a choice touches everything that comes later, the problem is a search over subsets and a one-dimension table will not capture it.
3. **The plain recursion solves the same suffix again and again.** The brute-force programs below count their calls, and the counts show the repetition directly.

The first problem asks for the cheapest set of travel passes covering a list of days. The second asks for the cheapest way to paint a row of houses so that neighbours differ.

## Cheapest passes to cover the travel days {#lc983}

Practise it on LeetCode: 983. Minimum Cost For Tickets.

You will travel on `n` different days of one year, given in increasing order as numbers from 1 to 365. A pass for 1 day costs `c0`, a pass for 7 days costs `c1` and a pass for 30 days costs `c2`. A pass bought on day `d` covers day `d` and the days after it, up to its length, so a 7-day pass bought on day 1 covers days 1 to 7. Find the smallest total price that covers every travel day. With no travel days the answer is 0.

Our example has the travel days 1, 3, 5, 8, 20 and 22, and passes priced 3, 8 and 25. Six single-day passes cost 6 x 3 = 18, and the 30-day pass alone costs 25. A better plan buys the 7-day pass on day 1 for 8, which covers days 1, 3 and 5, and then three single-day passes for days 8, 20 and 22. The total is 8 + 3 + 3 + 3 = 17.

### Brute force {#lc983-brute}

The direct approach is a recursion that stores nothing. At the first travel day `i` that is not yet covered, it tries each of the three passes, starting the pass on that very day. A pass determines `j`, the first travel day it does not reach, and the cost of that choice is the pass price plus the cheapest way to cover everything from day `j` on. The recursion returns the smallest of the three costs.

This is correct, because the first uncovered day must be covered by some pass and the recursion tries all three. The trouble is the cost. Every call makes three calls, so the number of calls can grow like $3^n$, and the program below shows that the real growth is not much gentler. Many different sequences of passes arrive at the same travel day. In our example the travel day 8 is the first uncovered day both after the 7-day pass bought on day 1 and after three single-day passes in a row, and the recursion solves it from scratch each time.

The program counts its calls. The example takes 52 calls. For a traveller who goes out every day, 10 days take 49 calls, 35 days take 15208 calls and 60 days take 4540327 calls. A whole year of daily travel would never finish.

<details><summary>Brute force program</summary>

```c title="pass_cost_brute.c"
#include <stdio.h>

static const int span[3] = {1, 7, 30};
long brute_calls;

/* Same task by plain recursion, nothing stored: at the first travel
   day not yet covered, try each of the 3 passes and keep the cheapest */
int cheapest(const int days[], int n, const int cost[], int i)
{
    int k, j, c, best = -1;
    brute_calls++;
    if (i == n)
        return 0;
    for (k = 0; k < 3; k++) {
        j = i + 1;
        while (j < n && days[j] < days[i] + span[k])
            j++;
        c = cost[k] + cheapest(days, n, cost, j);
        if (best < 0 || c < best)
            best = c;
    }
    return best;
}

int pass_cost_brute(const int days[], int n, const int cost[])
{
    return cheapest(days, n, cost, 0);
}

int main(void)
{
    int days[] = {1, 3, 5, 8, 20, 22};
    int cost[] = {3, 8, 25};
    int every[90], n, k;
    k = pass_cost_brute(days, 6, cost);
    printf("cheapest: %d, %ld calls\n", k, brute_calls);
    for (n = 0; n < 90; n++)
        every[n] = n + 1;      /* travelling every day 1..n */
    for (n = 10; n <= 60; n += 25) {
        brute_calls = 0;
        k = pass_cost_brute(every, n, cost);
        printf("every day 1..%d: %d, %ld calls\n", n, k, brute_calls);
    }
    return 0;
}
```

```text output-of="pass_cost_brute.c"
cheapest: 17, 52 calls
every day 1..10: 16, 49 calls
every day 1..35: 33, 15208 calls
every day 1..60: 50, 4540327 calls
```

</details>

<Quiz id="q1" />

### The key observation {#lc983-idea}

The cheapest cost from a given travel day onwards does not depend on how we arrived at that day. Whatever passes were bought earlier, the days from `days[i]` to the end still have to be covered, and the best way to cover them is a fixed number. So we define

`dp[i]` = the cheapest total that covers `days[i]`, `days[i + 1]`, ..., `days[n - 1]`

and fill the table from the last position to the first. On the first uncovered day `days[i]` some pass has to be bought. It is never worse to start it exactly on `days[i]`, because starting it earlier would only cover days that are already paid for. Each of the three passes then reaches up to some travel day `j`, the first one it does not cover, and what remains is `dp[j]`. Therefore

$$dp[i] = \min\bigl(c_0 + dp[i+1],\; c_1 + dp[j_7],\; c_2 + dp[j_{30}]\bigr)$$

where `j7` and `j30` are the first travel days that the 7-day and the 30-day pass miss. The base case is `dp[n] = 0`, because with no travel day left nothing has to be paid. The answer is `dp[0]`. The 1-day pass always reaches exactly the next travel day, so its `j` is `i + 1`.

### The solution in C {#lc983-code}

The code follows the recurrence. The array `span` holds the lengths of the three passes, and the array `cost` holds their prices in the same order. The outer loop runs `i` from the last travel day down to the first, so every `dp[j]` with `j > i` is ready when `dp[i]` is computed. The variable `best` starts as the 1-day option. The inner loop then tries the 7-day and the 30-day pass: it moves `j` forward from `i + 1` while the travel day is still inside the pass, which means `days[j] < days[i] + span[k]`, and the strict comparison is the correct one because a pass of length `L` bought on day `d` ends on day `d + L - 1`.

```c id="lc983-core"
#define MAXN 365

static const int span[3] = {1, 7, 30};   /* days a pass covers */

/* days[0..n-1]: the travel days, increasing, 1..365;
   cost[k]: the price of the pass that covers span[k] days.
   Returns the cheapest total that covers every travel day. */
int pass_cost(const int days[], int n, const int cost[])
{
    int dp[MAXN + 1], i, j, k, c, best;

    dp[n] = 0;                 /* no travel day left: pay nothing */
    for (i = n - 1; i >= 0; i--) {
        best = cost[0] + dp[i + 1];   /* a 1 day pass for days[i] */
        for (k = 1; k < 3; k++) {
            j = i + 1;         /* first travel day the pass misses */
            while (j < n && days[j] < days[i] + span[k])
                j++;
            c = cost[k] + dp[j];
            if (c < best)
                best = c;
        }
        dp[i] = best;          /* cheapest from days[i] onwards */
    }
    return dp[0];
}
```

<details><summary>Full program</summary>

```c title="pass_cost.c"
#include <stdio.h>

#define MAXN 365

static const int span[3] = {1, 7, 30};   /* days a pass covers */

/* days[0..n-1]: the travel days, increasing, 1..365;
   cost[k]: the price of the pass that covers span[k] days.
   Returns the cheapest total that covers every travel day. */
int pass_cost(const int days[], int n, const int cost[])
{
    int dp[MAXN + 1], i, j, k, c, best;

    dp[n] = 0;                 /* no travel day left: pay nothing */
    for (i = n - 1; i >= 0; i--) {
        best = cost[0] + dp[i + 1];   /* a 1 day pass for days[i] */
        for (k = 1; k < 3; k++) {
            j = i + 1;         /* first travel day the pass misses */
            while (j < n && days[j] < days[i] + span[k])
                j++;
            c = cost[k] + dp[j];
            if (c < best)
                best = c;
        }
        dp[i] = best;          /* cheapest from days[i] onwards */
    }
    return dp[0];
}

int main(void)
{
    int days[] = {1, 3, 5, 8, 20, 22};
    int cost[] = {3, 8, 25};
    printf("cheapest: %d\n", pass_cost(days, 6, cost));
    return 0;
}
```

</details>

```text id="lc983-out" output-of="pass_cost.c"
cheapest: 17
```

<SeeLink src="verify/see/pass_cost.c" output="lc983-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc983-trace}

The trace shows one line per value of `i`, from the last travel day to the first. Each line lists, for the three passes, the position `j` that the pass reaches and the sum of the pass price and `dp[j]`.

First `dp[6]` is 0. At `i = 5`, day 22, every pass reaches `j = 6`, so the options cost 3, 8 and 25 and `dp[5]` is 3. At `i = 4`, day 20, the 1-day pass gives 3 + 3 = 6, which beats 8 and 25, so `dp[4]` is 6. At `i = 3`, day 8, the 7-day pass covers days 8 to 14, so it reaches `j = 4` (day 20) and costs 8 + 6 = 14, while the 1-day pass costs 3 + 6 = 9. The table value `dp[3]` is 9, and `dp[2]` for day 5 is 3 + 9 = 12 in the same way.

At `i = 1`, day 3, the 7-day pass covers days 3 to 9, which contains days 3, 5 and 8. It reaches `j = 4` and costs 8 + 6 = 14, which is less than the 1-day option 3 + 12 = 15. So `dp[1]` is 14. At `i = 0`, day 1, the 7-day pass covers days 1 to 7. Day 8 lies outside it, so the pass reaches `j = 3` and costs 8 + 9 = 17. The 1-day pass costs 3 + 14 = 17 as well. Two different plans tie, and `dp[0]` is 17. The whole table reads 17, 14, 12, 9, 6, 3, 0 from left to right.

<details><summary>Trace of the run</summary>

```text id="lc983-trace" output-of="pass_cost_trace.c"
dp[6]=0, nothing left to cover
i=5 day 22: 1 day 3+dp[6]=3, 7 day j=6 8+dp[6]=8, 30 day j=6 25+dp[6]=25 -> dp[5]=3
i=4 day 20: 1 day 3+dp[5]=6, 7 day j=6 8+dp[6]=8, 30 day j=6 25+dp[6]=25 -> dp[4]=6
i=3 day 8: 1 day 3+dp[4]=9, 7 day j=4 8+dp[4]=14, 30 day j=6 25+dp[6]=25 -> dp[3]=9
i=2 day 5: 1 day 3+dp[3]=12, 7 day j=4 8+dp[4]=14, 30 day j=6 25+dp[6]=25 -> dp[2]=12
i=1 day 3: 1 day 3+dp[2]=15, 7 day j=4 8+dp[4]=14, 30 day j=6 25+dp[6]=25 -> dp[1]=14
i=0 day 1: 1 day 3+dp[1]=17, 7 day j=3 8+dp[3]=17, 30 day j=6 25+dp[6]=25 -> dp[0]=17
dp = 17 14 12 9 6 3 0
answer: 17
```

</details>

### Cost and edge cases {#lc983-cost}

**Time.** The table has `n + 1` cells and each is computed from three options. Finding `j` moves a pointer forward, and it can move at most 29 steps, because the travel days are distinct whole numbers and the longest pass is 30 days. So each cell costs a constant number of steps, and the total is $O(n)$. Since `n` is at most 365 the work is tiny, compared with the 4540327 calls that 60 travel days needed in the brute force.

**Space.** The table `dp` holds `n + 1` integers, so the space is $O(n)$, at most 366 integers.

**Edge cases.**
- With no travel days the loop does not run, `dp[0]` equals `dp[n]` and the answer is 0.
- With one travel day the answer is the cheapest pass that covers a day. For prices 2, 7 and 15 it is 2.
- Two days far apart, such as day 1 and day 365, never share a pass, so the cost is 2 + 2 = 4 with the same prices.
- Seven days in a row cost 7 with the 7-day pass, against 14 for seven single passes. An eighth day adds the 2 for one more single pass, giving 9.
- Prices do not have to grow with the length. If the 7-day pass costs 20 and the 30-day pass costs 1, the 30-day pass wins everything, and the recurrence handles it because it compares all three options.
- Equal prices, such as 4, 4 and 4, give 4 for any list that fits in 30 days.
- A whole year of daily travel with prices 3, 8 and 25 costs 308. Twelve 30-day passes cost 300 and cover days 1 to 360, and one 7-day pass for 8 covers the last five days.

> [!NOTE] Interview corner
> **What to say aloud.** Let `dp[i]` be the cheapest cost to cover the travel days from `i` onwards. On `days[i]` a pass has to be bought, and starting it that day is never worse. For each of the three pass lengths I jump to the first travel day it does not cover and add the price. I fill from the right with `dp[n] = 0`, in $O(n)$ time and space.
>
> **Usual follow-ups.** A table indexed by the day of the year instead: `f[d]` is the cheapest cover of days up to `d`, equal to `f[d - 1]` on a day without travel, and otherwise the minimum of `f[d - 1] + c0`, `f[d - 7] + c1` and `f[d - 30] + c2`, with negative indices read as 0. It gives the same answer in $O(365)$. More pass lengths: loop over a list of lengths. Which passes to buy: store the index of the best option in each cell and walk forward. Unsorted days: sort first.
>
> **Classic mistakes.** Using `dp[i + span]` as if day numbers were positions in the array. Writing `<=` in the cover test, which makes a 7-day pass cover 8 days. Starting the pass before the first uncovered day. Assuming that a longer pass is always the more expensive one.

## Painting a row of houses so that neighbours differ {#lc256}

Practise it on LeetCode: 256. Paint House.

A street has `n` houses in a row. Each house is painted red, green or blue, which we number 0, 1 and 2. The price of painting house `i` with colour `c` is `cost[i][c]`, and two houses next to each other must receive different colours. Find the smallest total price. With no houses the answer is 0.

Our example has four houses with these price rows, in the order red, green, blue: house 0 costs 7, 3, 8, house 1 costs 6, 9, 2, house 2 costs 5, 4, 10 and house 3 costs 3, 7, 6. The cheapest plan paints green, blue, green, red for 3 + 2 + 4 + 3 = 12. All neighbours differ, and no other valid plan is cheaper.

### Brute force {#lc256-brute}

Every colouring of the `n` houses is a number written with `n` digits in base 3, where digit `i` is the colour of house `i`. The brute force goes through all of them, discards those with two equal neighbours and keeps the smallest total among the rest. There are three choices for each of `n` houses, so $3^n$ colourings.

The program counts them. Four houses give 81 colourings, 10 houses give 59049 and 14 houses give 4782969. A street of 30 houses would need about $2 \times 10^{14}$. Extending only colourings that are still valid reduces the count to $3 \cdot 2^{n-1}$, but that is also exponential.

<details><summary>Brute force program</summary>

```c title="paint_cost_brute.c"
#include <stdio.h>

long tried;

/* Same task by brute force: every way to colour the n houses is a
   number from 0 to 3^n - 1 written in base 3 (digit i = the colour
   of house i); throw away those with 2 equal neighbours, keep the
   cheapest total of the rest. */
int paint_cost_brute(int n, int cost[][3])
{
    long total, x, code;
    int i, c, prev, ok, sum, best = -1;
    tried = 0;
    total = 1;
    for (i = 0; i < n; i++)
        total *= 3;            /* 3^n colourings */
    for (code = 0; code < total; code++) {
        x = code;
        prev = -1;
        ok = 1;
        sum = 0;
        for (i = 0; i < n && ok; i++) {
            c = (int)(x % 3);  /* the colour of house i */
            x /= 3;
            if (c == prev)
                ok = 0;        /* 2 neighbours alike */
            sum += cost[i][c];
            prev = c;
        }
        tried++;
        if (ok && (best < 0 || sum < best))
            best = sum;
    }
    return best < 0 ? 0 : best;
}

int main(void)
{
    int cost[4][3] = {{7, 3, 8}, {6, 9, 2}, {5, 4, 10}, {3, 7, 6}};
    static int big[14][3];
    int i, c, k;
    k = paint_cost_brute(4, cost);
    printf("cheapest: %d, %ld colourings tried\n", k, tried);
    for (i = 0; i < 14; i++)
        for (c = 0; c < 3; c++)
            big[i][c] = (i * 7 + c * 5) % 11 + 1;
    k = paint_cost_brute(10, big);
    printf("10 houses: %d, %ld colourings tried\n", k, tried);
    k = paint_cost_brute(14, big);
    printf("14 houses: %d, %ld colourings tried\n", k, tried);
    return 0;
}
```

```text output-of="paint_cost_brute.c"
cheapest: 12, 81 colourings tried
10 houses: 34, 59049 colourings tried
14 houses: 44, 4782969 colourings tried
```

</details>

### The key observation {#lc256-idea}

Suppose we know, for each colour, the cheapest way to paint the first `i` houses when house `i` has that colour. House `i + 1` can then be done in three short sums. To paint it with colour `c`, the house before it must use one of the other two colours, so we take the cheaper of those two:

$$new[c] = cost[i+1][c] + \min\bigl(old[\text{other colour}_1],\ old[\text{other colour}_2]\bigr)$$

The state is therefore the position together with the colour of the last house painted. The base case is the first row, the prices of house 0. The cells are filled house by house, and the answer is the smallest value in the last row. A row reads only the row before it, so three numbers are enough and the whole table never has to be stored.

<Quiz id="q3" />

### The solution in C {#lc256-code}

The code keeps the old row in `prev` and builds the new row in `cur`. The two other colours of `c` are `(c + 1) % 3` and `(c + 2) % 3`: for colour 0 they are 1 and 2, for colour 1 they are 2 and 0, and for colour 2 they are 0 and 1. The remainder operation walks around the three colours as if they stood on a circle. The new row is kept apart from the old one, because computing `cur[1]` still needs all three old values, so overwriting `prev` in place would corrupt later cells. After each house the new row is copied back. The guard `n == 0` comes first, because otherwise `cost[0]` would be read when there is no house.

```c id="lc256-core"
int paint_cost(int n, int cost[][3])
{
    int prev[3], cur[3], i, c, other, best;

    if (n == 0)
        return 0;
    for (c = 0; c < 3; c++)
        prev[c] = cost[0][c];  /* one house: its own price */
    for (i = 1; i < n; i++) {
        for (c = 0; c < 3; c++) {
            other = prev[(c + 1) % 3];   /* cheaper of the other 2 */
            if (prev[(c + 2) % 3] < other)
                other = prev[(c + 2) % 3];
            cur[c] = cost[i][c] + other;
        }
        for (c = 0; c < 3; c++)
            prev[c] = cur[c];  /* only the last row is needed */
    }
    best = prev[0];
    for (c = 1; c < 3; c++)
        if (prev[c] < best)
            best = prev[c];
    return best;
}
```

<details><summary>Full program</summary>

```c title="paint_cost.c"
#include <stdio.h>

/* cost[i][c]: painting house i with colour c (0 red, 1 green,
   2 blue). Neighbours must differ. Returns the cheapest total. */
int paint_cost(int n, int cost[][3])
{
    int prev[3], cur[3], i, c, other, best;

    if (n == 0)
        return 0;
    for (c = 0; c < 3; c++)
        prev[c] = cost[0][c];  /* one house: its own price */
    for (i = 1; i < n; i++) {
        for (c = 0; c < 3; c++) {
            other = prev[(c + 1) % 3];   /* cheaper of the other 2 */
            if (prev[(c + 2) % 3] < other)
                other = prev[(c + 2) % 3];
            cur[c] = cost[i][c] + other;
        }
        for (c = 0; c < 3; c++)
            prev[c] = cur[c];  /* only the last row is needed */
    }
    best = prev[0];
    for (c = 1; c < 3; c++)
        if (prev[c] < best)
            best = prev[c];
    return best;
}

int main(void)
{
    int cost[4][3] = {{7, 3, 8}, {6, 9, 2}, {5, 4, 10}, {3, 7, 6}};
    printf("cheapest: %d\n", paint_cost(4, cost));
    return 0;
}
```

</details>

```text id="lc256-out" output-of="paint_cost.c"
cheapest: 12
```

<SeeLink src="verify/see/paint_cost.c" output="lc256-out" label="Step through this in See" />

### Trace on our example {#lc256-trace}

Each trace line is one row of the table. A cell such as `red 6+min(3,8)=9` reads as follows: the price of red for house 1 is 6, the old green is 3 and the old blue is 8, so the cheaper of the two allowed predecessors is 3 and the cell is 9.

Row 0 is the price list 7, 3, 8. For house 1 the cells are 9, 16 and 5: red costs 6 + min(3, 8) = 9, green costs 9 + min(8, 7) = 16 and blue costs 2 + min(7, 3) = 5. For house 2 the cells are 10, 9 and 19. For house 3 the cells are 12, 17 and 15, so the last row is 12, 17, 15 and the answer is its smallest value, 12.

The program does not print the colours, but they can be recovered by walking backwards. House 3 red is 12 = 3 + 9, and the 9 is house 2 green. House 2 green is 9 = 4 + 5, and the 5 is house 1 blue. House 1 blue is 5 = 2 + 3, and the 3 is house 0 green. The colours are green, blue, green, red, as in the example.

<details><summary>Trace of the run</summary>

```text id="lc256-trace" output-of="paint_cost_trace.c"
house 0: red 7, green 3, blue 8
house 1: red 6+min(3,8)=9, green 9+min(8,7)=16, blue 2+min(7,3)=5
house 2: red 5+min(16,5)=10, green 4+min(5,9)=9, blue 10+min(9,16)=19
house 3: red 3+min(9,19)=12, green 7+min(19,10)=17, blue 6+min(10,9)=15
last row 12 17 15, cheapest 12
answer: 12
```

</details>

### Cost and edge cases {#lc256-cost}

**Time.** There are `n - 1` rows after the first, each with three cells, and each cell takes a constant number of steps, so the time is $O(n)$.

**Space.** `prev` and `cur` hold three numbers each, so the extra space is $O(1)$.

**Edge cases.**
- No houses: the guard returns 0.
- One house: the loop over rows does not run, and the answer is the smallest price in its row. For the prices 5, 9, 2 it is 2.
- All prices equal: five houses at 4 each cost 5 x 4 = 20.
- Zero prices are valid prices. Three houses with all prices 0 cost 0.
- A cheap colour shared by two houses with a different cheap colour between them: with the rows 1000, 1, 1000 and 1, 1000, 1000 and 1000, 1, 1000 the best plan is green, red, green for 1 + 1 + 1 = 3.
- Overflow is not an issue in practice. With prices up to 1000 and 100000 houses the total stays below 100 million, which fits in an `int`.

> [!NOTE] Interview corner
> **What to say aloud.** The state is the cheapest total for the houses so far, given the colour of the last one. Painting house `i` with colour `c` forces the house before it to use one of the other two colours, so I add the cheaper of those two. Only the previous row matters, so three variables are enough: $O(n)$ time and $O(1)$ space.
>
> **Usual follow-ups.** With `k` colours, the new cell adds the minimum of the previous row except column `c`. Keeping the smallest and the second smallest value of the previous row gives $O(nk)$ in total. To print the colours, store the best previous colour for every cell or walk backwards as in the trace. For houses in a circle, where the last house touches the first, fix the colour of house 0 (three cases), run the same loop, and exclude that colour from the last row. A rule such as "at most two equal colours in a row" adds one more piece to the state.
>
> **Classic mistakes.** Taking the minimum over the whole previous row, which allows the same colour twice. Painting every house with its cheapest allowed colour: for the two houses with rows 1, 2, 100 and 1, 100, 100 the greedy plan takes red for 1 and then 100, a total of 101, while green 2 followed by red 1 costs 3. Updating the row in place. An off-by-one in `(c + 2) % 3`.

<Quiz id="q4" />

## What the two tables have in common {#pattern-close}

In both problems the answer for the whole input is built from answers for a shorter piece, and the brute force repeated those answers an exponential number of times. In the pass problem the state was a position in the list of days, and the extra information was carried by the jump: each pass lands on a different later position. In the painting problem the state was a position and a colour, and the colour rule decided which cells of the previous row could be used. The pass problem keeps a whole table because each cell may look up to 30 days ahead, and the painting problem keeps three numbers because each row looks one row back.

A question to try next: in the painting problem, how many colours of the previous row can a cell use if the rule is that no two houses within distance 2 may share a colour, and what does that do to the state?

<Quiz id="q5" />
