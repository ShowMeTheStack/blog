---
title: "Stacks and Queues, Round 2, 5: Removing Runs of K Equal Letters and Colliding Asteroids"
slug: "stacks-and-queues-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two stack problems where a newcomer meets the top and may remove it: erasing runs of k equal letters, which cascades, and rocks flying along a line, where one rock can break several. Each is solved in one pass with a stack."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 227
teaches: [lc1209-remove-all-adjacent-duplicates-in-string-ii, lc735-asteroid-collision]
mentions: [reverse-first-k]
prerequisites: [dsa-queues, stacks-and-queues-problems-4]
merged_from: []
---

A [stack](/introduction-to-stacks#stack-adt) gives access to one end only, the top, and that end always holds the newest item that is still unfinished. Round 1 used it for brackets, for undo and for deleting neighbours in pairs. Round 2 adds two ideas that carry both problems below. First, each cell of the stack can carry extra information next to the item, as the [min stack](/introduction-to-stacks#min-stack) stored a second number per cell. Second, one newcomer can remove several cells from the top in a `while` loop, and the total work stays linear because every cell is pushed once and popped at most once, the same counting argument as in the [monotonic stack](/monotonic-stack-and-queue#amortized).

## How to recognise this pattern {#recognise}

A stack is the likely tool when the problem has some of these signals.

1. The most recent unfinished thing must be dealt with first. Brackets, nested groups and function calls that return in reverse order all fit.
2. A newcomer can cancel what is on top, and the cancellation can expose a new match underneath.
3. A newcomer can knock out several items on top, one after another, and what is left under them decides what happens next.
4. The input is nested, like a formula with brackets.
5. The scan goes left to right and only the top of the stored items matters. If the solution needs the bottom or the middle, a stack is the wrong structure.

For the minimum or maximum of a sliding window, a [deque](/dsa-queues#monotonic-deque) is the tool; first come, first served is a queue.

The first problem erases runs of equal letters, where one erasure can start another. The second lets rocks collide on a line, where one big rock can break many small ones.

## Erase k equal letters in a row, again and again {#lc1209}

Practise it on LeetCode: 1209. Remove All Adjacent Duplicates in String II.

Take a text of lowercase letters and a whole number $k$ that is at least 2. Whenever $k$ equal letters stand side by side, erase them. The letters on both sides then become neighbours and may form a new run of $k$, which is erased as well. Continue until no run of $k$ equal letters is left, and return the final text and its length. The result does not depend on which run is erased first.

For the text `abbcccbbad` with $k = 3$, the run `ccc` goes first and leaves `abbbbad`. Now four `b` letters stand together, three of them are erased, and `abad` remains, of length 4. After `ccc` is erased, how can a program know that the `b` before it and the `b` after it have just become neighbours without reading the text again?

### Brute force {#lc1209-brute}

The direct method scans the text for the first run of $k$ equal letters, cuts it out with `memmove`, and starts scanning again from the front. It stops after a scan that finds nothing. Every scan costs up to $n$ steps for a text of $n$ letters, and each pass erases only $k$ letters, so there can be about $n/k$ passes. The total is of order $n^2/k$. For a text of 10000 letters and $k = 2$ that is up to 5000 passes of 10000 steps, about 50 million steps, and the program re-reads the whole text after every single erasure.

<details><summary>Brute force program</summary>

```c title="erase_runs_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 1000

/* Brute force: scan the text for the first run of k equal letters,
   cut it out with memmove, and start the scan again from the front.
   Repeat until a full scan finds no run. Each pass is O(n) and there
   can be about n / k passes: order n squared. */
int erase_runs_brute(const char *s, int k, char out[])
{
    int n, i, j, found;

    strcpy(out, s);
    n = (int)strlen(out);
    do {
        found = 0;
        for (i = 0; i + k <= n && !found; i++) {
            for (j = 1; j < k && out[i + j] == out[i]; j++)
                ;
            if (j == k) {
                memmove(out + i, out + i + k,
                        (size_t)(n - i - k + 1));
                n -= k;
                found = 1;
            }
        }
    } while (found);
    return n;
}

int main(void)
{
    char out[MAXN + 1];

    erase_runs_brute("abbcccbbad", 3, out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="erase_runs_brute.c"
abad
```

</details>

### The key observation {#lc1209-idea}

Read the letters from left to right and keep the letters that are still alive on a stack. With each one, store a count: how many equal letters stand directly below it on the stack, itself included. A new letter equal to the top gets the top's count plus 1, and any other letter gets count 1. The moment a count reaches $k$, pop those $k$ letters at once.

The stack always holds exactly the surviving text, so the letter beneath an erased run is automatically the new top. That answers the question from the statement: the cascade needs no extra work, because the next letter is compared with the stack and not with the input. When the scan ends, the stack from bottom to top is the answer. In C the output buffer is the stack, and popping $k$ letters is the single statement `top -= k`.

<Quiz id="q1" />

### The solution in C {#lc1209-code}

The array `out` is the stack and `cnt[i]` is the count that belongs to `out[i]`. The variable `top` is the number of letters on the stack. For every input letter, the `if` reads the count of the current top when the letter equals it, and starts a new count otherwise. The letter is then pushed, and `cnt[top - 1]` is the count of the letter just pushed. If that count equals $k$, then the pushed letter and the $k - 1$ letters below it form a run, and `top -= k` removes all of them. The final `out[top] = '\0'` ends the string.

```c id="lc1209-core"
#define MAXN 1000

/* s has lowercase letters. Whenever k equal letters stand in a row
   they are erased, and the two sides close up, which may make a new
   run. Repeat until no run of k is left. Writes the final text to
   out (at least as big as s), returns its length. k >= 2. */
int erase_runs(const char *s, int k, char out[])
{
    int cnt[MAXN];
    int top = 0, i;

    for (i = 0; s[i] != '\0'; i++) {
        if (top > 0 && out[top - 1] == s[i])
            cnt[top] = cnt[top - 1] + 1;
        else
            cnt[top] = 1;
        out[top++] = s[i];
        if (cnt[top - 1] == k)
            top -= k;
    }
    out[top] = '\0';
    return top;
}
```

<details><summary>Full program</summary>

```c title="erase_runs.c"
#include <stdio.h>

#define MAXN 1000

/* s has lowercase letters. Whenever k equal letters stand in a row
   they are erased, and the two sides close up, which may make a new
   run. Repeat until no run of k is left. Writes the final text to
   out (at least as big as s), returns its length. k >= 2. */
int erase_runs(const char *s, int k, char out[])
{
    int cnt[MAXN];
    int top = 0, i;

    for (i = 0; s[i] != '\0'; i++) {
        if (top > 0 && out[top - 1] == s[i])
            cnt[top] = cnt[top - 1] + 1;
        else
            cnt[top] = 1;
        out[top++] = s[i];
        if (cnt[top - 1] == k)
            top -= k;
    }
    out[top] = '\0';
    return top;
}

int main(void)
{
    char out[MAXN + 1];

    erase_runs("abbcccbbad", 3, out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc1209-out" output-of="erase_runs.c"
abad
```

<SeeLink src="verify/see/erase_runs.c" output="lc1209-out" label="Step through this in See" />

### Trace on our example {#lc1209-trace}

The trace below follows `abbcccbbad` with $k = 3$ and prints the stack and the counts after each letter.

The first letter `a` and the first `b` start counts of 1. The second `b` equals the top, so its count is 2 and the stack is `abb`. The `c` letters then build `abbccc` one by one: counts 1, 2 and 3. At the third `c` the count reaches 3, so `top` drops from 6 to 3 and the stack is `abb` again. The next input letter is `b`. It equals the top `b`, whose count is 2, so its count is 3 and this run is erased too, which drops `top` to 1. This is the cascade, and it happened without looking at the input again. The following `b` finds `a` on top and starts a count of 1, then `a` and `d` are pushed with count 1 each. The stack holds `abad`, of length 4.

<details><summary>Trace of the run</summary>

```text id="lc1209-trace" output-of="erase_runs_trace.c"
s="abbcccbbad" k=3
i=0 c=a new letter, cnt=1
    top=1 out="a" cnt=[1]
i=1 c=b new letter, cnt=1
    top=2 out="ab" cnt=[1 1]
i=2 c=b same as the top, cnt=2
    top=3 out="abb" cnt=[1 1 2]
i=3 c=c new letter, cnt=1
    top=4 out="abbc" cnt=[1 1 2 1]
i=4 c=c same as the top, cnt=2
    top=5 out="abbcc" cnt=[1 1 2 1 2]
i=5 c=c same as the top, cnt=3, run of 3: erase, top=3
    top=3 out="abb" cnt=[1 1 2]
i=6 c=b same as the top, cnt=3, run of 3: erase, top=1
    top=1 out="a" cnt=[1]
i=7 c=b new letter, cnt=1
    top=2 out="ab" cnt=[1 1]
i=8 c=a new letter, cnt=1
    top=3 out="aba" cnt=[1 1 1]
i=9 c=d new letter, cnt=1
    top=4 out="abad" cnt=[1 1 1 1]
result "abad" length 4
```

</details>

### Cost and edge cases {#lc1209-cost}

Every letter is pushed exactly once, with one comparison and two writes. It is popped at most once, inside some `top -= k`. So the loop does at most two units of work per letter, and the time is $O(n)$. The array `cnt` holds up to $n$ integers, so the extra space is $O(n)$; the output buffer is needed anyway. Compared with the brute force of order $n^2/k$, a text of 10000 letters now needs about 20000 operations instead of tens of millions.

Edge cases the program handles correctly:

- An empty text returns the empty text, and one letter stays.
- Exactly $k$ equal letters disappear completely: `aaa` with $k = 3$ gives an empty text.
- Fewer than $k$ equal letters stay: `aa` with $k = 3$ is unchanged.
- A run longer than $k$ loses only one block of $k$ letters at a time. The seven letters `zzzzzzz` with $k = 3$ lose two blocks and leave a single `z`. In `xyyyyx` the fourth `y` is not erased and does not pair with anything, so `xyx` remains.
- A cascade across an erasure: `aabbbaac` with $k = 3$ loses `bbb`, then the `aaa` that forms, and leaves `ac`.
- With $k = 2$ the same code removes equal pairs, as in Round 1.

> [!NOTE] Interview corner
> **Say aloud.** "The brute force finds a run of $k$, cuts it out and starts again, which is about $n^2/k$. Instead I keep a stack of surviving letters, each with the count of equal letters directly below it. A letter equal to the top gets the top's count plus 1, any other gets 1, and when the count reaches $k$ I pop $k$ letters. The cascade is free because the letter under the run becomes the top by itself. Each letter is pushed once and popped at most once, so it is $O(n)$." Then run `abbcccbbad` on the board.
>
> **Follow-ups.**
> - What if $k = 2$? The same code works. Round 1 solved this case with a plain stack and no counts.
> - How many letters were erased? It is $n$ minus the final `top`.
> - What if letters arrive as a stream and the text can be asked for at any time? The stack already is the current text, and each letter costs $O(1)$.
> - Can the stack ever hold a run of $k$ or more? No, because a count reaches exactly $k$ and is popped at once, so every count on the stack is below $k$.
>
> **Classic mistakes.**
> - Comparing the new letter with the previous input letter `s[i - 1]` and not with the stack top `out[top - 1]`. This is wrong after an erasure.
> - Keeping one running count variable and forgetting to restore the count of the new top after a pop.
> - Popping $k - 1$ or $k + 1$ letters. The $k$-th letter has already been pushed when the count is tested.
> - Erasing with `memmove` inside the loop, which brings back the quadratic cost.
> - Forgetting the terminating `'\0'` at `out[top]`.

<Quiz id="q2" />

## Rocks flying along a line {#lc735}

Practise it on LeetCode: 735. Asteroid Collision.

Rocks fly along a straight line. They are given from left to right as whole numbers: the size of rock $i$ is the absolute value of `a[i]`, and its sign is its direction, positive for right and negative for left. All rocks move at the same speed. When two rocks meet, the smaller one breaks into dust and the larger one flies on; if the sizes are equal, both break. Two rocks that move the same way never meet. Return the rocks that survive, in their original order.

For `[5, 10, -5, 8, -12, 3]` the answer is `[-12, 3]`. The rocks 5 and 10 fly right. The rock -5 flies left and meets 10, and since 5 is less than 10, the -5 breaks. The rock 8 flies right. The rock -12 meets 8, then 10, then 5, and breaks all three. The rock 3 flies right behind -12, which is moving away, so they never meet. Which of the earlier rocks can a new rock meet, and in which order?

### Brute force {#lc735-brute}

The direct method simulates the line. It looks for the first place where a right-mover stands directly before a left-mover, because those two will meet before anything else between them can happen. It resolves that meeting by removing the smaller rock, or both when they are equal, closes the gap and looks again from the front. Each look costs $O(n)$, and each resolution removes at least one rock, so there can be up to $n$ looks: order $n^2$. For 10000 rocks that is about $10^8$ steps, plus a `memmove` after every break.

<details><summary>Brute force program</summary>

```c title="rocks_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 1000

/* Brute force: a plain simulation. Find the first place where a
   right-mover stands directly before a left-mover (they will meet),
   break the smaller one (or both), close the gap, and look again
   from the front. Each pass is O(n), there are up to n passes:
   order n squared. */
static void cut(int a[], int *n, int at, int how_many)
{
    memmove(a + at, a + at + how_many,
            sizeof(int) * (size_t)(*n - at - how_many));
    *n -= how_many;
}

int rocks_brute(const int a0[], int n, int out[])
{
    int i, found;

    memcpy(out, a0, sizeof(int) * (size_t)n);
    do {
        found = 0;
        for (i = 0; i + 1 < n && !found; i++) {
            if (out[i] > 0 && out[i + 1] < 0) {
                if (out[i] < -out[i + 1])
                    cut(out, &n, i, 1);
                else if (out[i] == -out[i + 1])
                    cut(out, &n, i, 2);
                else
                    cut(out, &n, i + 1, 1);
                found = 1;
            }
        }
    } while (found);
    return n;
}

int main(void)
{
    int a[6] = {5, 10, -5, 8, -12, 3};
    int out[6], m, i;

    m = rocks_brute(a, 6, out);
    for (i = 0; i < m; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="rocks_brute.c"
-12 3 
```

</details>

### The key observation {#lc735-idea}

Process the rocks from left to right and keep the survivors on a stack. A rock that moves right never meets anything to its left, because the rocks on the stack are either moving left, and so moving away from it, or moving right at the same speed. So a right-moving newcomer is pushed at once. A left-moving newcomer can meet only the right-movers that sit on top of the stack, and it meets them from the nearest one backwards, which is exactly the order in which they are stored. It compares itself with the top while the top moves right. A smaller top breaks and is popped, and the newcomer continues. An equal top breaks together with the newcomer. A larger top breaks the newcomer, and the top stays. If the newcomer survives all the fights, or the top moves left or the stack is empty, it is pushed.

A single newcomer can pop many rocks, so the argument for the cost is amortised: each rock is pushed once and popped at most once.

<Quiz id="q3" />

### The solution in C {#lc735-code}

The program uses `out` as the stack and the flag `alive` to record whether the newcomer is still flying. The `while` condition has four parts. The newcomer must be alive and moving left, `a[i] < 0`. The stack must not be empty, `top > 0`. Its top must move right, `out[top - 1] > 0`. Inside the loop, `out[top - 1] < -a[i]` compares the sizes: the left side is the size of the top and `-a[i]` is the size of the newcomer. If the top is smaller, it is popped and the loop repeats with the next top. Otherwise the newcomer breaks (`alive = 0`), and if the sizes are equal, the top breaks as well. After the loop, a newcomer that is still alive is pushed. A right-moving newcomer fails the `a[i] < 0` test at once and goes straight to the push.

```c id="lc735-core"
/* a[i] is a rock on a line: its size is |a[i]|, a positive rock
   moves right, a negative one moves left, all at the same speed.
   When two rocks meet, the smaller one breaks; equal sizes break
   both. Two rocks moving the same way never meet. Writes the rocks
   that survive, in order, to out and returns how many. */
int rocks(const int a[], int n, int out[])
{
    int top = 0, i, alive;

    for (i = 0; i < n; i++) {
        alive = 1;
        while (alive && a[i] < 0 && top > 0
               && out[top - 1] > 0) {
            if (out[top - 1] < -a[i]) {
                top--;
            } else {
                if (out[top - 1] == -a[i])
                    top--;
                alive = 0;
            }
        }
        if (alive)
            out[top++] = a[i];
    }
    return top;
}
```

<details><summary>Full program</summary>

```c title="rocks.c"
#include <stdio.h>

#define MAXN 1000

/* a[i] is a rock on a line: its size is |a[i]|, a positive rock
   moves right, a negative one moves left, all at the same speed.
   When two rocks meet, the smaller one breaks; equal sizes break
   both. Two rocks moving the same way never meet. Writes the rocks
   that survive, in order, to out and returns how many. */
int rocks(const int a[], int n, int out[])
{
    int top = 0, i, alive;

    for (i = 0; i < n; i++) {
        alive = 1;
        while (alive && a[i] < 0 && top > 0
               && out[top - 1] > 0) {
            if (out[top - 1] < -a[i]) {
                top--;
            } else {
                if (out[top - 1] == -a[i])
                    top--;
                alive = 0;
            }
        }
        if (alive)
            out[top++] = a[i];
    }
    return top;
}

int main(void)
{
    int a[6] = {5, 10, -5, 8, -12, 3};
    int out[6], m, i;

    m = rocks(a, 6, out);
    for (i = 0; i < m; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc735-out" output-of="rocks.c"
-12 3 
```

<SeeLink src="verify/see/rocks.c" output="lc735-out" label="Step through this in See" />

### Trace on our example {#lc735-trace}

The trace follows `[5, 10, -5, 8, -12, 3]` and shows the stack after each rock.

The rocks 5 and 10 move right, so they are pushed: the stack is `[5 10]`. The rock -5 moves left and meets the top 10. Since 10 is larger than 5, the newcomer breaks and the stack stays `[5 10]`. The rock 8 is pushed, giving `[5 10 8]`. Now -12 arrives. It breaks 8, then 10, then 5, each time because the top is smaller than 12. The stack is empty, so -12 is pushed and the stack is `[-12]`. Finally 3 moves right and is pushed, so the stack is `[-12 3]` and the program prints those two rocks. The single rock -12 popped three rocks in one go, which is the reason the loop is a `while`.

<details><summary>Trace of the run</summary>

```text id="lc735-trace" output-of="rocks_trace.c"
i=0 rock 5 arrives (moves right: it can never meet the stack, push)
    push 5
    alive=1 top=1 stack=[5]
i=1 rock 10 arrives (moves right: it can never meet the stack, push)
    push 10
    alive=1 top=2 stack=[5 10]
i=2 rock -5 arrives (moves left, meets the right-movers on the stack)
    10 > 5: the new rock -5 breaks, the top stays
    alive=0 top=2 stack=[5 10]
i=3 rock 8 arrives (moves right: it can never meet the stack, push)
    push 8
    alive=1 top=3 stack=[5 10 8]
i=4 rock -12 arrives (moves left, meets the right-movers on the stack)
    8 < 12: the top rock 8 breaks, pop
    10 < 12: the top rock 10 breaks, pop
    5 < 12: the top rock 5 breaks, pop
    push -12
    alive=1 top=1 stack=[-12]
i=5 rock 3 arrives (moves right: it can never meet the stack, push)
    push 3
    alive=1 top=2 stack=[-12 3]
result: top=2 stack=[-12 3]
```

</details>

### Cost and edge cases {#lc735-cost}

Each rock is pushed at most once. Every turn of the `while` loop either pops a rock, which can happen at most once per rock, so $n$ times in total, or ends the loop by setting `alive = 0`, which happens at most once per newcomer. The loop therefore runs at most $2n$ times over the whole input, however many rocks one newcomer pops. The time is $O(n)$ and the stack takes $O(n)$ space, and it is also the output.

Edge cases:

- Equal sizes head on: `[4, -4]` leaves nothing.
- All rocks moving the same way, such as `[1, 2, 3]` or `[-3, -2, -1]`, are returned unchanged.
- A left-moving rock at the front of the line has nothing to meet and survives: in `[-1, 5, -5, 5, -6]` the answer is `[-1, -6]`.
- A small rock between two bigger ones: in `[10, 2, -5]` the -5 breaks the 2 and then meets the 10, which breaks the -5, leaving `[10]`.
- One rock, or no rocks, are returned as they are.
- Alternating equal pairs such as `[1, -1, 1, -1]` all disappear.

> [!NOTE] Interview corner
> **Say aloud.** "The brute force finds a right-mover followed by a left-mover, resolves the meeting and repeats, which is $O(n^2)$. I keep a stack of survivors. A right-mover never meets what is behind it, so I push it. A left-mover fights the top while the top moves right: a smaller top is popped, an equal top is popped and the newcomer dies, and a larger top kills the newcomer. A survivor is pushed. Each rock is pushed once and popped at most once, so it is $O(n)$." Then show -12 popping three rocks in the example.
>
> **Follow-ups.**
> - What if the rocks have different speeds? A rock can then catch up with another that moves the same way, so the order on the stack no longer matches the order of meetings. The problem needs a simulation of meeting times.
> - What if the line is a circle? Left-movers at the front can still meet right-movers at the end. Run the stack, then resolve the remaining left-movers against the right-movers at the back.
> - Why does the order of resolving not matter? A right-mover and a left-mover with nothing between them always meet before any other event, so each meeting is forced.
> - What if `-a[i]` overflows? The smallest `int` has no positive counterpart. State the assumption that sizes are small.
>
> **Classic mistakes.**
> - Writing `if` where `while` is needed. After a pop the newcomer must fight the next top.
> - Forgetting that equal sizes break both rocks.
> - Testing only `top > 0` and not `out[top - 1] > 0`, so a left-mover is compared with another left-mover.
> - Comparing signed values with `out[top - 1] < a[i]`, which is always false for a negative `a[i]`.
> - Pushing the newcomer after it has broken, because the `alive` flag is missing.

<Quiz id="q4" />

## Where the stack sits in each problem {#compare}

Both programs keep the surviving items on a stack and let each newcomer deal with the top. In the letter problem the newcomer joins the top and may complete a run of $k$, which pops $k$ cells together. In the rock problem a left-moving newcomer fights the top and pops as many cells as it can break. In both, the stack always holds exactly what has survived so far, and each item is pushed once and popped at most once, so the cost is $O(n)$.

As a practice exercise, change the letter problem so that it also reports how many letters were erased, and change the rock problem to print the order in which rocks break. Then try the rocks on a circle, where the left-movers at the front can still meet the right-movers at the end.

<Quiz id="q5" />
