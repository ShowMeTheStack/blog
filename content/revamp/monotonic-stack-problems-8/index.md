---
title: "Monotonic Stack, Round 2, 8: People Visible in a Queue"
slug: "monotonic-stack-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "For every person in a line, count how many people ahead they can see, using a monotonic stack that is walked from the right end. The chapter derives the rule, traces it on a seven-person line and shows why the work is linear."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 238
teaches: [lc1944-number-of-visible-people-in-a-queue]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, monotonic-stack-and-queue, monotonic-stack-problems-7]
merged_from: []
---

A [monotonic stack](/monotonic-stack-and-queue#invariant) keeps its values in sorted order from bottom to top. Before a new value is pushed, every value on top that the newcomer beats is popped, and those popped values have just found their answer. Each value is pushed once and popped at most once, so the whole pass takes [linear time](/monotonic-stack-and-queue#amortized) even though a `while` loop sits inside a `for` loop. The problems of the previous chapters used this to find the next larger value, to sum subarray minimums and to find the largest rectangle in a histogram, and [the last chapter](/monotonic-stack-problems-7) applied it to a grid of ones.

This chapter closes the monotonic stack group with one problem. The stack is walked from the right end of the line towards the left, and it answers a question about visibility: how many people can each person in a line see?

## How many people ahead can each person see? {#lc1944}

Practise it on LeetCode: 1944. Number of Visible People in a Queue.

A line of $n$ people stands in a row, person 0 at the left end and person $n-1$ at the right end. All heights are different positive whole numbers, and $n$ is at most 100. Everyone looks to the right. Person $i$ can see person $j$ (with $j > i$) when everyone standing between them is shorter than both of them. The person right next to you can always be seen, because nobody stands between. For every person we report how many people they can see.

Our example has seven people with heights 8, 3, 6, 2, 9, 4, 7. Take the person of height 8 first. The 3 is next to them and is seen. The 6 is seen as well, because the only person between is the 3, who is shorter than both. The 2 is hidden, because the 6 stands between and is taller than 2. The 9 is seen, because the 3, the 6 and the 2 between are all shorter than 8 and 9. Everyone behind the 9 is hidden, since the 9 is taller than 8. So the person of height 8 sees 3 people.

The person of height 3 sees only the 6, and the 6 hides everyone further right. The person of height 6 sees the 2 and the 9, and the person of height 2 sees the 9. The person of height 9 sees the 4 and the 7, because the 4 between is shorter than both 9 and 7. The person of height 4 sees the 7, and the person of height 7 sees nobody. The answers, from left to right, are 3, 1, 2, 1, 2, 1, 0.

### Brute force {#lc1944-brute}

The definition can be coded directly. For every pair $i < j$, look at everyone between them, and count $j$ when nobody between is as tall as $h[i]$ or $h[j]$. That is three nested loops. For a given $i$ and $j$ the inner loop looks at $j - i - 1$ people. Adding this over all pairs gives the number of ways to choose three positions out of $n$, which is about $n^3/6$.

On our seven people there are 21 pairs, and the inner loops make 35 checks in all. With 1000 people the total grows to about 166 million checks, and the cost keeps growing with the cube of $n$. The brute force below prints the same seven lines as the fast solution, and it is the program we compare against.

<details><summary>Brute force program</summary>

```c title="visible_brute.c"
#include <stdio.h>

/* Brute force, straight from the definition: for
   every pair i < j look at everyone standing between
   them; j is visible from i when all of them are
   shorter than both h[i] and h[j]. Three loops. */
void visible_brute(const int h[], int n, int cnt[])
{
    int i, j, k, ok;
    for (i = 0; i < n; i++) {
        cnt[i] = 0;
        for (j = i + 1; j < n; j++) {
            ok = 1;
            for (k = i + 1; k < j; k++)
                if (h[k] >= h[i] || h[k] >= h[j])
                    ok = 0;     /* someone blocks */
            cnt[i] += ok;
        }
    }
}

int main(void)
{
    int h[] = {8, 3, 6, 2, 9, 4, 7};
    int cnt[7], i;
    visible_brute(h, 7, cnt);
    for (i = 0; i < 7; i++)
        printf("height %d sees %d\n", h[i], cnt[i]);
    return 0;
}
```

```text output-of="visible_brute.c"
height 8 sees 3
height 3 sees 1
height 6 sees 2
height 2 sees 1
height 9 sees 2
height 4 sees 1
height 7 sees 0
```

</details>

### The key observation {#lc1944-idea}

Look at what person $i$ sees when walking to the right. A person $j$ is visible only if $j$ is taller than everyone between $i$ and $j$. So the people that $i$ sees are exactly the ones who set a new height record while we walk right from $i$. In addition, $i$ cannot see past the first person who is taller than $i$, because that person hides everyone behind. The set of people seen by $i$ is therefore the rising records to the right of $i$, up to and including the first taller person. For $i = 0$ in our example, the records are 3, 6 and 9, and the 9 is the first person taller than 8, so the walk stops there.

This already gives a quadratic algorithm, but a stack makes it linear. Walk the line from the right end to the left and keep a stack of heights with the tallest at the bottom and the shortest on top. The stack holds the people to the right of the current person who are still visible from the left. When person $i$ arrives, there are three steps.

1. Every person on the stack who is shorter than $i$ is seen by $i$. Pop them and count one for each. They can be dropped for good, because $i$ stands in front of them and is taller, so nobody further left can see them.
2. If someone is left on the stack, the top is the first person taller than $i$. Then $i$ sees this person too, so count one more. This person stays on the stack, because people further left may still see him.
3. Push $i$.

After the push, the stack read from top to bottom is $i$, then the first person taller than $i$, then the first person taller than that one, and so on. This is the chain of records that anybody standing to the left of $i$ could see. We walk from the right because the answer for $i$ depends only on people to the right, so when we reach $i$ the stack already describes exactly that side.

<Quiz id="q1" />

### The solution in C {#lc1944-code}

The function `visible` follows the three steps. The stack `st` holds heights, and `top` is the number of heights on it. The first part of the code sets up the loop and the pop loop that counts the shorter people.

```c id="lc1944-core"
/* n people stand in a line, heights h[0..n-1], all
   different. Person i can see person j (j > i) when
   everyone standing between them is shorter than
   both of them. cnt[i] = how many people i can see
   to the right. The stack holds the heights of the
   people to the right of i that are still visible
   from the left; they grow from the top to the
   bottom. Walk from the right end to the left. */
void visible(const int h[], int n, int cnt[])
{
    int st[MAXN];           /* heights, a stack */
    int top = 0, i;
    for (i = n - 1; i >= 0; i--) {
        cnt[i] = 0;
        /* shorter people: i sees them, and from
           now on i hides them */
        while (top > 0 && st[top - 1] < h[i]) {
            top--;
            cnt[i]++;
        }
```

The first block ends when the pop loop is finished, so `cnt[i]` now holds the number of shorter people that `i` sees. The second block handles the first taller person, if there is one, and pushes the current height. Together they are the whole function.

```c id="lc1944-core2"
        /* the first taller person is seen too */
        if (top > 0)
            cnt[i]++;
        st[top++] = h[i];
    }
}
```

<details><summary>Full program</summary>

```c title="visible.c"
#include <stdio.h>

#define MAXN 100

/* n people stand in a line, heights h[0..n-1], all
   different. Person i can see person j (j > i) when
   everyone standing between them is shorter than
   both of them. cnt[i] = how many people i can see
   to the right. The stack holds the heights of the
   people to the right of i that are still visible
   from the left; they grow from the top to the
   bottom. Walk from the right end to the left. */
void visible(const int h[], int n, int cnt[])
{
    int st[MAXN];           /* heights, a stack */
    int top = 0, i;
    for (i = n - 1; i >= 0; i--) {
        cnt[i] = 0;
        /* shorter people: i sees them, and from
           now on i hides them */
        while (top > 0 && st[top - 1] < h[i]) {
            top--;
            cnt[i]++;
        }
        /* the first taller person is seen too */
        if (top > 0)
            cnt[i]++;
        st[top++] = h[i];
    }
}

int main(void)
{
    int h[] = {8, 3, 6, 2, 9, 4, 7};
    int cnt[7], i;
    visible(h, 7, cnt);
    for (i = 0; i < 7; i++)
        printf("height %d sees %d\n", h[i], cnt[i]);
    return 0;
}
```

</details>

```text id="lc1944-out" output-of="visible.c"
height 8 sees 3
height 3 sees 1
height 6 sees 2
height 2 sees 1
height 9 sees 2
height 4 sees 1
height 7 sees 0
```

<SeeLink src="verify/see/visible.c" output="lc1944-out" label="Step through this in See" />

### Trace on our example {#lc1944-trace}

The statement `cnt[i] = 0` starts the count for person `i`. The `while` condition `st[top - 1] < h[i]` pops while the top of the stack is shorter than the current person, and each pop adds one to `cnt[i]` because that person is seen. The test `top > 0` after the loop asks whether anyone is left. If so, the top is taller than `h[i]`, and one more person is seen. The last line pushes `h[i]`, which keeps the stack ordered from the tallest at the bottom to the shortest at the top. The comparison is strict, which is fine because all heights are different.

The run above prints 3, 1, 2, 1, 2, 1, 0, the same answers as the brute force and as our hand count. The trace below shows the work on our example. The loop starts with $i = 6$, the last person, and moves left.

At $i = 6$ the stack is empty, so nobody is taller to the right, and `cnt[6]` is 0. The height 7 is pushed. At $i = 5$ the height is 4, and the top is 7, which is taller. The 4 sees that person, so `cnt[5]` is 1, and the 4 is pushed on top of the 7. The stack is 7, 4.

At $i = 4$ the height is 9. The top, 4, is shorter, so it is popped and counted, and then 7 is popped and counted. The stack is empty, so there is no taller person, and `cnt[4]` is 2. Now the stack holds only the 9, which hides the 4 and the 7 from everybody on the left. At $i = 3$ the height is 2. The top is 9, which is taller, so `cnt[3]` is 1, and the 2 is pushed. The stack is 9, 2.

At $i = 2$ the height is 6. The top, 2, is shorter and is popped, so the count is 1. The next top is 9, which is taller, so the count becomes 2 and the loop stops. The 6 is pushed, and the stack is 9, 6. The 2 has disappeared for good, since the 6 now stands in front of it. At $i = 1$ the height is 3. The top is 6, which is taller, so `cnt[1]` is 1, and the stack becomes 9, 6, 3.

The last person, $i = 0$, has height 8. The 3 is popped and counted, and so is the 6. The top is now 9, which is taller, so one more is counted and the 9 stays. The count is 3, and the stack ends as 9, 8. The final array is 3, 1, 2, 1, 2, 1, 0.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc1944-trace" output-of="visible_trace.c"
h = 8 3 6 2 9 4 7, n = 7, i from 6 down to 0
i = 6, h[i] = 7, top = 0
   stack empty: nobody taller to the right, cnt[6] = 0
   push 7, top = 1
   stack (heights, bottom to top): 7
   cnt: ? ? ? ? ? ? 0
i = 5, h[i] = 4, top = 1
   top 7 > 4: taller, seen too, stop, cnt[5] = 1
   push 4, top = 2
   stack (heights, bottom to top): 7 4
   cnt: ? ? ? ? ? 1 0
i = 4, h[i] = 9, top = 2
   top 4 < 9: pop, seen, cnt[4] = 1
   top 7 < 9: pop, seen, cnt[4] = 2
   stack empty: nobody taller to the right, cnt[4] = 2
   push 9, top = 1
   stack (heights, bottom to top): 9
   cnt: ? ? ? ? 2 1 0
i = 3, h[i] = 2, top = 1
   top 9 > 2: taller, seen too, stop, cnt[3] = 1
   push 2, top = 2
   stack (heights, bottom to top): 9 2
   cnt: ? ? ? 1 2 1 0
i = 2, h[i] = 6, top = 2
   top 2 < 6: pop, seen, cnt[2] = 1
   top 9 > 6: taller, seen too, stop, cnt[2] = 2
   push 6, top = 2
   stack (heights, bottom to top): 9 6
   cnt: ? ? 2 1 2 1 0
i = 1, h[i] = 3, top = 2
   top 6 > 3: taller, seen too, stop, cnt[1] = 1
   push 3, top = 3
   stack (heights, bottom to top): 9 6 3
   cnt: ? 1 2 1 2 1 0
i = 0, h[i] = 8, top = 3
   top 3 < 8: pop, seen, cnt[0] = 1
   top 6 < 8: pop, seen, cnt[0] = 2
   top 9 > 8: taller, seen too, stop, cnt[0] = 3
   push 8, top = 2
   stack (heights, bottom to top): 9 8
   cnt: 3 1 2 1 2 1 0
height 8 sees 3
height 3 sees 1
height 6 sees 2
height 2 sees 1
height 9 sees 2
height 4 sees 1
height 7 sees 0
```

</details>

### Cost and edge cases {#lc1944-cost}

Each iteration of the outer loop pushes exactly one height, so there are $n$ pushes in total. A height can be popped only after it was pushed, and only once, so there are at most $n$ pops in total. Besides the pops, each iteration makes one failed comparison in the `while` test and one test of `top > 0`. The total work is at most $4n$ elementary steps, so the running time is $\Theta(n)$. The stack holds at most $n$ heights, which happens when the line is falling, so the extra space is $\Theta(n)$. The brute force costs $\Theta(n^3)$, or $\Theta(n^2)$ if it keeps a running maximum while walking right from each person.

The counts themselves add up to at most $2n - 1$, because each pop contributes one count and each person who ends up as a taller survivor contributes one. On our example the sum is $3 + 1 + 2 + 1 + 2 + 1 + 0 = 10$, which is 5 pops plus 5 survivors.

The edge cases follow from the same rules.

- One person: the loop runs once, the stack is empty, and the answer is 0. With no people at all the loop does not run.
- A rising line such as 1, 2, 3, 4: each person sees only the next one, who is taller and hides the rest, so the answers are 1, 1, 1, 0.
- A falling line such as 4, 3, 2, 1: each person again sees only the next one. That one is shorter, but it hides everyone shorter than itself, and nobody taller follows. The answers are 1, 1, 1, 0 again, for the opposite reason, and the stack grows to full size.
- A person who is taller than everyone to the right sees all the records, and the largest possible count is $n - 1$. The line 5, 1, 2, 3, 4 gives 4 for the first person.
- Equal heights are outside the problem, since all heights are different. If equal heights were allowed, an equal person would be seen and would also hide everyone behind, so he would have to be popped as well.
- Heights fit easily in an `int`, and the counts are at most $n - 1$, so there is no overflow.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** "A person sees the rising height records to the right, up to and including the first person taller than themselves. I walk the line from the right with a stack of heights that grow from the top to the bottom. Everyone on the stack shorter than the current person is seen and then popped, because the current person hides them from everyone further left. The first taller person on top is seen too and stays. Then I push the current person. Each person is pushed once and popped at most once, so time and space are linear."
>
> **Usual follow-ups.** Why walk from the right? The answer for a person depends only on people to the right, so the stack already describes that side when we arrive. Why is a popped person gone for good? The current person is taller and stands between him and everyone further left. Why is the taller survivor counted but not popped? The current person sees him, but people further left may see him as well. What changes when heights can repeat? An equal person is seen and hides everyone behind, so pop while the top is shorter, then if the top is equal count it and pop it, and otherwise count the taller top if there is one. To count how many people can see each person from their left, mirror the walk. To list who sees whom, record the popped heights and the survivor for each person, which gives at most $2n - 1$ pairs. The first taller person to the right is the next greater element of person $i$, and this problem also counts the records before it.
>
> **Classic mistakes.** Walking left to right. Forgetting to count the taller survivor. Counting only the survivor and not the pops. Popping while the top is taller instead of shorter. Counting a survivor when the stack is empty, which adds one for the tallest person. Using a stack smaller than $n$, which fails on a falling line.

## What the line of people shows {#summary}

What a person sees to the right is the chain of height records up to the first person who is taller. Walking from the right end, a stack of heights produces that chain for every position. The shorter people on the stack are counted and popped, because the current person hides them from everyone on the left, and the first taller person is counted and kept. The pass pushes and pops each person at most once, so it takes linear time.

This is the last problem of the monotonic stack group. In the problems of the group the stack stored either values or positions, and it was walked from the left, as for the next larger value and the largest rectangle, or from the right, as in this chapter. Two questions settle a new problem of this kind: which direction to walk, and what must be popped at the moment a new element arrives.

<Quiz id="q4" />

<Quiz id="q5" />
