---
title: "Stacks and Queues, Round 2, 11: Longest Balanced Bracket Stretch"
slug: "stacks-and-queues-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "One problem on a string of round brackets: find the longest balanced piece in a single pass, using a stack of positions with a base underneath that marks where the next balanced piece can start."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 233
teaches: [lc32-longest-valid-parentheses]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, stacks-and-queues-problems-10]
merged_from: []
---

A stack of brackets answers one question well: is a whole string balanced? Every `(` is pushed, every `)` pops one, and the string is balanced when no pop meets an empty stack and the stack is empty at the end. The chapter on [stacks](/introduction-to-stacks) introduced that idea, and [the previous chapter](/stacks-and-queues-problems-10) used a stack that held a whole table of counts for each open bracket. This chapter returns to plain round brackets with a harder question: how long is the longest balanced piece of the string?

The answer is a length, and a length is the difference of two positions. So the stack will hold positions instead of characters, and one extra entry at the bottom, a base, makes the subtraction work in every case. There is a single problem.

## Longest balanced bracket stretch {#lc32}

Practise it on LeetCode: 32. Longest Valid Parentheses.

A string `s` contains only the characters `(` and `)`, at most 100 of them. A piece of the string is a run of neighbouring characters. A piece is balanced when every `(` in it is closed by a later `)` inside the piece, in the right order, with nothing left over. The pieces `()`, `(())` and `()(())` are balanced; `(()` and `)(` are not. The task is to return the length of the longest balanced piece, or 0 when there is none.

Our example is the string `()(()))(()`, which has 10 characters at positions 0 to 9. The answer is 6. The first six characters `()(())` form a balanced piece, made of the two neighbouring balanced pieces `()` and `(())`. The character at position 6 is a `)` with nothing left to close, so no balanced piece can cross it, and the tail `(()` contains only the balanced piece `()` of length 2.

The yes-or-no check for a whole string does not help directly. It says "yes" for `()(())`, but on the long string it cannot tell us that the balanced piece reaches from position 0 to position 5 and does not stop at the inner `(())` from position 2 to 5.

### Brute force {#lc32-brute}

Try every start position `i`. From `i`, walk to the right and keep a counter that goes up by 1 for `(` and down by 1 for `)`. Whenever the counter is 0, the piece from `i` to the current position is balanced, and its length is a candidate for the answer. When the counter goes below 0, a `)` has no partner, and no piece that starts at `i` can be balanced any more, so the walk from `i` stops.

The walk from start `i` takes at most $n - i$ steps, so all walks together take at most $n + (n-1) + \dots + 1 = n(n+1)/2$ steps. For $n = 10$ that is 55 steps, and for a string of $n = 1000$ characters it is 500500 steps. The time grows with the square of the length, $O(n^2)$. A still slower version checks every piece with the yes-or-no stack check, which costs $O(n^3)$.

<details><summary>Brute force program</summary>

```c title="longest_balanced_brute.c"
#include <stdio.h>

/* Brute force: start at every position i and walk right with a
   counter, +1 for ( and -1 for ). While the counter is 0 the piece
   i..j is balanced; once it goes below 0 nothing starting at i can
   be balanced any more. */
int longest_balanced_brute(const char *s)
{
    int best = 0, i, j, bal;
    for (i = 0; s[i] != '\0'; i++) {
        bal = 0;
        for (j = i; s[j] != '\0'; j++) {
            bal += s[j] == '(' ? 1 : -1;
            if (bal < 0)
                break;
            if (bal == 0 && j - i + 1 > best)
                best = j - i + 1;
        }
    }
    return best;
}

int main(void)
{
    const char *s = "()(()))(()";
    printf("\"%s\" -> %d\n", s, longest_balanced_brute(s));
    return 0;
}
```

```text output-of="longest_balanced_brute.c"
"()(()))(()" -> 6
```

</details>

### The key observation {#lc32-idea}

Think about what a balanced piece looks like to the stack. Push the position of every `(`. When a `)` arrives, it pops the most recent `(`, and that `(` and this `)` are partners. After the pop, the new top of the stack is the position of the last `(` that is still open, or the position just before the whole piece in progress. Every character after that top and up to the current `)` is balanced, so the balanced piece ending here has length $i - \text{top}$. The top itself lies outside the piece, which is why the length is $i - \text{top}$ and not $i - \text{top} + 1$.

The stack needs one more entry. After the pop that closes `()` at the start of the string, the stack would be empty and there would be nothing to subtract. So the bottom of the stack is a base: the position just before the piece that can still be balanced. At the start the base is $-1$, the position before the first character, so the piece `()` at positions 0 and 1 has length $1 - (-1) = 2$.

