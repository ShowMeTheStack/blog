---
title: "DP One Dimension 2: Robbing Houses in a Row and Robbing Houses in a Circle"
slug: "dp-one-dimension-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two interview problems on choosing non-adjacent values: the largest loot from a row of houses, and the same task when the houses stand in a circle."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 158
teaches: [lc198-house-robber, lc213-house-robber-ii]
mentions: [house-robber]
prerequisites: [dynamic-programming, dp-one-dimension-problems-1]
merged_from: []
---

A one-dimensional dynamic programming problem has a state that is a single index, and the answer for index $i$ is built from the answers for a few earlier indices. The [dynamic programming chapter](/dynamic-programming#house-robber) introduced the house robber that way: define the best total up to house $i$, write the recurrence, fix the base case, and fill the table from left to right. The [previous problem chapter](/dp-one-dimension-problems-1) applied the same four steps to stairs and Fibonacci numbers.

This chapter treats the house robber as an interview question, with the reasoning an interviewer wants to hear. Then it changes the street into a circle, which adds one rule and needs one extra idea.

## Loot without touching neighbours {#lc198}

Practise it on LeetCode: 198. House Robber.

A street has $n$ houses in a row. House $i$ holds $a[i]$ rupees, and every amount is zero or more. A thief may empty any houses, with one restriction: two neighbouring houses cannot both be emptied. The task is to find the largest total the thief can collect.

Take the street $a = 2, 7, 9, 3, 1$. The best choice is houses 0, 2 and 4, which give $2 + 9 + 1 = 12$. Two simple ideas fail on small streets. Always taking the richest house still available fails on $4, 5, 4$: it takes the 5 and then both neighbours are blocked, for a total of 5, while the two outer houses give 8. Taking every second house fails on $2, 1, 1, 2$: the two choices of every second house give 3, while the two outer houses give 4. The answer needs a method that compares choices instead of following a fixed pattern.

### Brute force {#lc198-brute}

Every set of houses can be written as an $n$-bit mask, where bit $i$ says whether house $i$ is emptied. The program below walks through all masks, rejects a mask that contains two neighbouring bits, adds up the amounts of each legal mask and keeps the best sum.

There are $2^n$ masks and each one takes about $n$ steps to check, so the running time is $O(2^n \cdot n)$. The program prints how many sets it must try for 5, 10, 15 and 20 houses. At 20 houses there are already more than a million sets, and a street of 100 houses would need $2^{100}$ of them, which no computer can finish.

<details><summary>Brute force program</summary>

```c title="loot_brute.c"
#include <stdio.h>

/* try every set of houses (n <= 20), keep the best legal one */
int loot_brute(const int a[], int n)
{
    int mask, i, sum, ok, best = 0;

    for (mask = 0; mask < (1 << n); mask++) {
        ok = 1;
        sum = 0;
        for (i = 0; i < n; i++)
            if (mask & (1 << i)) {
                sum += a[i];
                if (i + 1 < n && (mask & (1 << (i + 1))))
                    ok = 0;
            }
        if (ok && sum > best)
            best = sum;
    }
    return best;
}

int main(void)
{
    int a[] = {2, 7, 9, 3, 1};
    int n;

    for (n = 5; n <= 20; n += 5)
        printf("%d houses: %lu sets to try\n", n,
               (unsigned long)1 << n);
    printf("loot_brute = %d\n", loot_brute(a, 5));
    return 0;
}
```

```text output-of="loot_brute.c"
5 houses: 32 sets to try
10 houses: 1024 sets to try
15 houses: 32768 sets to try
20 houses: 1048576 sets to try
loot_brute = 12
```

</details>

### The key observation {#lc198-idea}

Look only at the last house of a street and ask whether the thief empties it.

- If the thief takes the last house, the house next to it must be skipped. The rest of the plan is then a best plan for the houses before that neighbour, plus $a[\text{last}]$.
- If the thief skips the last house, the rest of the plan is a best plan for all the earlier houses.

The best total for the street is the larger of these two. Writing $f(i)$ for the best total using only houses $0$ to $i$, this reads

$$f(i) = \max\bigl(f(i-1),\; f(i-2) + a[i]\bigr).$$

Two properties of the problem make this valid. Each choice leaves a smaller street of the same kind, so the problem has optimal substructure. And the same smaller streets are asked for again by different choices, which is why a table or two saved values pay off. With no houses the best total is 0, and a street of one house gives $a[0]$. If $f$ of a negative index is taken as 0, a single formula covers both cases.

The formula reads only $f(i-1)$ and $f(i-2)$. So the table can be replaced by two variables that move along the street.

### The solution in C {#lc198-code}

In the function below, `prev1` holds $f(i-1)$ and `prev2` holds $f(i-2)$, and both start at 0, the value for an empty street. In each round `now` first receives the value for taking house $i$, which is `prev2 + a[i]`. If skipping the house is better, that is, if `prev1` is larger, `now` is replaced by `prev1`. The last two lines slide the window forward: the old `prev1` becomes `prev2` and `now` becomes `prev1`. After the loop, `prev1` holds the answer for the whole street.

```c title="loot.c"
#include <stdio.h>

/* best total from a[0..n-1], never two neighbours */
int loot(const int a[], int n)
{
    int prev2 = 0, prev1 = 0, now, i;
    /* prev2: best to house i-2, prev1: to i-1 */

    for (i = 0; i < n; i++) {
        now = prev2 + a[i];      /* take house i */
        if (prev1 > now)
            now = prev1;         /* or skip it */
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

int main(void)
{
    int a[] = {2, 7, 9, 3, 1};

    printf("loot = %d\n", loot(a, 5));
    return 0;
}
```

```text id="lc198-out" output-of="loot.c"
loot = 12
```

<SeeLink src="verify/see/loot.c" output="lc198-out" label="Step through this in See" />

### Trace on our example {#lc198-trace}

The trace shows the two variables and both options in every round, for the street $2, 7, 9, 3, 1$.

1. At house 0, taking gives $0 + 2 = 2$ and skipping gives 0, so the best is 2.
2. At house 1, taking gives $0 + 7 = 7$ and skipping gives 2. The 7 wins, because house 0 is a neighbour and cannot be added.
3. At house 2, taking gives $2 + 9 = 11$ (the best before house 1 is 2) and skipping gives 7, so the best is 11.
4. At house 3, taking gives $7 + 3 = 10$ and skipping gives 11. Skipping wins and the value stays at 11.
5. At house 4, taking gives $11 + 1 = 12$ and skipping gives 11. The best total is 12.

Following the winning choices backwards, house 4 was taken, so house 3 was skipped, and the 11 before it came from taking house 2 on top of the 2 from house 0. The robbed houses are 0, 2 and 4.

<details><summary>Trace of the run</summary>

```text id="lc198-trace" output-of="loot_trace.c"
start: prev2=0 prev1=0
i=0 a[i]=2: take=prev2+a[i]=0+2=2 skip=prev1=0 now=2  then prev2=0 prev1=2
i=1 a[i]=7: take=prev2+a[i]=0+7=7 skip=prev1=2 now=7  then prev2=2 prev1=7
i=2 a[i]=9: take=prev2+a[i]=2+9=11 skip=prev1=7 now=11  then prev2=7 prev1=11
i=3 a[i]=3: take=prev2+a[i]=7+3=10 skip=prev1=11 now=11  then prev2=11 prev1=11
i=4 a[i]=1: take=prev2+a[i]=11+1=12 skip=prev1=11 now=12  then prev2=11 prev1=12
answer: 12
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc198-cost}

The loop runs once for each of the $n$ houses and does a constant amount of work in each round: one addition, one comparison and two assignments. The time is $O(n)$. The function keeps three integers whatever $n$ is, so the extra space is $O(1)$. For 20 houses that is about 20 rounds, against more than a million sets for the brute force.

The edge cases follow from the formula.

- With no houses the loop does not run and the function returns 0.
- With one house, round 0 gives `now = 0 + a[0]`, so the answer is $a[0]$.
- With two houses the answer is the larger of the two amounts, because they are neighbours.
- With all amounts equal to 4 on four houses, the answer is 8, that is, every second house.
- On $9, 1, 1, 9$ the two ends are far enough apart, so the answer is 18.
- Amounts are zero or more, so taking a house never lowers a total. If amounts could be negative, the answer would still be correct as written, because the comparison with `prev1` allows skipping any house and the sums start at 0, which stands for taking nothing.
- Totals grow at most by the sum of all amounts, so overflow is a concern only when that sum can exceed the range of `int`.

> [!NOTE] Interview corner
> **What to say aloud.** "For the last house I either take it, and then I add its value to the best for the houses up to two before it, or I skip it, and then I use the best for the houses up to one before it. That recurrence needs only the previous two values, so I keep two variables. The time is linear and the space is constant."
>
> **Usual follow-ups.** Which houses were robbed? Keep the whole table instead of two variables and walk back from the end, taking house $i$ whenever $f(i)$ differs from $f(i-1)$. What if the thief must also leave a gap of two houses? Look back three places instead of two. What if some amounts are negative? Starting from 0 and taking the maximum already lets the thief take nothing.
>
> **Classic mistakes.** Choosing greedily by the largest amount. Reading `a[i - 2]` for $i < 2$ instead of starting the two variables at 0. Updating `prev2` after `prev1`, which loses the old value. Forgetting the empty street.

<Quiz id="q2" />

## Loot in a circle of houses {#lc213}

Practise it on LeetCode: 213. House Robber II.

The same thief now visits a street that closes into a circle, so house $n-1$ is next to house 0 as well. Amounts are zero or more, no two neighbouring houses may both be emptied, and the task is the largest total.

Take $a = 6, 2, 5, 3, 7$. If the five houses were in a row, the best choice would be houses 0, 2 and 4, with $6 + 5 + 7 = 18$. In the circle, house 4 is next to house 0, so that choice is illegal. The best legal choice is houses 2 and 4, with $5 + 7 = 12$. Pause here and think about why the row answer is wrong for the circle and how it can be repaired.

### Brute force {#lc213-brute}

The brute force is the previous one with a single change. House $i$ and house `(i + 1) % n` are neighbours, and the remainder operation makes house $n-1$ wrap around to house 0. A street of one house is answered directly, since that house has no other neighbour. The cost is the same $O(2^n \cdot n)$, and the printed counts are the same as before.

<details><summary>Brute force program</summary>

```c title="loot_circle_brute.c"
#include <stdio.h>

/* try every set of houses (n <= 20); in a circle house i and
   house (i + 1) % n are neighbours */
int loot_circle_brute(const int a[], int n)
{
    int mask, i, sum, ok, best = 0;

    if (n == 1)
        return a[0];
    for (mask = 0; mask < (1 << n); mask++) {
        ok = 1;
        sum = 0;
        for (i = 0; i < n; i++)
            if (mask & (1 << i)) {
                sum += a[i];
                if (mask & (1 << ((i + 1) % n)))
                    ok = 0;
            }
        if (ok && sum > best)
            best = sum;
    }
    return best;
}

int main(void)
{
    int a[] = {6, 2, 5, 3, 7};
    int n;

    for (n = 5; n <= 20; n += 5)
        printf("%d houses: %lu sets to try\n", n,
               (unsigned long)1 << n);
    printf("loot_circle_brute = %d\n", loot_circle_brute(a, 5));
    return 0;
}
```

```text output-of="loot_circle_brute.c"
5 houses: 32 sets to try
10 houses: 1024 sets to try
15 houses: 32768 sets to try
20 houses: 1048576 sets to try
loot_circle_brute = 12
```

</details>

### The key observation {#lc213-idea}

The only new rule is that house 0 and house $n-1$ cannot both be emptied. So every legal plan leaves out at least one of them, and there are two kinds of plans.

- Plans that leave out the last house. They are exactly the legal plans for the row of houses $0$ to $n-2$.
- Plans that leave out the first house. They are exactly the legal plans for the row of houses $1$ to $n-1$.

A plan that leaves out both ends belongs to both groups, which does no harm, since the answer is a maximum. Inside each row the circle rule can no longer be broken, because the two ends are never present together. So the answer is the larger of two row answers, and the recurrence and the two variables stay as they were.

One case needs separate handling. With a single house, both rows would be empty and give 0, but the correct answer is the amount in that house. With no houses the answer is 0.

<Quiz id="q3" />

### The solution in C {#lc213-code}

The function `loot_circle` shown first answers the two special cases and then calls the row function twice. The call `loot_row(a, n - 1)` covers houses $0$ to $n-2$. The call `loot_row(a + 1, n - 1)` covers houses $1$ to $n-1$: the expression `a + 1` is the address of `a[1]`, so `loot_row` sees the street from house 1 onwards as an array of $n-1$ houses. The larger of the two results is returned. The full program below it adds `loot_row`, which is the loop of the previous problem under a new name.

```c id="lc213-core"
/* houses in a circle: house 0 and house n-1 are neighbours */
int loot_circle(const int a[], int n)
{
    int skip_last, skip_first;

    if (n == 0)
        return 0;
    if (n == 1)
        return a[0];
    skip_last = loot_row(a, n - 1);   /* 0..n-2 */
    skip_first = loot_row(a + 1, n - 1); /* 1..n-1 */
    if (skip_last > skip_first)
        return skip_last;
    return skip_first;
}
```

<details><summary>Full program</summary>

```c title="loot_circle.c"
#include <stdio.h>

/* best total from the row a[0..n-1], never two neighbours */
int loot_row(const int a[], int n)
{
    int prev2 = 0, prev1 = 0, now, i;

    for (i = 0; i < n; i++) {
        now = prev2 + a[i];      /* take house i */
        if (prev1 > now)
            now = prev1;         /* or skip it */
        prev2 = prev1;
        prev1 = now;
    }
    return prev1;
}

/* houses in a circle: house 0 and house n-1 are neighbours */
int loot_circle(const int a[], int n)
{
    int skip_last, skip_first;

    if (n == 0)
        return 0;
    if (n == 1)
        return a[0];
    skip_last = loot_row(a, n - 1);   /* 0..n-2 */
    skip_first = loot_row(a + 1, n - 1); /* 1..n-1 */
    if (skip_last > skip_first)
        return skip_last;
    return skip_first;
}

int main(void)
{
    int a[] = {6, 2, 5, 3, 7};

    printf("row    = %d\n", loot_row(a, 5));
    printf("circle = %d\n", loot_circle(a, 5));
    return 0;
}
```

</details>

```text id="lc213-out" output-of="loot_circle.c"
row    = 18
circle = 12
```

<SeeLink src="verify/see/loot_circle.c" output="lc213-out" label="Step through this in See" />

### Trace on our example {#lc213-trace}

The program prints 18 for the row and 12 for the circle, which are the two answers discussed at the start. The trace below follows the two row runs that make up the circle answer.

1. The row without the last house is $6, 2, 5, 3$. House 0 gives 6. At house 1, taking gives $0 + 2 = 2$ and skipping gives 6, so the value stays 6. At house 2, taking gives $6 + 5 = 11$, which beats 6. At house 3, taking gives $6 + 3 = 9$ and skipping gives 11, so the value stays 11. This run gives 11.
2. The row without the first house is $2, 5, 3, 7$. House 0 gives 2, and house 1 gives 5 because $0 + 5$ beats 2. At house 2, taking gives $2 + 3 = 5$ and skipping gives 5, a tie. At house 3, taking gives $5 + 7 = 12$ and skipping gives 5. This run gives 12.
3. The larger of 11 and 12 is 12, which matches the brute force. It comes from houses 2 and 4, the 5 and the 7.

<details><summary>Trace of the run</summary>

```text id="lc213-trace" output-of="loot_circle_trace.c"
skip the last house, row: 6 2 5 3
i=0 a[i]=6: take=0+6=6 skip=0 now=6  then prev2=0 prev1=6
i=1 a[i]=2: take=0+2=2 skip=6 now=6  then prev2=6 prev1=6
i=2 a[i]=5: take=6+5=11 skip=6 now=11  then prev2=6 prev1=11
i=3 a[i]=3: take=6+3=9 skip=11 now=11  then prev2=11 prev1=11
skip_last = 11
skip the first house, row: 2 5 3 7
i=0 a[i]=2: take=0+2=2 skip=0 now=2  then prev2=0 prev1=2
i=1 a[i]=5: take=0+5=5 skip=2 now=5  then prev2=2 prev1=5
i=2 a[i]=3: take=2+3=5 skip=5 now=5  then prev2=5 prev1=5
i=3 a[i]=7: take=5+7=12 skip=5 now=12  then prev2=5 prev1=12
skip_first = 12
answer: 12
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc213-cost}

