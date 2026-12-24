---
title: "DP One Dimension 1: Counting Stair Climbs and Fibonacci by Memo and Table"
slug: "dp-one-dimension-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two one-dimensional dynamic programming problems with a two-term recurrence: counting the ways to climb a staircase, and the n-th Fibonacci number computed top down with a memo and bottom up with a table."
tags: [data-structures, algorithms, interview-problems, dp-one-dimension, c]
series: "Data Structures and Algorithms"
series_order: 157
teaches: [lc70-climbing-stairs, lc509-fibonacci-number]
mentions: [fibonacci-dp, climbing-stairs]
prerequisites: [dynamic-programming]
merged_from: []
---

[Dynamic programming](/dynamic-programming#memo-and-table) answers a question by combining the answers to smaller questions of the same kind and by keeping every answer, so that no question is solved twice. In the one-dimensional problems the question is described by a single number, such as a step of a staircase or a position in a sequence, and the answers form one row of values. Each problem is settled by five decisions, which [the theory chapter](/dynamic-programming#state-design) calls the state, the recurrence, the base cases, the order of evaluation and the cell that holds the answer.

This chapter has two problems of the simplest kind. The first counts the ways to climb a staircase, and the second computes a Fibonacci number twice, once with a memo and once with a table. Both have a recurrence with two terms, so they are a good place to see the five decisions without any other difficulty.

## How to recognise this pattern {#recognise}

A problem is a candidate for one-dimensional dynamic programming when most of these signs are present.

- The input is a number $n$ or a sequence of $n$ items, and the question asks for a count, a minimum, a maximum or a yes or no answer for the whole input.
- The last decision can be made in only a few ways, and each way leaves a smaller problem of the same kind, such as the same staircase with fewer steps.
- A plain recursive solution asks the same smaller question again and again, so the number of different questions is small compared with the number of calls.
- The answer for position $i$ needs only a fixed number of earlier answers, or a simple summary of all of them.

If a simple rule, such as always taking the largest coin, already gives the best answer, the problem needs a [greedy algorithm](/greedy-algorithms) instead. If the smaller problems never repeat, as in [merge sort](/merge-sort#recurrence), a table has nothing to remember.

## Ways to climb the stairs {#lc70}

Practise it on LeetCode: 70. Climbing Stairs.

A staircase has $n$ steps. In one move you climb one step or two steps. In how many different sequences of moves can you go from the ground to the top step? Two sequences are different when they differ in some move, so a climb of one step and then two steps is different from a climb of two steps and then one step.

For a staircase of 4 steps the sequences are `1+1+1+1`, `1+1+2`, `1+2+1`, `2+1+1` and `2+2`, which makes 5 ways. Our running example is a staircase of 6 steps, which has 13 ways.

### Brute force {#lc70-brute}

The direct approach tries every first move. If the staircase has $n$ steps left, a first move of one step leaves $n - 1$ steps and a first move of two steps leaves $n - 2$ steps, so the number of ways is the sum of the two counts for the shorter staircases. The function stops with the answer 1 when no steps are left, because the climb is finished, and with the answer 0 when the move overshoots the top.

This program counts the calls as well as the ways. The call count obeys $c(n) = 1 + c(n-1) + c(n-2)$, and it grows by the same factor as the answer itself, roughly 1.6 for each added step. The program shows how quickly this becomes unusable.

The brute force takes 41 calls for 6 steps and more than 535 million calls for 40 steps. The calls for the small staircases are 1, 3, 5, 9, 15, 25 and 41 for 0 to 6 steps. The call tree for 6 steps asks for the number of ways to climb 2 steps many times, and each repeat does all of its work again. A staircase of 40 steps has only 41 different questions, one for each smaller height, so almost all of the 535 million calls are repeats.

<details><summary>Brute force program</summary>

```c title="climb_brute.c"
#include <stdio.h>

static unsigned long calls;

/* every way, by trying a 1-step or a 2-step first */
int climb_brute(int n)
{
    calls++;
    if (n < 0)
        return 0;
    if (n == 0)
        return 1;
    return climb_brute(n - 1) + climb_brute(n - 2);
}

int main(void)
{
    int k, ways;
    int sizes[] = {6, 20, 30, 40};

    for (k = 0; k < 4; k++) {
        calls = 0;
        ways = climb_brute(sizes[k]);
        printf("n = %d: %d ways, %lu calls\n", sizes[k], ways, calls);
    }
    return 0;
}
```

```text output-of="climb_brute.c"
n = 6: 13 ways, 41 calls
n = 20: 10946 ways, 35421 calls
n = 30: 1346269 ways, 4356617 calls
n = 40: 165580141 ways, 535828591 calls
```

</details>

### The key observation {#lc70-idea}

The number of ways to reach step $i$ can be written $W(i)$. The last move onto step $i$ started either on step $i - 1$ (a move of one step) or on step $i - 2$ (a move of two steps). These two groups of climbs have nothing in common, and together they contain every climb to step $i$, so

$$W(i) = W(i-1) + W(i-2).$$

The recurrence needs two starting values. There is one way to be on the ground, which is to make no move, so $W(0) = 1$, and there is one way to reach step 1, so $W(1) = 1$.

An interviewer wants to hear two things at this point. First, why the two cases cover everything and do not overlap: the last move is either of one step or of two steps and cannot be both. Second, that $W(i)$ depends only on the two values just before it. A step is therefore computed from the previous two steps and the answers before them are never needed again, which means that two variables are enough and no array is required.

### The solution in C {#lc70-code}

The solution computes $W(i)$ for $i = 2, 3, \dots, n$ from left to right. Two variables hold the two latest values, `a` for $W(i-2)$ and `b` for $W(i-1)$. They start at $W(0) = 1$ and $W(1) = 1$.

Each round of the loop forms `next = a + b`, then moves the window one step to the right with `a = b` and `b = next`. After the round for $i$, the variable `b` holds $W(i)$, so the function returns `b`. For $n = 1$ the loop does not run and `b` is the correct answer 1. The same holds for $n = 0$, since `b` also starts at 1.

The program prints the answer for 1 to 6 steps. The values 1, 2, 3, 5, 8 and 13 are the Fibonacci numbers, and the staircase with 6 steps has 13 ways, matching the example above.

```c title="climb.c"
#include <stdio.h>

/* ways to climb n steps, 1 or 2 at a time (n <= 45) */
int climb(int n)
{
    /* a = ways(0) = 1, b = ways(1) = 1 */
    int a = 1, b = 1, next, i;

    for (i = 2; i <= n; i++) {
        next = a + b;
        a = b;
        b = next;
    }
    return b;
}

int main(void)
{
    int n;

    for (n = 1; n <= 6; n++)
        printf("climb(%d) = %d\n", n, climb(n));
    return 0;
}
```

```text id="lc70-out" output-of="climb.c"
climb(1) = 1
climb(2) = 2
climb(3) = 3
climb(4) = 5
climb(5) = 8
climb(6) = 13
```

<SeeLink src="verify/see/climb.c" output="lc70-out" label="Step through this in See" />

<Quiz id="q1" />

### Trace on our example {#lc70-trace}

The trace runs the same function on $n = 6$ and prints both variables after every round. It starts with `a = 1` and `b = 1`. In the round for step 2, `next` is $1 + 1 = 2$, so the window moves to `a = 1`, `b = 2`. In the round for step 3, `next` is $1 + 2 = 3$ and the window becomes `a = 2`, `b = 3`. Step 4 gives $2 + 3 = 5$, step 5 gives $3 + 5 = 8$, and step 6 gives $5 + 8 = 13$. After the last round `b` is 13, which is the answer.

Every line of the trace repeats the same pattern: the old `b` becomes the new `a`, and the sum becomes the new `b`. The values in `b` are the ways to reach step 2, 3, 4, 5 and 6, and the earlier values disappear once they are two steps behind.

<details><summary>Trace of the run</summary>

```text id="lc70-trace" output-of="climb_trace.c"
start: n=6 a=1 b=1
i=2: next=a+b=1+1=2  then a=1 b=2
i=3: next=a+b=1+2=3  then a=2 b=3
i=4: next=a+b=2+3=5  then a=3 b=5
i=5: next=a+b=3+5=8  then a=5 b=8
i=6: next=a+b=5+8=13  then a=8 b=13
answer: 13
```

</details>

### Cost and edge cases {#lc70-cost}

**Time.** The loop runs $n - 1$ times, from $i = 2$ to $i = n$, and each round does one addition and two assignments. The time is $O(n)$. **Space.** Three integer variables are used, however large $n$ is, so the space is $O(1)$. A version with an array $W[0..n]$ has the same time and uses $O(n)$ space, and it is the better choice when the intermediate values are needed later.

**Edge cases.**

- For $n = 0$ the function returns 1, the empty climb. Most statements promise $n \ge 1$, but the code is also right for 0.
- The answer is a Fibonacci number: $W(n)$ equals $F(n+1)$. For $n = 45$ the answer is 1836311903, which fits in a 32-bit `int` (the largest value is 2147483647). For $n = 46$ the answer is 2971215073, which does not fit, so a larger type is needed beyond 45 steps.
- There are no negative or duplicate inputs to worry about, because the only input is a single count.

> [!NOTE] Interview corner
> **What to say aloud.** "Let $W(i)$ be the number of ways to reach step $i$. The last move came from step $i-1$ or step $i-2$, so $W(i) = W(i-1) + W(i-2)$ with $W(0) = W(1) = 1$. The recursion repeats the same questions, so I will go from small to large and keep only the last two values. That gives $O(n)$ time and $O(1)$ space."
>
> **Usual follow-ups.** Allow moves of 1, 2 or 3 steps: the recurrence gets a third term and the loop keeps three variables. Some steps are broken and cannot be stood on: set $W(i) = 0$ for those steps and the same recurrence works. What happens when the answer is too large for an `int`: use a wider type, or ask whether the answer is wanted modulo some number.
>
> **Classic mistakes.** Setting $W(0) = 0$, which makes every later value too small: the loop would then print 3 for 4 steps instead of 5. Returning `a` instead of `b`. Writing the base cases only for $n = 1$ and $n = 2$ and forgetting that a staircase of 0 steps is possible when the input allows it.

<Quiz id="q2" />

## The n-th Fibonacci number, by memo and by table {#lc509}

Practise it on LeetCode: 509. Fibonacci Number.

The Fibonacci sequence starts with 0 and 1, and every later number is the sum of the two numbers before it: 0, 1, 1, 2, 3, 5, 8, 13, 21 and so on. Given $n$ with $0 \le n \le 46$, find the $n$-th number, counting from index 0. The upper limit is the last value of $n$ whose answer fits in an `int`: the number at index 46 is 1836311903, and the one at index 47 is 2971215073, which is above the largest `int`, 2147483647.

Our example is $n = 8$, whose answer is 21. This problem is close to the staircase problem. The number of ways to climb $n$ steps is the Fibonacci number at index $n + 1$, because the staircase starts with $W(0) = W(1) = 1$ while the Fibonacci numbers start with 0 and 1. The two problems use the same recurrence, and this chapter solves the second one in two different styles.

### Brute force {#lc509-brute}

The definition is already a recursive program: the answer for $n$ is $n$ itself when $n \le 1$, and otherwise the sum of the answers for $n - 1$ and $n - 2$. Nothing is stored. The program counts its calls, as the one for stairs does.

The calls satisfy $c(n) = 1 + c(n-1) + c(n-2)$ with $c(0) = c(1) = 1$, and the solution is $c(n) = 2F(n+1) - 1$. The number of calls therefore grows as fast as the answer does.

Computing the 8th number takes 67 calls, and the 40th takes 331,160,281 calls, although only 41 different questions are ever asked. For the 5th number, the recursive tree has 15 calls, and the number at index 2 is computed 3 times. Plain recursion pays for the same question again every time it is repeated.

<details><summary>Brute force program</summary>

```c title="fib_brute.c"
#include <stdio.h>

static unsigned long calls;

/* the definition itself as recursion, nothing is stored */
int fib_brute(int n)
{
    calls++;
    if (n <= 1)
        return n;
    return fib_brute(n - 1) + fib_brute(n - 2);
}

int main(void)
{
    int k, v;
    int sizes[] = {8, 20, 30, 40};

    for (k = 0; k < 4; k++) {
        calls = 0;
        v = fib_brute(sizes[k]);
        printf("fib(%d) = %d, %lu calls\n", sizes[k], v, calls);
    }
    return 0;
}
```

```text output-of="fib_brute.c"
fib(8) = 21, 67 calls
fib(20) = 6765, 21891 calls
fib(30) = 832040, 2692537 calls
fib(40) = 102334155, 331160281 calls
```

</details>

<Quiz id="q3" />

### The key observation {#lc509-idea}

The recurrence $F(n) = F(n-1) + F(n-2)$ is already correct, and the slowness comes only from the repeated questions. There are just $n + 1$ different questions, $F(0)$ to $F(n)$, so each can be answered once and then reused. There are two ways to do this.

In the **top-down** way, called memoization, the recursion stays as it is and a table of answers is added. When a call finds its answer in the table, it returns at once. Otherwise the call computes the answer by the recursion and stores it before returning. The recursion decides the order in which the cells are filled.

In the **bottom-up** way, called tabulation, a loop fills the table from index 0 up to $n$. Because the loop goes from left to right, the two cells that a step needs are already filled when it is reached.

Both are $O(n)$. The table version reads only the last two cells at each step, so it can shrink to the two variables of the staircase program.

### The solution in C {#lc509-code}

The program has three functions. `fib_memo` is the top-down version, `fib_table` is the bottom-up version, and `fib` is a small wrapper that prepares a fresh memo for `fib_memo`. The wrapper is shown here. It sets every cell of the memo to -1, which means that the answer is not known yet.

The memo needs a marker for "not known yet". The value 0 cannot be that marker, because 0 is the true answer for $n = 0$, and a stored 0 would look like an empty cell. A negative number such as -1 is never a Fibonacci number, so it is a safe marker.

Inside `fib_memo`, the base case returns $n$ itself for $n \le 1$, which gives 0 for index 0 and 1 for index 1 without a special case for each. Then the function tests the memo: a value that is not -1 is returned immediately. Otherwise it makes the two recursive calls, stores their sum in `memo[n]` and returns that stored value. In `fib_table`, the cells `f[0]` and `f[1]` are set to the base values, and a loop from 2 to $n$ fills `f[i]` as the sum of the two cells to its left. The answer is `f[n]`.

The program prints the first nine numbers, with the memo answer and the table answer side by side. Both agree, and index 8 gives 21.

```c id="lc509-core"
/* the memo version with a fresh cache (n <= 46) */
int fib(int n)
{
    int memo[MAXN + 1], i;

    for (i = 0; i <= n; i++)
        memo[i] = -1;        /* not known yet */
    return fib_memo(n, memo);
}
```

<details><summary>Full program</summary>

```c title="fib.c"
#include <stdio.h>

#define MAXN 46

/* top down: an answer is stored the first time it is found */
int fib_memo(int n, int memo[])
{
    if (n <= 1)
        return n;
    if (memo[n] != -1)       /* already known */
        return memo[n];
    memo[n] = fib_memo(n - 1, memo)
            + fib_memo(n - 2, memo);
    return memo[n];
}

/* bottom up: fill f[0..n] from left to right */
int fib_table(int n)
{
    int f[MAXN + 1], i;

    f[0] = 0;
    f[1] = 1;
    for (i = 2; i <= n; i++)
        f[i] = f[i - 1] + f[i - 2];
    return f[n];
}

/* the memo version with a fresh cache (n <= 46) */
int fib(int n)
{
    int memo[MAXN + 1], i;

    for (i = 0; i <= n; i++)
        memo[i] = -1;        /* not known yet */
    return fib_memo(n, memo);
}

int main(void)
{
    int n;

    for (n = 0; n <= 8; n++)
        printf("fib(%d) = %d by memo, %d by table\n",
               n, fib(n), fib_table(n));
    return 0;
}
```

</details>

```text id="lc509-out" output-of="fib.c"
fib(0) = 0 by memo, 0 by table
fib(1) = 1 by memo, 1 by table
fib(2) = 1 by memo, 1 by table
fib(3) = 2 by memo, 2 by table
fib(4) = 3 by memo, 3 by table
fib(5) = 5 by memo, 5 by table
fib(6) = 8 by memo, 8 by table
fib(7) = 13 by memo, 13 by table
fib(8) = 21 by memo, 21 by table
```

<SeeLink src="verify/see/fib.c" output="lc509-out" label="Step through this in See" />

<Quiz id="q4" />

### Trace on our example {#lc509-trace}

The trace runs the memo version on $n = 8$ and prints every call. The first seven calls are for the numbers 8, 7, 6, 5, 4, 3 and 2. None of them is in the memo, so each one starts its own computation and calls the next smaller number. This is the long left side of the call tree. Call 8 reaches the base case at index 1, which returns 1, and call 9 reaches the base case at index 0, which returns 0. The call for index 2 can now add them, stores 1 and returns.

The call for index 3 is waiting for its second term, and asks for index 1 in call 10, which is a base case. It stores 2. From here the pattern repeats. The call for index 4 asks for index 2 in call 11, finds 1 in the memo and stores 3. The call for index 5 finds index 3 in call 12 and stores 5. Calls 13, 14 and 15 do the same for indices 6, 7 and 8, and the last one stores 21.

In total there are 15 calls: 7 compute a new answer and store it, 3 are base cases and 5 find the answer already in the memo. The table version, at the end of the trace, fills `f[2]` to `f[8]` in 7 steps, from $1 + 0 = 1$ at index 2 to $13 + 8 = 21$ at index 8.

<details><summary>Trace of the run</summary>

```text id="lc509-trace" output-of="fib_trace.c"
memo: fib(8)
call 1: fib(8) not in memo, compute
call 2: fib(7) not in memo, compute
call 3: fib(6) not in memo, compute
call 4: fib(5) not in memo, compute
call 5: fib(4) not in memo, compute
call 6: fib(3) not in memo, compute
call 7: fib(2) not in memo, compute
call 8: fib(1) base = 1
call 9: fib(0) base = 0
fib(2) = 1 stored
call 10: fib(1) base = 1
fib(3) = 2 stored
call 11: fib(2) in memo = 1
fib(4) = 3 stored
call 12: fib(3) in memo = 2
fib(5) = 5 stored
call 13: fib(4) in memo = 3
fib(6) = 8 stored
call 14: fib(5) in memo = 5
fib(7) = 13 stored
call 15: fib(6) in memo = 8
fib(8) = 21 stored
memo: 15 calls, 7 stored, 5 found in memo
table: f[0]=0 f[1]=1
i=2: f[2]=f[1]+f[0]=1+0=1
i=3: f[3]=f[2]+f[1]=1+1=2
i=4: f[4]=f[3]+f[2]=2+1=3
i=5: f[5]=f[4]+f[3]=3+2=5
i=6: f[6]=f[5]+f[4]=5+3=8
i=7: f[7]=f[6]+f[5]=8+5=13
i=8: f[8]=f[7]+f[6]=13+8=21
answer: 21 by memo, 21 by table
```

</details>

### Cost and edge cases {#lc509-cost}

**Time.** In the memo version every index from 2 to $n$ is computed once, which is $n - 1$ computations. Each computation makes 2 calls and the first call comes from outside, so the number of calls is $2(n-1) + 1 = 2n - 1$, which is 15 for $n = 8$ as the trace shows. Each call does a constant amount of work, so the time is $O(n)$. The table version does one addition for each of $n - 1$ cells, so it is also $O(n)$.

**Space.** Both versions keep $n + 1$ cells. The memo version also uses a call stack of depth about $n$, which is at most 46 here. The table version can keep only the last two cells, which gives $O(1)$ space.

**Edge cases.**

- For $n = 0$ and $n = 1$ the answer is $n$ and no table cell is read. In `fib_table`, writing `f[1] = 1` is safe even for $n = 0$ because the array has room for 47 cells.
- The table needs $n + 1$ cells, one more than $n$, because index $n$ is used.
- For $n = 47$ and above the sum overflows `int`, which is undefined behaviour for signed numbers. A wider type such as `long long` is needed there.
- The memo must be reset between inputs of different size, or shared knowingly. A stale memo from a different run is a classic bug. The wrapper in this chapter makes a new one for every call.

> [!NOTE] Interview corner
> **What to say aloud.** "The definition $F(n) = F(n-1) + F(n-2)$ is the recurrence, and its plain recursion repeats questions, so the call count grows like the answer. There are only $n + 1$ different questions. With a memo, each is computed once, and with a table I fill the cells from the left. Both are $O(n)$. The table needs only the last two cells."
>
> **Usual follow-ups.** Which is better, top-down or bottom-up? Top-down computes only the cells that are needed and is a direct copy of the recurrence, but it uses the call stack. Bottom-up has no recursion and is easier to shrink in space. How would you save space? Keep two variables. How is this related to climbing stairs? It is the same sequence shifted by one place.
>
> **Classic mistakes.** Using 0 as the "unknown" marker, so that the answer 0 is recomputed or confused with an empty cell. Forgetting to store the result before returning. Allocating $n$ cells instead of $n + 1$. Overflowing `int` for $n \ge 47$.

<Quiz id="q5" />

## Two ways to remove repeated work {#two-ways}

Both problems have the recurrence $F(i) = F(i-1) + F(i-2)$ with different starting values, and in both the plain recursion repeats questions until it becomes unusable. Keeping the answers fixes that. Memoization stores them as the recursion discovers them, and tabulation computes them in order from the base cases. For a two-term recurrence the table can be reduced to two variables, which gives $O(n)$ time and $O(1)$ space.

To recognise the same shape in a new problem, write down the state, the recurrence, the base cases and the order of evaluation, and check how many earlier values each cell needs. Problems of this pattern with a choice at every step take the best of several earlier cells instead of their sum, and the same five decisions still apply.
