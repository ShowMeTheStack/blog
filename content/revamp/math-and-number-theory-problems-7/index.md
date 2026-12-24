---
title: "Math and Number Theory, Round 2, 7: Reverse Euclid Reachability"
slug: "math-and-number-theory-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to decide whether one pair of whole numbers can grow into another by adding one number to the other, by walking back from the target and letting the remainder operator undo many additions at once."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 195
teaches: [lc780-reaching-points]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-6]
merged_from: []
---

[Euclid's algorithm](/math-and-number-theory#euclid) rests on one fact: the remainder `a % b` is what is left after subtracting `b` from `a` as many times as possible, so one remainder does the work of many subtractions. Most problems in this pattern use that fact to compute a gcd or to test divisibility. The [bound on the number of steps](/math-and-number-theory#euclid-steps) shows that the loop is short even for numbers near a billion. The [previous chapter](/math-and-number-theory-problems-6) used remainders to find an angle and the winner of a circle game. This chapter has one hard problem in which the same loop runs on a target pair, backwards.

## Can One Pair Grow into Another? {#lc780}

Practise it on LeetCode: 780. Reaching Points.

We hold a pair of positive whole numbers `(x, y)`. One move replaces it by `(x + y, y)` or by `(x, x + y)`: the second number is added to the first, or the first is added to the second. Given a start pair `(sx, sy)` and a target pair `(tx, ty)`, all four numbers between 1 and 1 000 000 000, decide whether some sequence of moves turns the start into the target.

Our example starts at `(2, 3)`. From there the first moves give `(5, 3)` and `(2, 5)`, the next ones `(8, 3)`, `(5, 8)`, `(7, 5)` and `(2, 7)`, and the list of pairs keeps fanning out. The question is whether `(76, 27)` ever appears among them. A second question uses the same start and the target `(76, 28)`.

### Brute force {#lc780-brute}

The direct idea is to search forward from `(sx, sy)`. Both moves are tried at every pair, and a branch is dropped as soon as one of its numbers is larger than the target number in the same position, because numbers only grow. Without any memory, every pair has 2 children, so the work doubles with every move and is 2 to the power of the number of moves. Remembering the pairs already visited helps, but there can still be about `tx * ty` pairs below the target, which is far too many when the targets are near a billion. The pair `(1, 1)` with target `(1000000000, 1)` needs 999 999 999 moves along a single path. The program below is only usable for numbers up to 100, and its output agrees with the fast solution on both of our questions.

A second idea is better but still too slow. Walk backwards from the target and undo one addition at a time, as the next section explains. If every undo removes just one copy of the smaller number, the target `(1000000000, 1)` takes 999 999 999 steps for one query, and a test set can repeat that worst case many times.

<details><summary>Brute force program</summary>

```c title="reach_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: from (sx, sy) try both moves, in
   every order, and stop when a number passes the
   target. Needs tx, ty <= 100. Visits each pair
   once; without that it is 2 to the power of the
   number of moves. */
#define LIM 100

static int seen[LIM + 1][LIM + 1];

static int walk(int x, int y, int tx, int ty)
{
    if (x > tx || y > ty)
        return 0;
    if (x == tx && y == ty)
        return 1;
    if (seen[x][y])
        return 0;
    seen[x][y] = 1;
    return walk(x + y, y, tx, ty)
        || walk(x, x + y, tx, ty);
}

int reachable_brute(int sx, int sy, int tx, int ty)
{
    memset(seen, 0, sizeof seen);
    return walk(sx, sy, tx, ty);
}

int main(void)
{
    printf("(2, 3) -> (76, 27): %d\n",
           reachable_brute(2, 3, 76, 27));
    printf("(2, 3) -> (76, 28): %d\n",
           reachable_brute(2, 3, 76, 28));
    return 0;
}
```

```text output-of="reach_brute.c"
(2, 3) -> (76, 27): 1
(2, 3) -> (76, 28): 0
```

</details>

<Quiz id="q1" />

### The key observation {#lc780-idea}

Going forward there are 2 choices at every pair. Going backward there is only 1. Look at the target `(tx, ty)` and ask which move created it. If the last move was `(x, y) -> (x + y, y)`, then the first number is now larger than the second, because the second is at least 1. If the last move was `(x, y) -> (x, x + y)`, then the second number is the larger one. So when `tx > ty` the last move added `ty` to the first number, and the pair before it was `(tx - ty, ty)`. When `ty > tx` the pair before it was `(tx, ty - tx)`. When `tx == ty` no pair can come before it, because that would need a 0, so `(tx, tx)` can only be the start itself.

The way back is therefore one single path, and following it needs arithmetic and no search. Along that path the same smaller number is subtracted from the bigger one many times in a row. The largest number of subtractions that keeps the result positive leaves `tx % ty`, so a single remainder undoes the whole run. This is Euclid's algorithm run on the target pair, with a watch for the start pair on the way.

The walk stops when `tx` has come down to `sx`, or `ty` has come down to `sy`, or the two are equal. If `tx == sx`, the first number cannot decrease any more, so only `ty` can still be undone, and it can only be reduced by multiples of `tx`. The start is reachable exactly when `ty >= sy` and `(ty - sy) % tx == 0`. The same test with the roles swapped handles `ty == sy`. In every other case the answer is no.

One detail needs a reason. The true path may hit `sx` in the middle of a run of subtractions, and the remainder jumps past it. This can only happen when `tx` passes through the values `tx - ty`, `tx - 2 * ty`, and so on, and one of them equals `sx` while `ty` is still larger than `sy`. At that point the first number is already at least as large as the second one is allowed to be, so every later undo must again shrink the first number and never the second, and `ty` can never reach `sy`. So the answer is no, and the remainder gives it correctly. For example, `(3, 5) -> (100, 5)` is not reachable: `ty == sy` already, the first number has to come down from 100 to 3 in steps of 5, and `(100 - 3) % 5` is 2.

<Quiz id="q2" />

### The solution in C {#lc780-code}

The function applies the observation directly. The loop condition holds while both numbers are still above their start values and the two numbers differ. Because `sx` and `sy` are at least 1, both `tx` and `ty` are at least 2 inside the loop, and a remainder never makes either of them 0 while it is used as a divisor. After the loop the two final tests decide the answer.

```c id="lc780-core"
int reachable(int sx, int sy, int tx, int ty)
{
    while (tx > sx && ty > sy && tx != ty) {
        if (tx > ty)
            tx = tx % ty;
        else
            ty = ty % tx;
    }
    if (tx == sx)
        return ty >= sy && (ty - sy) % tx == 0;
    if (ty == sy)
        return tx >= sx && (tx - sx) % ty == 0;
    return 0;
}
```

<details><summary>Full program</summary>

```c title="reach.c"
#include <stdio.h>

/* Can the pair (sx, sy) grow into (tx, ty) using
   the moves (x, y) -> (x + y, y) and
   (x, y) -> (x, x + y)?  All numbers are >= 1.
   Walk back from the target: the bigger number
   was made by adding the smaller one again and
   again, so one % undoes all those additions. */
int reachable(int sx, int sy, int tx, int ty)
{
    while (tx > sx && ty > sy && tx != ty) {
        if (tx > ty)
            tx = tx % ty;
        else
            ty = ty % tx;
    }
    if (tx == sx)
        return ty >= sy && (ty - sy) % tx == 0;
    if (ty == sy)
        return tx >= sx && (tx - sx) % ty == 0;
    return 0;
}

int main(void)
{
    printf("(2, 3) -> (76, 27): %d\n",
           reachable(2, 3, 76, 27));
    printf("(2, 3) -> (76, 28): %d\n",
           reachable(2, 3, 76, 28));
    printf("(1, 1) -> (1000000000, 1): %d\n",
           reachable(1, 1, 1000000000, 1));
    return 0;
}
```

</details>

```text id="lc780-out" output-of="reach.c"
(2, 3) -> (76, 27): 1
(2, 3) -> (76, 28): 0
(1, 1) -> (1000000000, 1): 1
```

<SeeLink src="verify/see/reach.c" output="lc780-out" label="Step through this in See" />

### Trace on our example {#lc780-trace}

Start `(2, 3)`, target `(76, 27)`. At step 0 the loop test passes, since 76 is above 2, 27 is above 3 and the two differ. The first number is larger, so `tx = 76 % 27 = 22`. The quotient is 2, which means 2 additions of 27 were undone in one operation: 76 = 2 * 27 + 22. At step 1 the pair is `(22, 27)`, and now the second number is larger, so `ty = 27 % 22 = 5` with quotient 1. At step 2 the pair is `(22, 5)`, and `tx = 22 % 5 = 2` with quotient 4. At step 3 the pair is `(2, 5)`.

The loop ends because `tx > sx` is now false: 2 equals `sx`. The first final test applies. We need `ty >= sy`, which is 5 >= 3, and `(ty - sy) % tx = 2 % 2 = 0`, so the function returns 1. The quotients 2, 1 and 4 add up to 7 and the last test says the second number needs 1 more addition of 2, which makes 8 single additions in all, compared with only 3 remainder steps.

For the second question, `(2, 3) -> (76, 28)`, the walk goes `(76, 28)`, then `(20, 28)` since 76 % 28 = 20, then `(20, 8)` since 28 % 20 = 8, then `(4, 8)` since 20 % 8 = 4, then `(4, 0)` since 8 % 4 = 0. Here `ty` has fallen below `sy`, so the loop stops. Neither `tx == sx` (4 against 2) nor `ty == sy` (0 against 3) holds, so the answer is 0, as the program printed.

<details><summary>Trace of the run</summary>

```text id="lc780-trace" output-of="reach_trace.c"
start (2, 3), target (76, 27)
step 0: tx = 76, ty = 27
  tx > ty: tx = 76 % 27 = 22 (quotient 2)
step 1: tx = 22, ty = 27
  ty > tx: ty = 27 % 22 = 5 (quotient 1)
step 2: tx = 22, ty = 5
  tx > ty: tx = 22 % 5 = 2 (quotient 4)
step 3: tx = 2, ty = 5
loop ends: tx > sx is 0, ty > sy is 1, tx != ty is 1
tx == sx: ty = 5 >= sy = 3 and (ty - sy) % tx = 2 % 2 = 0, so 1
single subtractions in all: 8, modulo steps: 3
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc780-cost}

**Time.** Each remainder step makes the larger number smaller. When the two numbers are close in size, `a % b` is less than `a / 2`. When `a` is much larger than `b`, the remainder removes a whole run of subtractions and is smaller than `b`. In both cases the larger number has at least halved after 2 steps, the same argument as the [halving lemma for Euclid's algorithm](/math-and-number-theory#euclid-steps). With numbers up to 1 000 000 000, which is below 2 to the power 30, there are at most about 2 * 30 = 60 steps. The running time is $O(\log \max(tx, ty))$, against 1 000 000 000 steps for the one-at-a-time walk. **Space** is $O(1)$. There is no overflow, because the numbers only get smaller and `ty - sy` stays below a billion.

**Edge cases.**

- Start equal to target, as in `(1, 1) -> (1, 1)`: the loop does not run and the first final test returns 1.
- One move, as in `(1, 1) -> (2, 1)`: the answer is 1.
- Equal target numbers, as in `(3, 7) -> (3, 3)`: the loop stops at once, and the final tests return 0 because 7 is above 3 and no pair can lead to `(3, 3)` except `(3, 3)` itself.
- Target smaller than the start, as in `(6, 2) -> (4, 2)`: the answer is 0, since numbers never decrease going forward.
- A long run of single additions, as in `(1, 1) -> (100, 1)`: the answer is 1, because `(100 - 1) % 1 = 0`. The target `(1000000000, 1)` makes the loop stop at once, because `ty` already equals `sy`, and the final test answers directly.
- Same second number but the first cannot be reached, as in `(3, 5) -> (100, 5)`: the answer is 0, with the reason given in the key observation.

> [!NOTE] Interview corner
> **What to say aloud.** "Going forward there are 2 choices, going backward only 1, so I walk back from the target." "The bigger number must have been grown last, so I subtract the smaller one from it, and one remainder does all those subtractions at once." "I stop when a number reaches its start value, and then the other number has to come down in steps of exactly that value."
>
> **Follow-ups.** Ask what happens if the numbers can be 0 or negative: the single path breaks, because a pair before `(x, 0)` is not unique, so ask for the constraints first. Counting the moves is the sum of the quotients, which is 8 for our example. Printing the moves needs a stack that stores each quotient and which side it belongs to. If only one of the two moves were allowed, just one of the two final tests remains. Equal gcds are a quick necessary check, because both moves keep the gcd of the pair. The pair `(2, 3)` and the target `(76, 28)` have gcds 1 and 4, so the check rejects it at once. The check is not sufficient: `(2, 3)` and `(3, 2)` both have gcd 1, yet `(3, 2)` is unreachable, since the second number never decreases.
>
> **Classic mistakes.** Searching forward and running out of time. Subtracting one at a time and taking a billion steps. Using `%` after a number has fallen to its start value or to 0. Stopping on `tx == ty` and answering yes. Checking only `ty >= sy` after `tx == sx`, which forgets the divisibility test. Mixing up `tx` and `ty` in the final tests.

<Quiz id="q4" />

## What to remember {#summary}

When a process has two choices going forward and one going backward, run it backwards from the target. Here the last move is recognised by which number is larger, and a run of equal subtractions is replaced by one remainder, so the loop is Euclid's algorithm with a watch for the start pair. The loop stops when a number reaches its start value, and the final test needs both `ty >= sy` and `(ty - sy) % tx == 0` (or the mirror image). The cost is $O(\log \max(tx, ty))$ steps with $O(1)$ space.

<Quiz id="q5" />
