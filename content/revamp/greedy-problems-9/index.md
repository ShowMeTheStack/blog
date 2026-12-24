---
title: "Greedy, Round 2, 9: Cheapest Swaps to Equalise Baskets"
slug: "greedy-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two baskets of priced fruit must end up holding the same fruits, and a swap costs the cheaper of the two fruits. The chapter finds the least total cost by counting, sorting the fruits that must move and letting the cheapest fruit act as a courier."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 314
teaches: [lc2561-rearranging-fruits]
mentions: [greedy-choice-property, greedy-correctness, exchange-argument, activity-selection]
prerequisites: [greedy-algorithms, greedy-problems-8]
merged_from: []
---

A greedy algorithm takes the choice that looks best now and keeps it, and an [exchange argument](/greedy-algorithms#exchange-argument) shows that no better answer is lost by doing so: if an optimal answer disagrees with the greedy choice, swapping the two choices does not make it worse. The [previous chapter](/greedy-problems-8) turned a covering problem into a fewest-hops problem with one furthest-reach number.

This chapter has one problem, and it is a hard one. Two baskets of fruit have to be made equal by swapping fruits between them, and the price of a swap depends on which two fruits are swapped. Nothing in the statement mentions sorting, yet the solution counts, sorts and adds up the cheaper half of a list. The exchange argument does the work in two places: it decides which fruits pay, and it decides when paying a fruit's own price is a bad idea.

## Cheapest swaps to equalise 2 baskets {#lc2561}

Practise it on LeetCode: 2561. Rearranging Fruits.

There are two baskets with $n$ fruits each. Every fruit has a price, a whole number from 1 up to $10^9$, and $n$ can be as large as $10^5$. One swap takes one fruit out of the first basket and one fruit out of the second basket and exchanges them. The swap costs the cheaper of the two prices. We want both baskets to hold exactly the same fruits, meaning every price occurs equally often in both, in any order. The task is to find the least total cost, or to report $-1$ when no sequence of swaps can do it.

Our example has $n = 6$:

```text
basket 1: 8 3 2 8 3 8
basket 2: 5 10 8 2 10 5
```

One good plan has three swaps. Swap the 3 of the first basket with the 10 of the second basket, which costs 3. Next, the 8 of the first basket has to be exchanged for a 5 of the second basket, but doing that directly would cost 5. The cheapest fruit of all, the 2 in the first basket, can carry the swap instead: swap that 2 with the 5, which costs 2, and then swap the 8 with the 2 that now sits in the second basket, which costs 2 again. The 2 is back in the first basket. The total is $3 + 2 + 2 = 7$, and both baskets end up holding 2, 3, 5, 8, 8 and 10.

The second example, with the first basket holding 1 and 2 and the second basket holding 1 and 3, is impossible. The price 2 occurs only once in all four fruits, so no swap can put a 2 into both baskets, and the answer is $-1$.

### Brute force {#lc2561-brute}

A state of the problem is the set of fruits that the first basket holds, because the second basket holds the rest. A swap moves the state to a neighbouring state and costs the cheaper price of the two swapped fruits. The goal is any state in which every price is split evenly, so the answer is the cheapest path from the start state to a goal state, and Dijkstra's algorithm finds it. The program below stores a state as the count of every distinct price in the first basket, and it uses a small binary heap for the priority queue.

The number of states is at most $\binom{2n}{n}$, the ways to choose which $n$ of the $2n$ fruits sit in the first basket. For $n = 6$ that is 924. For $n = 50$ it already exceeds $10^{29}$, and every state has up to $n^2$ neighbours, one for each pair of fruits that could be swapped. The cost is exponential, so the program works only for baskets of about eight fruits. It does not use any property of the costs, which makes it useful as a reference for small cases.

<details><summary>Brute force program</summary>

```c title="rearrange_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Brute force: the cheapest way to make the baskets equal is a
   shortest path. A state is "which fruits basket 1 holds" (basket 2
   holds the rest), an edge is one swap costing the cheaper fruit.
   Dijkstra from the start state to the state where every value is
   split evenly. Only for small n (at most MAXB fruits a basket). */

#define MAXB 8
#define MAXV (2 * MAXB)
#define MAXS 20000
#define MAXH 800000

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static long hcost[MAXH];
static int hstate[MAXH], hn;

static void hpush(long c, int s)
{
    int i = hn++, p;
    while (i > 0) {
        p = (i - 1) / 2;
        if (hcost[p] <= c)
            break;
        hcost[i] = hcost[p];
        hstate[i] = hstate[p];
        i = p;
    }
    hcost[i] = c;
    hstate[i] = s;
}

static void hpop(long *c, int *s)
{
    long lc;
    int i = 0, ls, ch;
    *c = hcost[0];
    *s = hstate[0];
    hn--;
    lc = hcost[hn];
    ls = hstate[hn];
    for (;;) {
        ch = 2 * i + 1;
        if (ch >= hn)
            break;
        if (ch + 1 < hn && hcost[ch + 1] < hcost[ch])
            ch++;
        if (hcost[ch] >= lc)
            break;
        hcost[i] = hcost[ch];
        hstate[i] = hstate[ch];
        i = ch;
    }
    hcost[i] = lc;
    hstate[i] = ls;
}

long rearrange_brute(const int b1[], const int b2[], int n)
{
    static long dist[MAXS];
    static int done[MAXS];
    int all[2 * MAXB], vals[MAXV], tot[MAXV], radix[MAXV], cnt[MAXV];
    int m = 0, i, v, u, s, start = 0, goal = 0, nstates = 1, t;
    long c, c2;
    if (n == 0)
        return 0;
    for (i = 0; i < n; i++) {
        all[i] = b1[i];
        all[n + i] = b2[i];
    }
    qsort(all, (size_t)(2 * n), sizeof all[0], cmp_int);
    for (i = 0; i < 2 * n; i++) {       /* distinct values and their totals */
        if (m == 0 || vals[m - 1] != all[i]) {
            vals[m] = all[i];
            tot[m] = 0;
            m++;
        }
        tot[m - 1]++;
    }
    for (v = 0; v < m; v++) {
        if (tot[v] % 2 == 1)
            return -1;                  /* an odd total can never be split */
        radix[v] = nstates;
        nstates *= tot[v] + 1;
        goal += (tot[v] / 2) * radix[v];
    }
    for (v = 0; v < m; v++) {           /* the start: how many of each value basket 1 has */
        t = 0;
        for (i = 0; i < n; i++)
            t += b1[i] == vals[v];
        start += t * radix[v];
    }
    for (s = 0; s < nstates; s++) {
        dist[s] = -1;
        done[s] = 0;
    }
    hn = 0;
    dist[start] = 0;
    hpush(0, start);
    while (hn > 0) {
        hpop(&c, &s);
        if (done[s])
            continue;
        done[s] = 1;
        if (s == goal)
            return c;
        t = s;
        for (v = 0; v < m; v++) {       /* decode the counts of basket 1 */
            cnt[v] = t % (tot[v] + 1);
            t /= tot[v] + 1;
        }
        for (v = 0; v < m; v++) {       /* give a v from basket 1, take a u from basket 2 */
            if (cnt[v] == 0)
                continue;
            for (u = 0; u < m; u++) {
                if (u == v || tot[u] - cnt[u] == 0)
                    continue;
                i = s - radix[v] + radix[u];
                c2 = c + (vals[v] < vals[u] ? vals[v] : vals[u]);
                if (dist[i] < 0 || c2 < dist[i]) {
                    dist[i] = c2;
                    hpush(c2, i);
                }
            }
        }
    }
    return -1;
}

int main(void)
{
    int b1[] = {8, 3, 2, 8, 3, 8};
    int b2[] = {5, 10, 8, 2, 10, 5};
    long c = rearrange_brute(b1, b2, 6);
    if (c < 0)
        printf("impossible\n");
    else
        printf("minimum cost %ld\n", c);
    return 0;
}
```

```text output-of="rearrange_brute.c"
minimum cost 7
```

</details>

### The key observation {#lc2561-idea}

The reasoning goes in four steps, and each one is a sentence that can be said aloud in an interview.

1. **Count each price over both baskets.** The final baskets hold every price equally often, so the total number of fruits with a given price must be even. If some price has an odd total, the answer is $-1$. This test uses the two baskets together. In the second example, the first basket holds one 2 and the second basket holds none, so the total is 1.
2. **Only the surplus half moves.** Suppose a price occurs $p$ times in the first basket and $q$ times in the second basket. In the end each basket holds $(p + q)/2$ copies, so the first basket must give away $(p - q)/2$ copies when that number is positive, and the second basket gives away $(q - p)/2$ copies when the sign is the other way. We call the fruits that have to leave their basket the movers. The movers of the first basket and the movers of the second basket are equally many, say $m$ each, because the baskets have the same size. In total there are $2m$ movers.
3. **Pair cheap with dear, and the cheaper half pays.** Every swap exchanges one mover of each basket, so at least $m$ swaps are needed, and each swap pays only its cheaper fruit. The $m$ fruits that pay are $m$ different movers, so the total cost is at least the sum of the $m$ cheapest movers. This bound can be reached. List the movers of the first basket in rising order and the movers of the second basket in falling order, and swap them position by position. Let $t$ be the $m$-th smallest price among all movers. If $p$ of the movers of the first basket are at most $t$, then exactly $m - p$ of the movers of the second basket are at most $t$. In the paired lists the first $p$ pairs have a small fruit on the first basket side, and the remaining $m - p$ pairs have a small fruit on the second basket side. Every pair therefore contains exactly one of the $m$ cheapest movers, and that one is the cheaper of the pair.
4. **The cheapest fruit can act as a courier.** Let $mn$ be the cheapest price in either basket. A mover that costs more than $2 \cdot mn$ need not pay its own price. Swap the cheapest fruit with the mover's partner, which costs $mn$, and then swap the cheapest fruit with the mover, which costs $mn$ again. After two swaps both movers have changed basket and the courier is back in its original basket. So each payer pays at most $2 \cdot mn$, and the amount is the smaller of its own price and $2 \cdot mn$. No other plan does better, because every swap costs at least $mn$ and a swap cheaper than a payer's own price needs a partner cheaper than that payer.

The answer is therefore the sum, over the $m$ cheapest movers, of $\min(\text{price}, 2 \cdot mn)$. There are at most $n / 2$ swaps, that is $5 \cdot 10^4$ of them for $n = 10^5$, and a single payment can be $10^9$, so the total does not fit in an `int`. The sum is kept in a `long`, and so is the value $2 \cdot mn$, which alone can reach $2 \cdot 10^9$.

<Quiz id="q1" />

### The solution in C {#lc2561-code}

The function has three parts, and the code is shown in three consecutive blocks. The first block copies both baskets into the arrays `a` and `b` and sorts them. The sorted copies let one walk over both lists see all copies of a price together, and the original baskets stay untouched. An empty basket returns 0 straight away.

```c id="lc2561-core"
/* Two baskets of n fruits each, every fruit has a cost.
   One swap exchanges a fruit of basket 1 with a fruit of
   basket 2 and costs the cheaper of the two. Returns the
   least total cost that makes both baskets hold exactly
   the same fruits, or -1 when that is impossible. */
long rearrange(const int b1[], const int b2[], int n)
{
    static int a[MAXN], b[MAXN], mv[2 * MAXN];
    int i = 0, j = 0, k = 0, v, c1, c2, d, mn;
    long cost = 0, cap;
    if (n == 0)
        return 0;
    memcpy(a, b1, sizeof(int) * (size_t)n);
    memcpy(b, b2, sizeof(int) * (size_t)n);
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    qsort(b, (size_t)n, sizeof b[0], cmp_int);
```

The second block is the walk. Each round picks the smaller of the two current prices, `a[i]` and `b[j]`, as the price `v` to handle, and it counts the copies of `v` in each list: `c1` in the first basket and `c2` in the second basket, advancing `i` and `j` past them. If `c1 + c2` is odd, the function returns $-1$ at once, which is step 1. Otherwise `d` is $|c1 - c2| / 2$, the number of movers of this price, and the innermost loop appends `d` copies of `v` to the list `mv`. A price that occurs in only one basket works with the same code, because the other count is zero. The pointers `i` and `j` only move forward, so the walk takes at most $2n$ steps.

```c id="lc2561-core-2"
    while (i < n || j < n) {
        if (j == n || (i < n && a[i] < b[j]))
            v = a[i];
        else
            v = b[j];
        c1 = 0;
        c2 = 0;
        while (i < n && a[i] == v) {
            i++;
            c1++;
        }
        while (j < n && b[j] == v) {
            j++;
            c2++;
        }
        if ((c1 + c2) % 2 == 1)
            return -1;
        d = (c1 - c2) / 2;
        if (d < 0)
            d = -d;
        while (d-- > 0)
            mv[k++] = v;
    }
```

The third block sorts the movers and adds up the cheaper half. The list `mv` holds the movers of both baskets, so its length `k` is $2m$ and the number of swaps is `k / 2`. The cheapest fruit overall is the smaller of `a[0]` and `b[0]`, since both lists are sorted, and `cap` is twice that price, computed as a `long` by writing `2L`. Each of the `k / 2` cheapest movers pays the smaller of its price and `cap`.

```c id="lc2561-core-3"
    qsort(mv, (size_t)k, sizeof mv[0], cmp_int);
    mn = a[0] < b[0] ? a[0] : b[0];
    cap = 2L * mn;
    for (i = 0; i < k / 2; i++)
        cost += mv[i] < cap ? mv[i] : cap;
    return cost;
}
```

<details><summary>Full program</summary>

```c title="rearrange.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 100000

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Two baskets of n fruits each, every fruit has a cost.
   One swap exchanges a fruit of basket 1 with a fruit of
   basket 2 and costs the cheaper of the two. Returns the
   least total cost that makes both baskets hold exactly
   the same fruits, or -1 when that is impossible. */
long rearrange(const int b1[], const int b2[], int n)
{
    static int a[MAXN], b[MAXN], mv[2 * MAXN];
    int i = 0, j = 0, k = 0, v, c1, c2, d, mn;
    long cost = 0, cap;
    if (n == 0)
        return 0;
    memcpy(a, b1, sizeof(int) * (size_t)n);
    memcpy(b, b2, sizeof(int) * (size_t)n);
    qsort(a, (size_t)n, sizeof a[0], cmp_int);
    qsort(b, (size_t)n, sizeof b[0], cmp_int);
    while (i < n || j < n) {
        if (j == n || (i < n && a[i] < b[j]))
            v = a[i];
        else
            v = b[j];
        c1 = 0;
        c2 = 0;
        while (i < n && a[i] == v) {
            i++;
            c1++;
        }
        while (j < n && b[j] == v) {
            j++;
            c2++;
        }
        if ((c1 + c2) % 2 == 1)
            return -1;
        d = (c1 - c2) / 2;
        if (d < 0)
            d = -d;
        while (d-- > 0)
            mv[k++] = v;
    }
    qsort(mv, (size_t)k, sizeof mv[0], cmp_int);
    mn = a[0] < b[0] ? a[0] : b[0];
    cap = 2L * mn;
    for (i = 0; i < k / 2; i++)
        cost += mv[i] < cap ? mv[i] : cap;
    return cost;
}

int main(void)
{
    int b1[] = {8, 3, 2, 8, 3, 8};
    int b2[] = {5, 10, 8, 2, 10, 5};
    long c = rearrange(b1, b2, 6);
    if (c < 0)
        printf("impossible\n");
    else
        printf("minimum cost %ld\n", c);
    return 0;
}
```

</details>

```text id="lc2561-out" output-of="rearrange.c"
minimum cost 7
```

<Quiz id="q2" />

### Trace on our example {#lc2561-trace}

The trace follows the function on our example, and its steps correspond to the blocks above.

Step 1 sorts the baskets and gives `a` = 2, 3, 3, 8, 8, 8 and `b` = 2, 5, 5, 8, 10, 10.

Step 2 walks the two lists. The price 2 occurs once in each, so `d` is 0 and nothing moves. The price 3 occurs twice in the first basket and not in the second basket, so `d` is 1, and one 3 has to leave the first basket. The price 5 occurs twice in the second basket, which sends one 5 away from the second basket. The price 8 occurs 3 times in the first basket and once in the second basket, so $(3 - 1)/2 = 1$ copy of 8 leaves the first basket. The price 10 occurs twice in the second basket, so one 10 leaves the second basket. The movers are 3, 5, 8 and 10, so $k = 4$ and there are $k/2 = 2$ swaps. The movers come out of the walk already in rising order, because the walk handles the prices in rising order, and the sort in step 3 leaves them unchanged.

Step 4 finds $mn = 2$ and $cap = 4$. Step 5 adds up the cheaper half. The mover 3 is below the cap and pays 3 with a direct swap. The mover 5 is above the cap, so it pays 4, the cost of two swaps through the 2. The total is $3 + 4 = 7$, which matches the output of the program.

The last lines of the trace show the pairing from step 3 of the key observation. The movers of the first basket are 3 and 8 in rising order, and the movers of the second basket are 10 and 5 in falling order. Swapping 3 with 10 pays the cheaper price, 3. Swapping 8 with 5 would pay 5, but the courier does it for 4. The cheaper fruit of each pair is one of the two cheapest movers, 3 and 5, as the argument promised.

<details><summary>Trace of the run</summary>

```text id="lc2561-trace" output-of="rearrange_trace.c"
basket 1: [8 3 2 8 3 8]
basket 2: [5 10 8 2 10 5]
step 1, sort both baskets
  a = [2 3 3 8 8 8]
  b = [2 5 5 8 10 10]
step 2, walk both sorted lists value by value (i, j, c1, c2, d)
  value 2: c1 = 1, c2 = 1, i = 1, j = 1, d = 0: already balanced, k = 0
  value 3: c1 = 2, c2 = 0, i = 3, j = 1, d = 1: 1 of them must leave basket 1, k = 1
  value 5: c1 = 0, c2 = 2, i = 3, j = 3, d = -1: 1 of them must leave basket 2, k = 2
  value 8: c1 = 3, c2 = 1, i = 6, j = 4, d = 1: 1 of them must leave basket 1, k = 3
  value 10: c1 = 0, c2 = 2, i = 6, j = 6, d = -1: 1 of them must leave basket 2, k = 4
  mv = [3 5 8 10]
step 3, sort the movers, k = 4, so k / 2 = 2 swaps
  mv = [3 5 8 10]
step 4, mn = 2 (cheapest fruit of all), cap = 2 * mn = 4
step 5, the cheaper half pays, each at most cap
  mv[0] = 3: pay 3 (direct swap), cost = 3
  mv[1] = 5: pay 4 (2 swaps through the cheapest fruit), cost = 7
return 7
the pairing picture (cheapest leaver of one basket with the dearest of the other)
  leave basket 1, rising:  [3 8]
  leave basket 2, falling: [10 5]
  swap 3 with 10: the cheaper is 3, pay 3
  swap 8 with 5: the cheaper is 5, but 2 swaps through 2 pay 4
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc2561-cost}

**Time.** The two sorts of the baskets cost $O(n \log n)$ each. The walk moves `i` and `j` forward only, so it takes $O(n)$ steps in total, and the innermost loop adds one element to `mv` per step, so it is also part of that bound. Every mover is a surplus fruit, so `mv` has at most $n$ entries, and its sort costs $O(n \log n)$. The final loop is $O(n)$. The total is $O(n \log n)$, which is about 1.7 million comparisons for $n = 10^5$, compared with the exponential cost of the brute force.

**Space.** The function keeps the sorted copies `a` and `b` and the movers `mv`, which is $O(n)$ extra memory.

**Edge cases.**

- $n = 0$: both baskets are empty and the cost is 0, which the first test in the function handles. Without that test `a[0]` would be read from an empty array.
- Baskets that already hold the same fruits in a different order, such as 2, 7 and 7, 2, give no movers and cost 0.
- An odd total for some price gives $-1$. One fruit in each basket with different prices is the smallest example, and so are 1, 2 against 1, 3.
- The courier: with baskets 1, 100, 100 and 1, 50, 50 the movers are 50 and 100, there is one swap, $mn = 1$, and the swap costs $\min(50, 2) = 2$. Paying the cheaper fruit directly would cost 50.
- The cheapest fruit is itself a mover: with baskets 6, 1, 1 and 6, 6, 6 the movers are 1 and 6, and the single swap costs $\min(1, 2) = 1$. The courier rule never charges more than the fruit's own price.
- All fruits equal inside each basket: with six 9s in the first basket and six 8s in the second basket, the price 9 has 3 movers and so has the price 8. The 6 movers give 3 swaps, and the cheaper half is three 8s, so the cost is 24.
- Large prices: six fruits of $10^9$ against six of $9 \cdot 10^8$ give 3 swaps of $9 \cdot 10^8$ each, which is 2700000000 in total. This does not fit in an `int`, which is why the function returns a `long`.

> [!NOTE] Interview corner
> **What to say aloud.** First I count each price over both baskets, and an odd total for any price means the answer is $-1$. For each price only the surplus half has to move, so I collect those movers from both baskets. In a swap only the cheaper fruit pays, so I pair cheap movers with dear movers and exactly the cheaper half of the movers pays. Nobody has to pay more than twice the cheapest fruit, because that fruit can carry a swap in two trips. So I sort, count and add: $O(n \log n)$.
>
> **Follow-ups.**
> - Why is the sum of the cheapest half a lower bound? There are at least $m$ swaps, and each one pays one fruit, so $m$ different movers pay.
> - What if the cheapest fruit is itself a mover? It pays $\min(mn, 2 \cdot mn) = mn$, which is its own price, and the courier trick still works for the others because the courier always comes home.
> - Can the sort be avoided? Count the prices in a hash table and select the $m$ smallest movers in $O(n)$ expected time, or use counting when the prices are small.
> - What if a swap cost the sum of the two prices? Every pairing then costs the sum of all movers, so there is no choice left and the courier trick is useless.
>
> **Classic mistakes.**
> - Paying the cheaper price of every swap without the courier cap. The baskets 1, 100, 100 and 1, 50, 50 would give 50 instead of 2.
> - Using $p - q$ movers instead of half of it.
> - Summing all the movers instead of the cheaper half.
> - Testing for an odd count in each basket separately instead of over both baskets.
> - Overflowing an `int` with the cost or with $2 \cdot mn$.
> - Sorting only one basket, or trying all pairings in $O(n^2)$.

<Quiz id="q4" />

## Counting first, then choosing {#closing}

The problem looks as if it needs a search over swap sequences, and the brute force confirms how expensive that is. Counting removes most of the choice: the totals decide whether the task is possible, and the surplus halves decide which fruits move. What remains is a choice of who pays, and an exchange argument settles it with a sorted list. The cheaper half of the movers pays, and nobody pays more than twice the cheapest fruit.

To practise, work out by hand the answer for the first basket holding 4, 4, 9, 9 and the second basket holding 4, 9, 9, 9, if it is possible at all, and then for the first basket holding 5, 5, 8, 9 and the second basket holding 8, 9, 3, 3. Check each total price count first, then list the movers, and decide which of them pay their own price and which pay $2 \cdot mn$.

<Quiz id="q5" />