The function makes two passes over $n-1$ houses, each with constant work per house, so it takes $2(n-1)$ steps. That is $O(n)$ time, since a constant factor of two does not change the order. The memory is the two variables of each pass and the two results, which is $O(1)$. For 20 houses the work is $2 \cdot 19 = 38$ steps, against more than a million sets for the brute force.

The edge cases are these.

- With no houses the answer is 0. With one house the answer is its amount, which is the special case above.
- With two houses, such as $4, 9$, the two are neighbours in both directions, so the answer is 9, the larger one.
- With three houses in a circle every pair is a pair of neighbours, so the answer is the single largest amount. For $2, 3, 2$ that is 3.
- With five equal houses of 4, only two houses can be emptied in a circle, so the answer is 8. A row of five would allow three houses.
- On $9, 1, 1, 9$ a row gives 18, but the two 9s touch in a circle, so the answer is 10.
- On the earlier street $2, 7, 9, 3, 1$ the row answer 12 drops to 11, because houses 0 and 4 now touch.
- The circle answer never exceeds the row answer, since every legal circle plan is also a legal row plan.

> [!NOTE] Interview corner
> **What to say aloud.** "The circle adds one rule: house 0 and house $n-1$ cannot both be taken. Any legal plan skips at least one of them. So I solve the row problem twice, once without the last house and once without the first, and return the larger answer. It is still linear time and constant space, and a single house is a special case."
>
> **Usual follow-ups.** Which houses were robbed? Keep the table of the winning run and walk back. Can it be done in one pass? Yes, with extra variables that record whether house 0 was taken, at the same cost. What if the houses form a tree? The same take-or-skip idea works with a pair of values for each subtree. Why not take the row answer and remove the smaller end? On $9, 1, 1, 9$ the row answer is 18, and the circle answer is 10, which that rule cannot produce.
>
> **Classic mistakes.** Forgetting the single-house case, where both row runs see an empty street and return 0. Passing $n$ instead of $n-1$ with `a + 1`, which reads past the end of the array. Adding a third run for the plans that skip both ends, which are already counted. Writing `i + 1` instead of `(i + 1) % n` in the brute force.

<Quiz id="q5" />

## Cutting a circle open {#cutting}

Both problems come down to a decision for the last house: take it and step back two places, or skip it and step back one place. The row solution keeps only those two earlier values. The circle adds a rule that links the two ends, and the rule is removed by solving two rows in which the ends cannot meet. Cutting a cyclic condition open at its seam and taking the better of the resulting straight problems is a method that applies beyond houses.

A last exercise: change the circle program so that it also prints which houses were taken. A table in place of the two variables, and a walk back from the end of the winning row, is enough.
