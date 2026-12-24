---
title: "Monotonic Stack 2: Next Larger Element in a Circle and Counting Car Fleets"
slug: "monotonic-stack-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two monotonic stack problems: the next larger value in a circular array, solved by walking the array twice, and the number of car groups that reach a finish line, solved with a stack of arrival times."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 59
teaches: [lc503-next-greater-element-ii, lc853-car-fleet]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, monotonic-stack-and-queue, monotonic-stack-problems-1]
merged_from: []
---

Two chapters ago a monotonic stack of waiting positions answered every "next larger value" question in one pass. The [chapter on monotonic stacks and queues](/monotonic-stack-and-queue) explains the [invariant](/monotonic-stack-and-queue#invariant) (the values on the stack never rise from the bottom to the top) and the [amortized argument](/monotonic-stack-and-queue#amortized) (every position is pushed once and popped at most once). The [previous chapter of problems](/monotonic-stack-problems-1) used it for the next larger value in another array and for the number of days until a warmer day. The recipe is always the same: when a new value arrives, every waiting value that it beats sits at the top of the stack, so pop them one by one, record the new position as their answer, and push the new position.

This chapter has two problems where the recipe needs one extra idea. In the first, the array is a circle, so a value near the end may get its answer from the start of the array. In the second, the statement is about cars on a road and does not mention a stack at all, but after the cars are sorted a stack of group arrival times appears.

## The next larger value in a circle {#lc503}

Practise it on LeetCode: 503. Next Greater Element II.

An array `a` of $n$ whole numbers is read as a circle: after `a[n-1]` comes `a[0]` again. Repeated and negative values are allowed. For every position $i$ we want the position of the first value that is strictly larger than `a[i]` when we walk to the right from $i$ and wrap around at the end, or $-1$ when no value in the array is larger. We return positions instead of values so that the answer $-1$ cannot be mistaken for a real value.

Our example is `a` = 4, 7, 2, 5, 3 with $n = 5$. The 4 has the 7 at position 1. The 7 is the largest value, so it has no answer. The 2 has the 5 at position 3. The 5 is followed by the 3, and then the walk wraps around to the 4 and reaches the 7 at position 1. The 3 is last in the array, so the walk wraps immediately and finds the 4 at position 0. Two of the five answers need the wrap, which is the point of the example.

### Brute force {#lc503-brute}

The direct method starts at every position and walks to the right around the circle, for at most $n - 1$ steps, until it meets a larger value. In the worst case (all values equal, or values in decreasing order) every start walks the full $n - 1$ steps, so the program makes $n(n - 1)$ comparisons and takes $\Theta(n^2)$ time. For $n = 10000$ that is about $10^8$ comparisons.

<details><summary>Brute force program</summary>

```c title="next_larger_circle_brute.c"
#include <stdio.h>

/* Brute force: from every position walk right around the
   circle, up to n - 1 steps, until a larger value appears. */
void next_larger_circle_brute(const int a[], int n,
                              int out[])
{
    int i, k, j;
    for (i = 0; i < n; i++) {
        out[i] = -1;
        for (k = 1; k < n; k++) {
            j = (i + k) % n;
            if (a[j] > a[i]) {
                out[i] = j;
                break;
            }
        }
    }
}

int main(void)
{
    int a[] = {4, 7, 2, 5, 3};
    int out[5], i;
    next_larger_circle_brute(a, 5, out);
    for (i = 0; i < 5; i++) {
        if (out[i] < 0)
            printf("%d: none\n", a[i]);
        else
            printf("%d: %d at position %d\n",
                   a[i], a[out[i]], out[i]);
    }
    return 0;
}
```

```text output-of="next_larger_circle_brute.c"
4: 7 at position 1
7: none
2: 5 at position 3
5: 7 at position 1
3: 4 at position 0
```

</details>

### The key observation {#lc503-idea}

Walking the array twice turns the circle into a straight line of $2n$ values. A position $i$ in the first walk then sees everything to its right in the first walk and, after that, everything to its left in the second walk, which is exactly the wrap. On that doubled line the ordinary monotonic stack works without change: when the value at the current position is larger than the value on top of the stack, pop it and record the current position as its answer.

Only the first walk pushes. Every position is already on the stack (or already answered) after the first walk, so the second walk only answers questions and never asks new ones. Whatever is still on the stack after the second walk has no larger value anywhere in the array, and its answer stays $-1$.

### The solution in C {#lc503-code}

The function sets every answer to $-1$ and then runs a loop with `i` from 0 to $2n - 1$. The index `j = i % n` is the position in the array that is seen at step `i`. The `while` loop pops while the value at the top is smaller than `a[j]`; the statement `out[st[--top]] = j` first decrements `top`, so `st[top]` is the popped position, and then stores `j` as its answer. The comparison is strict, so equal values do not answer each other. The push happens only when `i < n`, which is the first walk.

```c id="lc503-core"
#define MAXN 100

/* a[0..n-1] is read as a circle: after a[n-1] comes a[0].
   out[i] is the position of the first value strictly larger
   than a[i] when walking right from i (wrapping around), or
   -1 if no value in the array is larger. The stack holds the
   positions still waiting; their values never rise from the
   bottom to the top. */
void next_larger_circle(const int a[], int n,
                        int out[])
{
    int st[MAXN];
    int top = 0, i, j;
    for (i = 0; i < n; i++)
        out[i] = -1;
    for (i = 0; i < 2 * n; i++) {
        j = i % n;  /* the value seen now */
        while (top > 0 && a[st[top - 1]] < a[j])
            out[st[--top]] = j;
        if (i < n)  /* push in round 1 only */
            st[top++] = j;
    }
}
```

<details><summary>Full program</summary>

```c title="next_larger_circle.c"
#include <stdio.h>

#define MAXN 100

/* a[0..n-1] is read as a circle: after a[n-1] comes a[0].
   out[i] is the position of the first value strictly larger
   than a[i] when walking right from i (wrapping around), or
   -1 if no value in the array is larger. The stack holds the
   positions still waiting; their values never rise from the
   bottom to the top. */
void next_larger_circle(const int a[], int n,
                        int out[])
{
    int st[MAXN];
    int top = 0, i, j;
    for (i = 0; i < n; i++)
        out[i] = -1;
    for (i = 0; i < 2 * n; i++) {
        j = i % n;  /* the value seen now */
        while (top > 0 && a[st[top - 1]] < a[j])
            out[st[--top]] = j;
        if (i < n)  /* push in round 1 only */
            st[top++] = j;
    }
}

int main(void)
{
    int a[] = {4, 7, 2, 5, 3};
    int out[5], i;
    next_larger_circle(a, 5, out);
    for (i = 0; i < 5; i++) {
        if (out[i] < 0)
            printf("%d: none\n", a[i]);
        else
            printf("%d: %d at position %d\n",
                   a[i], a[out[i]], out[i]);
    }
    return 0;
}
```

</details>

```text id="lc503-out" output-of="next_larger_circle.c"
4: 7 at position 1
7: none
2: 5 at position 3
5: 7 at position 1
3: 4 at position 0
```

<SeeLink src="verify/see/next_larger_circle.c" output="lc503-out" label="Step through this in See" />

### Trace on our example {#lc503-trace}

The trace shows `i`, the value `a[j]`, the pops, the stack as position(value) from the bottom to the top, and the array `out`.

In the first walk, `i` = 0 pushes position 0 (the 4). At `i` = 1 the 7 pops the 4, so `out[0]` becomes 1, and then the 7 is pushed. At `i` = 2 the 2 is smaller than the 7, so nothing pops and the 2 is pushed. At `i` = 3 the 5 pops the 2, so `out[2]` becomes 3, and stops at the 7. The 5 is pushed, and at `i` = 4 the 3 is pushed on top of it. The stack now holds the positions 1, 3 and 4, with the values 7, 5 and 3.

The second walk starts at `i` = 5, where `j` is 0 and the value is the 4 again. The 3 on top is smaller, so it pops and `out[4]` becomes 0: the last element of the array has found its larger value at the front. The 5 below it is not smaller than 4, so the popping stops. At `i` = 6 the 7 pops the 5, so `out[3]` becomes 1, and stops at the other 7 because the comparison is strict. The steps `i` = 7, 8 and 9 see the values 2, 5 and 3, none of which beats the 7, so nothing changes. The 7 at position 1 stays on the stack and keeps the answer $-1$.

<details><summary>Trace of the run</summary>

```text id="lc503-trace" output-of="next_larger_circle_trace.c"
a = 4 7 2 5 3, n = 5, loop i from 0 to 2n - 1 = 9
i = 0, j = i % n = 0, a[j] = 4
   push 0
   stack (positions, bottom to top): 0(4)
   out: -1 -1 -1 -1 -1
i = 1, j = i % n = 1, a[j] = 7
   a[0] = 4 < 7: pop 0, out[0] = 1
   push 1
   stack (positions, bottom to top): 1(7)
   out: 1 -1 -1 -1 -1
i = 2, j = i % n = 2, a[j] = 2
   a[1] = 7 is not smaller: stop popping
   push 2
   stack (positions, bottom to top): 1(7) 2(2)
   out: 1 -1 -1 -1 -1
i = 3, j = i % n = 3, a[j] = 5
   a[2] = 2 < 5: pop 2, out[2] = 3
   a[1] = 7 is not smaller: stop popping
   push 3
   stack (positions, bottom to top): 1(7) 3(5)
   out: 1 -1 3 -1 -1
i = 4, j = i % n = 4, a[j] = 3
   a[3] = 5 is not smaller: stop popping
   push 4
   stack (positions, bottom to top): 1(7) 3(5) 4(3)
   out: 1 -1 3 -1 -1
i = 5, j = i % n = 0, a[j] = 4 (round 2)
   a[4] = 3 < 4: pop 4, out[4] = 0
   a[3] = 5 is not smaller: stop popping
   round 2: no push
   stack (positions, bottom to top): 1(7) 3(5)
   out: 1 -1 3 -1 0
i = 6, j = i % n = 1, a[j] = 7 (round 2)
   a[3] = 5 < 7: pop 3, out[3] = 1
   a[1] = 7 is not smaller: stop popping
   round 2: no push
   stack (positions, bottom to top): 1(7)
   out: 1 -1 3 1 0
i = 7, j = i % n = 2, a[j] = 2 (round 2)
   a[1] = 7 is not smaller: stop popping
   round 2: no push
   stack (positions, bottom to top): 1(7)
   out: 1 -1 3 1 0
i = 8, j = i % n = 3, a[j] = 5 (round 2)
   a[1] = 7 is not smaller: stop popping
   round 2: no push
   stack (positions, bottom to top): 1(7)
   out: 1 -1 3 1 0
i = 9, j = i % n = 4, a[j] = 3 (round 2)
   a[1] = 7 is not smaller: stop popping
   round 2: no push
   stack (positions, bottom to top): 1(7)
   out: 1 -1 3 1 0
4: 7 at position 1
7: none
2: 5 at position 3
5: 7 at position 1
3: 4 at position 0
```

</details>

### Cost and edge cases {#lc503-cost}

The loop runs $2n$ times. Each position is pushed once, in the first walk, and popped at most once, so the pops over the whole run total at most $n$. Each loop step also makes at most one comparison that fails and ends the popping. The total work is therefore at most $2n + n + 2n = 5n$ elementary steps, which is $\Theta(n)$. The stack holds at most $n$ positions, so the extra space is $\Theta(n)$. The brute force needs $\Theta(n^2)$ time.

Edge cases.

- One element: the array 9 has no larger value, so the answer is $-1$ (printed as none).
- All values equal, such as 3, 3, 3: the comparison is strict, so every answer is $-1$.
- Increasing values 1, 2, 3, 4: each value is answered by its right neighbour and the 4 has no answer.
- Decreasing values 4, 3, 2, 1: the 4 has no answer, and each of the other three values is answered by the 4 at position 0 after the wrap. Every answer here needs the second walk.
- Negative values such as $-2$, $-5$, $-1$: nothing special happens, and the answer for the $-2$ is position 2. Returning positions keeps the answer $-1$ unambiguous even though $-1$ is also a possible value.
- Duplicates such as 2, 1, 2, 1: the first 2 has no larger value, and the 1s are answered by the 2 that follows them.
- An empty array: the loops do not run.

> [!NOTE] Interview corner
> **What to say aloud.** "This is the next larger element with a wrap. I walk the array twice with the index `i % n` and push positions only in the first walk. The monotonic stack pops every waiting smaller value when a larger one arrives, and the popped value's answer is the current position. Time and space are linear."
>
> **Usual follow-ups.** Why the second walk does not push: every position is already handled, and pushing again would double the stack to $2n$ entries without changing any answer. Doing it without the modulo: copy the array twice, which costs $2n$ extra memory. The next smaller value in a circle: reverse the comparison. The previous larger value: scan from the right, or read the top of the stack when a position is pushed. Returning values instead of positions: use `a[out[i]]`, and mention that $-1$ then collides with a possible value.
>
> **Classic mistakes.** One walk only, which leaves every position after the maximum unanswered; `<=` instead of `<`, which lets equal values answer each other; indexing with `i` instead of `i % n`, which reads outside the array; pushing in the second walk, which overflows a stack of size $n$; and forgetting to set the answers to $-1$ first.

<Quiz id="q1" />

<Quiz id="q2" />

## Groups of cars at the finish line {#lc853}

Practise it on LeetCode: 853. Car Fleet.

Cars drive on a one-lane road towards a finish line at position `target`. Car $k$ starts at position `pos[k]` (all different, all below `target`) and drives at a constant speed `speed[k]`. A faster car that catches a slower one cannot overtake it. From that moment both continue together, as one group, at the slower speed. Cars that reach the same point exactly at the finish line also count as one group. How many groups cross the finish line? We assume that positions, the target and speeds are at most 10000.

Our example has `target` = 12 and five cars given as (position, speed): (10, 2), (8, 4), (0, 1), (5, 1) and (3, 3). Alone, each car would need the time distance divided by speed: 2/2 = 1, 4/4 = 1, 12/1 = 12, 7/1 = 7 and 9/3 = 3 time units for the five cars in this order. The fastest car, at position 3, still cannot get ahead of the slow car at position 5, since it catches that car and then crawls along with it. The answer is 3 groups.

### Brute force {#lc853-brute}

The definition leads to a direct method. A car leads a group exactly when nothing catches it, and that is the case when it would arrive strictly later than every car that starts ahead of it: a car ahead with an arrival time at most its own is caught by it. So for each car, compare its arrival time with that of every car ahead, and count the cars that are never caught. That is $n(n - 1)$ comparisons, $\Theta(n^2)$ time; for $n = 100000$ cars it is about $10^{10}$ comparisons. To avoid fractions the program compares $d_k / v_k \le d_m / v_m$ as $d_k v_m \le d_m v_k$, which is valid because all distances and speeds are positive.

<details><summary>Brute force program</summary>

```c title="car_fleets_brute.c"
#include <stdio.h>

struct car {
    int pos;    /* start position, all different */
    int speed;
};

/* Brute force, straight from the definition: car k leads a
   group exactly when it is not caught by anything, that is
   when it would arrive strictly later than every car ahead
   of it. Compare the times as fractions: cross-multiply.
   (positions, target and speeds at most 10000) */
int car_fleets_brute(const struct car c[], int n,
                     int target)
{
    int groups = 0, k, m, dk, dm, leads;
    for (k = 0; k < n; k++) {
        dk = target - c[k].pos;
        leads = 1;
        for (m = 0; m < n; m++) {
            if (c[m].pos <= c[k].pos)
                continue;  /* behind, or k itself */
            dm = target - c[m].pos;
            /* time k <= time m: k catches m */
            if (dk * c[m].speed <= dm * c[k].speed)
                leads = 0;
        }
        groups += leads;
    }
    return groups;
}

int main(void)
{
    struct car c[] = {{10, 2}, {8, 4}, {0, 1},
                      {5, 1}, {3, 3}};
    printf("groups at the finish: %d\n",
           car_fleets_brute(c, 5, 12));
    return 0;
}
```

```text output-of="car_fleets_brute.c"
groups at the finish: 3
```

</details>

### The key observation {#lc853-idea}

Sort the cars by start position with the car nearest to the finish line first. Only the group directly ahead matters for the next car. A car alone would need the time $d / v$. If that time is at most the time of the group ahead, the car catches the group and arrives with it, so it joins. If the time is larger, nothing ahead can ever come back to it, so it starts a new group, and it becomes the group ahead for the cars behind.

This is a stack of group times that increase strictly from the bottom to the top. A car that would not be pushed above the top joins the top group instead of being pushed, and the answer is the height of the stack. The comparison $d_2 / v_2 \le d_1 / v_1$ is done as $d_2 v_1 \le d_1 v_2$.

### The solution in C {#lc853-code}

The `car` struct holds `pos` and `speed`. The comparator `by_pos_desc` is given to the library function `qsort`, which sorts an array when it is told the size of an element and a function that returns a negative number, zero or a positive number. The expression `(u->pos < v->pos) - (u->pos > v->pos)` gives 1, 0 or $-1$ and puts the larger position first. Both are in the full program below the function.

The stack is kept as two parallel arrays, `dist` and `spd`, which hold the distance and speed of the leading car of each group, so the cross-multiplication needs no fractions.

After the sort, the loop computes the distance `d` and the speed `v` of the car. If the stack is not empty and `d * spd[top - 1] <= dist[top - 1] * v`, the car reaches the finish no later than the group ahead, so `continue` skips the push and the car joins that group. Otherwise the car's distance and speed are pushed as a new group. The return value is `top`, the number of groups.

```c id="lc853-core"
/* n cars drive towards the finish line at target; car k
   starts at c[k].pos < target with speed c[k].speed. A
   car that catches up with a slower car cannot pass, so
   both go on together as one group at the slower speed.
   Returns how many groups reach the finish line.
   (positions, target and speeds at most 10000, so that
   distance * speed fits in an int) */
int car_fleets(struct car c[], int n, int target)
{
    int dist[MAXN], spd[MAXN];  /* the stack */
    int top = 0, k, d, v;
    qsort(c, (size_t)n, sizeof c[0], by_pos_desc);
    for (k = 0; k < n; k++) {
        d = target - c[k].pos;
        v = c[k].speed;
        /* time d / v <= time of the group ahead? */
        if (top > 0 &&
            d * spd[top - 1] <= dist[top - 1] * v)
            continue;  /* joins that group */
        dist[top] = d;  /* a new group starts */
        spd[top] = v;
        top++;
    }
    return top;
}
```

<details><summary>Full program</summary>

```c title="car_fleets.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 100

struct car {
    int pos;    /* start position, all different */
    int speed;
};

/* nearest to the finish line first */
static int by_pos_desc(const void *x, const void *y)
{
    const struct car *u = x, *v = y;
    return (u->pos < v->pos) - (u->pos > v->pos);
}

/* n cars drive towards the finish line at target; car k
   starts at c[k].pos < target with speed c[k].speed. A
   car that catches up with a slower car cannot pass, so
   both go on together as one group at the slower speed.
   Returns how many groups reach the finish line.
   (positions, target and speeds at most 10000, so that
   distance * speed fits in an int) */
int car_fleets(struct car c[], int n, int target)
{
    int dist[MAXN], spd[MAXN];  /* the stack */
    int top = 0, k, d, v;
    qsort(c, (size_t)n, sizeof c[0], by_pos_desc);
    for (k = 0; k < n; k++) {
        d = target - c[k].pos;
        v = c[k].speed;
        /* time d / v <= time of the group ahead? */
        if (top > 0 &&
            d * spd[top - 1] <= dist[top - 1] * v)
            continue;  /* joins that group */
        dist[top] = d;  /* a new group starts */
        spd[top] = v;
        top++;
    }
    return top;
}

int main(void)
{
    struct car c[] = {{10, 2}, {8, 4}, {0, 1},
                      {5, 1}, {3, 3}};
    printf("groups at the finish: %d\n",
           car_fleets(c, 5, 12));
    return 0;
}
```

</details>

```text id="lc853-out" output-of="car_fleets.c"
groups at the finish: 3
```

<SeeLink src="verify/see/car_fleets.c" output="lc853-out" label="Step through this in See" />

### Trace on our example {#lc853-trace}

After sorting, the cars are (position 10, speed 2), (8, 4), (5, 1), (3, 3) and (0, 1), with the times 1, 1, 7, 3 and 12.

The car at 10 meets an empty stack and starts the first group with the time 1. The car at 8 has distance 4 and speed 4. The test is $4 \cdot 2 = 8 \le 2 \cdot 4 = 8$, which is true, so it catches the first car exactly at the finish line and joins. The car at 5 has distance 7 and speed 1, and the test is $7 \cdot 2 = 14 \le 2 \cdot 1 = 2$, which is false: it is slower than the group ahead and starts a second group with the time 7. The car at 3 has distance 9 and speed 3, and the test is $9 \cdot 1 = 9 \le 7 \cdot 3 = 21$, which is true, so it catches the car at 5 and joins it. The last car, at 0, has distance 12 and speed 1, and the test is $12 \cdot 1 = 12 \le 7 \cdot 1 = 7$, which is false, so it starts the third group with the time 12. The stack holds three groups, and the answer is 3.

<details><summary>Trace of the run</summary>

```text id="lc853-trace" output-of="car_fleets_trace.c"
target 12, cars (pos, speed): (10,2) (8,4) (0,1) (5,1) (3,3)
sorted, nearest to the finish first: (pos 10, speed 2) (pos 8, speed 4) (pos 5, speed 1) (pos 3, speed 3) (pos 0, speed 1)
k = 0: car at 10, speed 2: d = 12 - 10 = 2, time d / v = 2/2 = 1
   the stack is empty: the first group
   push: top = 1
   stack (groups, bottom to top, as distance/speed = time): 2/2=1
k = 1: car at 8, speed 4: d = 12 - 8 = 4, time d / v = 4/4 = 1
   4 * 2 = 8 <= 2 * 4 = 8: it catches the group ahead, joins it
   stack (groups, bottom to top, as distance/speed = time): 2/2=1
k = 2: car at 5, speed 1: d = 12 - 5 = 7, time d / v = 7/1 = 7
   7 * 2 = 14 > 2 * 1 = 2: slower than the group ahead, a new group
   push: top = 2
   stack (groups, bottom to top, as distance/speed = time): 2/2=1 7/1=7
k = 3: car at 3, speed 3: d = 12 - 3 = 9, time d / v = 9/3 = 3
   9 * 1 = 9 <= 7 * 3 = 21: it catches the group ahead, joins it
   stack (groups, bottom to top, as distance/speed = time): 2/2=1 7/1=7
k = 4: car at 0, speed 1: d = 12 - 0 = 12, time d / v = 12/1 = 12
   12 * 1 = 12 > 7 * 1 = 7: slower than the group ahead, a new group
   push: top = 3
   stack (groups, bottom to top, as distance/speed = time): 2/2=1 7/1=7 12/1=12
groups at the finish: 3
```

</details>

### Cost and edge cases {#lc853-cost}

Sorting $n$ cars takes $\Theta(n \log n)$ time. The loop then makes one comparison and at most one push per car, which is $\Theta(n)$. The total is $\Theta(n \log n)$, and the stack takes $\Theta(n)$ space. The stack is never popped, because a car behind cannot make a group ahead faster, so a single pair of variables for the top group would be enough. The brute force needs $\Theta(n^2)$ time.

Edge cases.

- One car gives 1 group, and no cars give 0.
- Equal speeds, such as four cars at the positions 0, 1, 2 and 3 with speed 2: nobody catches anybody, so the answer is 4.
- An exact tie at the finish line: with `target` = 10, the cars (4, 3) and (6, 2) both need 2 time units, so they form 1 group. This is why the test uses `<=`.
- A very fast car far behind, such as (0, 100) behind (9, 1): it catches the slow car before the finish, so the answer is 1. If the fast car is in front, as in (9, 100) and (0, 1), the answer is 2.
- Overflow: with positions, target and speeds at most 10000, a product $d \cdot v$ is at most $10^8$ and fits in an `int`. If the limits are $10^6$, the products reach $10^{12}$, and a 64-bit type is needed.

> [!NOTE] Interview corner
> **What to say aloud.** "I sort the cars by start position, from the finish line backwards. A car either catches the group directly ahead, when its own arrival time is at most that group's time, or it starts a new group. I count the groups. Sorting is $O(n \log n)$ and the pass is linear. I compare times by cross-multiplication to avoid fractions."
>
> **Usual follow-ups.** Why only the group directly ahead matters: the group times increase from the front to the back, so the group directly ahead has the largest time of all groups ahead, and a car that cannot catch it cannot catch any other group. Why nothing is popped, and that one variable is enough. How to return the leaders: store the leader's index with each group. What happens with equal positions or a car starting at the target: the statement excludes both.
>
> **Classic mistakes.** Not sorting, or sorting in the wrong direction; `<` instead of `<=`, which splits cars that meet exactly at the finish line; comparing speeds instead of times; dividing integers, so that 7 / 2 gives 3; and comparing with the next car in the input order instead of the next car by position.

<Quiz id="q3" />

<Quiz id="q4" />

## Hidden stacks and doubled walks {#shapes}

The circle was a line walked twice, with pushes in the first walk only. In the car problem the stack only appeared after the cars were sorted, and the usual pop was replaced by a join: a car that cannot be pushed above the top becomes part of the top group. In both cases the question to ask is what the nearest waiting item that matters is, and whether it can be kept on a stack.

A good exercise is the circular version of the warmer-day problem from the previous chapter: the number of days until a warmer day when the last day is followed by the first. The next chapter uses the same stack to delete digits and letters so that the result is as small as possible.

<Quiz id="q5" />