A `)` can also find nothing to close. Then its pop removes the base itself and the stack is empty. That `)` is a wall: no balanced piece can cross it. It becomes the new base, which is the only entry on the stack, and the search for balanced pieces starts again to its right.

Neighbouring balanced pieces join by themselves. After `()` the stack is back at the base, so the `(())` that follows is measured from the base as well, and the length is 6 and not 4. This is the part of the problem that is easy to get wrong.

<Quiz id="q1" />

### The solution in C {#lc32-code}

The function keeps the stack in an array `st` with `top` entries. It has `MAXN + 1` slots because the base sits under as many as `MAXN` open brackets. Line by line, the loop does the following.

```c id="lc32-core"
#define MAXN 100

/* s holds only ( and ), at most MAXN of them. Returns the length of
   the longest piece of s that is balanced. The stack holds positions:
   at the bottom a base, the position of the last ')' that found no
   partner (-1 before any), above it every '(' still open. */
int longest_balanced(const char *s)
{
    int st[MAXN + 1];
    int top = 0, best = 0, i;
    st[top++] = -1;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == '(') {
            st[top++] = i;
        } else {
            top--;
            if (top == 0)
                st[top++] = i;
            else if (i - st[top - 1] > best)
                best = i - st[top - 1];
        }
    }
    return best;
}
```

The first statement pushes the base $-1$. For an open bracket the code pushes its position. For a close bracket it pops first. If that pop leaves the stack empty, the base was popped, so the position `i` becomes the new base. Otherwise the new top is at `st[top - 1]`, the piece ends at `i` and has length `i - st[top - 1]`, and `best` is updated when it is longer than every earlier piece. The program prints the answer for our example.

<details><summary>Full program</summary>

```c title="longest_balanced.c"
#include <stdio.h>

#define MAXN 100

/* s holds only ( and ), at most MAXN of them. Returns the length of
   the longest piece of s that is balanced. The stack holds positions:
   at the bottom a base, the position of the last ')' that found no
   partner (-1 before any), above it every '(' still open. */
int longest_balanced(const char *s)
{
    int st[MAXN + 1];
    int top = 0, best = 0, i;
    st[top++] = -1;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == '(') {
            st[top++] = i;
        } else {
            top--;
            if (top == 0)
                st[top++] = i;
            else if (i - st[top - 1] > best)
                best = i - st[top - 1];
        }
    }
    return best;
}

int main(void)
{
    const char *s = "()(()))(()";
    printf("\"%s\" -> %d\n", s, longest_balanced(s));
    return 0;
}
```

</details>

```text id="lc32-out" output-of="longest_balanced.c"
"()(()))(()" -> 6
```

<SeeLink src="verify/see/longest_balanced.c" output="lc32-out" label="Step through this in See" />

### Trace on our example {#lc32-trace}

Each step below gives the position `i`, its character, the action, and the stack from bottom to top. The full printed run is in the box after the steps.

- **Start.** The stack holds only the base, $-1$, and `best` is 0.
- **i = 0, `(`.** Push 0. The stack is $[-1, 0]$.
- **i = 1, `)`.** Pop 0. The top is now the base $-1$, so the balanced piece `()` has length $1 - (-1) = 2$, which beats 0. `best` becomes 2.
- **i = 2 and 3, `(` `(`.** Push 2 and push 3. The stack is $[-1, 2, 3]$.
- **i = 4, `)`.** Pop 3. The top is 2, and the piece from position 3 to 4 has length $4 - 2 = 2$. This is not better than 2.
- **i = 5, `)`.** Pop 2. The top is the base $-1$ again, and the length is $5 - (-1) = 6$. The base reaches back over both `()` and `(())`, so `best` becomes 6.
- **i = 6, `)`.** Pop the base. The stack is empty, so position 6 is a wall and becomes the new base. The stack is $[6]$.
- **i = 7 and 8, `(` `(`.** Push 7 and push 8. The stack is $[6, 7, 8]$.
- **i = 9, `)`.** Pop 8. The top is 7, and the length is $9 - 7 = 2$, which is not better than 6.

The string ends with `best` equal to 6, which is the answer.

<details><summary>Trace of the run</summary>

