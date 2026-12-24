---
title: "Matrix and Simulation 1: Counting with Divisibility Rules and Exchanging Empties for Full Bottles"
slug: "matrix-and-simulation-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two easy simulation problems that need no matrix: labelling the numbers 1 to n by divisibility rules, and counting the drinks when empty bottles are exchanged for full ones."
tags: [data-structures, algorithms, interview-problems, matrix-and-simulation, c]
series: "Data Structures and Algorithms"
series_order: 10
teaches: [lc412-fizz-buzz, lc1518-water-bottles]
mentions: [matrix-and-simulation]
prerequisites: [matrix-and-simulation]
merged_from: []
---

[Matrix and simulation problems](/matrix-and-simulation#recognise) give a rule and ask for what the rule produces when it is followed exactly, step by step. The [theory chapter](/matrix-and-simulation) applied that idea to grids, with flat indices, walls and direction vectors. The two problems here contain no grid at all. They train the part that remains when the grid is removed: read the rule carefully, apply it in the right order, and notice when a loop can be replaced by a count.

## How to recognise this pattern {#recognise}

Three signals point to a simulation problem.

- The statement gives a rule and asks for the result of applying it to every number, every step or every cell. The answer is what the rule produces, and no search for a best choice is involved. A request for the best of many options belongs to greedy or dynamic programming instead.
- The rule has several cases, and the order in which the cases are tested changes the answer. Writing the cases in the right order is the main skill.
- The input is small enough that doing every step is acceptable, or the steps can be grouped so that a whole batch is handled at once.

The chapter solves two problems: labelling the numbers 1 to n with divisibility rules, and counting how many bottles are drunk when empty bottles can be exchanged for full ones.

## Labels for the numbers 1 to n {#lc412}

Practise it on LeetCode: 412. Fizz Buzz.

A game calls out the numbers 1, 2, 3 and so on up to `n`. For a multiple of 3 and of 5 the player must say FizzBuzz. For a multiple of 3 only the word is Fizz, for a multiple of 5 only it is Buzz, and for any other number the player says the number itself. The task is to produce the `n` words in order.

Our example is `n = 20`. The numbers 3 and 5 give Fizz and Buzz, the number 15 is a multiple of both and gives FizzBuzz, and the number 7 is said as 7. The full list of twenty words is in the output below.

### Brute force {#lc412-brute}

The most literal solution avoids the remainder operator and answers the question "is `i` a multiple of `d`?" by searching: try `k = 1, 2, ..., i` and see whether `d * k` equals `i`. A multiple is found before the loop ends, but a number that is not a multiple takes all `i` tries. Each number asks two such questions, one for 3 and one for 5, so the work for the numbers 1 to `n` is at most $2(1 + 2 + \dots + n) = n(n+1)$ steps. For `n = 10000` that is about 100 million steps, which is far more than a single pass needs.

<details><summary>Brute force program</summary>

```c title="label_numbers_brute.c"
#include <stdio.h>
#include <string.h>

/* Same labels, but with no % at all: to know
   whether i is a multiple of d, try every
   k from 1 to i and see if d * k equals i. */
static int is_multiple(int i, int d)
{
    int k;
    for (k = 1; k <= i; k++)
        if (d * k == i)
            return 1;
    return 0;
}

void label_numbers_brute(int n, char out[][12])
{
    int i;
    for (i = 1; i <= n; i++) {
        int three = is_multiple(i, 3);
        int five = is_multiple(i, 5);
        if (three && five)
            strcpy(out[i - 1], "FizzBuzz");
        else if (three)
            strcpy(out[i - 1], "Fizz");
        else if (five)
            strcpy(out[i - 1], "Buzz");
        else
            sprintf(out[i - 1], "%d", i);
    }
}

int main(void)
{
    char out[20][12];
    int i, n = 20;
    label_numbers_brute(n, out);
    for (i = 0; i < n; i++)
        printf("%s%s", out[i], i < n - 1 ? " " : "\n");
    return 0;
}
```

```text output-of="label_numbers_brute.c"
1 2 Fizz 4 Buzz Fizz 7 8 Fizz Buzz 11 Fizz 13 14 FizzBuzz 16 17 Fizz 19 Buzz
```

</details>

### The key observation {#lc412-idea}

A number `i` is a multiple of `d` exactly when `i % d` is 0, and one remainder costs a constant amount of time. That removes the searching.

The second point is the order of the tests. A multiple of 15 is a multiple of 3 and also of 5, so it satisfies all three conditions. If the Fizz test came first, the number 15 would be labelled Fizz and the FizzBuzz case could never be reached. The combined case must be tested first, then 3, then 5, and the number itself is the fallback. The test `i % 15 == 0` is the same as `i % 3 == 0 && i % 5 == 0`, because 3 and 5 share no factor.

### The solution in C {#lc412-code}

The function fills `out[i - 1]` with the word for `i`, so the array is indexed from 0 while the numbers start at 1. The loop starts at `i = 1` because the statement starts there. Each word is copied with `strcpy`, and a plain number is written with `sprintf`.

```c id="lc412-core"
void label_numbers(int n, char out[][12])
{
    int i;
    for (i = 1; i <= n; i++) {
        if (i % 15 == 0)
            strcpy(out[i - 1], "FizzBuzz");
        else if (i % 3 == 0)
            strcpy(out[i - 1], "Fizz");
        else if (i % 5 == 0)
            strcpy(out[i - 1], "Buzz");
        else
            sprintf(out[i - 1], "%d", i);
    }
}
```

<details><summary>Full program</summary>

```c title="label_numbers.c"
#include <stdio.h>
#include <string.h>

/* Labels the numbers 1 to n: "FizzBuzz" for a
   multiple of 15, "Fizz" for a multiple of 3,
   "Buzz" for a multiple of 5, else the number
   itself. out[i - 1] gets the label of i. */
void label_numbers(int n, char out[][12])
{
    int i;
    for (i = 1; i <= n; i++) {
        if (i % 15 == 0)
            strcpy(out[i - 1], "FizzBuzz");
        else if (i % 3 == 0)
            strcpy(out[i - 1], "Fizz");
        else if (i % 5 == 0)
            strcpy(out[i - 1], "Buzz");
        else
            sprintf(out[i - 1], "%d", i);
    }
}

int main(void)
{
    char out[20][12];
    int i, n = 20;
    label_numbers(n, out);
    for (i = 0; i < n; i++)
        printf("%s%s", out[i], i < n - 1 ? " " : "\n");
    return 0;
}
```

</details>

```text id="lc412-out" output-of="label_numbers.c"
1 2 Fizz 4 Buzz Fizz 7 8 Fizz Buzz 11 Fizz 13 14 FizzBuzz 16 17 Fizz 19 Buzz
```

<SeeLink src="verify/see/label_numbers.c" output="lc412-out" label="Step through this in See" />

### Trace on our example {#lc412-trace}

Start with `i = 1`. Its remainders are 1, 1 and 1, so none of the tests succeeds and the word is the number 1. The number 2 behaves the same way. For `i = 3` the remainder by 15 is 3, but the remainder by 3 is 0, so the word is Fizz. For `i = 5` the remainder by 3 is 2 and the remainder by 5 is 0, so the word is Buzz. The numbers 6 and 9 are Fizz and 10 is Buzz, and 7, 8 and 11 are plain numbers. The interesting step is `i = 15`: the remainder by 15 is already 0, so FizzBuzz is chosen before the Fizz test is even looked at, although the remainders by 3 and by 5 are also 0. After that the pattern repeats with a period of 15, so 18 gives Fizz and 20 gives Buzz, as the trace shows.

<details><summary>Trace of the run</summary>

```text id="lc412-trace" output-of="label_numbers_trace.c"
i=1 i%15=1 i%3=1 i%5=1 -> 1
i=2 i%15=2 i%3=2 i%5=2 -> 2
i=3 i%15=3 i%3=0 i%5=3 -> Fizz
i=4 i%15=4 i%3=1 i%5=4 -> 4
i=5 i%15=5 i%3=2 i%5=0 -> Buzz
i=6 i%15=6 i%3=0 i%5=1 -> Fizz
i=7 i%15=7 i%3=1 i%5=2 -> 7
i=8 i%15=8 i%3=2 i%5=3 -> 8
i=9 i%15=9 i%3=0 i%5=4 -> Fizz
i=10 i%15=10 i%3=1 i%5=0 -> Buzz
i=11 i%15=11 i%3=2 i%5=1 -> 11
i=12 i%15=12 i%3=0 i%5=2 -> Fizz
i=13 i%15=13 i%3=1 i%5=3 -> 13
i=14 i%15=14 i%3=2 i%5=4 -> 14
i=15 i%15=0 i%3=0 i%5=0 -> FizzBuzz
i=16 i%15=1 i%3=1 i%5=1 -> 16
i=17 i%15=2 i%3=2 i%5=2 -> 17
i=18 i%15=3 i%3=0 i%5=3 -> Fizz
i=19 i%15=4 i%3=1 i%5=4 -> 19
i=20 i%15=5 i%3=2 i%5=0 -> Buzz
```

</details>

### Cost and edge cases {#lc412-cost}

The loop runs `n` times. Each pass makes at most three remainders and one string copy, which is a constant amount of work, so the time is $O(n)$. The output has `n` words, so no method can do better than linear time. The extra memory besides the output array is a few variables, $O(1)$.

Edge cases: `n = 0` produces no words, and `n = 1` produces the single word 1. Each slot holds 12 characters. FizzBuzz needs 8 letters and a terminating zero, which is 9. A decimal `int` has at most 10 digits, so a number word needs at most 11 characters with the terminator, and 12 is enough with room to spare. The loop condition `i <= n` would never end if `n` were the largest `int`, so `n` is assumed to be moderate.

> [!NOTE] Interview corner
> **What to say aloud.** I loop `i` from 1 to `n`. I test the multiple of 15 first, because it is a multiple of both 3 and 5. Then I test 3, then 5, and otherwise I write the number. The time is $O(n)$ and the output is the only memory that grows.
>
> **Follow-ups.** If a third word is added for multiples of 7, the if-chain would need eight combinations. Instead start with an empty word, append Fizz when `i % 3 == 0`, Buzz when `i % 5 == 0` and Bazz when `i % 7 == 0`, and use the number only if the word is still empty. If the remainder operator is forbidden, keep two counters that count up to 3 and to 5 and reset to 0. Printing directly instead of storing the words saves the output array.
>
> **Classic mistakes.** Testing 3 before 15 makes 15 print Fizz. Starting `i` at 0 makes the first word Fizz, because 0 is a multiple of everything. A buffer that is too small for the number words, a stray space or newline in the printing, and `=` written instead of `==` complete the usual list.

<Quiz id="q1" />

<Quiz id="q2" />

<Quiz id="q3" />

## Drinks from exchanging empties {#lc1518}

Practise it on LeetCode: 1518. Water Bottles.

A shop gives you `full` bottles of water, all full. You drink every full bottle, and each drunk bottle becomes an empty one. Any `k` empty bottles, with `k` at least 2, can be handed back for one new full bottle, which you also drink and which becomes an empty one again. The task is to count all the bottles drunk.

Our example is `full = 17` and `k = 3`. The answer is 25, as the program below shows. Two small cases help to understand the rule: with 4 full bottles and `k = 5` no exchange is ever possible, so the answer is 4, and with 5 full bottles and `k = 5` exactly one exchange is possible, which gives 6.

### Brute force {#lc1518-brute}

Follow the story one bottle at a time. Drink a bottle, which adds one to the number drunk and one to the empties. When the number of empties reaches `k`, hand them in: the empties drop to 0 and one full bottle appears. The loop ends when no full bottle is left. Each pass drinks exactly one bottle, so the cost is the number of bottles drunk. That number is at most twice `full`, so the time is $O(\text{full})$. This is correct and fast enough for modest inputs, but it works in single steps where a batch is possible.

<details><summary>Brute force program</summary>

```c title="count_drinks_brute.c"
#include <stdio.h>

/* Same question, one bottle at a time: drink 1
   bottle; as soon as k empties are in hand,
   exchange them for 1 full bottle. */
int count_drinks_brute(int full, int k)
{
    int empty = 0, drunk = 0;
    while (full > 0) {
        full--;
        drunk++;
        empty++;
        if (empty == k) {
            empty = 0;
            full++;
        }
    }
    return drunk;
}

int main(void)
{
    printf("%d\n", count_drinks_brute(17, 3));
    return 0;
}
```

```text output-of="count_drinks_brute.c"
25
```

</details>

### The key observation {#lc1518-idea}

All the empties in hand can be exchanged at once. With `empty` empties, `empty / k` (integer division) fresh bottles are obtained in one trade, and `empty % k` empties are left over. The fresh bottles are drunk and become empties again, so after one round the number of empties is `empty % k + empty / k`. The process stops when fewer than `k` empties remain. The leftover `empty % k` must be kept, because those bottles can still be part of a later exchange.

### The solution in C {#lc1518-code}

The variable `drunk` starts at `full`, because every original bottle is drunk, and `empty` starts at `full` as well. Each pass of the loop is one round of trading: `fresh` is the number of new bottles, `drunk` grows by `fresh`, and `empty` becomes the remainder plus `fresh`. The loop test is `empty >= k`, which allows an exchange of exactly `k` empties.

The second function in the block is a follow-up with a closed form, explained after the trace.

```c id="lc1518-core"
int count_drinks(int full, int k)
{
    int drunk = full, empty = full, fresh;
    while (empty >= k) {
        fresh = empty / k;
        drunk += fresh;
        empty = empty % k + fresh;
    }
    return drunk;
}

/* follow-up: every exchange loses k - 1 bottles
   of "emptiness", so the answer has a formula */
int count_drinks_formula(int full, int k)
{
    return full + (full - 1) / (k - 1);
}
```

<details><summary>Full program</summary>

```c title="count_drinks.c"
#include <stdio.h>

/* You start with `full` full bottles. You drink
   them, and every k empty bottles can be
   exchanged for 1 new full bottle (k >= 2).
   Returns how many bottles you drink in all. */
int count_drinks(int full, int k)
{
    int drunk = full, empty = full, fresh;
    while (empty >= k) {
        fresh = empty / k;
        drunk += fresh;
        empty = empty % k + fresh;
    }
    return drunk;
}

/* follow-up: every exchange loses k - 1 bottles
   of "emptiness", so the answer has a formula */
int count_drinks_formula(int full, int k)
{
    return full + (full - 1) / (k - 1);
}

int main(void)
{
    printf("%d\n", count_drinks(17, 3));
    printf("%d\n", count_drinks_formula(17, 3));
    return 0;
}
```

</details>

```text id="lc1518-out" output-of="count_drinks.c"
25
25
```

<SeeLink src="verify/see/count_drinks.c" output="lc1518-out" label="Step through this in See" />

### Trace on our example {#lc1518-trace}

Start with `drunk = 17` and `empty = 17`. In round 1 the 17 empties give 5 fresh bottles and leave 2, because 17 = 3 * 5 + 2. Then `drunk` becomes 22 and `empty` becomes 2 + 5 = 7. In round 2 the 7 empties give 2 fresh bottles and leave 1, so `drunk` becomes 24 and `empty` becomes 1 + 2 = 3. In round 3 the 3 empties give 1 fresh bottle and leave 0, so `drunk` becomes 25 and `empty` becomes 0 + 1 = 1. Now `empty = 1` is less than `k = 3`, the loop stops, and the answer is 25. The formula gives the same value: each exchange removes `k - 1` empties from the pile, so the number of exchanges is `(full - 1) / (k - 1)`, which is 16 / 2 = 8 here, and 17 + 8 = 25. In the trace the three rounds hold 5 + 2 + 1 = 8 exchanges as well.

<details><summary>Trace of the run</summary>

```text id="lc1518-trace" output-of="count_drinks_trace.c"
start: drunk=17 empty=17
round 1: fresh=5 drunk=22 empty=7
round 2: fresh=2 drunk=24 empty=3
round 3: fresh=1 drunk=25 empty=1
stop: empty=1 < k=3, answer 25
```

</details>

### Cost and edge cases {#lc1518-cost}

Each round replaces `empty` by `empty % k + empty / k`. The remainder is below `k` and the quotient is about `empty / k`, so the pile shrinks by a factor close to `k` each round. For `k = 2`, the slowest case, the pile goes 17, 9, 5, 3, 2, 1, and the number of rounds is about $\log_k(\text{full})$, so the time is $O(\log \text{full})$ and the extra space is $O(1)$.

The closed form comes from counting what one exchange does. It hands in `k` empties and returns one bottle that becomes an empty, so the number of empties drops by `k - 1`. The process ends with between 1 and `k - 1` empties, since the pile is never emptied completely and stops below `k`. Starting from `full` empties and losing `k - 1` per exchange, the number of exchanges is `(full - 1) / (k - 1)` with integer division, and the answer is `full + (full - 1) / (k - 1)`. This takes constant time. It needs `full >= 1`, and it works only while the exchange rate stays the same in every round, whereas the loop also handles a rate that changes.

Edge cases: when `k` is larger than `full` no exchange happens and the answer is `full`. With `full = 1` the answer is 1. The answer is at most twice `full`, so `int` overflows only when `full` is above about a billion.

> [!NOTE] Interview corner
> **What to say aloud.** I drink everything first, then keep exchanging while I hold `k` or more empties. In each round I hand in `empty / k` bottles at once and keep the remainder, and the bottles I drink become new empties. The loop ends after about $\log_k$ of `full` rounds. If time allows I add the closed form.
>
> **Follow-ups.** Derive `full + (full - 1) / (k - 1)` from the loss of `k - 1` empties per exchange. If the shop allowed borrowing, so that `k - 1` empties could be traded by owing one bottle, only the stop test of the loop would change. If the exchange rate changed from round to round, only the loop would still work.
>
> **Classic mistakes.** Setting `empty = fresh` drops the remainder. Forgetting to count the first `full` bottles gives too few. The test `empty > k` instead of `empty >= k` misses an exchange of exactly `k` empties. Mixing floating-point division into the integer arithmetic is the other usual slip.

<Quiz id="q4" />

<Quiz id="q5" />

## What the two problems share {#shared}

Both problems follow a rule exactly, and in both the right order or the right grouping is what makes the code short. In the labels problem the combined case 15 must be tested before 3 and 5. In the bottles problem the empties are exchanged in a batch, and the remainder has to stay in the pile. Each brute force is a correct but slow way of doing the same thing, and each can serve as a reference when the faster version is tested on random inputs.

As practice, add a third word for multiples of 7 by building the word piece by piece. Then compare the loop and the closed form for count_drinks on five pairs of your own, and try to explain by hand why they agree.
