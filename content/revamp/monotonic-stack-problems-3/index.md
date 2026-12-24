---
title: "Monotonic Stack 3: Removing Digits for the Smallest Number and Smallest Subsequence of Distinct Letters"
slug: "monotonic-stack-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "A stack that keeps its values in sorted order and two problems where it builds an answer."
tags: [data-structures, algorithms, interview-problems, monotonic-stack, c]
series: "Data Structures and Algorithms"
series_order: 60
teaches: [lc402-remove-k-digits, lc316-remove-duplicate-letters]
mentions: [reverse-first-k]
prerequisites: [dsa-queues, monotonic-stack-and-queue, monotonic-stack-problems-2]
merged_from: []
---

The [monotonic stack](/monotonic-stack-and-queue#invariant) keeps the candidates that are still alive in sorted order. When a new value arrives, the items on top that the new value makes useless are popped, and then the value is pushed. Because every item is pushed once and popped at most once, a whole scan costs linear time, as derived in [the amortized argument](/monotonic-stack-and-queue#amortized). In the earlier problem chapters a pop meant that an answer had been found for the popped index.

In this chapter a pop means that a digit or letter is deleted. We build the smallest possible result from left to right, and the output buffer is the stack itself. A new symbol that is smaller than the top says that the top was a poor choice, since a smaller symbol in that place beats anything that follows. What changes from one problem to the next is the rule that decides when a pop is allowed.

1. Delete exactly $k$ digits to leave the smallest number: pops are allowed while the budget of $k$ deletions lasts.
2. Keep every distinct letter once and make the word smallest: a pop is allowed only for a letter that appears again later.

## Delete k digits, smallest number {#lc402}

Practise it on LeetCode: 402. Remove K Digits.

We are given a string `s` of $n$ decimal digits and a number $k$ with $0 \le k \le n$. We must delete exactly $k$ of the digits. The digits that remain, in their original order, form a number, and we want the smallest one. The answer is printed without leading zeros, and it is `0` when nothing is left.

Take `s` = 5374182 and $k$ = 3, so 4 digits remain. The first digit of the answer must be the smallest of the first $k + 1$ = 4 digits, which are 5, 3, 7 and 4. That digit is 3, and getting it first costs the deletion of the 5. From 74182 with 2 deletions left, the next digit is the smallest of the next 3 digits 7, 4 and 1, which is 1, at the cost of deleting the 7 and the 4. No deletion remains for 82. The answer is 3182. Doing this by hand is a search, and the stack does it in one pass.

Pause here with the string 2199 and $k$ = 1. Deleting the largest digit 9 gives 219. Is there a smaller result? Deleting the 2 gives 199, which is smaller, so the digit to delete is the first one that is bigger than its right neighbour.

### Brute force {#lc402-brute}

A direct solution tries every choice of which $n - k$ digits to keep, in order. A recursion decides for each position whether to keep or delete the digit and stops early when too few digits are left. The candidates all have the same length, so comparing them as strings gives the same order as comparing them as numbers. The smallest candidate wins and its leading zeros are stripped at the end.

The number of candidates is $\binom{n}{k}$. For $n$ = 7 and $k$ = 3 that is 35, which is fine. For $n$ = 30 and $k$ = 15 it is about 155 million candidates, and for a string of $10^5$ digits the count is far beyond any computer. The program in the box prints 3182 for our example, the same as the fast solution below.

<details><summary>Brute force program</summary>

```c title="remove_digits_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 32

static char best[MAXN], cur[MAXN];
static int n, keep;

/* try every way to choose which keep digits stay, in order:
   pos is the next digit of s to decide about, got is how
   many are kept so far */
static void choose(const char *s, int pos, int got)
{
    if (got == keep) {
        cur[got] = '\0';
        if (best[0] == '\0' || strcmp(cur, best) < 0)
            strcpy(best, cur);  /* same length: strcmp
                                   is the number order */
        return;
    }
    if (n - pos < keep - got)
        return;  /* not enough digits left */
    cur[got] = s[pos];
    choose(s, pos + 1, got + 1);  /* keep s[pos] */
    choose(s, pos + 1, got);      /* delete s[pos] */
}

/* Brute force: every choice of n - k digits to keep
   (n choose k of them), the smallest wins. */
void remove_digits_brute(const char *s, int k, char out[])
{
    int lead = 0;
    n = (int)strlen(s);
    keep = n - k;
    best[0] = '\0';
    if (keep <= 0) {
        strcpy(out, "0");
        return;
    }
    choose(s, 0, 0);
    while (lead < keep - 1 && best[lead] == '0')
        lead++;
    strcpy(out, best + lead);
}

int main(void)
{
    char out[16];
    remove_digits_brute("5374182", 3, out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="remove_digits_brute.c"
3182
```

</details>

<Quiz id="q1" />

### The key observation {#lc402-idea}

Compare two ways of leaving the same number of digits. They have the same length, so the first position where they differ decides which number is smaller. Suppose the digit on top of the stack is bigger than the digit that has just arrived. The top sits in an earlier position than the new digit. Removing the top lets the new digit move into that earlier position, and any result that keeps the top there has a bigger digit at the first position where the two differ. So the top should be deleted, provided that a deletion is still available.

This gives a loop over the digits from left to right. Keep the digits chosen so far on a stack. While $k$ is positive and the top is bigger than the new digit, pop the top and decrease $k$. Then push the new digit. Equal digits do not pop each other, because deleting one of two equal digits does not make the number smaller and would only use up a deletion.

If deletions are left when the digits run out, no digit was ever bigger than the one after it, so the stack is in non-decreasing order and the biggest digits are at the end. Cutting the remaining deletions from the top is therefore correct. A last step skips leading zeros, keeping at least one digit.

### The solution in C {#lc402-code}

The function writes into `out`, and `out` serves as the stack. The variable `top` counts the digits on the stack, so `out[top - 1]` is the top. Digits are compared as characters. This works because the character codes of `'0'` to `'9'` are in increasing order, so `'3' < '5'` is true.

The `while` loop has three conditions. The budget `k > 0` says a deletion is allowed. The test `top > 0` says the stack is not empty. The comparison `out[top - 1] > s[i]` says the top is bigger than the new digit. When all three hold, the top is dropped by decreasing `top` and the budget is reduced. Since `k` is a parameter, only the local copy changes. The push `out[top++] = s[i]` comes after the loop for every digit.

After the scan, `top -= k` cuts the deletions that were not used from the end. If nothing is left, the answer is the string `0`. Otherwise the loop with `lead` counts the leading zeros, stopping one digit before the end so that a result such as `000` becomes `0`. The `memmove` call shifts the remaining digits to the front of `out`, and the terminator is written after them. It is `memmove` and not `strcpy` because the source and the destination overlap.

```c id="lc402-core"
void remove_digits(const char *s, int k, char out[])
{
    int top = 0, i, lead = 0;
    for (i = 0; s[i] != '\0'; i++) {
        /* a smaller digit comes: drop bigger ones */
        while (k > 0 && top > 0
               && out[top - 1] > s[i]) {
            top--;
            k--;
        }
        out[top++] = s[i];
    }
    top -= k;  /* deletions left: cut from the end */
    if (top <= 0) {
        strcpy(out, "0");
        return;
    }
    while (lead < top - 1 && out[lead] == '0')
        lead++;  /* skip leading zeros, keep 1 */
    memmove(out, out + lead, (size_t)(top - lead));
    out[top - lead] = '\0';
}
```

<details><summary>Full program</summary>

```c title="remove_digits.c"
#include <stdio.h>
#include <string.h>

/* s holds n decimal digits. Delete exactly k of them
   (0 <= k <= n) so that the digits left, in their order,
   form the smallest possible number. Writes that number
   into out without leading zeros ("0" if nothing is left).
   out is used as the stack: out[0..top-1] are the digits
   kept so far, never decreasing from the bottom to the top
   while deletions remain. */
void remove_digits(const char *s, int k, char out[])
{
    int top = 0, i, lead = 0;
    for (i = 0; s[i] != '\0'; i++) {
        /* a smaller digit comes: drop bigger ones */
        while (k > 0 && top > 0
               && out[top - 1] > s[i]) {
            top--;
            k--;
        }
        out[top++] = s[i];
    }
    top -= k;  /* deletions left: cut from the end */
    if (top <= 0) {
        strcpy(out, "0");
        return;
    }
    while (lead < top - 1 && out[lead] == '0')
        lead++;  /* skip leading zeros, keep 1 */
    memmove(out, out + lead, (size_t)(top - lead));
    out[top - lead] = '\0';
}

int main(void)
{
    char out[16];
    remove_digits("5374182", 3, out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc402-out" output-of="remove_digits.c"
3182
```

<SeeLink src="verify/see/remove_digits.c" output="lc402-out" label="Step through this in See" />

### Trace on our example {#lc402-trace}

The trace shows the stack after each digit, for the example and for two further inputs.

- i = 0, digit 5: the stack is empty, so 5 is pushed.
- i = 1, digit 3: the top 5 is bigger and $k$ = 3, so 5 is popped and $k$ becomes 2. The stack is now 3.
- i = 2, digit 7: the top 3 is not bigger than 7, so nothing is popped. The stack is 37.
- i = 3, digit 4: the top 7 is bigger, so 7 is popped and $k$ becomes 1. Then 3 is smaller than 4 and stays. The stack is 34.
- i = 4, digit 1: the top 4 is bigger, so it is popped and $k$ becomes 0. The next top 3 is also bigger than 1, but no deletion is left, so it stays. The stack is 31.
- i = 5, digit 8: the top 1 is smaller, so 8 is pushed and the stack is 318.
- i = 6, digit 2: the top 8 is bigger, but $k$ is 0, so 2 is pushed and the stack is 3182.

At the end $k$ is 0, so nothing is cut and there are no leading zeros. The output is 3182, as the brute force found. The step at i = 4 is the one to study: the 3 is bigger than the 1, yet it stays, because the budget of deletions is used up.

The second input of the trace is 20010 with $k$ = 1. The first 0 pops the 2 and the budget is gone, then 0, 0, 1 and 0 are pushed and the stack is 0010. Two leading zeros are skipped and the answer is 10. The third input is 12345 with $k$ = 2. Nothing is ever popped because the digits increase, so the stack is 12345 and the 2 unused deletions cut the last two digits. The answer is 123.

<details><summary>Trace of the run</summary>

```text id="lc402-trace" output-of="remove_digits_trace.c"
s = 5374182, k = 3
i = 0, digit 5, k = 3
   push 5
   stack (bottom to top): 5
i = 1, digit 3, k = 3
   5 > 3 and k = 3 > 0: pop 5, k = 2
   push 3
   stack (bottom to top): 3
i = 2, digit 7, k = 2
   3 <= 7: no pop
   push 7
   stack (bottom to top): 37
i = 3, digit 4, k = 2
   7 > 4 and k = 2 > 0: pop 7, k = 1
   3 <= 4: no pop
   push 4
   stack (bottom to top): 34
i = 4, digit 1, k = 1
   4 > 1 and k = 1 > 0: pop 4, k = 0
   3 > 1 but k = 0: nothing more to delete
   push 1
   stack (bottom to top): 31
i = 5, digit 8, k = 0
   1 <= 8: no pop
   push 8
   stack (bottom to top): 318
i = 6, digit 2, k = 0
   8 > 2 but k = 0: nothing more to delete
   push 2
   stack (bottom to top): 3182
end of the digits: k = 0 deletions left, cut 0 from the end
   stack (bottom to top): 3182
leading zeros skipped: 0
3182
--- 20010, k = 1 (leading zeros)
i = 0, digit 2, k = 1
   push 2
   stack (bottom to top): 2
i = 1, digit 0, k = 1
   2 > 0 and k = 1 > 0: pop 2, k = 0
   push 0
   stack (bottom to top): 0
i = 2, digit 0, k = 0
   0 <= 0: no pop
   push 0
   stack (bottom to top): 00
i = 3, digit 1, k = 0
   0 <= 1: no pop
   push 1
   stack (bottom to top): 001
i = 4, digit 0, k = 0
   1 > 0 but k = 0: nothing more to delete
   push 0
   stack (bottom to top): 0010
end of the digits: k = 0 deletions left, cut 0 from the end
   stack (bottom to top): 0010
leading zeros skipped: 2
10
--- 12345, k = 2 (deletions left at the end)
i = 0, digit 1, k = 2
   push 1
   stack (bottom to top): 1
i = 1, digit 2, k = 2
   1 <= 2: no pop
   push 2
   stack (bottom to top): 12
i = 2, digit 3, k = 2
   2 <= 3: no pop
   push 3
   stack (bottom to top): 123
i = 3, digit 4, k = 2
   3 <= 4: no pop
   push 4
   stack (bottom to top): 1234
i = 4, digit 5, k = 2
   4 <= 5: no pop
   push 5
   stack (bottom to top): 12345
end of the digits: k = 2 deletions left, cut 2 from the end
   stack (bottom to top): 123
leading zeros skipped: 0
123
```

</details>

### Cost and edge cases {#lc402-cost}

Each digit is pushed once, and each digit is popped at most once, with at most $k \le n$ pops in total. Every pass through the loop does a constant amount of work, so the scan takes $n$ pushes plus at most $n$ pops. The final cut and the skipping of zeros take at most $n$ steps more. The running time is $\Theta(n)$, in contrast with the $\binom{n}{k}$ candidates of the brute force. The output buffer is the only memory used besides a few integers, so the space is $\Theta(n)$.

Edge cases that the code handles:

- Deletions left at the end: 12345 with $k$ = 2 gives 123.
- A decreasing number: 54321 with $k$ = 2 gives 321, since every digit pops the one before it.
- Leading zeros: 20010 with $k$ = 1 gives 10, and 100 with $k$ = 1 gives 0, because the digits 00 form the number 0.
- Everything deleted: 10 with $k$ = 2 gives 0.
- Nothing to delete: 9 with $k$ = 0 gives 9, and the empty string with $k$ = 0 gives 0.
- Equal digits: 112 with $k$ = 1 gives 11, and 7777 with $k$ = 2 gives 77.

> [!NOTE] Interview corner
> **Say aloud.** "This is a greedy choice with a stack. I scan the digits, pop the top while it is bigger than the new digit and I may still delete, then push. Deletions that are left over cut the end of the stack, and then I strip leading zeros. Each digit is pushed once and popped at most once, so it is linear."
>
> **Follow-ups.**
> - Why is popping a bigger top correct? The results have equal length, so the first differing position decides, and a smaller digit placed earlier wins whatever follows.
> - How do you get the largest number? Pop while the top is smaller than the new digit.
> - Can it be done without a stack? Repeat $k$ times the step "delete the first digit that is bigger than its right neighbour", which costs $\Theta(nk)$.
> - Why are zeros stripped at the end? A 0 in the middle of the stack is a fine digit. It only has to be removed when it leads the final number.
>
> **Classic mistakes.**
> - Popping on `>=`. For 112 with $k$ = 1 that returns 12 instead of 11.
> - Forgetting to cut the unused deletions at the end.
> - Leaving `k > 0` out of the pop test, which deletes more digits than allowed.
> - Returning an empty string or `00` instead of `0`.
> - Using `strcpy` where the ranges overlap.

<Quiz id="q2" />

<Quiz id="q3" />

## Smallest word, every letter once {#lc316}

Practise it on LeetCode: 316. Remove Duplicate Letters.

We are given a string `s` of lowercase letters. We delete letters so that every distinct letter of `s` stays exactly once and the remaining letters keep their original order. Among all such results we want the smallest in dictionary order.

Take `s` = bcabdcb. The distinct letters are a, b, c and d, so the answer has 4 letters. Starting with the only a, at position 2, is best. After it the letters d, b and c remain in the order they have in `s`. The choice "bdc" from positions 3, 4 and 5 beats "dcb" from positions 4, 5 and 6, so the answer is abdc. This example makes every rule of the solution fire once: a pop, a pop that is refused, and a skipped letter.

Pause here with the string zyxzyx. Each of x, y and z has to appear once. What is the smallest word? The answer is xzy, using the x at position 2 and the z and y after it.

### Brute force {#lc316-brute}

Every subsequence of `s` is a candidate: each of the $n$ letters is either kept or deleted, which gives $2^n$ ways. The brute force keeps the ways in which every letter of `s` appears exactly once and picks the smallest. For $n$ = 7 that is 128 ways, and for $n$ = 30 it is more than a billion. Checking each way costs a further $\Theta(n)$, so the total is $\Theta(2^n n)$. The program in the box prints abdc for our example.

<details><summary>Brute force program</summary>

```c title="smallest_distinct_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 32

static char best[MAXN], cur[MAXN];
static int n, need[26], have[26];

/* keep or delete every letter in turn (2^n ways); a way
   counts when every letter is kept exactly once */
static void choose(const char *s, int pos, int got)
{
    int c;
    if (pos == n) {
        for (c = 0; c < 26; c++)
            if (have[c] != (need[c] > 0))
                return;
        cur[got] = '\0';
        if (best[0] == '\0' || strcmp(cur, best) < 0)
            strcpy(best, cur);
        return;
    }
    c = s[pos] - 'a';
    if (have[c] == 0) {           /* keep s[pos] */
        have[c] = 1;
        cur[got] = s[pos];
        choose(s, pos + 1, got + 1);
        have[c] = 0;
    }
    choose(s, pos + 1, got);      /* delete s[pos] */
}

/* Brute force: every subsequence with each letter once. */
void smallest_distinct_brute(const char *s, char out[])
{
    int i;
    n = (int)strlen(s);
    for (i = 0; i < 26; i++)
        need[i] = have[i] = 0;
    for (i = 0; i < n; i++)
        need[s[i] - 'a']++;
    best[0] = '\0';
    choose(s, 0, 0);
    strcpy(out, best);
}

int main(void)
{
    char out[27];
    smallest_distinct_brute("bcabdcb", out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="smallest_distinct_brute.c"
abdc
```

</details>

### The key observation {#lc316-idea}

The stack is the same as before, with two rules that protect the requirement that every letter appears exactly once. Before the main loop we record `last[c]`, the last position of every letter `c`.

The first rule is that a letter already in the word is skipped. Every letter above it on the stack is bigger than it, since a smaller letter arriving later would have popped it, and it appears again here. A copy of it placed further right would stand behind bigger letters, so the word could only become bigger.

The second rule limits the pops. When a smaller letter arrives, the top may be popped only if it comes again later, which means `last[top] > i`. Otherwise popping it would lose that letter for good. So the loop pops while the top is bigger than the new letter and the top has a later copy, and then it pushes the new letter and marks it as used. A popped letter is unmarked, because it has to be allowed back in when its later copy arrives.

### The solution in C {#lc316-code}

The first loop fills `last` with the last position of each letter, because later positions overwrite earlier ones. Only letters that occur in `s` are looked up afterwards, so the array needs no other initialisation. The array `used` starts at zero and tells whether a letter is currently in the word.

In the main loop, `if (used[c]) continue;` implements the skip. The `while` loop has three conditions: the stack is not empty, the top is bigger than the new letter, and the top appears again after position `i`. In its body, `used[out[--top] - 'a'] = 0` pops the top and clears its mark in one expression. After the loop, `out[top++] = s[i]` pushes the letter and `used[c] = 1` marks it. The word is finished with a terminator after the scan.

```c id="lc316-core"
void smallest_distinct(const char *s, char out[])
{
    int last[26], used[26] = {0};
    int top = 0, i, c;
    for (i = 0; s[i] != '\0'; i++)
        last[s[i] - 'a'] = i;  /* last position */
    for (i = 0; s[i] != '\0'; i++) {
        c = s[i] - 'a';
        if (used[c])
            continue;  /* already in the word */
        /* a smaller letter comes: drop a bigger one,
           but only if it comes again later */
        while (top > 0 && out[top - 1] > s[i]
               && last[out[top - 1] - 'a'] > i)
            used[out[--top] - 'a'] = 0;
        out[top++] = s[i];
        used[c] = 1;
    }
    out[top] = '\0';
}
```

<details><summary>Full program</summary>

```c title="smallest_distinct.c"
#include <stdio.h>

/* s holds lowercase letters. Delete letters so that every
   distinct letter of s stays exactly once, in its original
   order, and the word left is the smallest in dictionary
   order. Writes it into out. out is used as the stack:
   out[0..top-1] is the word built so far. */
void smallest_distinct(const char *s, char out[])
{
    int last[26], used[26] = {0};
    int top = 0, i, c;
    for (i = 0; s[i] != '\0'; i++)
        last[s[i] - 'a'] = i;  /* last position */
    for (i = 0; s[i] != '\0'; i++) {
        c = s[i] - 'a';
        if (used[c])
            continue;  /* already in the word */
        /* a smaller letter comes: drop a bigger one,
           but only if it comes again later */
        while (top > 0 && out[top - 1] > s[i]
               && last[out[top - 1] - 'a'] > i)
            used[out[--top] - 'a'] = 0;
        out[top++] = s[i];
        used[c] = 1;
    }
    out[top] = '\0';
}

int main(void)
{
    char out[27];
    smallest_distinct("bcabdcb", out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc316-out" output-of="smallest_distinct.c"
abdc
```

<SeeLink src="verify/see/smallest_distinct.c" output="lc316-out" label="Step through this in See" />

### Trace on our example {#lc316-trace}

Here is the trace for bcabdcb. The last positions are b at 6, c at 5, a at 2 and d at 4.

- i = 0, letter b: the stack is empty and b is pushed.
- i = 1, letter c: b is smaller than c, so there is no pop. The stack is bc.
- i = 2, letter a: c is bigger than a and its last position 5 is later than 2, so c is popped. Then b is bigger than a and its last position 6 is later than 2, so b is popped. The stack is a.
- i = 3, letter b: a is smaller, so b is pushed and the stack is ab.
- i = 4, letter d: b is smaller than d, and the stack becomes abd.
- i = 5, letter c: d is bigger than c, but the last position of d is 4, which is before 5. This is the last copy of d, so it is kept and c is pushed. The stack is abdc.
- i = 6, letter b: b is already in the word and is skipped.

The result is abdc. The refused pop at i = 5 is the step to study. Without the test on `last`, the d would be removed and the word would lose its d.

<details><summary>Trace of the run</summary>

```text id="lc316-trace" output-of="smallest_distinct_trace.c"
s = bcabdcb
last positions: b=6 c=5 a=2 d=4
i = 0, letter b, last[b] = 6
   push b
   stack (bottom to top): b
i = 1, letter c, last[c] = 5
   b < c: no pop
   push c
   stack (bottom to top): bc
i = 2, letter a, last[a] = 2
   c > a and last[c] = 5 > 2: pop c
   b > a and last[b] = 6 > 2: pop b
   push a
   stack (bottom to top): a
i = 3, letter b, last[b] = 6
   a < b: no pop
   push b
   stack (bottom to top): ab
i = 4, letter d, last[d] = 4
   b < d: no pop
   push d
   stack (bottom to top): abd
i = 5, letter c, last[c] = 5
   d > c but last[d] = 4 < 5: its last copy, keep it
   push c
   stack (bottom to top): abdc
i = 6, letter b, last[b] = 6
   b is already in the word: skip
   stack (bottom to top): abdc
abdc
```

</details>

### Cost and edge cases {#lc316-cost}

The first pass over `s` takes $n$ steps. In the second pass each letter is pushed at most once and popped at most once, and everything else costs a constant amount of work. The time is $\Theta(n)$. The arrays `last` and `used` have 26 entries each, and the answer has at most 26 letters, so the extra space is $\Theta(1)$. The brute force costs $\Theta(2^n n)$.

Edge cases:

- One repeated letter: aaaa gives a, because every later copy is skipped.
- Already increasing and distinct: abcd gives abcd.
- Distinct and decreasing: dcba gives dcba, since every letter is its own last copy and no pop is allowed.
- A single letter, or the empty string: a gives a, and the empty string gives the empty string.
- Repeats that are skipped: abacb gives abc.

> [!NOTE] Interview corner
> **Say aloud.** "A stack builds the answer from left to right. A letter that is already in the answer is skipped. A smaller letter pops bigger letters above it, but only those that appear again later, so no letter is lost. It takes linear time and 26 counters."
>
> **Follow-ups.**
> - Why skip a letter that is already there? Its earlier copy stands in front of bigger letters, and moving it right could only make the word bigger.
> - Why `last[]` and not a count of remaining copies? A count works too: decrease it as each letter passes, and pop only while the count is still positive.
> - What if the alphabet is larger? Use a map from letter to last position and a set of used letters.
> - How does this relate to the digit problem? There the budget $k$ limits the pops. Here the last-copy rule limits them.
>
> **Classic mistakes.**
> - Popping the last copy of a letter. For the string yb the answer yb becomes b.
> - Not skipping letters already in the word, which puts duplicates in the answer.
> - Storing the first position of each letter instead of the last.
> - Forgetting to clear `used` when a letter is popped.
> - Forgetting the terminator on `out`.

<Quiz id="q4" />

<Quiz id="q5" />

## Two rules for one stack {#rules}

Both problems use a stack that is also the output, and both pop a larger symbol when a smaller one arrives. The rule that allows a pop is what differs. In the digit problem the budget $k$ allows at most $k$ pops, and deletions that are left at the end are cut from the top. In the letter problem the last-copy rule allows a pop only if the letter returns later, and a used mark skips the letters that are already in the word. Each symbol is pushed once and popped at most once, so both solutions run in linear time.

For practice, solve the digit problem again for the largest number, and then solve the letter problem with an array of remaining counts in place of `last[]`.

> [!SOLUTION] Show solution
> 1. For the largest number, pop while the top is smaller than the new digit and $k$ is positive.
> 2. For the counts, fill `count[c]` with the number of copies of each letter. When a letter is read, decrease its count first. The pop test becomes: the top is bigger than the new letter and `count` of the top is positive.
