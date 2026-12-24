---
title: "Greedy, Round 2, 7: Distributing Candy by Ratings"
slug: "greedy-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Hand out the fewest candies to a row of rated children when a child with a higher rating than a neighbour must get more. Two passes over the row give each child the larger of two forced lower bounds, in linear time."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 312
teaches: [lc135-candy]
mentions: [greedy-choice-property, greedy-correctness, exchange-argument, activity-selection]
prerequisites: [greedy-algorithms, greedy-problems-6]
merged_from: []
---

A [greedy algorithm](/greedy-algorithms#greedy-idea) makes the choice that looks best now and never takes it back. It is correct when the [greedy choice property](/greedy-algorithms#exchange-argument) holds, and the usual way to show that is an exchange argument or a proof that the greedy answer always stays ahead. The [previous chapter](/greedy-problems-6) counted the swaps that balance a bracket string by watching how far the balance drops.

This chapter has a different flavour of greedy. Nothing is sorted and there is no choice to argue about. Each value in the answer is forced by its neighbours, so the algorithm gives every child the least the rules allow and then shows that this least amount can really be reached. The chapter solves one hard problem: the fewest candies for a row of rated children.

## Fewest candies for a row of rated children {#lc135}

Practise it on LeetCode: 135. Candy.

A row holds $n$ children, and child $i$ has a rating $r[i]$, which can be any integer. A teacher hands out candies under two rules.

1. Every child gets at least 1 candy.
2. A child whose rating is higher than a neighbour's rating gets more candies than that neighbour. Equal ratings promise nothing.

The task is to find the smallest total number of candies, and to say how many candies each child gets. Take seven children with ratings

1 5 4 3 2 2 6

The program in this chapter hands out 1, 4, 3, 2, 1, 1 and 2 candies, a total of 14. Child 1 has rating 5, and the neighbour on the left has rating 1, so 2 candies would be enough on that side. Yet child 1 gets 4. On the right the ratings fall as 5, 4, 3, 2, so child 3 needs more than child 4, child 2 needs more than child 3, and child 1 needs more than child 2. That chain has four children, which forces at least 4 candies on child 1.

### Brute force {#lc135-brute}

Start by giving every child 1 candy. Then walk along the row, and whenever a child is rated higher than a neighbour but holds no more candies than that neighbour, raise the child to the neighbour's amount plus 1. Repeat full walks until one walk changes nothing.

Every raise is forced, because the child really must hold more than that neighbour, and the neighbour already holds the least it can. When the process stops, every child holds the least the rules allow, so this method is correct. Its cost is the problem. When the ratings fall steadily, such as 5 4 3 2 1, each walk repairs only one more child from the right, so about $n$ walks of $n$ steps are needed. That is $O(n^2)$ time. For 20,000 children it means about 400 million steps, and an interviewer will ask for a linear method.

<details><summary>Brute force program</summary>

```c title="candy_brute.c"
#include <stdio.h>

/* Brute force: start with 1 candy each,
   then keep fixing: a child rated above a
   neighbour but not holding more candies
   gets neighbour + 1. Repeat full passes
   until nothing changes. Every raise is
   forced, so the result is the minimum. */
int candy_brute(const int r[], int n,
                int c[])
{
    int i, changed, total = 0;
    for (i = 0; i < n; i++)
        c[i] = 1;
    do {
        changed = 0;
        for (i = 0; i < n; i++) {
            if (i > 0 && r[i] > r[i - 1]
                && c[i] <= c[i - 1]) {
                c[i] = c[i - 1] + 1;
                changed = 1;
            }
            if (i < n - 1 && r[i] > r[i + 1]
                && c[i] <= c[i + 1]) {
                c[i] = c[i + 1] + 1;
                changed = 1;
            }
        }
    } while (changed);
    for (i = 0; i < n; i++)
        total += c[i];
    return total;
}

int main(void)
{
    int r[] = {1, 5, 4, 3, 2, 2, 6};
    int c[7], i, total;
    total = candy_brute(r, 7, c);
    printf("candies:");
    for (i = 0; i < 7; i++)
        printf(" %d", c[i]);
    printf("\ntotal %d\n", total);
    return 0;
}
```

```text output-of="candy_brute.c"
candies: 1 4 3 2 1 1 2
total 14
```

</details>

### The key observation {#lc135-idea}

The amount a child needs is forced from two independent sides.

From the left, let $L[i]$ be the number of children in the strictly rising run that ends at child $i$, counting child $i$ itself. If the ratings rise over $k$ steps into child $i$, that child needs at least $k+1$ candies, so $L[i] = L[i-1] + 1$ when $r[i] > r[i-1]$ and $L[i] = 1$ otherwise. From the right, $R[i]$ is the same quantity for the falling run that starts at child $i$. So every valid distribution has $c[i] \ge \max(L[i], R[i])$.

Now give each child exactly $c[i] = \max(L[i], R[i])$. Suppose $r[i] > r[i-1]$. Then $L[i] = L[i-1] + 1$, which is larger than $L[i-1]$. On the other side, the ratings rise from child $i-1$ to child $i$, so no falling run starts at child $i-1$ and $R[i-1] = 1$. Because $c[i] \ge L[i] \ge 2$, we get $c[i] > R[i-1]$, and with $c[i] > L[i-1]$ this gives $c[i] > c[i-1]$. The case $r[i] > r[i+1]$ is the mirror image. So the maximum satisfies both rules, and since every value is a lower bound that is reached, the total is the minimum.

On our example the left values are 1 2 1 1 1 1 2, the right values are 1 4 3 2 1 1 1, and the larger of each pair gives 1 4 3 2 1 1 2, which adds up to 14. In the language of greedy algorithms, each child gets the least the rules allow, and a child at a peak gets exactly the longer of its two slopes plus 1.

<Quiz id="q1" />

### The solution in C {#lc135-code}

The function makes two passes over the row. The first loop sets every child to 1, which covers the rule that everyone gets a candy and also the "otherwise 1" case of $L$. The left-to-right loop then raises a child to one more than the left neighbour whenever the rating rises, so after it, $c[i]$ equals $L[i]$. The right-to-left loop handles falling runs. A child rated above the right neighbour needs one more than that neighbour, but must keep what the first pass gave if that is already larger. The inner `if` is the maximum. When the ratings fall from child $i$ to child $i+1$, the left run at $i+1$ has length 1, so $c[i+1]$ equals $R[i+1]$ at that moment and $c[i+1] + 1$ is exactly $R[i]$. The caller supplies the array `c` with room for $n$ values, and the function returns the total.

```c id="lc135-core"
int candy(const int r[], int n, int c[])
{
    int i, total = 0;
    for (i = 0; i < n; i++)
        c[i] = 1;
    /* left to right: rise from the left */
    for (i = 1; i < n; i++)
        if (r[i] > r[i - 1])
            c[i] = c[i - 1] + 1;
    /* right to left: rise from the right */
    for (i = n - 2; i >= 0; i--)
        if (r[i] > r[i + 1])
            if (c[i] < c[i + 1] + 1)
                c[i] = c[i + 1] + 1;
    for (i = 0; i < n; i++)
        total += c[i];
    return total;
}
```

<details><summary>Full program</summary>

```c title="candy.c"
#include <stdio.h>

/* r[i] is the rating of child i in a row of
   n. Every child gets at least 1 candy, and
   a child rated higher than a neighbour
   gets more candies than that neighbour.
   c[] gets the candies. Returns the
   smallest possible total. */
int candy(const int r[], int n, int c[])
{
    int i, total = 0;
    for (i = 0; i < n; i++)
        c[i] = 1;
    /* left to right: rise from the left */
    for (i = 1; i < n; i++)
        if (r[i] > r[i - 1])
            c[i] = c[i - 1] + 1;
    /* right to left: rise from the right */
    for (i = n - 2; i >= 0; i--)
        if (r[i] > r[i + 1])
            if (c[i] < c[i + 1] + 1)
                c[i] = c[i + 1] + 1;
    for (i = 0; i < n; i++)
        total += c[i];
    return total;
}

int main(void)
{
    int r[] = {1, 5, 4, 3, 2, 2, 6};
    int c[7], i, total;
    total = candy(r, 7, c);
    printf("candies:");
    for (i = 0; i < 7; i++)
        printf(" %d", c[i]);
    printf("\ntotal %d\n", total);
    return 0;
}
```

</details>

```text id="lc135-out" output-of="candy.c"
candies: 1 4 3 2 1 1 2
total 14
```

<SeeLink src="verify/see/candy.c" output="lc135-out" label="Step through this in See" />

### Trace on our example {#lc135-trace}

The trace shows the row after each change. The left pass starts from seven 1s. It raises child 1 to 2, because rating 5 follows rating 1, and child 6 to 2, because rating 6 follows rating 2. At children 2, 3 and 4 the ratings fall, and at child 5 the ratings are equal, so those stay at 1. The row after the left pass is 1 2 1 1 1 1 2.

The right pass starts at child 5 and moves left. Children 5 and 4 are not rated above their right neighbours, so they stay at 1. Child 3 has rating 3 above rating 2, and holds 1 candy while its neighbour holds 1, so it becomes 2. Child 2 has rating 4 above rating 3 and becomes 3. Child 1 has rating 5 above rating 4 and holds 2 while its neighbour holds 3, so it becomes 4: the chain of falling ratings fills in from the right, one more candy at each step. Child 0 has rating 1, below rating 5, and stays at 1. The final row is 1 4 3 2 1 1 2, and the total is 14. In this example the branch where a child already holds enough never fires. It would for a child at the top of a long rise from the left, such as the 3 in the ratings 1 2 3 2.

<details><summary>Trace of the run</summary>

```text id="lc135-trace" output-of="candy_trace.c"
== candy, ratings [1 5 4 3 2 2 6], n = 7
start, 1 each: c = [1 1 1 1 1 1 1]
== left to right
i = 1, r[i - 1] = 1, r[i] = 5: rise, c[i] = c[i - 1] + 1 = 2
i = 2, r[i - 1] = 5, r[i] = 4: no rise, c[i] stays 1
i = 3, r[i - 1] = 4, r[i] = 3: no rise, c[i] stays 1
i = 4, r[i - 1] = 3, r[i] = 2: no rise, c[i] stays 1
i = 5, r[i - 1] = 2, r[i] = 2: no rise, c[i] stays 1
i = 6, r[i - 1] = 2, r[i] = 6: rise, c[i] = c[i - 1] + 1 = 2
after the left pass: c = [1 2 1 1 1 1 2]
== right to left
i = 5, r[i] = 2, r[i + 1] = 6, c[i] = 1, c[i + 1] = 2: no rise, c[i] stays 1
i = 4, r[i] = 2, r[i + 1] = 2, c[i] = 1, c[i + 1] = 1: no rise, c[i] stays 1
i = 3, r[i] = 3, r[i + 1] = 2, c[i] = 1, c[i + 1] = 1: rise, too few, c[i] becomes 2
i = 2, r[i] = 4, r[i + 1] = 3, c[i] = 1, c[i + 1] = 2: rise, too few, c[i] becomes 3
i = 1, r[i] = 5, r[i + 1] = 4, c[i] = 2, c[i + 1] = 3: rise, too few, c[i] becomes 4
i = 0, r[i] = 1, r[i + 1] = 5, c[i] = 1, c[i + 1] = 4: no rise, c[i] stays 1
after the right pass: c = [1 4 3 2 1 1 2]
total 14
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc135-cost}

The function has four loops over the $n$ children, and each step costs constant time, so about $4n$ steps are done and the time is $O(n)$. The array `c` holds $n$ integers, which is $O(n)$ memory that the caller wants as the answer anyway. The brute force needs up to $n$ passes of $n$ steps, which is $O(n^2)$. The largest value a child can get is $n$, when the ratings rise or fall through the whole row, so the total is at most $n(n+1)/2$. For $n = 20000$ that is about 200 million, which fits in a 32-bit `int`.

Edge cases that apply here:

- No children: the loops do nothing and the total is 0.
- One child: the total is 1.
- All ratings equal, for example 3 3 3: equal ratings promise nothing, so every child gets 1 and the total is 3.
- Strictly rising 1 2 3 4 or strictly falling 4 3 2 1: the candies are 1, 2, 3, 4 in one order or the other, and the total is 10.
- A plateau on top, 1 2 2 1: both children rated 2 get 2 candies, one because of the rise from the left and one because of the fall to the right, and the total is 6.
- Negative ratings, for example -3 -1 -2: only the order matters, so the answer is 1 2 1 with total 4.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **Say aloud.** "Each child's candies are forced by two independent things: the length of the rising run that ends at the child, and the length of the falling run that starts there. The child needs the longer of the two. Giving exactly that satisfies both neighbours, because on the side where the rating rises into the child, the neighbour's other run has length 1. One pass left to right builds the first run lengths, one pass right to left takes the maximum with the second. That is $O(n)$ time, and the answer is minimal because each value is a lower bound that is reached."
>
> **Follow-ups.** Return only the total in $O(1)$ extra space: walk along the row counting the current rising and falling runs, give a peak the larger of its two runs plus 1, and add $1 + 2 + \dots + d$ for a falling run of length $d$. Children standing in a circle, so that the first and last are neighbours: run the two passes twice around the circle, or start at a child with the lowest rating. Equal ratings required to get equal candies: that changes the problem, because each plateau then behaves as a single child.
>
> **Classic mistakes.** Letting the right pass overwrite the value instead of taking the maximum, which takes candies away from a child whose left run is longer. Treating equal ratings as a rise, so that 3 3 3 would cost 6. Starting the array at 0 instead of 1. Making only one pass: on our example that gives 9 instead of 14, because the falling chain on the right is never seen. Starting the right loop at $n-1$, which reads one element past the end.

## Two passes, two forced bounds {#summary}

Each child's candies are bounded from below by the rising run that ends at the child and by the falling run that starts there. A pass from the left computes the first bound, a pass from the right takes the larger of the two bounds, and the larger one satisfies both rules, so the total is the smallest possible. The method runs in linear time, where repeated repair of the row needs quadratic time. A problem whose answer is forced by neighbours on both sides can often be solved this way, with one pass per direction.

<Quiz id="q4" />
