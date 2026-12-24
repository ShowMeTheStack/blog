---
title: "Monotonic Stack 1: Next Larger Element in Another Array and Days Until a Warmer Day"
slug: "monotonic-stack-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "A monotonic stack answers the question of the next larger value to the right for every element of an array in a single pass. This chapter uses it to find the first larger value after chosen entries and to count the days until a warmer day."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 58
teaches: [lc496-next-greater-element-i, lc739-daily-temperatures]
mentions: [circular-array-deque, multiple-queues-in-one-array]
prerequisites: [dsa-queues, monotonic-stack-and-queue]
merged_from: []
---

A stack keeps the newest open item on top, so the item added last is the first one handled. A [monotonic stack](/monotonic-stack-and-queue#invariant) adds one rule: before a new item is pushed, every item on top that the newcomer beats is popped, so the values on the stack stay in sorted order from bottom to top. The popped items have just found their answer. Each item is pushed once and popped at most once, so a whole pass takes [linear time](/monotonic-stack-and-queue#amortized), even though a `while` loop sits inside a `for` loop.

This chapter applies the idea to two problems. The first asks for the first larger value to the right of some chosen values of an array, and the second asks, for every day, how many days pass until a warmer day.

## How to recognise this pattern {#recognise}

Four signs in a problem statement point to a monotonic stack.

- For each element the answer is the nearest element to the right (or to the left) that is greater or smaller, or the distance to that element.
- A left-to-right pass is enough, and each new element settles the fate of several earlier elements at once.
- The brute force scans ahead from every element, which costs $n^2$ steps when the values keep falling.
- The stack holds values when the answer is a value and the values are distinct. It holds positions when the answer is a distance or when values can repeat.

Other patterns look similar. The maximum of every window of fixed size needs a deque, because elements also expire at the front. The $k$-th largest value needs a heap, and sorted data calls for binary search or two pointers.

<Quiz id="q1" />

## First larger value to the right {#lc496}

Practise it on LeetCode: 496. Next Greater Element I.

An array `a` holds $n$ distinct whole numbers in the range 0 to 999, and a list `q` holds $m$ queries, each of which is one of the values of `a`. For each query, look at the numbers to the right of its position in `a` and report the first one that is larger, or $-1$ if there is none.

Our example is `a` = 6, 2, 9, 4, 7, 3, 8 and `q` = 4, 6, 3, 9. To the right of 4 come 7, 3 and 8, and the first larger one is 7. To the right of 6 the first larger value is 9, and to the right of 3 it is 8. Nothing to the right of 9 is larger, so that query gives $-1$. The answers are 7, 9, 8 and $-1$.

### Brute force {#lc496-brute}

For each query, find its position by scanning `a` from the left, and then scan to the right until a larger number appears. Each query costs up to $n$ steps to find the position and up to $n$ more to scan, so $m$ queries cost about $2nm$ steps. With $n = m = 1000$ this is about 2 million steps. The cost grows quickly because every query repeats work that other queries have already done: the scans for neighbouring values pass over the same numbers.

<details><summary>Brute force program</summary>

```c title="next_larger_brute.c"
#include <stdio.h>

#define MAXV 1000
#define MAXN 1000   /* n different values from 0 to 999: n is at most 1000 */

/* Brute force: for each query find its place in a, then scan to the right. */
void next_larger_brute(const int a[], int n,
                       const int q[], int m,
                       int out[])
{
    int k, i, j;
    for (k = 0; k < m; k++) {
        out[k] = -1;
        for (i = 0; i < n && a[i] != q[k]; i++)
            ;
        for (j = i + 1; j < n; j++) {
            if (a[j] > q[k]) {
                out[k] = a[j];
                break;
            }
        }
    }
}

int main(void)
{
    int a[] = {6, 2, 9, 4, 7, 3, 8};
    int q[] = {4, 6, 3, 9};
    int out[4], k;
    next_larger_brute(a, 7, q, 4, out);
    for (k = 0; k < 4; k++)
        printf("after %d comes larger %d\n", q[k], out[k]);
    return 0;
}
```

```text output-of="next_larger_brute.c"
after 4 comes larger 7
after 6 comes larger 9
after 3 comes larger 8
after 9 comes larger -1
```

</details>

### The key observation {#lc496-idea}

Instead of answering one query at a time, answer for every element of `a` in a single pass from left to right, and keep the answers in a table indexed by value. An element is waiting until a larger number shows up. When `a[i]` arrives, every waiting element smaller than `a[i]` has found its answer, and that answer is `a[i]`, because `a[i]` is the first larger number to the right of each of them. So the newcomer pops all waiting elements that are smaller, records itself as their answer, and then starts waiting itself.

The waiting elements always decrease from the bottom of the stack to the top. A smaller element below a larger newcomer would have been popped, so no waiting element can sit below a larger one. Whatever is still on the stack at the end never met a larger number, and its answer stays $-1$. A query is then a single table lookup.

### The solution in C {#lc496-code}

The first loop sets `nxt[v]` to $-1$ for every value `v` in `a`, so an element that is never popped keeps the right answer without extra code. The second loop is the stack pass. The test `st[top - 1] < a[i]` compares the top of the stack with the newcomer, and each pop stores `a[i]` in `nxt` at the popped value. The values are distinct, so the stack can hold the values themselves and the table can be indexed by value, which is why the problem limits them to 0 to 999. The last loop answers the queries by lookup. The function below is the full solution.

```c id="lc496-core"
#define MAXV 1000
#define MAXN 1000   /* n different values from 0 to 999: n is at most 1000 */

/* a has n distinct values, each in 0..MAXV-1; every q[k] is one of them.
   out[k] is the first value to the right of q[k] in a that is larger than
   q[k], or -1 if there is none. */
void next_larger(const int a[], int n,
                 const int q[], int m,
                 int out[])
{
    int nxt[MAXV];
    int st[MAXN];
    int top = 0, i, k;
    for (i = 0; i < n; i++)
        nxt[a[i]] = -1;
    for (i = 0; i < n; i++) {
        while (top > 0 && st[top - 1] < a[i])
            nxt[st[--top]] = a[i];
        st[top++] = a[i];
    }
    for (k = 0; k < m; k++)
        out[k] = nxt[q[k]];
}
```

<details><summary>Full program</summary>

```c title="next_larger.c"
#include <stdio.h>

#define MAXV 1000
#define MAXN 1000   /* n different values from 0 to 999: n is at most 1000 */

/* a has n distinct values, each in 0..MAXV-1; every q[k] is one of them.
   out[k] is the first value to the right of q[k] in a that is larger than
   q[k], or -1 if there is none. */
void next_larger(const int a[], int n,
                 const int q[], int m,
                 int out[])
{
    int nxt[MAXV];
    int st[MAXN];
    int top = 0, i, k;
    for (i = 0; i < n; i++)
        nxt[a[i]] = -1;
    for (i = 0; i < n; i++) {
        while (top > 0 && st[top - 1] < a[i])
            nxt[st[--top]] = a[i];
        st[top++] = a[i];
    }
    for (k = 0; k < m; k++)
        out[k] = nxt[q[k]];
}

int main(void)
{
    int a[] = {6, 2, 9, 4, 7, 3, 8};
    int q[] = {4, 6, 3, 9};
    int out[4], k;
    next_larger(a, 7, q, 4, out);
    for (k = 0; k < 4; k++)
        printf("after %d comes larger %d\n", q[k], out[k]);
    return 0;
}
```

</details>

```text id="lc496-out" output-of="next_larger.c"
after 4 comes larger 7
after 6 comes larger 9
after 3 comes larger 8
after 9 comes larger -1
```

<SeeLink src="verify/see/next_larger.c" output="lc496-out" label="Step through this in See" />

### Trace on our example {#lc496-trace}

The trace shows every push and pop. The array is processed from left to right.

- Positions 0 and 1 hold 6 and 2. Neither is larger than the top, so both are pushed and the stack is 6, 2.
- Position 2 holds 9. It is larger than 2, so 2 is popped and its answer is 9. It is larger than 6, so 6 is popped with answer 9. The stack is empty, so 9 is pushed.
- Position 3 holds 4, which is smaller than 9, so it is pushed. The stack is 9, 4.
- Position 4 holds 7. It pops 4, whose answer becomes 7, and then stops at 9. The stack is 9, 7.
- Position 5 holds 3 and is pushed, giving 9, 7, 3.
- Position 6 holds 8. It pops 3 and then 7, both with answer 8, and stops at 9. Then 8 is pushed, and the stack ends as 9, 8.

The values 9 and 8 never met a larger number, so their answers stay $-1$. The queries 4, 6, 3 and 9 read the table and give 7, 9, 8 and $-1$, the same as the brute force.

<details><summary>Trace of the run</summary>

```text id="lc496-trace" output-of="next_larger_trace.c"
i=0 a[i]=6
  push 6, stack=[6] top=1
i=1 a[i]=2
  push 2, stack=[6 2] top=2
i=2 a[i]=9
  top 2 < 9: pop 2, nxt[2] = 9
  top 6 < 9: pop 6, nxt[6] = 9
  push 9, stack=[9] top=1
i=3 a[i]=4
  push 4, stack=[9 4] top=2
i=4 a[i]=7
  top 4 < 7: pop 4, nxt[4] = 7
  push 7, stack=[9 7] top=2
i=5 a[i]=3
  push 3, stack=[9 7 3] top=3
i=6 a[i]=8
  top 3 < 8: pop 3, nxt[3] = 8
  top 7 < 8: pop 7, nxt[7] = 8
  push 8, stack=[9 8] top=2
left on the stack have nxt -1: 9 8
q[0]=4 -> out[0]=7
q[1]=6 -> out[1]=9
q[2]=3 -> out[2]=8
q[3]=9 -> out[3]=-1
```

</details>

### Cost and edge cases {#lc496-cost}

Each element is pushed once, so there are $n$ pushes. An element leaves the stack only by being popped, so over the whole run there are at most $n$ pops in total. The inner `while` loop can pop many elements in one step, but the total number of pops is bounded by the total number of pushes. The pass therefore does at most $2n$ stack operations plus $n$ failing tests that end the inner loop, and answering $m$ queries takes $m$ lookups. The time is $O(n + m)$. The space is $O(n)$ for the stack plus the table of 1000 entries, which is a fixed amount for values below 1000. The brute force costs about $2nm$ steps.

Edge cases:

- One element: the loop pushes it and nothing is popped, so the answer is $-1$.
- A strictly increasing array: each new element pops the one before it, so every answer is the next element.
- A strictly decreasing array: nothing is ever popped and every answer is $-1$. The stack grows to $n$ elements.
- A query for the maximum: it is never popped, so its answer is $-1$.
- No queries: the pass runs and the output is empty.
- Repeated values: the table indexed by value would be ambiguous when the same value appears twice, so the stack must hold positions instead. The next problem does this.



> [!NOTE] Interview corner
> **What to say aloud.** "The brute force finds each query and scans to its right, about $2nm$ steps. Instead I compute the next larger value for every element in one pass. I keep a stack of elements that are still waiting, and they decrease from bottom to top. A new element pops every smaller element on top and becomes its answer. Leftovers get $-1$. I store the answers by value and look the queries up, so the time is $O(n + m)$ because each element is pushed once and popped once." Then walk the example.
>
> **Usual follow-ups.** For the next smaller element, flip the comparison. For the previous larger element, scan from the right. If values repeat, keep positions on the stack and store answers by position. If the values are large, replace the table indexed by value with a lookup table keyed by value, for example a dictionary. If the array is circular, run the pass over $2n$ positions using `i % n`, so that every element sees the elements before it as well.
>
> **Classic mistakes.** Popping with `<=` when the problem asks for a strictly larger value, which matters when values repeat. Forgetting to set the answers to $-1$ at the start. Starting the brute-force scan at index 0 instead of to the right of the query. Reading the pass as a search to the left, since the stack gives the right side. Treating the stack as sorted storage: it is decreasing only because of the pops.

<Quiz id="q2" />

## Days until a warmer day {#lc739}

Practise it on LeetCode: 739. Daily Temperatures.

You are given the temperature of each of $n$ days, as whole numbers that may be negative. For each day, report how many days later the first strictly warmer day comes, or 0 if no later day is warmer.

Our example is 31, 29, 33, 30, 30, 36, 28, 34. Day 0 has 31 degrees, and the first warmer day is day 2 with 33, so the wait is 2. Days 3 and 4 both have 30 degrees, and both wait for the 36 on day 5, so their waits are 2 and 1. Day 5 has the highest temperature, so its wait is 0, and the last day always has wait 0. The answers are 2, 1, 3, 2, 1, 0, 1, 0.

This is the same waiting idea as in the first problem. The stack now holds positions rather than values, because the answer is a distance and the temperature 30 appears twice.

### Brute force {#lc739-brute}

For every day, scan forward until a warmer day appears. When the temperatures never rise, every scan runs to the end, so the comparisons are $(n-1) + (n-2) + \dots + 1 = n(n-1)/2$. For $n = 100000$ days this is about 5 billion comparisons, far too many for a time limit of a second or two.

<details><summary>Brute force program</summary>

```c title="warmer_brute.c"
#include <stdio.h>

#define MAXN 100000   /* at most 100000 days */

/* Brute force: for every day scan forward until a warmer day shows up. */
void days_to_warmer_brute(const int t[], int n,
                          int wait[])
{
    int i, j;
    for (i = 0; i < n; i++) {
        wait[i] = 0;
        for (j = i + 1; j < n; j++) {
            if (t[j] > t[i]) {
                wait[i] = j - i;
                break;
            }
        }
    }
}

int main(void)
{
    int t[] = {31, 29, 33, 30, 30, 36, 28, 34};
    int wait[8], i;
    days_to_warmer_brute(t, 8, wait);
    for (i = 0; i < 8; i++)
        printf("day %d, %d degrees: wait %d\n", i, t[i], wait[i]);
    return 0;
}
```

```text output-of="warmer_brute.c"
day 0, 31 degrees: wait 2
day 1, 29 degrees: wait 1
day 2, 33 degrees: wait 3
day 3, 30 degrees: wait 2
day 4, 30 degrees: wait 1
day 5, 36 degrees: wait 0
day 6, 28 degrees: wait 1
day 7, 34 degrees: wait 0
```

</details>

### The key observation {#lc739-idea}

A day is waiting until a warmer day arrives. Keep the waiting days on a stack of positions. When day `i` is warmer than the day on top, that day has found its answer, namely `i` minus its position, so pop it and test the next one, and so on. Then day `i` starts waiting. The temperatures of the waiting days never rise from bottom to top, because a colder day below a warmer arrival would already have been popped. Equal temperatures are not popped, because the next day must be strictly warmer.

### The solution in C {#lc739-code}

The stack holds positions, because the answer `i - j` needs the position `j` of the popped day, and the temperature is read through `t[st[top - 1]]`. Setting `wait[i]` to 0 before the loop gives the right answer to every day that is never popped. The comparison is `<`, so a day with the same temperature as the newcomer stays on the stack.

```c id="lc739-core"
#define MAXN 100000   /* at most 100000 days */

/* t[0..n-1] are the temperatures of n days. wait[i] is the number of days
   after day i until a strictly warmer day, or 0 if no warmer day follows.
   The stack holds the days still waiting; their temperatures never rise
   from the bottom to the top. */
void days_to_warmer(const int t[], int n,
                    int wait[])
{
    int st[MAXN];
    int top = 0, i;
    for (i = 0; i < n; i++) {
        wait[i] = 0;
        while (top > 0 && t[st[top - 1]] < t[i]) {
            int j = st[--top];
            wait[j] = i - j;
        }
        st[top++] = i;
    }
}
```

<details><summary>Full program</summary>

```c title="warmer.c"
#include <stdio.h>

#define MAXN 100000   /* at most 100000 days */

/* t[0..n-1] are the temperatures of n days. wait[i] is the number of days
   after day i until a strictly warmer day, or 0 if no warmer day follows.
   The stack holds the days still waiting; their temperatures never rise
   from the bottom to the top. */
void days_to_warmer(const int t[], int n,
                    int wait[])
{
    int st[MAXN];
    int top = 0, i;
    for (i = 0; i < n; i++) {
        wait[i] = 0;
        while (top > 0 && t[st[top - 1]] < t[i]) {
            int j = st[--top];
            wait[j] = i - j;
        }
        st[top++] = i;
    }
}

int main(void)
{
    int t[] = {31, 29, 33, 30, 30, 36, 28, 34};
    int wait[8], i;
    days_to_warmer(t, 8, wait);
    for (i = 0; i < 8; i++)
        printf("day %d, %d degrees: wait %d\n", i, t[i], wait[i]);
    return 0;
}
```

</details>

```text id="lc739-out" output-of="warmer.c"
day 0, 31 degrees: wait 2
day 1, 29 degrees: wait 1
day 2, 33 degrees: wait 3
day 3, 30 degrees: wait 2
day 4, 30 degrees: wait 1
day 5, 36 degrees: wait 0
day 6, 28 degrees: wait 1
day 7, 34 degrees: wait 0
```

<SeeLink src="verify/see/warmer.c" output="lc739-out" label="Step through this in See" />

### Trace on our example {#lc739-trace}

The trace prints the stack of positions together with their temperatures.

- Days 0 and 1 (31 and 29) are pushed. The stack of days is 0, 1.
- Day 2 has 33. It pops day 1 (29 is lower), whose wait is $2 - 1 = 1$, and then day 0 (31 is lower), whose wait is $2 - 0 = 2$. Day 2 is pushed.
- Days 3 and 4 both have 30. A 30 is not larger than the 30 or the 33 below it, so both are pushed, and the stack of days is 2, 3, 4.
- Day 5 has 36. It pops day 4 with wait 1, day 3 with wait 2 and day 2 with wait 3. All three pops come from a single arrival.
- Day 6 has 28 and is pushed. Day 7 has 34 and pops day 6 with wait 1.

Days 5 and 7 stay on the stack, so their waits stay 0. The final answer is 2, 1, 3, 2, 1, 0, 1, 0.

<details><summary>Trace of the run</summary>

```text id="lc739-trace" output-of="warmer_trace.c"
i=0 t[i]=31
  push 0, stack of days=[0] temps=[31] top=1
i=1 t[i]=29
  push 1, stack of days=[0 1] temps=[31 29] top=2
i=2 t[i]=33
  t[1]=29 < 33: pop day 1, wait[1] = 2 - 1 = 1
  t[0]=31 < 33: pop day 0, wait[0] = 2 - 0 = 2
  push 2, stack of days=[2] temps=[33] top=1
i=3 t[i]=30
  push 3, stack of days=[2 3] temps=[33 30] top=2
i=4 t[i]=30
  push 4, stack of days=[2 3 4] temps=[33 30 30] top=3
i=5 t[i]=36
  t[4]=30 < 36: pop day 4, wait[4] = 5 - 4 = 1
  t[3]=30 < 36: pop day 3, wait[3] = 5 - 3 = 2
  t[2]=33 < 36: pop day 2, wait[2] = 5 - 2 = 3
  push 5, stack of days=[5] temps=[36] top=1
i=6 t[i]=28
  push 6, stack of days=[5 6] temps=[36 28] top=2
i=7 t[i]=34
  t[6]=28 < 34: pop day 6, wait[6] = 7 - 6 = 1
  push 7, stack of days=[5 7] temps=[36 34] top=2
never popped (wait stays 0): days 5 7
wait = [2 1 3 2 1 0 1 0]
```

</details>

### Cost and edge cases {#lc739-cost}

Every day is pushed exactly once and popped at most once, so the pops over the whole run number at most $n$, even though one arrival can pop many days. The pass makes $n$ pushes, at most $n$ pops and at most $n$ comparisons that end the inner loop, which is at most $3n$ steps, so the time is $O(n)$. The space is $O(n)$, since a sequence of falling temperatures keeps every day on the stack. For $n = 100000$ the pass takes a few hundred thousand steps, against about 5 billion for the brute force.

Edge cases:

- No days or one day: the answer is empty, or just 0.
- All temperatures equal, for example 7, 7, 7: equal is not warmer, so every wait is 0.
- Strictly increasing temperatures, such as 1, 2, 3, 4, 5: every wait is 1 except the last, which is 0.
- Strictly decreasing temperatures: nothing is popped, every wait is 0 and the stack grows to $n$.
- Negative temperatures: only comparisons are used, so they work like any other values.
- Ties in the middle, such as the two 30s in our example, wait for the same warmer day but have different waits.



> [!NOTE] Interview corner
> **What to say aloud.** "The brute force scans forward from every day, which is $O(n^2)$ when temperatures keep falling. I keep a stack of waiting days. A new day pops every colder day on top and tells it the distance, then waits itself. The stack is monotonic, and each day is pushed once and popped once, so the time is $O(n)$." Then walk the example.
>
> **Usual follow-ups.** The next colder day, or the nearest warmer day to the left, comes from flipping the comparison or scanning from the right. To return the temperature instead of the distance, store `t[i]` at pop time. If the days form a circle, loop $2n$ times with `i % n`. If equal temperatures should count as warmer, pop with `<=`. The same stack, with other information stored on it, solves stock spans and the largest rectangle in a histogram, as the [monotonic stack chapter](/monotonic-stack-and-queue#spans) shows.
>
> **Classic mistakes.** Storing temperatures on the stack, which loses the position needed for `i - j`. Using `<=` in the pop test, which gives equal days an answer they should not have. Forgetting to set `wait[i]` to 0, so that the days left on the stack hold garbage. Believing the nested loops are $O(n^2)$ without giving the pop-count argument.

<Quiz id="q3" />

<Quiz id="q4" />

## What the two stacks have in common {#summary}

Both problems keep a stack of items that are waiting for something bigger. A new element pops every waiting item that it beats, which answers them all, and then it waits itself. The first problem stores values and fills a table indexed by value, so a query is a lookup. The second stores positions, because the answer is a distance and temperatures repeat. In both, each element is pushed once and popped at most once, so the nested loops cost $O(n)$ in total.

As a last exercise, change the second program so that it reports the temperature of the first warmer day instead of the number of days to wait, and then change the pop test so that equal temperatures also count as warmer. Run both on 31, 29, 33, 30, 30, 36, 28, 34 and compare the waits of days 3 and 4.

<Quiz id="q5" />
