---
title: "Monotonic Stack, Round 2, 6: Largest Rectangle in a Histogram"
slug: "monotonic-stack-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Finds the area of the largest rectangle that fits under a row of bars of different heights, in a single pass with a stack of rising bars. Each bar is popped at the moment both of its boundaries are known."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 236
teaches: [lc84-largest-rectangle-in-histogram]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, monotonic-stack-and-queue, monotonic-stack-problems-5]
merged_from: []
---

A [monotonic stack](/monotonic-stack-and-queue#invariant) keeps only the elements that can still matter to a later question, in sorted order from bottom to top. Every element is pushed once and popped at most once, so a whole pass costs time proportional to the number of elements (see [why each index is pushed once and popped once](/monotonic-stack-and-queue#amortized)). The first problems of this pattern used a stack to find the next larger value to the right, as in [days until a warmer day](/monotonic-stack-problems-1). The [subarray minimums](/monotonic-stack-problems-4) chapter needed the nearest smaller value on both sides of every element, and the [widest ramp](/monotonic-stack-problems-5) chapter built a falling stack of candidate left ends from the left and emptied it with a pass from the right.

This chapter solves the classic hard problem of the pattern, the largest rectangle under a bar chart. The stack here is rising: from bottom to top the bars get taller. The moment a bar is popped, both of the edges of its rectangle are known, one from the bar that caused the pop and one from the bar left below it on the stack.

## Largest rectangle under bars {#lc84}

Practise it on LeetCode: 84. Largest Rectangle in Histogram.

A row of $n$ bars stands side by side, each bar 1 unit wide, and bar $i$ is $h[i]$ units tall. The heights are whole numbers and may be 0. A rectangle drawn inside the chart covers a stretch of consecutive bars, and its height can be at most the height of the shortest bar in the stretch. The task is the largest area of such a rectangle.

Our example has seven bars with heights 2, 4, 3, 5, 1, 6, 2 at positions 0 to 6. The answer is 9: the bars at positions 1, 2 and 3 have heights 4, 3 and 5, so a rectangle of height 3 and width 3 fits under them. Other candidates are smaller. The tallest bar alone gives 6, the first four bars at height 2 give 8, and all seven bars at height 1 give 7.

### Brute force {#lc84-brute}

Every stretch of bars from position $i$ to position $j$ is a candidate, and its height is the lowest bar in it. Fixing $i$ and letting $j$ grow by one bar at a time, the lowest bar so far is updated with a single comparison, so each stretch costs constant time. The number of stretches is $n(n+1)/2$, which is 28 for the example and about five billion for a chart of 100,000 bars. The loop is easy to get right and far too slow for large charts. The program is in the box below.

<details><summary>Brute force program</summary>

```c title="hist_rect_brute.c"
#include <stdio.h>

/* Brute force: every stretch of bars i..j is a rectangle
   whose height is the lowest bar in it. Keep the lowest
   bar while j grows: n(n + 1) / 2 stretches. */
int hist_rect_brute(const int h[], int n)
{
    int i, j, low, best = 0;
    for (i = 0; i < n; i++) {
        low = h[i];
        for (j = i; j < n; j++) {
            if (h[j] < low)
                low = h[j];
            if (low * (j - i + 1) > best)
                best = low * (j - i + 1);
        }
    }
    return best;
}

int main(void)
{
    int h[] = {2, 4, 3, 5, 1, 6, 2};
    printf("largest rectangle: %d\n", hist_rect_brute(h, 7));
    return 0;
}
```

```text output-of="hist_rect_brute.c"
largest rectangle: 9
```

</details>

<Quiz id="q1" />

### The key observation {#lc84-idea}

Look at the best rectangle and its lowest bar, called bar $k$. The rectangle can be no taller than $h[k]$, and if it were shorter it could be raised until its top touches bar $k$. So some optimal rectangle has height exactly $h[k]$ for some bar $k$, and with that height it should be as wide as possible. It stretches left until just before the nearest bar lower than $h[k]$ and right until just before the next bar lower than $h[k]$. If those two bars sit at positions $L$ and $R$, with $-1$ and $n$ standing for "no such bar", the rectangle has width $R - L - 1$ and area $h[k]\,(R - L - 1)$.

The answer is therefore the largest of these areas over all bars $k$, and the task has become finding the nearest smaller bar on each side of every bar. That is the job of a monotonic stack. Walk $i$ from left to right and keep the positions of bars whose heights rise strictly from bottom to top. When bar $i$ is not taller than the bar on top of the stack, the top bar $k$ has found its right edge: bar $i$ is the first bar to the right of $k$ that is not taller. Pop $k$. The bar now on top of the stack is its left edge. Every bar between the two was popped earlier by a bar that was no taller than it, and that chain ends at $k$, so all of them are at least as tall as $k$. The bar below $k$ on the stack is strictly lower, because the stack is strictly rising.

Say it this way to an interviewer: the best rectangle is as tall as one of the bars and reaches to the nearest lower bar on each side, so I need the nearest smaller bar on both sides, and a stack of rising bars delivers both edges at the moment a bar is popped. A bar of height 0 added after the last real bar pops everything that is still on the stack.

<Quiz id="q2" />

### The solution in C {#lc84-code}

The stack `st` holds positions. The width of a rectangle is computed from positions, and the heights can always be read back through them with `h[st[...]]`. The loop runs to $i = n$ inclusive. For $i < n$ the current height `cur` is `h[i]`, and for $i = n$ it is the sentinel 0, which is at most every height, so it pops everything that is left. This is why `st` has room for one more element than the chart has bars: position $n$ is pushed at the very end and never read.

The `while` loop pops while the top bar is at least as tall as `cur`. The popped position is `k`, and `left` is the position now on top, or $-1$ when the stack is empty because no lower bar exists on the left. The right edge is `i`, so the bars strictly between the edges number `i - left - 1`, and the area of the rectangle whose height is `h[k]` is that width times `h[k]`. After the loop, `i` is pushed.

The full program is in the box, and its output on our example is below.

```c id="lc84-core"
/* Bars of width 1 with heights h[0..n-1]. Returns the
   area of the largest rectangle that fits under them.
   The stack holds positions of bars whose heights rise
   from bottom to top. When a lower bar arrives (or the
   end, as a bar of height 0) every taller bar on the
   stack is popped: it is the lowest bar of a rectangle
   that reaches from the bar below it on the stack
   (exclusive) to the arriving bar i (exclusive). */
int hist_rect(const int h[], int n)
{
    int st[MAXN + 1];
    int top = 0, i, best = 0;
    for (i = 0; i <= n; i++) {
        int cur = i < n ? h[i] : 0;
        while (top > 0 && h[st[top - 1]] >= cur) {
            int k = st[--top];
            int left = top > 0 ? st[top - 1] : -1;
            int area = h[k] * (i - left - 1);
            if (area > best)
                best = area;
        }
        st[top++] = i;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="hist_rect.c"
#include <stdio.h>

#define MAXN 100

/* Bars of width 1 with heights h[0..n-1]. Returns the
   area of the largest rectangle that fits under them.
   The stack holds positions of bars whose heights rise
   from bottom to top. When a lower bar arrives (or the
   end, as a bar of height 0) every taller bar on the
   stack is popped: it is the lowest bar of a rectangle
   that reaches from the bar below it on the stack
   (exclusive) to the arriving bar i (exclusive). */
int hist_rect(const int h[], int n)
{
    int st[MAXN + 1];
    int top = 0, i, best = 0;
    for (i = 0; i <= n; i++) {
        int cur = i < n ? h[i] : 0;
        while (top > 0 && h[st[top - 1]] >= cur) {
            int k = st[--top];
            int left = top > 0 ? st[top - 1] : -1;
            int area = h[k] * (i - left - 1);
            if (area > best)
                best = area;
        }
        st[top++] = i;
    }
    return best;
}

int main(void)
{
    int h[] = {2, 4, 3, 5, 1, 6, 2};
    printf("largest rectangle: %d\n", hist_rect(h, 7));
    return 0;
}
```

</details>

```text id="lc84-out" output-of="hist_rect.c"
largest rectangle: 9
```

<SeeLink src="verify/see/hist_rect.c" output="lc84-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc84-trace}

The trace follows the stack bottom to top, with the heights of the stacked bars beside the positions. The first half covers $i = 0$ to $4$.

- At $i = 0$ the stack is empty, so position 0 is pushed. Stack: 0, with height 2.
- At $i = 1$ the new height 4 is larger than the top height 2, so nothing is popped. Push 1. Stack: 0, 1 with heights 2, 4.
- At $i = 2$ the new height is 3. The top bar, at position 1 with height 4, is at least 3 and is popped. Its left edge is position 0, so its width is $2 - 0 - 1 = 1$ and its area is $4 \cdot 1 = 4$. The best so far is 4. The bar at position 0 has height 2, which is below 3, so the popping stops. Push 2. Stack: 0, 2 with heights 2, 3.
- At $i = 3$ the new height 5 is above the top height 3. Push 3. Stack: 0, 2, 3 with heights 2, 3, 5.
- At $i = 4$ the new height is 1, and all three bars are popped. Position 3 has height 5, its left edge is 2, and its width is $4 - 2 - 1 = 1$, so its area is 5 and the best becomes 5. Position 2 has height 3, its left edge is 0, and its width is $4 - 0 - 1 = 3$, so its area is 9 and the best becomes 9. This is the rectangle of height 3 under the bars at positions 1, 2 and 3, found by the bar at position 2. Position 0 has height 2, and since the stack is now empty its left edge is $-1$ and its width is $4 - (-1) - 1 = 4$, so its area is 8 and the best stays 9. Push 4. Stack: 4 with height 1.

The second half covers the last three steps.

- At $i = 5$ the new height 6 is above the top height 1. Push 5. Stack: 4, 5 with heights 1, 6.
- At $i = 6$ the new height is 2. Position 5 has height 6 and is popped, with left edge 4, width $6 - 4 - 1 = 1$ and area 6. Position 4 has height 1, which is below 2, so the popping stops. Push 6. Stack: 4, 6 with heights 1, 2.
- At $i = 7$ the sentinel height 0 arrives. Position 6 has height 2, left edge 4, width $7 - 4 - 1 = 2$ and area 4. Position 4 has height 1, empty stack below it so left edge $-1$, width $7 - (-1) - 1 = 7$ and area 7. Both areas are below 9. The sentinel is pushed and never used.

The function returns 9. The bar at position 4, with height 1, reached across the whole chart because nothing lower exists on either side of it. The bar at position 2 gave the winning rectangle.

<details><summary>Trace of the run</summary>

```text id="lc84-trace" output-of="hist_rect_trace.c"
i=0 cur=h[0]=2:
  stack empty; push 0, stack=[0] heights=[2] top=1
i=1 cur=h[1]=4:
  h[0]=2 < 4: stop; push 1, stack=[0 1] heights=[2 4] top=2
i=2 cur=h[2]=3:
  h[1]=4 >= 3: pop 1, left=0, width=2-0-1=1, area=4*1=4, best = 4
  h[0]=2 < 3: stop; push 2, stack=[0 2] heights=[2 3] top=2
i=3 cur=h[3]=5:
  h[2]=3 < 5: stop; push 3, stack=[0 2 3] heights=[2 3 5] top=3
i=4 cur=h[4]=1:
  h[3]=5 >= 1: pop 3, left=2, width=4-2-1=1, area=5*1=5, best = 5
  h[2]=3 >= 1: pop 2, left=0, width=4-0-1=3, area=3*3=9, best = 9
  h[0]=2 >= 1: pop 0, left=-1 (none), width=4-(-1)-1=4, area=2*4=8, best stays 9
  stack empty; push 4, stack=[4] heights=[1] top=1
i=5 cur=h[5]=6:
  h[4]=1 < 6: stop; push 5, stack=[4 5] heights=[1 6] top=2
i=6 cur=h[6]=2:
  h[5]=6 >= 2: pop 5, left=4, width=6-4-1=1, area=6*1=6, best stays 9
  h[4]=1 < 2: stop; push 6, stack=[4 6] heights=[1 2] top=2
i=7 cur=0 (the end):
  h[6]=2 >= 0: pop 6, left=4, width=7-4-1=2, area=2*2=4, best stays 9
  h[4]=1 >= 0: pop 4, left=-1 (none), width=7-(-1)-1=7, area=1*7=7, best stays 9
  stack empty; push 7, stack=[7] heights=[0] top=1
return best = 9
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc84-cost}

Every position from 0 to $n$ is pushed exactly once, so there are $n + 1$ pushes. Each position is popped at most once, so there are at most $n + 1$ pops. Each test of the `while` condition either pops a position or ends the loop for the current $i$, and the loop ends once for every $i$, so the number of tests is at most the number of pops plus the number of values of $i$. The remaining work in each step is constant, so the running time is $\Theta(n)$. In the example there are 8 pushes and 7 pops, 15 stack operations in all. The stack holds up to $n$ positions at once, for example when the bars rise all the way to the end, so the extra space is $O(n)$. The brute force needs $n(n+1)/2$ steps instead.

The area is a product. With heights up to 10,000 and at most 100,000 bars the largest possible area is 1,000,000,000, which fits in a 32-bit `int`. For larger limits the product `h[k] * (i - left - 1)` should be computed in a `long long`.

Edge cases, each checked against the brute force:

- No bars: only the sentinel is pushed, and the answer is 0.
- One bar: the answer is its height. A chart of the single bar 5 gives 5.
- Bars of height 0: a zero bar pops everything, like the sentinel, and its own rectangle has area 0. The chart 4, 0, 4 gives 4, because the zero bar splits the chart into two parts of one bar each.
- All bars equal: the chart 3, 3, 3 gives 9. With `>=` the second 3 pops the first bar and measures it too narrow, with width 1, and the third 3 pops the second bar with width 2. The last bar is popped by the sentinel, and its left edge is $-1$, so it reports the full width 3 and the area 9. Using `>` instead gives the same answers, with the full width credited to the first of the equal bars. Skipping equal bars without pushing them would be wrong.
- Rising or falling charts: 1, 2, 3, 4, 5 gives 9, from the bars 3, 4, 5 at height 3. The chart 5, 4, 3, 2, 1 gives 9 as well, by symmetry.
- A flat top: 2, 2, 5, 5, 2, 2 gives 12, from all six bars at height 2, which beats the 10 of the two 5s.

> [!NOTE] Interview corner
> **Say aloud.** The brute force tries every stretch with a running minimum and costs $n^2$. The best rectangle is as tall as some bar and reaches to the nearest lower bar on each side. A stack of positions with rising heights finds both edges when a bar is popped: the bar that pops it is the right edge and the bar below it is the left edge. A bar of height 0 at the end empties the stack. Each position is pushed once and popped once, so the time is $O(n)$ and the space is $O(n)$. Then walk the example.
>
> **Usual follow-ups.** Can it be done without the sentinel? Yes, with a second loop that pops the remaining positions using the right edge $n$. Can it be done in two passes? Yes: find the nearest smaller bar on the left for every bar in one pass and on the right in another, then take the largest area, at the cost of two extra arrays. Is there a divide-and-conquer method? Split at the lowest bar, take its full-width rectangle and recurse on both sides, which is fast on average and quadratic on a chart that is already sorted. What if the bars have different widths? Keep the same stack and measure widths with prefix sums of the bar widths. What about the largest square? A simple dynamic program does that without a stack.
>
> **Classic mistakes.** Forgetting the sentinel, so bars left on the stack are never measured and a rising chart returns 0. Using the width `i - left` instead of `i - left - 1`. Using 0 instead of $-1$ for the left edge when the stack is empty, which takes one column away from the rectangle that starts at the first bar. Storing heights on the stack and then having no way to compute widths. Offering the quadratic loop as the final answer for a chart of 100,000 bars. Multiplying in `int` when the limits make the product large.

## What a pop tells you {#habit}

A popped bar of the rising stack is the lowest bar of a rectangle whose two edges are known at that moment, and the largest area among these rectangles is the answer. The stack needs one comparison per step, a sentinel at the end, and the rule that the bar below the popped one is the left edge, with $-1$ when nothing is below. The cost is $\Theta(n)$ because every position enters and leaves the stack once.

As an exercise, run the function by hand on the chart 3, 1, 3, 1, 3 and list every pop with its width and area. Every bar of height 3 gives an area of 3. The first bar of height 1 gets the width 3 and the area 3, and the second bar of height 1 is popped by the sentinel with the left edge $-1$, so it gets the full width 5 and the area 5, which is the answer.

<Quiz id="q5" />
