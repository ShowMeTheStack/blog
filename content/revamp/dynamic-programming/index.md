---
title: "Dynamic Programming: Memoization, Tabulation and the Classic One-Dimensional Problems"
slug: "dynamic-programming"
date: "2026-12-14"
updated: "2026-12-14"
description: "Dynamic programming solves each subproblem once and stores the answer. This chapter explains overlapping subproblems and optimal substructure, memoization and tabulation, and how to design a state, then works through climbing stairs, house robber, both forms of coin change, the longest increasing subsequence and grid paths."
tags: [data-structures, algorithms, dynamic-programming, memoization, tabulation, coin-change, c]
series: "Data Structures and Algorithms"
series_order: 48
teaches: [overlapping-subproblems, optimal-substructure, memoization, tabulation, fibonacci-dp, climbing-stairs, house-robber, coin-change-min-coins, coin-change-count-ways, longest-increasing-subsequence, grid-paths, greedy-vs-dp, dp-state-design]
mentions: [fibonacci-call-tree, exponential-blowup, recursion-stack-space, big-theta, state-space-tree, divide-and-conquer, greedy-choice-property, exchange-argument, greedy-failure-coin-change, lower-bound-upper-bound, floyd-warshall, dag, kadane-maximum-subarray, zero-one-knapsack, unbounded-knapsack, longest-common-subsequence, dp-space-optimization, reconstructing-dp-solutions]
prerequisites: [recursion-in-c, performance-of-algorithms, backtracking, greedy-algorithms]
merged_from: []
---

