---
title: "Greedy, Round 2, 5: One Swap for the Largest Number and Wildcard Parentheses Check"
slug: "greedy-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two greedy interview problems: the largest number reachable with one swap of two digits, and checking a bracket string whose stars may be either bracket or nothing. Each is solved in one pass with a small state."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 310
teaches: [lc670-maximum-swap, lc678-valid-parenthesis-string]
mentions: [greedy-choice-property, greedy-correctness, exchange-argument, activity-selection]
prerequisites: [greedy-algorithms, greedy-problems-4]
merged_from: []
---

A greedy algorithm follows one fixed rule at every step and never goes back on a choice. It is correct only when an exchange argument or a "stay ahead" argument shows that the rule cannot lose; the [theory chapter](/greedy-algorithms#exchange-argument) develops both. The [previous chapter](/greedy-problems-4) used counts and last positions as the state. The two problems here use rules that are a little less obvious. The first picks the leftmost digit that can be improved and gives it the best digit available. The second keeps a whole range of possible open-bracket counts instead of a single count.

## One swap for the largest number {#lc670}

Practise it on LeetCode: 670. Maximum Swap.

You are given a whole number with at most 9 digits. You may swap two of its digits, at most once. The task is to make the number as large as possible, and the answer is the number itself when no swap helps.

Our example is 27371. Swapping the 2 with the last 7 gives 77321. Swapping the 2 with the first 7 gives 72371, which is smaller, so the choice of which 7 matters. Two more numbers appear later: 98761, where the digits only fall from left to right and no swap helps, and 1993, which becomes 9913.

### Brute force {#lc670-brute}

Try every pair of positions, swap those two digits, read the number, keep the largest value seen and swap back. The result with no swap at all is the starting value. A number with $n$ digits has $n(n-1)/2$ pairs, and reading a number costs $n$ steps, so the cost is $O(n^3)$. Our 5-digit example has 10 pairs and a 9-digit number has 36. For so few digits the brute force is instant. It is still worth keeping, because it is the easy way to check the fast rule on many numbers, and an interviewer expects the linear rule with its reason.

<details><summary>Brute force program</summary>

```c title="max_swap_brute.c"
#include <stdio.h>

static int digits(int x, int d[])
{
    int n = 0, t = x, i;
    do {
        n++;
        t /= 10;
    } while (t > 0);
    for (i = n - 1; i >= 0; i--) {
        d[i] = x % 10;
        x /= 10;
    }
    return n;
}

static int number(const int d[], int n)
{
    int i, y = 0;
    for (i = 0; i < n; i++)
        y = y * 10 + d[i];
    return y;
}

/* Brute force: try every pair of positions, swap, read the number, keep
   the largest; no swap at all is allowed too. n digits give n * (n - 1) / 2
   pairs. */
int max_swap_brute(int x)
{
    int d[10], n, i, j, t, y, best = x;
    n = digits(x, d);
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            t = d[i];
            d[i] = d[j];
            d[j] = t;
            y = number(d, n);
            if (y > best)
                best = y;
            t = d[i];
            d[i] = d[j];
            d[j] = t;
        }
    return best;
}

int main(void)
{
    printf("%d -> %d\n", 27371, max_swap_brute(27371));
    printf("%d -> %d\n", 98761, max_swap_brute(98761));
    printf("%d -> %d\n", 1993, max_swap_brute(1993));
    return 0;
}
```

```text output-of="max_swap_brute.c"
27371 -> 77321
98761 -> 98761
1993 -> 9913
```

</details>

### The key observation {#lc670-idea}

Look at where the swap should happen. The digits on the left carry the most weight, so the swap should improve the leftmost position that can be improved at all. A position can be improved when some digit to its right is bigger than the digit it holds. If every position to the left of $i$ already holds a digit at least as large as everything to its right, no swap involving those positions can raise the number, and a swap that lowers one of them only makes things worse. So the swap involves the first such position $i$, counted from the left.

Position $i$ should receive the largest digit that lies to its right, because any smaller digit gives a smaller number. When that largest digit occurs more than once, take its rightmost copy. The digit that was at position $i$ is smaller, and it moves into the place the big digit left. The further right that place is, the less weight the small digit carries. In 27371 the largest digit to the right of the 2 is 7, which occurs twice, and moving the 2 behind the last 7 keeps the first 7 in front.

A single scan from the right finds both choices. Keep `big`, the position of the largest digit seen so far, and replace it only when a strictly larger digit appears, so ties keep the rightmost copy. Whenever the current digit is smaller than the digit at `big`, the pair (current position, `big`) is a candidate swap. Candidates found later in the scan lie further left, so the last candidate is the leftmost position that can be improved.

### The solution in C {#lc670-code}

The function `digits` (in the full program below) writes the digits of the number into an array, first digit first, and returns how many there are. The scan then runs from the second-last digit down to the first. `lo` and `hi` hold the latest candidate pair, and both start at -1 to mean that there is none. After the scan, one swap and a rebuild of the number from the array give the answer.

```c id="lc670-core"
/* x is a whole number from 0 to 999999999. Swap 2 of its digits at most
   once so that the number becomes as large as possible. */
int max_swap(int x)
{
    int d[10], n, i, big, lo = -1, hi = -1, y = 0;
    n = digits(x, d);
    big = n - 1;
    for (i = n - 2; i >= 0; i--) {
        if (d[i] > d[big])
            big = i;
        else if (d[i] < d[big]) {
            lo = i;
            hi = big;
        }
    }
    if (lo >= 0) {
        i = d[lo];
        d[lo] = d[hi];
        d[hi] = i;
    }
    for (i = 0; i < n; i++)
        y = y * 10 + d[i];
    return y;
}
```

<details><summary>Full program</summary>

```c title="max_swap.c"
#include <stdio.h>

/* Writes the digits of x into d[], first digit first, and returns how many. */
static int digits(int x, int d[])
{
    int n = 0, t = x, i;
    do {
        n++;
        t /= 10;
    } while (t > 0);
    for (i = n - 1; i >= 0; i--) {
        d[i] = x % 10;
        x /= 10;
    }
    return n;
}

/* x is a whole number from 0 to 999999999. Swap 2 of its digits at most
   once so that the number becomes as large as possible. */
int max_swap(int x)
{
    int d[10], n, i, big, lo = -1, hi = -1, y = 0;
    n = digits(x, d);
    big = n - 1;
    for (i = n - 2; i >= 0; i--) {
        if (d[i] > d[big])
            big = i;
        else if (d[i] < d[big]) {
            lo = i;
            hi = big;
        }
    }
    if (lo >= 0) {
        i = d[lo];
        d[lo] = d[hi];
        d[hi] = i;
    }
    for (i = 0; i < n; i++)
        y = y * 10 + d[i];
    return y;
}

int main(void)
{
    printf("%d -> %d\n", 27371, max_swap(27371));
    printf("%d -> %d\n", 98761, max_swap(98761));
    printf("%d -> %d\n", 1993, max_swap(1993));
    return 0;
}
```

</details>

```text id="lc670-out" output-of="max_swap.c"
27371 -> 77321
98761 -> 98761
1993 -> 9913
```

<SeeLink src="verify/see/max_swap.c" output="lc670-out" label="Step through this in See" />

### Trace on our example {#lc670-trace}

Take 27371, with digits 2, 7, 3, 7, 1 at positions 0 to 4. The scan starts with `big` at position 4, the digit 1.

At position 3 the digit 7 is larger than 1, so `big` becomes 3. At position 2 the digit 3 is smaller than the 7 at `big`, so the pair (2, 3) becomes the candidate. At position 1 the digit 7 equals the digit at `big`. Nothing changes, and `big` stays at the right-hand 7. This is the tie rule at work. At position 0 the digit 2 is smaller than 7, so the candidate becomes (0, 3), replacing the earlier one. The scan is over.

The candidate (0, 3) is the leftmost improvable position paired with the rightmost largest digit. Swapping digits 0 and 3 gives 7, 7, 3, 2, 1, which is 77321.

For 98761 every digit is larger than the best one to its right, so each step only moves `big` leftwards and no candidate appears. The answer is the number itself. For 1993 the scan moves `big` to the 9 at position 2, ignores the 9 at position 1 and finds the candidate (0, 2). The swap gives 9913, and the other choice would have given 9193.

<details><summary>Trace of the run</summary>

```text id="lc670-trace" output-of="max_swap_trace.c"
== first number
digits: 2 7 3 7 1 (n = 5)
start at the right: big = 4 (digit 1)
i = 3, d[i] = 7 > d[big] = 1: bigger, big = 3
i = 2, d[i] = 3 < d[big] = 7: smaller, candidate lo = 2, hi = 3
i = 1, d[i] = 7 = d[big] = 7: equal, nothing changes
i = 0, d[i] = 2 < d[big] = 7: smaller, candidate lo = 0, hi = 3
swap d[0] and d[3]: 7 7 3 2 1
answer 77321
== second number
digits: 9 8 7 6 1 (n = 5)
start at the right: big = 4 (digit 1)
i = 3, d[i] = 6 > d[big] = 1: bigger, big = 3
i = 2, d[i] = 7 > d[big] = 6: bigger, big = 2
i = 1, d[i] = 8 > d[big] = 7: bigger, big = 1
i = 0, d[i] = 9 > d[big] = 8: bigger, big = 0
no candidate: the digits never rise to the right, no swap
answer 98761
== third number
digits: 1 9 9 3 (n = 4)
start at the right: big = 3 (digit 3)
i = 2, d[i] = 9 > d[big] = 3: bigger, big = 2
i = 1, d[i] = 9 = d[big] = 9: equal, nothing changes
i = 0, d[i] = 1 < d[big] = 9: smaller, candidate lo = 0, hi = 2
swap d[0] and d[2]: 9 9 1 3
answer 9913
```

</details>

### Cost and edge cases {#lc670-cost}

The function `digits` runs two loops over at most 9 digits. The scan takes $n-1$ steps with one or two comparisons each, and the rebuild takes $n$ steps. The time is $O(n)$ and the space is a fixed array of 10 digits, so $O(1)$. The brute force is $O(n^3)$.

The value never overflows. A number with 9 digits is below $2^{31}$, and a swap keeps the number of digits and the largest possible value is still 999999999. For a number of 10 or more digits, keep the digits in a character array and run the same scan on it.

Edge cases:
- 0 and any single digit have nothing to swap, and the answer is the number itself.
- 10 stays 10. Moving the 0 to the front would give 01, which is 1. The rule never does this, because the 1 is not smaller than any digit on its right.
- Digits that never rise to the right, such as 98761, 55555 or 999999999, produce no candidate.
- 12345 becomes 52341: the leftmost digit takes the 5 from the far end.
- 90909 becomes 99900: the first 0 takes the last 9, and the swap with the first 9 would give only 99009.
- 199999999 becomes 999999991: the 1 goes to the very end.

> [!NOTE] Interview corner
> **Say aloud.** "I improve the leftmost position that can be improved. It receives the largest digit to its right, and among equal largest digits the rightmost one. One pass from the right with the position of the maximum so far gives this in $O(n)$ time and $O(1)$ space." Mention the ties at once: 1993 must become 9913, because the swap with the first 9 would give only 9193.
>
> **Follow-ups.** At most $k$ swaps is no longer greedy and needs a search over the digits. For the smallest number with one swap the mirror rule applies, but a 0 must not move to the front. For a number of any length, run the same pass over a character array. You may be asked to prove the rule, which is the exchange argument above. The scan goes from the right so that the largest digit to the right of a position is known in constant time.
>
> **Classic mistakes.** Using `>=` in the scan takes the leftmost copy of the largest digit and fails on repeated digits. Starting the scan one position too early skips a digit. Swapping at the first digit that is smaller than its right neighbour, instead of smaller than the largest digit anywhere to its right, turns 27371 into 72371. Using an int for a number with 10 digits can overflow.

<Quiz id="q1" />
<Quiz id="q2" />

## Brackets with wildcards {#lc678}

Practise it on LeetCode: 678. Valid Parenthesis String.

A string contains only the characters `(`, `)` and `*`. Each `*` may stand for `(`, for `)` or for nothing, and different stars may be treated differently. The task is to decide whether some choice makes the brackets balanced. Balanced means that at no point have more `)` been read than `(`, and that every `(` is closed by the end.

Our example is `((*)*))`, with 7 characters. The answer is yes: let the first star be `(` and the second star be nothing, which gives `((()))`. A second string, `(*((`, has 3 real opening brackets and only one star that could close anything, so the answer is no.

### Brute force {#lc678-brute}

Replace each star by one of its 3 options and check every resulting string with a counter. The counter rises on `(`, falls on `)`, must never go below zero and must end at zero. With $k$ stars there are $3^k$ strings; our first example has 2 stars and so 9 strings. For 100 stars, the usual limit, $3^{100}$ is far too many. A better middle step notices that the state is only the position and the open count, so a table over the set of reachable counts costs $O(n^2)$. The greedy idea below needs only two numbers.

<details><summary>Brute force program</summary>

```c title="star_brackets_brute.c"
#include <stdio.h>

/* Brute force: every '*' becomes '(' or ')' or nothing, 3 choices each, so
   3 to the power (number of stars) strings. Check each one with a counter.
   go() walks the string with the current open count. */
static int go(const char s[], int len, int i, int open)
{
    if (open < 0)
        return 0;
    if (i == len)
        return open == 0;
    if (s[i] == '(')
        return go(s, len, i + 1, open + 1);
    if (s[i] == ')')
        return go(s, len, i + 1, open - 1);
    return go(s, len, i + 1, open + 1)
        || go(s, len, i + 1, open - 1)
        || go(s, len, i + 1, open);
}

int star_brackets_brute(const char s[], int len)
{
    return go(s, len, 0, 0);
}

int main(void)
{
    printf("((*)*)) : %s\n", star_brackets_brute("((*)*))", 7) ? "yes" : "no");
    printf("(*((    : %s\n", star_brackets_brute("(*((", 4) ? "yes" : "no");
    return 0;
}
```

```text output-of="star_brackets_brute.c"
((*)*)) : yes
(*((    : no
```

</details>

### The key observation {#lc678-idea}

After reading a prefix of the string, consider the set of open counts that some choice for the stars can produce. This set is a range of consecutive numbers from a smallest value `lo` to a largest value `hi`. Every value in between is reachable, because turning one star from `)` into nothing, and then into `(`, moves the count by 1 each time.

So the state is the pair (`lo`, `hi`). A `(` adds 1 to both. A `)` subtracts 1 from both. A `*` subtracts 1 from `lo` (the star acts as `)`) and adds 1 to `hi` (the star acts as `(`).

Two checks follow. If `hi` falls below 0, then even the choice that makes every star an opening bracket has more closings than openings, so the answer is no. If `lo` falls below 0, the smallest count belongs to a choice that is illegal, since it would close a bracket that was never opened. Those counts are discarded by setting `lo` back to 0, and the range stays a block of consecutive numbers. At the end, the string can be balanced exactly when 0 is in the range, which means `lo` is 0.

### The solution in C {#lc678-code}

The loop updates `lo` and `hi` according to the character. If `hi` is below 0 the function returns 0 at once. Otherwise `lo` is clamped to 0, and the final answer is whether `lo` equals 0.

```c id="lc678-core"
int star_brackets(const char s[], int len)
{
    int lo = 0, hi = 0, i;
    for (i = 0; i < len; i++) {
        if (s[i] == '(') {
            lo++;
            hi++;
        } else if (s[i] == ')') {
            lo--;
            hi--;
        } else {
            lo--;
            hi++;
        }
        if (hi < 0)
            return 0;
        if (lo < 0)
            lo = 0;
    }
    return lo == 0;
}
```

<details><summary>Full program</summary>

```c title="star_brackets.c"
#include <stdio.h>

/* s holds len characters, each '(', ')' or '*'. A '*' may stand for '(',
   for ')' or for nothing at all. Returns 1 if some choice for the stars
   makes the brackets balanced, else 0. */
int star_brackets(const char s[], int len)
{
    int lo = 0, hi = 0, i;
    for (i = 0; i < len; i++) {
        if (s[i] == '(') {
            lo++;
            hi++;
        } else if (s[i] == ')') {
            lo--;
            hi--;
        } else {
            lo--;
            hi++;
        }
        if (hi < 0)
            return 0;
        if (lo < 0)
            lo = 0;
    }
    return lo == 0;
}

int main(void)
{
    printf("((*)*)) : %s\n", star_brackets("((*)*))", 7) ? "yes" : "no");
    printf("(*((    : %s\n", star_brackets("(*((", 4) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc678-out" output-of="star_brackets.c"
((*)*)) : yes
(*((    : no
```

<SeeLink src="verify/see/star_brackets.c" output="lc678-out" label="Step through this in See" />

### Trace on our example {#lc678-trace}

Trace `((*)*))` and watch the pair (`lo`, `hi`).

The two opening brackets give (1, 1) and then (2, 2). The star widens the range to (1, 3). The closing bracket after it gives (0, 2). The next star would give (-1, 3), and the clamp changes it to (0, 3). The `)` that follows gives (-1, 2), which the clamp turns into (0, 2). The last `)` gives (-1, 1), clamped to (0, 1). At the end `lo` is 0, so the answer is yes.

For `(*((` the pair goes (1, 1), (0, 2), (1, 3), (2, 4). The end value of `lo` is 2, so at least 2 brackets stay open and the answer is no.

Two short strings show the checks. In `*)(` the pair ends at (1, 1), because the final `(` can never be closed. In `))(` the first `)` already gives `hi` equal to -1, and the function stops at once.

<details><summary>Trace of the run</summary>

```text id="lc678-trace" output-of="star_brackets_trace.c"
== first string ((*)*))
i = 0, '(': lo = 1, hi = 1
i = 1, '(': lo = 2, hi = 2
i = 2, '*': lo = 1, hi = 3
i = 3, ')': lo = 0, hi = 2
i = 4, '*': lo = -1, hi = 3
  lo below 0: clamp lo to 0
i = 5, ')': lo = -1, hi = 2
  lo below 0: clamp lo to 0
i = 6, ')': lo = -1, hi = 1
  lo below 0: clamp lo to 0
end: lo = 0, answer yes
== second string (*((
i = 0, '(': lo = 1, hi = 1
i = 1, '*': lo = 0, hi = 2
i = 2, '(': lo = 1, hi = 3
i = 3, '(': lo = 2, hi = 4
end: lo = 2, answer no
== third string *)(
i = 0, '*': lo = -1, hi = 1
  lo below 0: clamp lo to 0
i = 1, ')': lo = -1, hi = 0
  lo below 0: clamp lo to 0
i = 2, '(': lo = 1, hi = 1
end: lo = 1, answer no
== fourth string ))(
i = 0, ')': lo = -1, hi = -1
  hi below 0: too many ')', answer no
```

</details>

### Cost and edge cases {#lc678-cost}

The loop visits each character once and does a constant amount of work, so the time is $O(n)$ and the space is $O(1)$ for `lo`, `hi` and the index. The brute force takes $3^k$ steps and the table over reachable counts takes $O(n^2)$. For a string of 100 characters the greedy needs 100 steps.

Edge cases:
- The empty string is balanced, because the loop never runs and `lo` stays 0.
- A lone `*` is yes, since it can be nothing. A lone `(` or `)` is no.
- `)(` is no although the counts match, because `hi` drops below 0 at the first character. Order matters.
- `(*` and `*)` are yes, as the star acts as the partner.
- `(((**` is no: 3 opening brackets and only 2 stars.
- A string of 21 stars followed by one `)` is yes, since every star but one can be nothing.

> [!NOTE] Interview corner
> **Say aloud.** "I keep the range of possible open counts, `lo` to `hi`, instead of one count. A `(` shifts it up, a `)` shifts it down and a `*` widens it. If `hi` goes below 0 the answer is no. I clamp `lo` at 0 because a negative count is illegal. At the end the answer is yes when `lo` is 0. That is $O(n)$ time and $O(1)$ space." Add why the range has no gaps: a star changes the count in steps of 1.
>
> **Follow-ups.** Print one valid choice for the stars. Describe the steps from the $3^k$ search to the $O(n^2)$ table to the linear pass. A second solution scans left to right with every star as `(` and then right to left with every star as `)`, and both scans must never go negative. A variant where each star must be a bracket and cannot be nothing changes how `lo` is adjusted. With several kinds of brackets plus wildcards, the range idea no longer works and a stack is needed.
>
> **Classic mistakes.** Using one counter with stars as `(` only fails on `)(` and `*)(`. Forgetting the clamp lets `lo` drift negative and rejects `((*)*))`. Checking `hi < 0` only at the end misses strings like `))(`. Returning `hi == 0` at the end, or `lo <= 0`, gives wrong answers.

<Quiz id="q3" />
<Quiz id="q4" />

## The two rules side by side {#rules}

Both problems reduce a search over many choices to one pass with a tiny state. In the digit problem the state is the position of the best digit so far, and the proof is an exchange argument: the leftmost improvable position gets the largest digit, taken from its rightmost copy. In the bracket problem the state is the pair (`lo`, `hi`), and the proof is that the reachable counts always form an unbroken range. Both run in $O(n)$ time with $O(1)$ extra space, and in both cases a brute force on small inputs is the natural way to test the rule.

<Quiz id="q5" />
