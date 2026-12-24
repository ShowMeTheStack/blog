---
title: "Greedy, Round 2, 6: Swaps to Balance Brackets"
slug: "greedy-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to find the fewest swaps that turn a string of square brackets into a balanced one. The answer comes from the lowest point of the running balance, with a proof in two halves: a lower bound and a swap that reaches it."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 311
teaches: [lc1963-minimum-number-of-swaps-to-make-the-string-balanced]
mentions: [greedy-choice-property, greedy-correctness, exchange-argument, activity-selection]
prerequisites: [greedy-algorithms, greedy-problems-5]
merged_from: []
---

A greedy algorithm commits to the choice that looks best at the moment and never takes it back; the [chapter on greedy algorithms](/greedy-algorithms#exchange-argument) shows how to prove such a choice safe with an exchange argument. The [previous chapter](/greedy-problems-5) used the idea for the largest number after one swap and for a parentheses string with wildcards. This chapter has one problem, and its code is only ten lines long. What the interviewer asks for is the proof, which has two halves: no plan can use fewer swaps than a certain number, and a simple plan uses exactly that number.

## Fewest swaps to balance a bracket string {#lc1963}

Practise it on LeetCode: 1963. Minimum Number of Swaps to Make the String Balanced.

A string `s` holds $n$ square brackets, where $n$ is even and exactly half of the brackets are `[`. The string is **balanced** when, reading from left to right, every `]` finds an earlier `[` that is still unmatched, which is the check a [stack](/introduction-to-stacks) performs. One **swap** exchanges the characters at any two positions of `s`. The task is to find the fewest swaps after which `s` is balanced.

Our example is `]][[]]][[[`, which has 10 brackets. The answer is 2, and the trace below shows which two swaps do it. The shorter string `]][[` has two misplaced closing brackets, yet a single swap of positions 0 and 3 turns it into `[][]`. One swap moves a `]` to the right and a `[` to the left, so it repairs two things at once. Every number in the chapter follows from this fact.

### Brute force {#lc1963-brute}

The direct approach treats every arrangement of the brackets as a state and every swap as a move to another state. A breadth-first search, as in [graph traversal](/graph-traversal), starts from `s`, looks at every string one swap away, then every string two swaps away, and stops at the first balanced string. Because the search visits strings in order of distance, that string is at the smallest possible distance.

A state is fixed by choosing which positions hold `[`, so there are $\binom{n}{n/2}$ states. For $n = 10$ that is 252, for $n = 16$ it is 12870 and for $n = 20$ it is 184756. Each state tries every pairing of one `[` with one `]`, because swapping two equal brackets changes nothing. With $n$ up to a million the number of states cannot even be written down, so this search serves only to check a faster method on short strings.

<details><summary>Brute force program</summary>

```c title="bracket_swaps_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: breadth first search over
   every string 1 swap away, then 2 swaps
   away, and so on, until a balanced string
   appears. A string of n brackets is a bit
   mask: bit i is 1 for '['. n up to 16. */
#define MAXB 16
static int dist[1 << MAXB];
static unsigned queue[1 << MAXB];

static int balanced(unsigned m, int n)
{
    int bal = 0, i;
    for (i = 0; i < n; i++) {
        bal += (m >> i) & 1 ? 1 : -1;
        if (bal < 0)
            return 0;
    }
    return bal == 0;
}

int bracket_swaps_brute(const char s[],
                        int n)
{
    unsigned start = 0, m, t;
    int head = 0, tail = 0, i, j;
    for (i = 0; i < n; i++)
        if (s[i] == '[')
            start |= 1u << i;
    memset(dist, -1, sizeof dist);
    dist[start] = 0;
    queue[tail++] = start;
    while (head < tail) {
        m = queue[head++];
        if (balanced(m, n))
            return dist[m];
        for (i = 0; i < n; i++)
            for (j = i + 1; j < n; j++) {
                if (((m >> i) & 1)
                    == ((m >> j) & 1))
                    continue;  /* same */
                t = m ^ (1u << i);
                t ^= 1u << j;
                if (dist[t] < 0) {
                    dist[t] = dist[m] + 1;
                    queue[tail++] = t;
                }
            }
    }
    return -1;
}

int main(void)
{
    const char *a = "]][[]]][[[";
    const char *b = "[[]]";
    const char *c = "]][[";
    printf("%s: minimum swaps %d\n", a,
        bracket_swaps_brute(a, (int)strlen(a)));
    printf("%s: minimum swaps %d\n", b,
        bracket_swaps_brute(b, (int)strlen(b)));
    printf("%s: minimum swaps %d\n", c,
        bracket_swaps_brute(c, (int)strlen(c)));
    return 0;
}
```

```text output-of="bracket_swaps_brute.c"
]][[]]][[[: minimum swaps 2
[[]]: minimum swaps 0
]][[: minimum swaps 1
```

</details>

<Quiz id="q1" />

### The key observation {#lc1963-idea}

Walk through the string and keep a running **balance**: add 1 for each `[` and subtract 1 for each `]`. The string is balanced exactly when the balance never drops below 0. It ends at 0 anyway, because the two kinds of bracket are equally frequent. Let the lowest value the balance reaches be $-m$, with $m = 0$ for a balanced string. On our example the balances are

$$-1,\ -2,\ -1,\ 0,\ -1,\ -2,\ -3,\ -2,\ -1,\ 0,$$

so the lowest point is $-3$ and $m = 3$.

**Lower bound.** Take a swap that exchanges a `]` at position $i$ with a `[` at a later position $j$. A prefix that ends before position $i$ contains neither character, and a prefix that ends at position $j$ or later contains both, so the balances of these prefixes do not change. A prefix that ends at one of the positions $i, i+1, \dots, j-1$ contains the `[` that moved in only through the swap, and it lost the `]` that moved out, so its balance rises by exactly 2. Any other swap leaves the balances as they are or lowers some of them. Hence one swap lifts the lowest point by at most 2, and at least $m/2$ swaps are needed, rounded up.

**Construction.** Swap the first position where the balance goes negative, which holds a `]`, with the last `[` in the string. Every prefix before the first position has a balance of at least 0, by the choice of that position. After the last `[` only closing brackets follow, so the balance can only fall and still ends at 0, which means every prefix from the last `[` onward also has a balance of at least 0. All negative prefixes therefore lie between the two swapped positions, and each of them gains 2. The lowest point rises from $-m$ to $-m + 2$, or to 0 when $m = 1$. Repeating the step needs $m/2$ swaps, rounded up, which matches the lower bound.

The first swap on our example shows both halves at work. The balances of `]][[]]][[[` are $-1, -2, -1, 0, -1, -2, -3, -2, -1, 0$. The first negative balance is at position 0 and the last `[` is at position 9, so the swap exchanges these two characters and gives `[][[]]][[]`. Its balances are $1, 0, 1, 2, 1, 0, -1, 0, 1, 0$. Positions 0 to 8 each gained 2, position 9 is unchanged, and the lowest point rose from $-3$ to $-1$. A second swap is still needed, and it brings the lowest point to 0.

It is tempting to answer with the number of unmatched closing brackets, which is the number of `]` that a stack check cannot match. For `]][[` that number is 2, yet one swap is enough, and the argument above explains why: a swap repairs a `]` and a `[` together. The number to measure is the depth of the lowest point, and the number of swaps is half of it, rounded up.

The two halves together give the answer: it is $m/2$ rounded up, which in integer arithmetic is $(m+1)/2$. For our example this is $(3+1)/2 = 2$. This is the exchange argument in its simplest form. The lower bound says that no plan does better, and the construction shows that one plan does as well.

<Quiz id="q2" />

### The solution in C {#lc1963-code}

The construction suggests a program that swaps, but the answer needs no swaps at all. It is enough to find $m$, the depth of the lowest point, in one pass. The variable `bal` is the running balance, `worst` is the lowest value seen so far, and the last line turns $-m$ into $(m+1)/2$.

```c id="lc1963-core"
int bracket_swaps(const char s[], int n)
{
    int bal = 0, worst = 0, i;
    for (i = 0; i < n; i++) {
        if (s[i] == '[')
            bal++;
        else
            bal--;
        if (bal < worst)
            worst = bal;
    }
    return (1 - worst) / 2;
}
```

Reading the function line by line: `bal` starts at 0, which is the balance of the empty prefix, and `worst` also starts at 0, so a balanced string leaves it unchanged and the answer is $(1 - 0)/2$, which is 0 in integer division. The loop adds 1 to `bal` for `[` and subtracts 1 for `]`, so `bal` is the size that a stack of unmatched openers would have, allowed to go below zero. The test `bal < worst` records a new lowest point. After the loop `worst` equals $-m$, and $(1 - \text{worst})/2 = (m+1)/2$ rounds $m/2$ up, because adding 1 before the division by 2 turns an odd $m$ into the next even number. The three variables are the only memory used, and the string is declared `const` because the program counts swaps and never performs them.

<details><summary>Full program</summary>

```c title="bracket_swaps.c"
#include <stdio.h>
#include <string.h>

/* s has n brackets, n / 2 of them '[' and
   n / 2 of them ']'. One swap exchanges any
   2 characters of s. Returns the fewest
   swaps that make s balanced. */
int bracket_swaps(const char s[], int n)
{
    int bal = 0, worst = 0, i;
    for (i = 0; i < n; i++) {
        if (s[i] == '[')
            bal++;
        else
            bal--;
        if (bal < worst)
            worst = bal;
    }
    return (1 - worst) / 2;
}

int main(void)
{
    const char *a = "]][[]]][[[";
    const char *b = "[[]]";
    const char *c = "]][[";
    printf("%s: minimum swaps %d\n", a,
        bracket_swaps(a, (int)strlen(a)));
    printf("%s: minimum swaps %d\n", b,
        bracket_swaps(b, (int)strlen(b)));
    printf("%s: minimum swaps %d\n", c,
        bracket_swaps(c, (int)strlen(c)));
    return 0;
}
```

</details>

```text id="lc1963-out" output-of="bracket_swaps.c"
]][[]]][[[: minimum swaps 2
[[]]: minimum swaps 0
]][[: minimum swaps 1
```

<SeeLink src="verify/see/bracket_swaps.c" output="lc1963-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc1963-trace}

The first two brackets are `]`, so the balance falls to $-1$ and then to $-2$, and `worst` follows it down. The next two are `[`, and the balance climbs back to $-1$ and then to 0 without touching `worst`. Positions 4 to 6 are three closing brackets in a row. The balance falls to $-1$, $-2$ and then $-3$, and the last of these is a new low, so `worst` becomes $-3$. The final three `[` bring the balance up to 0. The formula gives $(1 - (-3))/2 = 2$.

The second part of the trace performs the swaps of the construction on a copy of the string. The first negative balance appears at position 0, and the last `[` is at position 9. Swapping them gives `[][[]]][[]`, whose lowest balance is $-1$. The first negative balance of this string appears at position 6, and the last `[` is now at position 8. Swapping those gives `[][[]][[]]`, which is balanced after two swaps, as the formula predicted.

For `]][[` the lowest balance is $-2$, and $(1 - (-2))/2$ is $3/2$, which C evaluates as 1. One swap of positions 0 and 3 is enough.

<details><summary>Trace of the run</summary>

```text id="lc1963-trace" output-of="bracket_swaps_trace.c"
== bracket_swaps("]][[]]][[["), n = 10
i = 0, s[i] = ], bal = -1, worst becomes -1
i = 1, s[i] = ], bal = -2, worst becomes -2
i = 2, s[i] = [, bal = -1, worst stays -2
i = 3, s[i] = [, bal = 0, worst stays -2
i = 4, s[i] = ], bal = -1, worst stays -2
i = 5, s[i] = ], bal = -2, worst stays -2
i = 6, s[i] = ], bal = -3, worst becomes -3
i = 7, s[i] = [, bal = -2, worst stays -3
i = 8, s[i] = [, bal = -1, worst stays -3
i = 9, s[i] = [, bal = 0, worst stays -3
worst = -3, answer (1 - worst) / 2 = (1 - (-3)) / 2 = 2
== the swaps: first unmatched ']' with the last '['
]][[]]][[[  worst -3
swap 1: positions 0 and 9 -> [][[]]][[]  worst -1
swap 2: positions 6 and 8 -> [][[]][[]]  worst 0
2 swaps, balanced
== bracket_swaps("]][["), n = 4
i = 0, s[i] = ], bal = -1, worst becomes -1
i = 1, s[i] = ], bal = -2, worst becomes -2
i = 2, s[i] = [, bal = -1, worst stays -2
i = 3, s[i] = [, bal = 0, worst stays -2
worst = -2, answer (1 - worst) / 2 = (1 - (-2)) / 2 = 1
== the swaps: first unmatched ']' with the last '['
]][[  worst -2
swap 1: positions 0 and 3 -> [][]  worst 0
1 swaps, balanced
```

</details>

### Cost and edge cases {#lc1963-cost}

The loop runs $n$ times. Each round makes one comparison with `[`, one increment or decrement and one comparison with `worst`, which is constant work, so the running time is $O(n)$. The function uses three integers and never changes the string, so the extra space is $O(1)$. A string of $10^6$ brackets takes a million rounds, whereas the search over states could not finish. The values of `bal` and `worst` stay between $-n$ and $n$, so an `int` cannot overflow for any string that fits in memory.

The edge cases follow from the formula.

- An empty string and `[]` give 0, because `worst` starts at 0 and never moves. Starting `worst` at the first balance instead would break this.
- `][` has $m = 1$ and needs 1 swap, although only one bracket is misplaced.
- `]][[` has $m = 2$ and also needs 1 swap, as shown above.
- `][][][` falls below zero three separate times, but each dip has depth 1, so $m = 1$ and the single swap of the first and last position gives `[][][]`. The answer depends on the depth of the deepest dip, and the number of dips plays no part.
- `]]][[[` has $m = 3$ and needs 2 swaps, `]]]][[[[` has $m = 4$ and needs 2, and `]]]]][[[[[` has $m = 5$ and needs 3.
- A string with unequal numbers of `[` and `]` cannot be balanced by swaps. The problem excludes it, and in an interview it is worth saying so before writing code.

<Quiz id="q4" />

> [!NOTE] Interview corner
> **What to say aloud.** I keep a running balance, plus 1 for `[` and minus 1 for `]`, and remember its lowest value, minus $m$. A swap of a `]` at position $i$ with a `[` at a later position $j$ adds exactly 2 to the prefixes from $i$ to $j-1$ and changes nothing else, so one swap lifts the lowest point by at most 2 and I need at least $m/2$ swaps, rounded up. Swapping the first position where the balance goes negative with the last `[` gains exactly 2 every time, so that bound is reached. The answer is $(m+1)/2$, found in one pass, with $O(n)$ time and $O(1)$ space, and the string is never modified.
>
> **Usual follow-ups.** Asked for the swaps themselves, use two pointers: one moves right to find the first dip, the other moves left to find the last `[`, and the whole list takes $O(n)$ time. Asked what happens with several kinds of brackets, say that the counting argument no longer applies, since `([)]` has a balance of at least 0 everywhere and is still not balanced. Asked for the fewest insertions instead of swaps, the same running balance gives another greedy rule. Asked why no stack is needed, answer that only the size of the stack matters, and `bal` is that size.
>
> **Classic mistakes.** Returning $m$, the number of unmatched closing brackets, without halving. Rounding $m/2$ down, which gives 0 for `][`. Counting the dips instead of measuring the depth of the deepest one. Performing the swaps with nested loops, which costs $O(n^2)$ or more for a long string. Keeping a real stack of characters, which is correct but uses linear memory for nothing. Starting `worst` at the first balance instead of 0, which returns a wrong answer for strings that are already balanced.

## What carries over to other problems {#carry-over}

When a question asks for the fewest operations and each operation improves some measure by a bounded amount, the answer often has two parts: a bound on how much one operation can improve the measure, and an operation that reaches that bound every time. Here the measure is the lowest point of the running balance and the bound is 2 per swap. Once both parts are proved, the operations themselves need not be carried out, and a single pass that computes the measure gives the answer.

For the bracket problem the pass keeps a running balance and its minimum, and returns $(m+1)/2$ in $O(n)$ time and $O(1)$ space.

<Quiz id="q5" />