```text id="lc32-trace" output-of="longest_balanced_trace.c"
text "()(()))(()"
start: base -1 pushed | stack [-1] best 0
i=0 '(': push 0 | stack [-1 0] best 0
i=1 ')': pop, length 1 - -1 = 2, new best | stack [-1] best 2
i=2 '(': push 2 | stack [-1 2] best 2
i=3 '(': push 3 | stack [-1 2 3] best 2
i=4 ')': pop, length 4 - 2 = 2, not better | stack [-1 2] best 2
i=5 ')': pop, length 5 - -1 = 6, new best | stack [-1] best 6
i=6 ')': pop the base, stack empty, new base 6 | stack [6] best 6
i=7 '(': push 7 | stack [6 7] best 6
i=8 '(': push 8 | stack [6 7 8] best 6
i=9 ')': pop, length 9 - 7 = 2, not better | stack [6 7] best 6
end: best = 6
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc32-cost}

Every character is looked at once. An open bracket is pushed once. A close bracket pops once, and it pushes once more only when it becomes the new base. So each character causes at most two stack operations and one subtraction, and the running time is $O(n)$ for a string of $n$ characters. The brute force needed $n(n+1)/2$ steps, which is 55 for our string of 10 characters and 5050 for 100 characters. The stack grows the most on a string such as `(((((`, where it holds the base and $n$ positions, so the extra space is $O(n)$.

Edge cases worth checking by hand:

- **Empty string.** The loop does nothing and the answer is 0.
- **A single bracket.** `(` and `)` both give 0. The `(` is never closed, and the `)` becomes a wall.
- **`()`.** The answer is 2, and it works only because of the base: $1 - (-1) = 2$.
- **Open brackets left over.** The string `(()(` gives 2. The last `(` stays on the stack and does not spoil the piece `()` before it.
- **A close bracket first.** The string `)()` gives 2. The first `)` becomes the base at position 0, and then $2 - 0 = 2$.
- **Only walls.** The string `))((` gives 0. Every `)` becomes a wall, and the `(` brackets never find partners.
- **Everything balanced.** The strings `(((())))` and `((()))(())()` give 8 and 12, the full length. Neighbouring pieces join.
- **Long runs of one kind.** The strings `(((((` and `)))))` both give 0.

<Quiz id="q3" />

<Quiz id="q4" />

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force tries every start with a counter and stops when it goes negative, which is $O(n^2)$. For one pass I keep a stack of positions with a base at the bottom. An open bracket pushes its position. A close bracket pops. If the stack is empty after the pop, this close bracket has no partner and becomes the new base. Otherwise $i$ minus the new top is the length of a balanced piece ending at $i$, and I keep the maximum. That is $O(n)$ time and $O(n)$ space. The base is the reason that neighbouring balanced pieces join: after a complete piece the stack is back at the base, so the next piece is measured from the same base."
>
> **Usual follow-ups.**
> - *Can it be done in $O(1)$ extra space?* Yes, with two counters and two passes, and no stack. Go from left to right and count the open and close brackets since the last reset. When they are equal, the piece since the reset is balanced and has length twice the count of close brackets. When the close count exceeds the open count, reset both counters, because that `)` is a wall. This pass misses pieces that end with open brackets left over, as in `(()`, where the counts never become equal after the first `(`. So the same walk is repeated from right to left with the roles of the two brackets swapped. On our example the first pass already finds 6, at position 5, where both counts are 3.
> - *Can you return the piece itself?* When a new best is found, the piece starts at `top + 1` and ends at `i`; remember both.
> - *Count all balanced pieces?* Every pop that leaves a top behind gives one balanced piece ending at `i`, so count those pops.
> - *Several kinds of brackets?* Push the bracket character together with its position, and treat a close bracket of the wrong kind as a wall.
>
> **Classic mistakes.**
> - Leaving out the base. After the pop for `()` the stack is empty, and `i - top` reads below the array.
> - Computing `i - top + 1`. The top lies outside the piece.
> - Pushing a wall on top of the open brackets. A wall must be the only entry, because nothing before it can be used any more.
> - Using only the left-to-right counter pass. The string `(()` then gives 0 instead of 2.
> - Returning twice the number of matched pairs. The string `()(()` has 2 pairs, but the longest balanced piece has length 2 and not 4, because the pairs are not neighbours.
> - Checking every piece with the yes-or-no stack check, which costs $O(n^3)$.

## Where the base matters {#base-summary}

The problem asks for a length, so the stack stores positions, and the answer is always a difference between the current position and a position on the stack. The base makes that difference exist when the stack would be empty and marks the place where the next balanced piece may start. A close bracket that cannot find a partner removes the base and takes its place, and a close bracket that does find a partner measures `i` minus the new top. One pass over the string and a stack of at most $n + 1$ positions are enough, and the same idea carries over to several kinds of brackets.

As an exercise, change the program so that it also prints the start and end position of the best piece, and test it on `()(()))(()` and `)()())()()(`.

<Quiz id="q5" />
