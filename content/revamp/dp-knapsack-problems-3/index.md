---
title: "DP Knapsack 3: Splitting into Equal Halves and Counting Sign Assignments"
slug: "dp-knapsack-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Decide whether a list of numbers splits into two groups of equal sum, and count the plus and minus sign choices that reach a target, with one array scanned downward."
tags: [data-structures, algorithms, interview-problems, dp-knapsack, c]
series: "Data Structures and Algorithms"
series_order: 163
teaches: [lc416-partition-equal-subset-sum, lc494-target-sum]
mentions: [zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, edit-distance]
prerequisites: [dynamic-programming-patterns, dp-knapsack-problems-2]
merged_from: []
---

Two problems in which every number is used at most once: one asks whether a list of whole numbers can be split into two groups of equal sum, and the other counts the ways to put plus and minus signs in front of the numbers so that they add up to a target. Both reduce to counting or finding subsets with a given sum, solved with one array scanned from right to left.

The previous chapters, [Knapsack 1](/dp-knapsack-problems-1) and [Knapsack 2](/dp-knapsack-problems-2), used one array indexed by an amount. When a coin could be used again, the inner loop went upward. The 0/1 knapsack in [the patterns chapter](/dynamic-programming-patterns#knapsack-one-row) is different in one respect: every item is taken whole or left out, so it is used at most once. The array then stays indexed by the sum, and the inner loop goes downward. Both problems below are of this kind, and each one shows why the direction of the loop matters.

The first problem asks whether the numbers can be split into two groups with equal sums. The second counts the sign choices that reach a target.

## Two equal halves {#lc416}

Practise it on LeetCode: 416. Partition Equal Subset Sum.

We are given some whole numbers, none of them negative. Can each number be put into one of two groups so that both groups have the same sum? The answer is yes or no.

Our example is the list 3, 1, 5, 9, 12. The total is 30, so each group would need to add up to 15. The answer is yes: the group 3 and 12 has sum 15, and the remaining numbers 1, 5 and 9 also add up to 15.

The example shows what to look for. Both groups have exactly half of the total, so it is enough to find one group whose sum is half of the total. The numbers that are left over then form the other group by themselves. If the total is odd, no split exists, because half of it is not a whole number.

### Brute force {#lc416-brute}

The most direct method tries every group. Each number is either in the group or outside it, so a list of $n$ numbers has $2^n$ groups, and a bit mask from 0 up to $2^n - 1$ visits them all. For each mask the program adds up the chosen numbers, which takes $n$ steps, and compares twice the sum with the total. The time is therefore proportional to $n \cdot 2^n$. For our 5 numbers there are 32 groups, which is nothing, but already for $n = 30$ there are more than a billion groups, so this cannot be used for lists of realistic size.

The program is in the box below. It prints the same answer as the solution further down.

<details><summary>Brute force program</summary>

```c title="equal_halves_brute.c"
#include <stdio.h>

/* Brute force: try every group of numbers (2 to the
   power n choices, n <= 20) and see whether one of
   them has exactly half of the total. */
int equal_halves_brute(const int a[], int n)
{
    unsigned long mask;
    int total = 0, sum, i;
    for (i = 0; i < n; i++)
        total += a[i];
    for (mask = 0; mask < (1UL << n); mask++) {
        sum = 0;
        for (i = 0; i < n; i++)
            if (mask >> i & 1UL)
                sum += a[i];
        if (2 * sum == total)
            return 1;
    }
    return 0;
}

int main(void)
{
    int a[] = {3, 1, 5, 9, 12};
    printf("%s\n", equal_halves_brute(a, 5) ? "yes" : "no");
    return 0;
}
```

```text output-of="equal_halves_brute.c"
yes
```

</details>

### The key observation {#lc416-idea}

Start with the odd total, which gives the answer no at once. If the total is even, the question becomes whether some group has sum exactly half of it, which is 15 in our example.

To answer that, build up what can be reached. Let `ok[s]` be 1 when some group of the numbers seen so far adds up to exactly $s$. Before any number is seen, only the empty group exists, and its sum is 0, so `ok[0]` is 1 and every other entry is 0.

Now a new number $x$ arrives. A sum $s$ becomes reachable when $s - x$ was reachable before this number was considered: take that group and add $x$ to it. This gives the rule `ok[s] = 1` when `ok[s - x]` is 1. The answer at the end is `ok[half]`.

The detail that matters is that each number may be used once. The rule above must read `ok[s - x]` as it was before $x$ arrived. If the loop over $s$ goes upward, then `ok[s - x]` may already have been set by the same $x$, and the number would be used twice. Take the two numbers 2 and 6. The total is 8 and the half is 4. The correct answer is no, since 2 and 6 cannot be split evenly. With an upward loop and $x = 2$, entry `ok[2]` becomes 1, and then, a little later in the same pass, `ok[4]` becomes 1 because `ok[2]` is 1. The program would answer yes, as if the number 2 were available twice. With a downward loop, `ok[4]` is looked at first, while `ok[2]` is still 0, so it stays 0, and the answer is no.

So the loop over $s$ goes from the half down to $x$. It stops at $x$ because a smaller $s$ would need `ok[s - x]` with a negative index.

### The solution in C {#lc416-code}

The function first adds up the numbers and returns 0 at once if the total is odd. Then it sets `half`, clears the array up to `half`, and sets `ok[0]` to 1. The array has room for sums up to 4000, which is the value of `MAXS`. The two nested loops follow the rule described above: the outer loop takes the numbers one at a time, and the inner loop runs downward from `half` to `a[i]`.

```c id="lc416-core"
#define MAXS 4000

/* Can the numbers (all >= 0) be split into two groups
   with the same sum? ok[s] = 1 when some group of the
   numbers seen so far adds up to exactly s. */
int equal_halves(const int a[], int n)
{
    int ok[MAXS + 1], total = 0, half, i, s;
    for (i = 0; i < n; i++)
        total += a[i];
    if (total % 2 != 0)
        return 0;
    half = total / 2;
    for (s = 0; s <= half; s++)
        ok[s] = 0;
    ok[0] = 1;
    for (i = 0; i < n; i++)
        for (s = half; s >= a[i]; s--)
            if (ok[s - a[i]])
                ok[s] = 1;
    return ok[half];
}
```

<details><summary>Full program</summary>

```c title="equal_halves.c"
#include <stdio.h>

#define MAXS 4000

/* Can the numbers (all >= 0) be split into two groups
   with the same sum? ok[s] = 1 when some group of the
   numbers seen so far adds up to exactly s. */
int equal_halves(const int a[], int n)
{
    int ok[MAXS + 1], total = 0, half, i, s;
    for (i = 0; i < n; i++)
        total += a[i];
    if (total % 2 != 0)
        return 0;
    half = total / 2;
    for (s = 0; s <= half; s++)
        ok[s] = 0;
    ok[0] = 1;
    for (i = 0; i < n; i++)
        for (s = half; s >= a[i]; s--)
            if (ok[s - a[i]])
                ok[s] = 1;
    return ok[half];
}

int main(void)
{
    int a[] = {3, 1, 5, 9, 12};
    printf("%s\n", equal_halves(a, 5) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc416-out" output-of="equal_halves.c"
yes
```

<SeeLink src="verify/see/equal_halves.c" output="lc416-out" label="Step through this in See" />

### Trace on our example {#lc416-trace}

The total is 30 and the half is 15, so the array has the entries 0 to 15. At the start only `ok[0]` is 1.

The number 3 sets `ok[3]`, since `ok[0]` is 1. The reachable sums are now 0 and 3.

The number 1 is next. The loop starts at 15 and goes down. At $s = 4$ the entry `ok[3]` is 1, so `ok[4]` becomes 1, and at $s = 1$ the entry `ok[0]` is 1, so `ok[1]` becomes 1. The reachable sums are 0, 1, 3 and 4, which are exactly the sums of the groups made of 3 and 1.

The number 5 adds 9, 8, 6 and 5, coming from the sums 4, 3, 1 and 0. The number 9 adds 15, 14, 13, 12 and 10, coming from 6, 5, 4, 3 and 1. At this point `ok[15]` is already 1: it came from `ok[6]`, and 6 is the sum of the group 1 and 5, so the group 1, 5, 9 has sum 15.

The last number, 12, changes nothing, because each of the entries it could reach is already 1. The final answer is `ok[15]`, which is 1, so the program prints yes.

<details><summary>Trace of the run</summary>

```text id="lc416-trace" output-of="equal_halves_trace.c"
total = 30, half = 15
start     1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
number a[0] = 3
  s = 3: ok[0] is 1, so ok[3] = 1
after  3: 1 0 0 1 0 0 0 0 0 0 0 0 0 0 0 0
number a[1] = 1
  s = 4: ok[3] is 1, so ok[4] = 1
  s = 1: ok[0] is 1, so ok[1] = 1
after  1: 1 1 0 1 1 0 0 0 0 0 0 0 0 0 0 0
number a[2] = 5
  s = 9: ok[4] is 1, so ok[9] = 1
  s = 8: ok[3] is 1, so ok[8] = 1
  s = 6: ok[1] is 1, so ok[6] = 1
  s = 5: ok[0] is 1, so ok[5] = 1
after  5: 1 1 0 1 1 1 1 0 1 1 0 0 0 0 0 0
number a[3] = 9
  s = 15: ok[6] is 1, so ok[15] = 1
  s = 14: ok[5] is 1, so ok[14] = 1
  s = 13: ok[4] is 1, so ok[13] = 1
  s = 12: ok[3] is 1, so ok[12] = 1
  s = 10: ok[1] is 1, so ok[10] = 1
after  9: 1 1 0 1 1 1 1 0 1 1 1 0 1 1 1 1
number a[4] = 12
after 12: 1 1 0 1 1 1 1 0 1 1 1 0 1 1 1 1
answer yes (ok[15] = 1)
```

</details>

### Cost and edge cases {#lc416-cost}

The loops run over the $n$ numbers, and for each number over at most half of the total entries. The time is $\Theta(n \cdot S)$, where $S$ is the total of the numbers, and the extra memory is $\Theta(S)$ for the array. This is called pseudo-polynomial: the running time grows with the size of the numbers as well as with how many there are. With 100 numbers that are each at most 40, the total is at most 4000, the half is at most 2000, and the loops perform at most 200000 steps, which is instant. The brute force would need $2^{100}$ groups for the same list.

Edge cases, all checked against the brute force:

- An odd total, such as the single number 7, gives no at once.
- The numbers 1, 2 and 5 have an even total of 8, but no group has sum 4, so the answer is no.
- The numbers 4 and 4 give yes, and so do 0 and 0, since both groups have sum 0.
- The empty list has total 0, and two empty groups have equal sums, so the answer is yes.
- Negative numbers are not allowed in this version. With them, the idea of a smaller sum being reached from a smaller index breaks down.
- The array in the code holds sums up to 4000, so the total must be at most 8000. A larger total needs a larger array.

> [!NOTE] Interview corner
> **What to say aloud.** If the total is odd, the answer is no. Otherwise I look for a subset with sum equal to half of the total. `ok[s]` tells whether the numbers seen so far can make the sum $s$, with `ok[0]` equal to 1. Each number is used once, so the inner loop runs downward from the half to the number. The time is $O(n \cdot S)$ and the space is $O(S)$.
>
> **Usual follow-ups.**
> - Why must the loop go down? Use the numbers 2 and 6 to show that an upward loop uses a number twice.
> - What is the smallest possible difference between two groups? Run the same table to the end and take the largest reachable $s$ that is at most half of the total. The difference is the total minus twice that $s$.
> - Print one of the groups. Keep a second table that records, for each sum, the number that first reached it, and walk back from the half.
>
> **Classic mistakes.** Forgetting the odd-total check. Looping upward. Running the inner loop down to 0 instead of down to `a[i]`, which reads a negative index.

<Quiz id="q1" />

<Quiz id="q2" />

## Signs that reach a target {#lc494}

Practise it on LeetCode: 494. Target Sum.

We are given whole numbers, none of them negative, and a target. A plus or a minus sign must be put in front of every number, and the signed numbers are added. How many different choices of signs give exactly the target? Equal numbers at different positions are different numbers, so they count separately.

Our example is the list 2, 3, 1, 2, 2 with target 4. There are 4 ways:

- $+2 - 3 + 1 + 2 + 2$
- $-2 + 3 - 1 + 2 + 2$
- $+2 + 3 - 1 - 2 + 2$
- $+2 + 3 - 1 + 2 - 2$

Each one adds up to 4. Try to see what the minus numbers have in common before reading on. If the numbers with a minus sign add up to $m$, and the whole list adds up to $s$, then the total is $s - 2m$. What does $m$ have to be?

### Brute force {#lc494-brute}

Every number gets one of two signs, so there are $2^n$ sign choices. The program turns each mask into a choice of signs (bit $i$ set means a minus in front of the $i$-th number), adds the signed numbers in $n$ steps and counts the masks whose sum equals the target. The time is proportional to $n \cdot 2^n$. For our 5 numbers that is 32 sign choices, and it prints 4 ways. As in the first problem, the cost doubles with every extra number.

<details><summary>Brute force program</summary>

```c title="sign_ways_brute.c"
#include <stdio.h>

/* Brute force: try all 2 to the power n ways to choose
   the signs (bit i set = minus in front of a[i]),
   n <= 20, and count those with total == target. */
unsigned long sign_ways_brute(const int a[], int n, int target)
{
    unsigned long mask, count = 0;
    int sum, i;
    for (mask = 0; mask < (1UL << n); mask++) {
        sum = 0;
        for (i = 0; i < n; i++)
            sum += (mask >> i & 1UL) ? -a[i] : a[i];
        if (sum == target)
            count++;
    }
    return count;
}

int main(void)
{
    int a[] = {2, 3, 1, 2, 2};
    printf("%lu ways\n", sign_ways_brute(a, 5, 4));
    return 0;
}
```

```text output-of="sign_ways_brute.c"
4 ways
```

</details>

### The key observation {#lc494-idea}

Let $s$ be the sum of all the numbers and let $m$ be the sum of the numbers that get a minus sign. The numbers with a plus sign add up to $s - m$, so the total is

$$(s - m) - m = s - 2m.$$

Setting this equal to the target gives $m = (s - \text{target}) / 2$. In our example $s = 10$ and the target is 4, so $m = 3$. The question has become: in how many ways can a group of the numbers add up to 3? Each such group is the set of numbers that get a minus sign, and different groups give different sign choices, so the counts agree.

The value of $m$ has to make sense. The difference $s - \text{target}$ must be even, otherwise $m$ is not a whole number and the answer is 0. Also the target must lie between $-s$ and $s$, because no sign choice gives a total outside that range.

Counting groups with a given sum is the same table as before, with counts in place of yes and no. Let `ways[j]` be the number of groups of the numbers seen so far with sum $j$. At the start `ways[0]` is 1, for the empty group. A new number $x$ adds, for every $j$, the groups that end with $x$: `ways[j] += ways[j - x]`. The loop over $j$ goes downward for the same reason as in the first problem, so that each number is used once.

### The solution in C {#lc494-code}

The function adds up the numbers into `s`, returns 0 when the target is outside the range or the difference is odd, and then computes `need`, which is the $m$ of the argument above. The array `ways` is cleared up to `need`, and `ways[0]` is set to 1. The loops are the same as before with one change: the assignment `ok[s] = 1` is replaced by an addition. The count is kept in an `unsigned long`.

```c id="lc494-core"
#define MAXS 4000

/* Put + or - in front of every number (all >= 0) so the
   total becomes target. Counts the ways. The numbers with
   a minus have sum m, so s - 2m = target and
   m = (s - target) / 2: count groups with that sum. */
unsigned long sign_ways(const int a[], int n, int target)
{
    unsigned long ways[MAXS + 1];
    int s = 0, need, i, j;
    for (i = 0; i < n; i++)
        s += a[i];
    if (target > s || -target > s || (s - target) % 2 != 0)
        return 0;
    need = (s - target) / 2;
    for (j = 0; j <= need; j++)
        ways[j] = 0;
    ways[0] = 1;
    for (i = 0; i < n; i++)
        for (j = need; j >= a[i]; j--)
            ways[j] += ways[j - a[i]];
    return ways[need];
}
```

<details><summary>Full program</summary>

```c title="sign_ways.c"
#include <stdio.h>

#define MAXS 4000

/* Put + or - in front of every number (all >= 0) so the
   total becomes target. Counts the ways. The numbers with
   a minus have sum m, so s - 2m = target and
   m = (s - target) / 2: count groups with that sum. */
unsigned long sign_ways(const int a[], int n, int target)
{
    unsigned long ways[MAXS + 1];
    int s = 0, need, i, j;
    for (i = 0; i < n; i++)
        s += a[i];
    if (target > s || -target > s || (s - target) % 2 != 0)
        return 0;
    need = (s - target) / 2;
    for (j = 0; j <= need; j++)
        ways[j] = 0;
    ways[0] = 1;
    for (i = 0; i < n; i++)
        for (j = need; j >= a[i]; j--)
            ways[j] += ways[j - a[i]];
    return ways[need];
}

int main(void)
{
    int a[] = {2, 3, 1, 2, 2};
    printf("%lu ways\n", sign_ways(a, 5, 4));
    return 0;
}
```

</details>

```text id="lc494-out" output-of="sign_ways.c"
4 ways
```

<SeeLink src="verify/see/sign_ways.c" output="lc494-out" label="Step through this in See" />

### Trace on our example {#lc494-trace}

Here $s = 10$, the target is 4, the difference 6 is even and `need` is 3. The array has the entries 0 to 3, and at the start it is 1, 0, 0, 0.

The first number is 2. Only $j = 2$ is in range, and `ways[2]` becomes $0 + 1 = 1$. The second number is 3, which sets `ways[3]` to 1. After these two numbers the array reads 1, 0, 1, 1.

The third number is 1. At $j = 3$ the entry `ways[3]` grows from 1 to 2, because `ways[2]` is 1: the groups with sum 3 are now the group 3 and the group 2, 1. At $j = 1$ the entry `ways[1]` becomes 1. The array is 1, 1, 1, 2.

The fourth number is 2. At $j = 3$ the entry grows from 2 to 3, using `ways[1]`, and at $j = 2$ it grows from 1 to 2. The array is 1, 1, 2, 3.

The fifth number is another 2. The entry `ways[3]` becomes 4 and `ways[2]` becomes 3. The answer is `ways[3]`, which is 4: the group 3 alone, and the group 1 together with each of the three 2s. These are the four sign choices listed at the start.

<details><summary>Trace of the run</summary>

```text id="lc494-trace" output-of="sign_ways_trace.c"
s = 10, target = 4, s - target = 6 (even), need = 3
start     1 0 0 0
number a[0] = 2
  j = 2: ways[2] = 0 + ways[0] = 1 -> 1
after 2:   1 0 1 0
number a[1] = 3
  j = 3: ways[3] = 0 + ways[0] = 1 -> 1
after 3:   1 0 1 1
number a[2] = 1
  j = 3: ways[3] = 1 + ways[2] = 1 -> 2
  j = 1: ways[1] = 0 + ways[0] = 1 -> 1
after 1:   1 1 1 2
number a[3] = 2
  j = 3: ways[3] = 2 + ways[1] = 1 -> 3
  j = 2: ways[2] = 1 + ways[0] = 1 -> 2
after 2:   1 1 2 3
number a[4] = 2
  j = 3: ways[3] = 3 + ways[1] = 1 -> 4
  j = 2: ways[2] = 2 + ways[0] = 1 -> 3
after 2:   1 1 3 4
answer 4
```

</details>

### Cost and edge cases {#lc494-cost}

The loops are the same as in the first problem. The time is $\Theta(n \cdot \text{need})$ with $\text{need} \le s$, and the space is $\Theta(\text{need})$.

Edge cases, all checked against the brute force:

- A single number 1 with target 1 has 1 way, and with target $-1$ also 1 way. With target 0 it has 0 ways, since the difference 1 is odd.
- The numbers 0, 0 and 0 with target 0 have 8 ways. Every zero can carry either sign without changing the total, so each zero doubles the count. The code handles this because for $x = 0$ the inner loop runs down to $j = 0$ and adds `ways[j]` to itself.
- Five numbers 1 with target 1 have 10 ways, and with target 6 they have 0 ways, because 6 is larger than the sum 5.
- The numbers 5 and 5 with target 0 have 2 ways.
- The empty list with target 0 has 1 way, the empty choice of signs.
- A count can be as large as $2^n$, which overflows a 64-bit integer for large $n$. When the problem asks for the answer modulo some number, reduce after each addition.

> [!NOTE] Interview corner
> **What to say aloud.** If the minus numbers add up to $m$, the total is $s - 2m$, so $m = (s - \text{target}) / 2$. If that is not a whole number, or if the target lies outside $-s$ to $s$, the answer is 0. Otherwise I count the groups with sum $m$ using `ways[0] = 1` and `ways[j] += ways[j - x]`, with $j$ going downward. The time is $O(n \cdot \text{need})$ and the space is $O(\text{need})$.
>
> **Usual follow-ups.**
> - Can it be solved without the reduction? Yes, with a top-down recursion on the pair (position, running total) and a memo table, or a table indexed by the running total shifted by $s$. It is slower and larger, and it is the natural first answer if the reduction is not seen.
> - What if the count is large? Use a wider type, or take the remainder after each addition.
> - What if zeros occur? Each zero doubles the count, and the loop above already does this.
>
> **Classic mistakes.** Skipping the parity check, so that the integer division quietly rounds. Forgetting that the target can be negative or larger than the sum. Looping upward, which counts a number several times.

<Quiz id="q3" />

## What the two problems share {#shared}

Both problems are the 0/1 knapsack with a sum in place of a weight limit. The array is indexed by the sum, the outer loop takes the numbers one at a time, and the inner loop runs from the largest sum down to the number, so that each number is used once. In the first problem the table holds yes or no and the target is half of the total. In the second problem the table holds counts, and a short calculation turns signs into a subset with sum $(s - \text{target})/2$.

When a problem says that each item is used once and asks about a sum, check whether the parity and the range of the sum rule out the answer before building the table, and then pick the direction of the loop deliberately.

<Quiz id="q4" />