A recursive solution splits a problem into smaller problems of the same kind. In [backtracking](/backtracking#state-space-tree) the smaller problems were all different, and the search had to visit each of them. In many counting and optimisation problems, however, the same smaller problem comes up again and again on different branches of the recursion. Dynamic programming solves each distinct subproblem once, stores its answer in a table, and looks the answer up whenever it is needed again. The code changes very little, while the cost can drop from exponential to linear: the naive Fibonacci function takes exponential time, and the same function with a table takes linear time.

This chapter introduces the two conditions under which dynamic programming applies, the two ways of writing it, called memoization and tabulation, and a short recipe for designing the table. It then applies the recipe to the problems that interviews ask first: climbing stairs, house robber, coin change in its two forms, the longest increasing subsequence and paths through a grid.

**Prerequisites:** [Recursion](/recursion-in-c#tree-recursion), including the Fibonacci call tree, and [asymptotic analysis](/performance-of-algorithms). The comparison with greedy algorithms refers to [the greedy chapter](/greedy-algorithms).

## Fibonacci again: one subproblem, many calls {#fibonacci}

The Fibonacci numbers start with $F(0) = 0$ and $F(1) = 1$, and each later one is the sum of the two before it, so the sequence runs 0, 1, 1, 2, 3, 5, 8, 13. The [recursion chapter](/recursion-in-c#tree-recursion) computed them straight from this definition, with `fib(n)` calling `fib(n - 1)` and `fib(n - 2)`, and counted the calls. If $C(n)$ is the number of calls made by `fib(n)`, then

$$
\begin{aligned}
C(0) &= C(1) = 1,\\
C(n) &= 1 + C(n-1) + C(n-2),
\end{aligned}
$$

and, as that chapter showed, the solution is $C(n) = 2F(n+1) - 1$. The call `fib(5)` makes 15 calls, and `fib(40)` makes 331,160,281. The count grows like $\varphi^n$, where $\varphi \approx 1.618$ is the golden ratio.

Yet `fib(40)` needs only 41 different values, $F(0)$ to $F(40)$. Figure 1 shows the 15 calls of `fib(5)` at the top and its 6 distinct subproblems at the bottom. In the tree, `fib(3)` is solved twice and `fib(2)` three times, and each repeated call repeats the whole subtree below it. In the lower picture each subproblem appears once, with an arrow to each subproblem it uses. This picture is called the subproblem graph, and it contains all the work that is really needed.

![Top: the call tree of fib(5), fifteen circles in five levels, with the repeated calls of fib(3) shaded amber and the repeated calls of fib(2) shaded blue. Bottom: the six subproblems from fib(5) down to fib(0) in a row. Each of fib(5) to fib(2) has a straight arrow to its right neighbour and a curved arrow to the circle two places to the right; fib(1) and fib(0) have none.](figures/fib-tree-dag.svg)

*Figure 1. Top: the 15 calls made by fib(5), with repeated subproblems shaded. Bottom: the 6 distinct subproblems, each with arrows to the two it uses; the base cases use none.*

<Quiz id="q1" />

## Overlapping subproblems and optimal substructure {#two-properties}

Dynamic programming applies when a problem has two properties.

> [!DEFINITION] Overlapping subproblems
> A recursive solution has overlapping subproblems when it solves the same subproblem more than once, so that the number of distinct subproblems is much smaller than the number of calls.

> [!DEFINITION] Optimal substructure
> A problem has optimal substructure when an optimal solution can be assembled from optimal solutions of its subproblems. For a counting problem, the matching property is that the solutions split by their last decision into disjoint cases, each counted by a smaller problem, so the count is the sum of the smaller counts.

Fibonacci has both, in the counting sense. Shortest paths in a graph have optimal substructure: every part of a shortest path is itself a shortest path between its two ends, since a shorter route for the part would shorten the whole path. The [Floyd-Warshall algorithm](/shortest-paths#floyd-warshall) is a dynamic program built on this fact.

When the subproblems do not overlap, a table does not help. [Merge sort](/merge-sort#recurrence) splits an array into two halves that share no elements, so every call works on a different piece, and a stored result would never be looked up again. Divide and conquer and dynamic programming both build answers from smaller answers, and they differ in whether the smaller problems repeat.

Plain recursion remembers nothing between calls. A call's frame holds its arguments and local variables only until the call returns; the result then goes to the caller and is not kept anywhere else. A recursive function therefore solves a repeated subproblem again every time it is asked, and the table is what turns it into dynamic programming.

> [!DEEPER] Going deeper: a problem without optimal substructure
> The longest simple path, a path that repeats no vertex, is the standard counterexample. Take a square with vertices q, r, s and t and the edges q-r, r-s, s-t and t-q. The longest simple path from q to t is q, r, s, t, and its first part, from q to r, is the single edge q-r. The longest simple path from q to r is q, t, s, r, which is longer. Gluing the best paths of the parts does not work, because the best solution of one part may use vertices that the other part needs, so the subproblems are not independent. No efficient algorithm for longest simple paths is known; the problem is NP-hard, as [the chapter on intractability](/p-np-and-intractability#np-complete) explains. Shortest paths avoid the difficulty because, without negative cycles, a shortest walk never gains by repeating a vertex, so the two parts never compete for vertices.

<Quiz id="q2" />

## Memoization and tabulation {#memo-and-table}

There are two ways to make a recursive solution remember its answers. The [recursion chapter](/recursion-in-c#memoization) already used the first one on Fibonacci; this section sets the two side by side.

**Memoization** keeps the recursive function and adds a table. Before computing anything, the function looks up its argument. If the answer is stored, it returns it; otherwise it computes the answer by the usual recursion and stores it before returning. The calls start at the whole problem and work down to the base cases, so memoization is also called top-down dynamic programming.

**Tabulation** drops the recursion. A loop fills the table from the base cases upward, in an order chosen so that every entry a step reads has already been filled. This is called bottom-up dynamic programming.

The program below computes $F(40)$ both ways. A zero in `memo` means "not computed yet", which is safe because $F(k) \ge 1$ for every $k \ge 1$, and the base cases return before the table is read.

```c title="fib.c"
#include <stdio.h>

long long memo[41];           // memo[k] = F(k), or 0 if not computed yet
int calls;                    // calls made to fib_memo

long long fib_memo(int n) {   // top-down
    calls++;
    if (n <= 1)
        return n;
    if (memo[n] == 0)
        memo[n] = fib_memo(n - 1) + fib_memo(n - 2);
    return memo[n];
}

long long fib_table(int n) {  // bottom-up, for 1 <= n <= 40
    long long dp[41];
    dp[0] = 0;
    dp[1] = 1;
    for (int i = 2; i <= n; i++)
        dp[i] = dp[i - 1] + dp[i - 2];
    return dp[n];
}

int main(void) {
    long long f = fib_memo(40);
    printf("memo:  F(40) = %lld after %d calls\n", f, calls);
    printf("table: F(40) = %lld\n", fib_table(40));
    return 0;
}
```

```text output-of="fib.c"
memo:  F(40) = 102334155 after 79 calls
table: F(40) = 102334155
```

<SeeLink src="verify/see/fib.c" label="Step through this in See" />

In See, watch `memo` fill from index 2 upward as the first chain of calls returns. From then on, the second recursive call in every frame finds its answer in the table at once.

The memoized function makes $2n - 1 = 79$ calls for $n = 40$. The first branch, `fib_memo(n - 1)`, fills every entry below $n$, so the second branch, `fib_memo(n - 2)`, returns after one call at every level. The table version makes no calls and $n - 1 = 39$ additions. Both take $\Theta(n)$ time and $\Theta(n)$ space for the table, and the memoized version also holds up to $n$ stack frames at once.

**Keeping only what the next step needs.** Each entry of `dp` reads only the two entries before it. Once `dp[i]` is known, `dp[i - 2]` is never read again, so two variables can replace the array, as the [house robber program](#house-robber) does. The time stays $\Theta(n)$ and the auxiliary space drops to $\Theta(1)$. The reduction needs tabulation, because only a loop with a fixed order tells the programmer which entries are finished with.

| | Memoization (top-down) | Tabulation (bottom-up) |
|:--|:--|:--|
| Shape | the recursion plus a table | loops over a table |
| Order of evaluation | found by the recursion | chosen by the programmer |
| Subproblems solved | only those the full problem reaches | all of them |
| Extra space | the table and a stack frame per level | the table, often reducible |
| Typical bug | a stack overflow on deep recursion | reading an entry before it is filled |

Memoization is usually quicker to write, since it is the recursive definition with two added lines, and it skips subproblems that the full problem never reaches. Tabulation avoids deep recursion, which matters when $n$ runs into the millions, and makes the space reduction possible. Interviewers often ask for the memoized version first and the tabulated one as a follow-up.

> [!DEEPER] Going deeper: memo tables in practice
> - The mark for "not computed" must be a value that no answer can take. Zero works for Fibonacci. In coin change an answer can be "impossible", and a separate array of flags is clearer than reserving one more special number.
> - A hash map in place of an array memoizes states that are not small integers, such as strings or pairs of indices. [In Java](/laziness-and-memoization#memoizing-function), a recursive function must not fill its memo with `computeIfAbsent` on the same map, because the recursion changes the map while the outer call is still computing its entry.
> - The time of a dynamic program is the number of states times the work per state, whichever of the two forms computes it; memoization adds a constant factor for the calls.

## Designing the state {#state-design}

Fibonacci came with its recurrence. For a new problem the recurrence has to be found, and most of the work lies in deciding what one table entry means. Five questions organise the design.

1. **State.** What does one entry mean? Write it as a sentence, such as "W(i) is the number of ways to reach step i".
2. **Recurrence.** How does an entry follow from smaller ones? Look at the last decision: the last move, the last house robbed or skipped, the last coin paid.
3. **Base cases.** Which entries are known without the recurrence?
4. **Order.** In which order can the entries be filled so that each one comes after the entries it reads?
5. **Answer.** Which entry, or which combination of entries, answers the original question?

The state must remember everything about the earlier decisions that the later ones depend on, and nothing more. If it remembers too little, no recurrence can be written; if it remembers too much, the table becomes too large to fill. The running time is the number of states times the work per state, and the space is the size of the table.

In the language of Figure 1, the states are the vertices of the subproblem graph and the recurrence draws its arrows. The order of question 4 is a [topological order](/topological-sort-and-scc) of that graph, which exists only when the graph has no cycle: a state that depended on itself, directly or through others, could never be computed first.

> [!STRUX] Practice in Strux
> - [Recursion and the call stack](strux:topic/app-recursion) shows the frames of a recursive call pile up and come off again; play the deep preset and count the frames, which a memoized function needs as well.
> - [Recursion everywhere](strux:course/recursion) collects the recursive algorithms of the series; for each one, note that no subproblem is ever solved twice, which is why none of them needs a table.
> - [Floyd-Warshall](strux:topic/floyd-warshall) fills a table of distances round by round; watch each entry improve from entries of the previous round.

## Climbing stairs {#climbing-stairs}

LeetCode 70 describes a staircase with $n$ steps, where each move climbs one or two steps. In how many different sequences of moves can the top be reached? For $n = 3$ there are three: 1+1+1, 1+2 and 2+1. The five questions give the solution.

- **State:** $W(i)$ is the number of ways to reach step $i$ from the ground.
- **Recurrence:** the last move onto step $i$ came from step $i - 1$ or from step $i - 2$. The two groups of climbs have no climb in common and together contain every climb, so $W(i) = W(i-1) + W(i-2)$ for $i \ge 2$.
- **Base cases:** $W(0) = 1$, the empty climb, and $W(1) = 1$.
- **Order:** $i = 2, 3, \dots, n$. **Answer:** $W(n)$.

The values for $i = 0$ to $5$ are 1, 1, 2, 3, 5, 8, the Fibonacci numbers shifted by one place, so $W(n) = F(n+1)$ and a staircase of 5 steps can be climbed in 8 ways. The code is the Fibonacci loop with different starting values.

The base case $W(0) = 1$ surprises many people. There is exactly one way to climb zero steps, which is to make no move, and the recurrence needs this value: with $W(0) = 0$ it would give $W(2) = 1$, although 1+1 and 2 are two different climbs.

Other sets of moves change only the recurrence. With moves of 1, 2 or 3 steps, the last move came from one of three places, so $W(i) = W(i-1) + W(i-2) + W(i-3)$, with $W(i) = 0$ for negative $i$.

<Quiz id="q3" />

## House robber {#house-robber}

In LeetCode 198, houses stand in a row and house $i$ holds $a[i]$ in cash. The alarms of neighbouring houses are connected, so no two neighbouring houses may be robbed. What is the largest total the robber can take? For the street 2, 7, 9, 3, 1 the answer is 12, from houses 0, 2 and 4.

Two greedy rules come to mind, and both fail. Robbing the richest house first takes the 3 from the street 2, 3, 2 and blocks both of its neighbours, although 2 + 2 = 4 is more. Taking every other house, the better of the even and the odd positions, gets 3 from the street 2, 1, 1, 2, although houses 0 and 3 give 4.

- **State:** $R(i)$ is the most that can be taken from houses $0$ to $i$, with $R(i) = 0$ for $i < 0$.
- **Recurrence:** look at house $i$. If it is skipped, the best is $R(i-1)$. If it is robbed, house $i - 1$ must be skipped, and the best is $a[i] + R(i-2)$. So $R(i) = \max(R(i-1),\ a[i] + R(i-2))$.
- **Order:** left to right. **Answer:** $R(n-1)$.

The table for the street 2, 7, 9, 3, 1 shows both options at each house, skip $= R(i-1)$ and rob $= a[i] + R(i-2)$, with the cash $a[i]$ of house $i$ in brackets:

| house $i$ ($a[i]$) | skip, rob | $R(i)$ |
|--:|--:|--:|
| 0 (2) | 0, 2 | 2 |
| 1 (7) | 2, 7 | 7 |
| 2 (9) | 7, 11 | 11 |
| 3 (3) | 11, 10 | 11 |
| 4 (1) | 11, 12 | 12 |

The state needs only an index, because whether house $i - 1$ was robbed is settled inside $R(i-1)$ and $R(i-2)$. Each entry reads the two before it, so two variables replace the table, as in Fibonacci.

**Houses in a circle.** LeetCode 213 puts the houses around a circle, so the first and the last house are neighbours too. A state that is only an index cannot tell, at the last house, whether house 0 was robbed. Rather than enlarge the state, split the problem: in every allowed plan house 0 is skipped or the last house is skipped, so the answer is the better of the row problems on houses 1 to $n - 1$ and on houses 0 to $n - 2$. For the same five houses in a circle these give 10 and 11, so the answer is 11; the plan 2 + 9 + 1 is no longer allowed, because houses 0 and 4 are now neighbours. A single house needs a case of its own, since both rows would then be empty.

```c title="robber.c"
#include <stdio.h>

int max(int x, int y) { return x > y ? x : y; }

// the best total from houses a[lo..hi] standing in a row
int rob_row(const int a[], int lo, int hi) {
    int before = 0, best = 0;            // R(i-2) and R(i-1)
    for (int i = lo; i <= hi; i++) {
        int now = max(best, a[i] + before);
        before = best;
        best = now;
    }
    return best;
}

// houses in a circle: house 0 or house n-1 stays unrobbed
int rob_circle(const int a[], int n) {
    if (n == 1)
        return a[0];
    return max(rob_row(a, 1, n - 1), rob_row(a, 0, n - 2));
}

int main(void) {
    int street[] = {2, 7, 9, 3, 1}, b[] = {2, 1, 1, 2};
    printf("row %d, circle %d\n", rob_row(street, 0, 4),
           rob_circle(street, 5));
    printf("row %d\n", rob_row(b, 0, 3));
    return 0;
}
```

The program prints 12 for the street, 11 for the circle and 4 for the street 2, 1, 1, 2. Both versions take $\Theta(n)$ time and $\Theta(1)$ auxiliary space.

<Quiz id="q4" />

## Coin change: the fewest coins {#coin-min}

LeetCode 322 gives a set of coin values and an amount. With as many coins of each value as needed, what is the smallest number of coins that adds up to the amount, if any combination does? With coins 1, 2 and 5 the amount 11 needs 3 coins, for example 5 + 5 + 1.

- **State:** $M(a)$ is the fewest coins that make the amount $a$, or $\infty$ if no combination does.
- **Recurrence:** the last coin paid is some value $c \le a$, and the coins before it make $a - c$, with as few coins as possible. So $M(a) = 1 + \min_{c \le a} M(a - c)$, where the minimum of no values is $\infty$.
- **Base case:** $M(0) = 0$. **Order:** $a = 1, 2, \dots$ up to the amount. **Answer:** $M(\text{amount})$.

Figure 2 shows the table for coins 1, 2 and 5. The last entry looks back 1, 2 and 5 places, finds 2, 3 and 2 coins, and adds one coin to the smallest.

![A row of twelve cells for the amounts 0 to 11 holding M(a) = 0, 1, 1, 2, 2, 1, 2, 2, 3, 3, 2, 3. Curved arrows run from the cells for 10, 9 and 6 to the cell for 11. Below: M(11) = 1 + min(M(10), M(9), M(6)) = 1 + min(2, 3, 2) = 3.](figures/coin-min-table.svg)

*Figure 2. The fewest coins for each amount up to 11 with coins 1, 2 and 5. Each entry adds one coin to the best of the entries 1, 2 and 5 places to its left.*

The program below marks an impossible amount with $\text{amount} + 1$ coins. That is more than any real answer needs, since every coin is worth at least 1, so it plays the role of $\infty$ and adding 1 to it cannot overflow. The function returns whether the amount can be made and passes the count back through a pointer.

```c title="coins.c"
#include <stdio.h>
#include <stdbool.h>

// fewest coins for amount <= 100; false if impossible
bool min_coins(const int c[], int k, int amount, int *out) {
    int m[101] = {0};                // m[0] = 0: no coins for 0
    for (int a = 1; a <= amount; a++) {
        m[a] = amount + 1;           // more than any real answer
        for (int j = 0; j < k; j++)
            if (c[j] <= a && m[a - c[j]] + 1 < m[a])
                m[a] = m[a - c[j]] + 1;
    }
    if (m[amount] > amount)
        return false;
    *out = m[amount];
    return true;
}

int main(void) {
    int coins[] = {1, 2, 5}, twos[] = {2}, n;
    for (int a = 0; a <= 11; a++)
        if (min_coins(coins, 3, a, &n))
            printf(a > 0 ? " %d" : "%d", n);
    if (!min_coins(twos, 1, 3, &n))
        printf("\n3 from coins of 2: impossible\n");
    return 0;
}
```

```text output-of="coins.c"
0 1 1 2 2 1 2 2 3 3 2 3
3 from coins of 2: impossible
```

<SeeLink src="verify/see/coins.c" label="Step through this in See" />

The table has one entry per amount, and each entry tries every coin, so the time is $\Theta(A k)$ for the amount $A$ and $k$ coin values, and the space is $\Theta(A)$. The loops can also be nested the other way round, with the coins outside and the amounts inside. The table comes out the same, because a minimum does not depend on the order in which the candidates are seen. For counting, the order matters, as the section on [counting the ways](#coin-ways) shows.

The table gives the number of coins. To list the coins, store for each amount the coin that achieved its minimum and follow these coins back from the amount. With the loop above, which keeps the first coin that reaches the minimum, the walk back from 11 gives 1, 5 and 5. The [next chapter](/dynamic-programming-patterns#knapsack-reconstruct) treats this reconstruction in general.

> [!DEEPER] Going deeper: why Θ(Ak) is not polynomial
> The running time $\Theta(Ak)$ looks polynomial, but the input states the amount with only about $\log_2 A$ bits. Doubling the number of digits of the amount squares the amount, and the table grows with it, so the time is exponential in the length of the input. An algorithm that is polynomial in the numeric value of its input, but not in its length, is called pseudo-polynomial. Change-making with arbitrary coin values is [NP-hard](/p-np-and-intractability#np-complete), so no algorithm polynomial in the length of the input is known for it. The table method is still the right tool whenever the amount itself is moderate, as it is in every interview version.

## Greedy versus dynamic programming {#greedy-vs-dp}

A cashier gives change greedily: take the largest coin that fits, subtract it, and repeat. With coins 1, 5, 10 and 25 and the amount 30, the greedy rule pays 25 and 5, two coins, which is the best possible. The [greedy chapter](/greedy-algorithms#coin-change) showed that the rule can fail. With coins 1, 3 and 4 and the amount 6, it pays 4, 1 and 1, three coins, while 3 + 3 needs only two. Taking the 5 out of the first set breaks it as well: for 30 with coins 1, 10 and 25, the greedy rule pays 25 and five coins of 1, six coins in all, against three coins of 10.

The table finds the two-coin answer for 6 because it tries every last coin:

$$
\begin{aligned}
M(6) &= 1 + \min\bigl(M(5), M(3), M(2)\bigr)\\
&= 1 + \min(2, 1, 2) = 2.
\end{aligned}
$$

A greedy algorithm commits to one choice at every step and never reconsiders it. It is correct only for problems with the greedy-choice property, which has to be proved for each problem, usually by an [exchange argument](/greedy-algorithms#exchange-argument). Coin systems for which the greedy rule is optimal for every amount are called canonical, and the 1, 5, 10, 25 system is one of them. Dynamic programming needs only optimal substructure, so it is correct for every set of coins, at the price of filling the whole table. The richest-house-first rule for the robber failed for the same reason: the best choice now depends on choices that come later.

> [!DEEPER] Going deeper: testing a coin system
> Kozen and Zaks proved that if the greedy rule is not optimal for some amount, then it already fails for some amount below the sum of the two largest coins. So comparing the greedy answer with $M(a)$ for every amount up to that sum decides whether a coin system is canonical. For coins 1, 3 and 4 the sum is 7, and the counterexample 6 lies below it.

<Quiz id="q5" />

## Coin change: counting the ways {#coin-ways}

LeetCode 518 asks a different question about the same coins: in how many ways can the amount be paid, where a way is a combination of coins, so that 1 + 2 + 2 and 2 + 1 + 2 count as the same way? With coins 1, 2 and 5 the amount 5 can be paid in 4 ways: 5, 2+2+1, 2+1+1+1 and 1+1+1+1+1.

Copying the recurrence of the previous section gives $N(a) = \sum_{c \le a} N(a - c)$, which splits the payments by their last coin. That counts sequences of coins: 2 + 1 + 2 ends with a 2 and 2 + 2 + 1 ends with a 1, so they fall into different groups and are both counted. For the amount 5 this gives 9. It answers a different problem, LeetCode 377, and climbing stairs is the same count with the coins 1 and 2.

To count each combination once, introduce the coin values one at a time.

- **State:** $N_j(a)$ is the number of ways to pay $a$ with the first $j$ coin values only.
- **Recurrence:** either no coin of value $c_j$ is used, which leaves $N_{j-1}(a)$ ways, or at least one is, and removing one of them leaves a payment of $a - c_j$ that may still use $c_j$. So $N_j(a) = N_{j-1}(a) + N_j(a - c_j)$.
- **Base cases:** with no coin values there is one way to pay 0 and none to pay more.

The program keeps one row for $N_j$ and updates it in place, with the coins in the outer loop and the amounts increasing in the inner loop. When `w[a - c[j]]` is read, it already holds the new row's value $N_j(a - c_j)$, which is exactly what the recurrence asks for. Figure 3 shows the row after each coin and, below it, the sequence counts.

![Top: a table with columns for the amounts 0 to 5. The row at the start reads 1 0 0 0 0 0, after coin 1 it reads 1 1 1 1 1 1, after coin 2 it reads 1 1 2 2 3 3, and after coin 5 it reads 1 1 2 2 3 4. Bottom: one row for sequences, 1 1 2 3 5 9.](figures/coin-ways.svg)

*Figure 3. Coins in the outer loop count combinations: 4 ways to pay 5. Amounts in the outer loop count sequences: 9.*

```c title="ways.c"
#include <stdio.h>

// combinations: each multiset of coins is counted once
long long combinations(const int c[], int k, int amount) {
    long long w[101] = {1};          // w[0] = 1: pay 0 with no coins
    for (int j = 0; j < k; j++)      // coins outside
        for (int a = c[j]; a <= amount; a++)
            w[a] += w[a - c[j]];
    return w[amount];
}

// sequences: 1+2 and 2+1 are counted separately
long long sequences(const int c[], int k, int amount) {
    long long w[101] = {1};
    for (int a = 1; a <= amount; a++)    // amounts outside
        for (int j = 0; j < k; j++)
            if (c[j] <= a)
                w[a] += w[a - c[j]];
    return w[amount];
}

int main(void) {
    int c[] = {1, 2, 5};
    for (int a = 5; a <= 11; a += 6)
        printf("amount %d: %lld combinations, %lld sequences\n", a,
               combinations(c, 3, a), sequences(c, 3, a));
    return 0;
}
```

The program prints 4 combinations and 9 sequences for the amount 5, and 11 combinations and 218 sequences for the amount 11. Both versions take $\Theta(Ak)$ time and $\Theta(A)$ space. Counts grow quickly with the amount, which is why the table holds `long long`.

<Quiz id="q6" />

## Longest increasing subsequence {#lis}

A subsequence keeps some elements of an array in their original order, though not necessarily next to each other. LeetCode 300 asks for the length of the longest strictly increasing subsequence. In 10, 9, 2, 5, 3, 7, 101, 18 it is 4, for example 2, 3, 7, 18 or 2, 5, 7, 101.

The state needs care here. A first attempt, "L(i) is the length of the longest increasing subsequence of the first $i + 1$ elements", leads to no recurrence: whether $a[i]$ can extend a subsequence depends on that subsequence's last element, and $L(i-1)$ does not record it. Putting the end into the state fixes this.

- **State:** $E(i)$ is the length of the longest increasing subsequence that ends with $a[i]$.
- **Recurrence:** the element before $a[i]$, if there is one, is some $a[j]$ with $j < i$ and $a[j] < a[i]$. So $E(i) = 1 + \max\{E(j) : j < i,\ a[j] < a[i]\}$, and $E(i) = 1$ when no such $j$ exists.
- **Answer:** the largest $E(i)$ over all $i$.

| $i$ | $a[i]$ | $E(i)$ |
|--:|--:|--:|
| 0 | 10 | 1 |
| 1 | 9 | 1 |
| 2 | 2 | 1 |
| 3 | 5 | 2 |
| 4 | 3 | 2 |
| 5 | 7 | 3 |
| 6 | 101 | 4 |
| 7 | 18 | 4 |

The answer is the maximum, which need not be the last entry: in 1, 2, 3, 0 the last entry is 1 while the answer is 3. Returning the last entry is a common bug, and the example above happens to hide it. The same kind of state, "the best one that ends at index $i$", gives Kadane's algorithm for the maximum subarray in [the prefix sums chapter](/prefix-sums-and-subarray-problems#kadane).

```c title="lis.c"
#include <stdio.h>

// length of the longest strictly increasing subsequence, n <= 100
int lis(const int a[], int n) {
    int e[100], best = 0;           // e[i]: longest one ending with a[i]
    for (int i = 0; i < n; i++) {
        e[i] = 1;
        for (int j = 0; j < i; j++)
            if (a[j] < a[i] && e[j] + 1 > e[i])
                e[i] = e[j] + 1;
        if (e[i] > best)
            best = e[i];
    }
    return best;
}

int main(void) {
    int a[] = {10, 9, 2, 5, 3, 7, 101, 18}, b[] = {1, 2, 3, 0};
    printf("%d %d\n", lis(a, 8), lis(b, 4));
    return 0;
}
```

The program prints 4 and 3. There are $n$ states and each scans up to $n$ earlier entries, so the time is $\Theta(n^2)$ and the space $\Theta(n)$. No two-variable trick applies, because $E(i)$ may read any earlier entry. Changing `a[j] < a[i]` to `a[j] <= a[i]` gives the longest non-decreasing subsequence: for 7, 7, 7, 7 the strict version gives 1 and the non-decreasing one 4.

> [!DEEPER] Going deeper: the O(n log n) method
> Keep an array `tails` in which `tails[k]` is the smallest last element of any increasing subsequence of length $k + 1$ seen so far. The array is always sorted. For each new element $x$, find the first entry that is at least $x$ with a [lower-bound binary search](/binary-search#lower-upper) and replace it by $x$, or append $x$ if every entry is smaller. The length of `tails` at the end is the answer.
>
> On 10, 9, 2, 5, 3, 7, 101, 18 the array becomes [10], [9], [2], [2, 5], [2, 3], [2, 3, 7], [2, 3, 7, 101] and finally [2, 3, 7, 18], of length 4. Each element costs one binary search, so the time is $\Theta(n \log n)$. The method is called patience sorting, after a card game in which cards are dealt onto piles.
>
> The array `tails` is not itself an increasing subsequence in general: on 3, 4, 1 it ends as [1, 4], although 1 comes after 4 in the input. To recover a subsequence, store with each element the index of the element before it. For the non-decreasing version, search for the first entry greater than $x$ (an upper bound) instead.

<Quiz id="q7" />

## Paths through a grid {#grid-paths}

In LeetCode 62 a robot starts in the top-left cell of a grid with $m$ rows and $n$ columns and moves only right or down. How many different paths reach the bottom-right cell? The state now has two indices.

- **State:** $P(i, j)$ is the number of paths from the start to the cell in row $i$ and column $j$.
- **Recurrence:** the last move came from the cell above or from the cell to the left, so $P(i, j) = P(i-1, j) + P(i, j-1)$.
- **Base cases:** every cell in the top row or the left column has exactly one path, straight along the edge.
- **Order:** row by row, left to right. **Answer:** $P(m-1, n-1)$.

![A grid of 3 rows and 7 columns. The top row holds 1 in every cell, the middle row 1, 2, 3, 4, 5, 6, 7, and the bottom row 1, 3, 6, 10, 15, 21, 28. The cell holding 10 is shaded amber, and the two cells it adds, the 4 above it and the 6 to its left, are shaded blue. The top-left cell is marked start and the bottom-right cell, holding 28, is marked goal.](figures/grid-paths.svg)

*Figure 4. Paths in a grid with 3 rows and 7 columns. Every cell adds the cell above and the cell to the left, as 4 + 6 = 10 shows; 28 paths reach the goal.*

A closed formula exists for this case. Every path makes $m - 1$ moves down and $n - 1$ moves right in some order, and choosing which of the $m + n - 2$ moves go down fixes the path, so there are $\binom{m+n-2}{m-1}$ paths; for 3 rows and 7 columns, $\binom{8}{2} = 28$. The table method keeps working when the formula stops: blocked cells (LeetCode 63) get $P = 0$, and cells with costs turn the sum into a minimum, as in the problem below.

One row of the table is enough. Before `row[j]` is updated it still holds the value from the row above, and `row[j - 1]` already holds the value of the current row, so `row[j] += row[j - 1]` is the recurrence.

```c title="grid.c"
#include <stdio.h>

// right-and-down paths across an m x n grid, n <= 100
long long unique_paths(int m, int n) {
    long long row[100];
    for (int j = 0; j < n; j++)
        row[j] = 1;                  // the top row: one path to each cell
    for (int i = 1; i < m; i++)
        for (int j = 1; j < n; j++)
            row[j] += row[j - 1];    // above plus left
    return row[n - 1];
}

int main(void) {
    printf("3 x 3: %lld\n", unique_paths(3, 3));
    printf("3 x 7: %lld\n", unique_paths(3, 7));
    printf("10 x 10: %lld\n", unique_paths(10, 10));
    return 0;
}
```

The program prints 6, 28 and 48620 paths. The time is $\Theta(mn)$, and the space is $\Theta(n)$ in place of the $\Theta(mn)$ of the full table.

**Problem (LeetCode 64, minimum path sum).** Each cell of the grid below holds a cost. Moving only right or down, find the cheapest path from the top-left to the bottom-right cell, where a path costs the sum of the cells it visits, both ends included.

| | col 0 | col 1 | col 2 |
|:--|--:|--:|--:|
| row 0 | 1 | 3 | 1 |
| row 1 | 1 | 5 | 1 |
| row 2 | 4 | 2 | 1 |

> [!SOLUTION] Show solution
> 1. State: $D(i, j)$ is the cheapest cost of a path from the start to cell $(i, j)$, including both cells. Recurrence: $D(i, j) = g(i, j) + \min(D(i-1, j), D(i, j-1))$, where a neighbour outside the grid is left out of the minimum. Base case: $D(0, 0) = g(0, 0) = 1$.
> 2. The top row adds up along the edge, 1, 4, 5, and so does the left column, 1, 2, 6.
> 3. The middle cell is $5 + \min(4, 2) = 7$, and the next cell in that row is $1 + \min(5, 7) = 6$.
> 4. In the bottom row, $D(2, 1) = 2 + \min(7, 6) = 8$ and $D(2, 2) = 1 + \min(6, 8) = 7$.
> 5. The cheapest path costs 7. It goes right, right, down, down through the cells 1, 3, 1, 1, 1:
>
>    $$
>    1 + 3 + 1 + 1 + 1 = 7.
>    $$

<Quiz id="q8" />

## Interview problems {#interview}

The classic interview questions on this chapter's material have been solved above: LeetCode 70 (Climbing Stairs), 198 and 213 (House Robber and House Robber II), 322 (Coin Change), 518 (Coin Change II), 300 (Longest Increasing Subsequence), 62 (Unique Paths) and 64 (Minimum Path Sum). Two more apply the same one-dimensional pattern to strings. In both, the state is a prefix of the string, and the recurrence looks at the last piece.

**Problem 1 (Word Break, LeetCode 139).** Given a string $s$ and a list of words, decide whether $s$ can be cut into pieces that are all words of the list, where words may be used more than once. For example, "leetcode" with the words "leet" and "code" can be cut, while "catsandog" with the words "cats", "dog", "sand", "and" and "cat" cannot.

> [!SOLUTION] Show solution
> 1. State: $B(i)$ is true when the first $i$ characters of $s$ can be cut into words. Base case: $B(0)$ is true, since the empty prefix needs no words.
> 2. Recurrence: the last word ends at position $i$. So $B(i)$ is true when some word $w$ of length $\ell \le i$ has $B(i - \ell)$ true and equals the last $\ell$ characters of the prefix.
> 3. For "leetcode", $B(4)$ is true because the first four characters are "leet", and $B(8)$ is true because $B(4)$ is true and the last four characters are "code". The answer $B(8)$ is true.
> 4. For "catsandog", $B(3)$ and $B(4)$ are true ("cat", "cats") and $B(7)$ is true ("cat" + "sand" or "cats" + "and"). The only word that could end the string is "dog", which would need $B(6)$, and $B(6)$ is false, so the answer $B(9)$ is false.
> 5. With $n$ characters and $k$ words of length at most $L$, there are $n + 1$ states, each tries $k$ words and compares up to $L$ characters, so the time is $O(nkL)$. A plain recursion that tries every cut takes exponential time on inputs such as a long run of the letter a followed by b, with the words a, aa and aaa: every way of cutting the run into these words is tried before the b makes each attempt fail.

**Problem 2 (Decode Ways, LeetCode 91).** The letters are encoded as numbers, A as 1 up to Z as 26. Given a string of digits, count the ways to decode it. For example, "226" decodes as BZ (2 26), VF (22 6) and BBF (2 2 6), so there are 3 ways.

> [!SOLUTION] Show solution
> 1. State: $D(i)$ is the number of decodings of the first $i$ digits, with $D(0) = 1$.
> 2. Recurrence: the last letter uses one digit or two. One digit works if that digit is not 0, and adds $D(i-1)$. Two digits work if they form a number from 10 to 26, and add $D(i-2)$.
> 3. For "226": $D(1) = 1$; $D(2) = 1 + 1 = 2$, since 2 and 22 are both letters; $D(3) = 2 + 1 = 3$, since 6 and 26 are both letters.
> 4. The digit 0 needs care. For "06", the 0 is no letter and 06 is not a two-digit code, so $D(1) = 0$, $D(2) = 0$ and there is no decoding. For "11106" the values are 1, 1, 2, 3, 2, 2, so there are 2 decodings, AAJF and KJF.
> 5. This is climbing stairs in which some moves are forbidden by the digits, with $\Theta(n)$ time and $\Theta(1)$ space when only the last two values are kept.

The [next chapter](/dynamic-programming-patterns) keeps the five questions and changes the shape of the state: two indices for two strings in the longest common subsequence and the edit distance, an item and a remaining capacity for the knapsack problems, and an interval of a chain for matrix-chain multiplication.
