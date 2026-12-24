---
title: "Stacks and Queues 4: Removing the Fewest Brackets to Balance and Deleting a Pattern Repeatedly"
slug: "stacks-and-queues-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two stack problems on text: removing the fewest brackets so the rest are balanced, and deleting a pattern again and again until it no longer occurs. Both are solved in one left-to-right pass."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 56
teaches: [lc1249-minimum-remove-to-make-valid-parentheses, lc1910-remove-all-occurrences-of-a-substring]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, stacks-and-queues-problems-3]
merged_from: []
---

A stack hands back the item that went in last, and that single rule solves any problem in which the newest unfinished thing must be settled first. The [matching brackets](/introduction-to-stacks#balanced-brackets) section used it to test a text, and [the previous problem chapter](/stacks-and-queues-problems-3) used it to keep a running minimum and to simplify a path. Here the stack is used to clean a text. The first problem removes the fewest brackets so that the rest are balanced, and the stack holds positions, so that the decision about a bracket can wait until the end. The second problem deletes a pattern again and again, and the stack is the output text itself.

## Remove the fewest brackets {#lc1249}

Practise it on LeetCode: 1249. Minimum Remove to Make Valid Parentheses.

A text `s` contains lowercase letters and the brackets `(` and `)`. Remove as few brackets as possible so that the brackets left are balanced: every `(` has a `)` after it that closes it, every `)` has a `(` before it, and the pairs nest properly. Letters are always kept. If several answers are equally short, any one of them is correct.

Our example is `a)b(c)d(e(f)g(`, which has 14 characters at positions 0 to 13. The `)` at position 1 has nothing before it to close. The `(` at position 13 has nothing after it. Of the two `(` at positions 7 and 9, only one can be closed by the `)` at position 11, so one of them must go. The shortest answer removes 3 brackets, for example `ab(c)de(f)g`, which drops positions 1, 7 and 13. The text `ab(c)d(ef)g`, which drops positions 1, 9 and 13, is equally short and equally correct, and it is the one the brute force below prints.

### Brute force {#lc1249-brute}

Scan the text with a counter of open brackets. The first `)` that would make the counter negative has no partner, so delete it and start the scan again. When no such `)` remains but the counter ends above zero, delete the last `(` of the text and scan again. Each deletion costs a scan plus a shift of the rest of the text, which is $O(n)$, and a text such as `))))` followed by many more of the same can need about $n$ deletions. The total is $O(n^2)$. For a text of 1000 closing brackets that is about 1000000 steps. The method is correct, because it only deletes brackets that cannot be matched, but it repeats work that one pass can do.

<details><summary>Brute force program</summary>

```c title="fix_brackets_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: scan with a counter of open brackets. The first ) that
   would make the counter negative is deleted and the scan starts again.
   When no such ) is left but the counter ends above 0, the last ( is
   deleted and the scan starts again. Every deletion shifts the rest of
   the text. */
int fix_brackets_brute(const char *s, char out[])
{
    int n, i, open, bad;
    strcpy(out, s);
    n = (int)strlen(out);
    for (;;) {
        open = 0;
        bad = -1;
        for (i = 0; i < n; i++) {
            if (out[i] == '(') {
                open++;
            } else if (out[i] == ')') {
                if (open == 0) {
                    bad = i;
                    break;
                }
                open--;
            }
        }
        if (bad < 0 && open == 0)
            break;
        if (bad < 0) {
            for (i = n - 1; out[i] != '('; i--)
                ;
            bad = i;
        }
        memmove(out + bad, out + bad + 1, (size_t)(n - bad));
        n--;
    }
    return n;
}

int main(void)
{
    char out[100];
    fix_brackets_brute("a)b(c)d(e(f)g(", out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="fix_brackets_brute.c"
ab(c)d(ef)g
```

</details>

### The key observation {#lc1249-idea}

A `)` can only be closed by a `(` that comes before it and is still open. When a `)` arrives and nothing is open, no choice made later can ever match it, so it can be dropped at once. A `(` is different: a `)` further right may still close it, so its fate is unknown. The program therefore pushes the **position** of each `(` on a stack. A `)` that finds a position on the stack pops it, and the two brackets form a pair. A `(` still on the stack when the text ends never found a partner, so it is dropped as well. Everything that is not marked as dropped is copied to the answer.

Storing the position and not the character matters, because the brackets that remain on the stack at the end must be found in the text again to be marked. The number of dropped brackets is the minimum, because each one is a bracket that no choice of pairs could have matched.

<Quiz id="q1" />

### The solution in C {#lc1249-code}

The function makes two passes over the text. The first pass runs the stack and records the decisions in the array `drop`, and the second pass copies the characters whose mark is still 0. The program prints `ab(c)de(f)g`, and the trace below shows how it gets there.

```c id="lc1249-scan"
/* s has lowercase letters and the brackets ( and ). Removes the fewest
   brackets so that the brackets left are balanced, writes the result to
   out and returns its length. The positions of the ( still open wait on
   a stack. A ) with nothing open can never be matched: it is dropped at
   once. The ( still on the stack at the end never found a partner: they
   are dropped too. Everything else is copied. */
int fix_brackets(const char *s, char out[])
{
    int st[MAXN];
    char drop[MAXN];
    int top = 0, n = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        drop[i] = 0;
        if (s[i] == '(') {
            st[top++] = i;
        } else if (s[i] == ')') {
            if (top > 0)
                top--;
            else
                drop[i] = 1;
        }
    }
```

The second part drops the brackets still waiting on the stack and then copies every character that is not marked.

```c id="lc1249-copy"
    while (top > 0)
        drop[st[--top]] = 1;
    for (i = 0; s[i] != '\0'; i++)
        if (!drop[i])
            out[n++] = s[i];
    out[n] = '\0';
    return n;
}
```

<details><summary>Full program</summary>

```c title="fix_brackets.c"
#include <stdio.h>

#define MAXN 100000   /* the longest text we allow */

/* s has lowercase letters and the brackets ( and ). Removes the fewest
   brackets so that the brackets left are balanced, writes the result to
   out and returns its length. The positions of the ( still open wait on
   a stack. A ) with nothing open can never be matched: it is dropped at
   once. The ( still on the stack at the end never found a partner: they
   are dropped too. Everything else is copied. */
int fix_brackets(const char *s, char out[])
{
    int st[MAXN];
    char drop[MAXN];
    int top = 0, n = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        drop[i] = 0;
        if (s[i] == '(') {
            st[top++] = i;
        } else if (s[i] == ')') {
            if (top > 0)
                top--;
            else
                drop[i] = 1;
        }
    }
    while (top > 0)
        drop[st[--top]] = 1;
    for (i = 0; s[i] != '\0'; i++)
        if (!drop[i])
            out[n++] = s[i];
    out[n] = '\0';
    return n;
}

int main(void)
{
    char out[100];
    fix_brackets("a)b(c)d(e(f)g(", out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc1249-out" output-of="fix_brackets.c"
ab(c)de(f)g
```

<SeeLink src="verify/see/fix_brackets.c" output="lc1249-out" label="Step through this in See" />

### Trace on our example {#lc1249-trace}

The trace lists, for every position, what happens and the state afterwards: the stack of positions, and the marks `drop` written so far, where a 1 means that the character at that place is dropped.

Position 0 is the letter `a`, which is kept. Position 1 is a `)` and the stack is empty, so the mark for position 1 becomes 1 at once. Position 3 is a `(` and 3 goes on the stack. The `)` at position 5 pops it, so the first pair is complete and the stack is empty again. Position 7 pushes 7, position 9 pushes 9, and the `)` at position 11 pops 9, which leaves 7 waiting. Position 13 pushes 13, so the stack holds 7 and 13 when the text ends. The `while` loop pops both and marks them as dropped, which gives the marks `01000001000001`, with a 1 at positions 1, 7 and 13. The copy pass skips those three and writes `ab(c)de(f)g`, which has 11 characters.

This answer differs from the brute force, which dropped position 9 and not position 7. Both leave a balanced text of the same length. The stack solution drops the `(` that has stayed unmatched the longest, since it is the one lower on the stack.

<details><summary>Trace of the run</summary>

```text id="lc1249-trace" output-of="fix_brackets_trace.c"
s = "a)b(c)d(e(f)g("
i=0 s[i]=a: letter, kept
    top=0 stack=[] drop=0
i=1 s[i]=): close bracket, nothing open: drop it
    top=0 stack=[] drop=01
i=2 s[i]=b: letter, kept
    top=0 stack=[] drop=010
i=3 s[i]=(: open bracket, push 3
    top=1 stack=[3] drop=0100
i=4 s[i]=c: letter, kept
    top=1 stack=[3] drop=01000
i=5 s[i]=): close bracket, matches the ( at 3, pop
    top=0 stack=[] drop=010000
i=6 s[i]=d: letter, kept
    top=0 stack=[] drop=0100000
i=7 s[i]=(: open bracket, push 7
    top=1 stack=[7] drop=01000000
i=8 s[i]=e: letter, kept
    top=1 stack=[7] drop=010000000
i=9 s[i]=(: open bracket, push 9
    top=2 stack=[7 9] drop=0100000000
i=10 s[i]=f: letter, kept
    top=2 stack=[7 9] drop=01000000000
i=11 s[i]=): close bracket, matches the ( at 9, pop
    top=1 stack=[7] drop=010000000000
i=12 s[i]=g: letter, kept
    top=1 stack=[7] drop=0100000000000
i=13 s[i]=(: open bracket, push 13
    top=2 stack=[7 13] drop=01000000000000
end of s: the ( at 13 is still open: drop it
the ( at 7 is still open: drop it
    top=0 stack=[] drop=01000001000001
copy the characters not dropped: "ab(c)de(f)g" length 11
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc1249-cost}

The first pass reads every character once. A `(` causes one push, a `)` causes one pop or one mark, so there is at most one stack operation per character. The final loop pops each leftover position once, and a position is pushed at most once, so the pops of the whole run never exceed $n$. The copy pass reads $n$ characters and writes at most $n$. The total is about $3n$ steps, which is $O(n)$ time, with the stack and the `drop` array giving $O(n)$ space. For 1000 characters that is about 3000 steps, against the 1000000 of the brute force.

Edge cases:

- The empty text gives the empty text.
- A text with only letters is copied unchanged.
- A text of only `(` or only `)` loses every bracket: all of them end on the stack, or all of them are dropped at once.
- The text `)(` loses both brackets. The `)` comes first and is dropped, and the `(` is never closed.
- The text `()` is already balanced and stays.
- The text `(a(b)` has two `(` and one `)`. The solution drops the first `(` and returns `a(b)`, while the brute force drops the last `(` and returns `(ab)`. Both have 1 bracket removed.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force deletes the first bracket that cannot match and rescans, which is quadratic. A `)` with nothing open can never be matched, so I drop it immediately. A `(` may still be matched later, so I push its position. Whatever is left on the stack at the end is dropped, and I copy the rest. That is two passes, $O(n)$ time and $O(n)$ space, and it removes the minimum number because every dropped bracket had no possible partner."
>
> **Usual follow-ups.** If only the number of removals is wanted, no stack is needed: one counter for the open brackets and one for the `)` that were dropped are enough, and the answer is their sum at the end. To balance the text by adding brackets, the same two counters give the number to add. With several kinds of brackets the stack must remember the kind, and the minimum problem becomes harder than this single pass.
>
> **Classic mistakes.** Dropping a `(` as soon as it is read because a counter looks wrong, when it can only be judged at the end. Pushing the character, so that the leftover `(` cannot be located in the text. Forgetting the final loop, so that the text `(a` stays as it is.

<Quiz id="q3" />

## Delete a pattern repeatedly {#lc1910}

Practise it on LeetCode: 1910. Remove All Occurrences of a Substring.

A text `s` and a pattern `p` are both made of lowercase letters, and `p` is not empty. Repeat the following step: find the leftmost copy of `p` in `s` and delete it. Stop when `p` no longer occurs, and report the final text. Deleting a copy can join the letters on its two sides into a new copy, and that copy must be deleted as well.

Our example is `s = xccatatcaty` with `p = cat`, a text of 11 characters. The leftmost copy sits at positions 2 to 4, and deleting it gives `xcatcaty`. The leftmost copy is now at position 1, and deleting it gives `xcaty`. Another copy is at position 1, and deleting it gives `xy`. There were 3 deletions and the answer `xy` has length 2.

### Brute force {#lc1910-brute}

Do exactly what the statement says. Find the leftmost copy with `strstr`, shift the rest of the text over it with `memmove`, and repeat until `strstr` finds nothing. One search costs up to $n \cdot m$ steps for a text of length $n$ and a pattern of length $m$, one shift costs $O(n)$, and there can be about $n / m$ rounds. The total is quadratic in $n$. For $n = 10^5$ and $m = 3$ the number of rounds can be over 30000 and every round walks across a large part of the text.

<details><summary>Brute force program</summary>

```c title="remove_pattern_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: do what the statement says. Find the leftmost copy of p
   in the text (strstr), shift the rest of the text over it, and repeat
   until strstr finds nothing. */
int remove_pattern_brute(const char *s, const char *p,
                         char out[])
{
    int m = (int)strlen(p);
    char *at;
    strcpy(out, s);
    while ((at = strstr(out, p)) != NULL)
        memmove(at, at + m, strlen(at + m) + 1);
    return (int)strlen(out);
}

int main(void)
{
    char out[100];
    remove_pattern_brute("xccatatcaty", "cat", out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="remove_pattern_brute.c"
xy
```

</details>

### The key observation {#lc1910-idea}

Read the text from left to right and ask which copy of `p` is completed first. Copies have the same length, so the leftmost copy is also the one that ends first. That suggests building the answer as a stack of characters. Push each character of `s`, and after every push look at the top $m$ characters of the stack. If they spell `p`, pop all $m$ of them together.

Deleting a copy can create a new copy only across the place of the deletion, and that new copy ends at or after the point the scan has reached, so later pushes will meet it. In other words, after reading `s[0..i]` the stack holds exactly the text that the brute force would have after deleting every copy that ends at or before position `i`. When the scan finishes, the stack is the answer.

### The solution in C {#lc1910-code}

The array `out` is the stack and `n` is its size. After a push, if `n` is at least `m`, the function compares `out[n - m]` to `out[n - 1]` with `p`. A full match sets `n -= m`, which forgets the $m$ characters without moving anything. The guard `n < m` stops the comparison from reading before `out[0]`. The comparison reads `out` and not `s`, because the copies that deletions create exist only in `out`.

```c id="lc1910-core"
int remove_pattern(const char *s, const char *p,
                   char out[])
{
    int m = (int)strlen(p);
    int n = 0, i, j;
    for (i = 0; s[i] != '\0'; i++) {
        out[n++] = s[i];
        if (n < m)
            continue;
        for (j = 0; j < m; j++)
            if (out[n - m + j] != p[j])
                break;
        if (j == m)
            n -= m;
    }
    out[n] = '\0';
    return n;
}
```

<details><summary>Full program</summary>

```c title="remove_pattern.c"
#include <stdio.h>
#include <string.h>

/* Deletes the leftmost copy of the pattern p from the text s, again and
   again, until no copy is left; writes the final text into out and
   returns its length. out works as a stack of characters: every
   character of s is pushed, and when the top m characters spell p they
   are popped together. */
int remove_pattern(const char *s, const char *p,
                   char out[])
{
    int m = (int)strlen(p);
    int n = 0, i, j;
    for (i = 0; s[i] != '\0'; i++) {
        out[n++] = s[i];
        if (n < m)
            continue;
        for (j = 0; j < m; j++)
            if (out[n - m + j] != p[j])
                break;
        if (j == m)
            n -= m;
    }
    out[n] = '\0';
    return n;
}

int main(void)
{
    char out[100];
    remove_pattern("xccatatcaty", "cat", out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc1910-out" output-of="remove_pattern.c"
xy
```

<SeeLink src="verify/see/remove_pattern.c" output="lc1910-out" label="Step through this in See" />

### Trace on our example {#lc1910-trace}

Every push shows `out` and `n` after it, and for `n` of at least 3 it also says whether the top 3 characters spell `cat`.

The first three pushes build `x`, `xc` and `xcc`. After the third push there are 3 characters, and the top three, `xcc`, differ from `cat` at the first letter. After position 3 the stack is `xcca`, whose top three characters `cca` agree with `cat` at the first letter and differ at the second. After position 4 the stack is `xccat`, whose top three characters spell `cat`, so `n` goes from 5 to 2 and the stack is `xc`. This is the first deletion. Positions 5 and 6 push `a` and `t`, the stack is `xcat`, its top three characters spell `cat`, and `n` goes from 4 to 1. This copy was created by the first deletion, since the `c` came from the left of it and the `at` from the right. The brute force needed a fresh search to find it, and the stack found it in passing. Positions 7, 8 and 9 repeat the pattern with `c`, `a` and `t`, and `n` goes from 4 to 1 again. Position 10 pushes `y`, and the stack `xy` is the answer, with length 2.

<details><summary>Trace of the run</summary>

```text id="lc1910-trace" output-of="remove_pattern_trace.c"
s = "xccatatcaty", p = "cat", m = 3
i=0 push x: out="x" n=1, fewer than 3 characters, no check
i=1 push c: out="xc" n=2, fewer than 3 characters, no check
i=2 push c: out="xcc" n=3, top 3 are not "cat" (differ at j=0)
i=3 push a: out="xcca" n=4, top 3 are not "cat" (differ at j=1)
i=4 push t: out="xccat" n=5, top 3 spell "cat": pop them, out="xc" n=2
i=5 push a: out="xca" n=3, top 3 are not "cat" (differ at j=0)
i=6 push t: out="xcat" n=4, top 3 spell "cat": pop them, out="x" n=1
i=7 push c: out="xc" n=2, fewer than 3 characters, no check
i=8 push a: out="xca" n=3, top 3 are not "cat" (differ at j=0)
i=9 push t: out="xcat" n=4, top 3 spell "cat": pop them, out="x" n=1
i=10 push y: out="xy" n=2, fewer than 3 characters, no check
result "xy" length 2
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc1910-cost}

Each of the $n$ characters is pushed once. After a push at most $m$ comparisons are made, so the comparisons number at most $n \cdot m$. A pop is the single assignment `n -= m`, and at most $n / m$ pops can happen. The time is $O(n \cdot m)$ and the space is $O(n)$ for `out`. When $m$ is a few letters this is linear in $n$: for $n = 10^5$ and $m = 3$ it is at most 300000 comparisons.

Edge cases:

- `s` equal to `p` gives the empty text, and a `p` longer than `s` changes nothing, because `n` never reaches `m`.
- A pattern that does not occur leaves the text as it is.
- The cascade `aabb` with pattern `ab` becomes `ab` after one deletion and the empty text after the second. A single `strstr` pass would stop at `ab`.
- Overlapping copies: in `ababa` with pattern `aba` the leftmost copy is deleted, and the result is `ba`. Deleting the right copy would give `ab`.
- A one-letter pattern removes every occurrence of that letter, so `zzzz` with `z` gives the empty text.
- With `aaaaa` and `aa` the stack pops after the second and fourth letter, and one `a` remains.
- The empty text has no pushes and stays empty.

> [!NOTE] Interview corner
> **What to say aloud.** "The brute force uses `strstr` and `memmove` repeatedly and is quadratic. In a left-to-right scan the leftmost copy is the first one to be completed, so I keep the answer as a stack of characters. After each push I check whether the top $m$ characters spell the pattern, and if so I pop them all. A deletion can only create a copy that ends at the scan point, which the next pushes will catch. The time is $O(n \cdot m)$ and the space is $O(n)$."
>
> **Usual follow-ups.** To make each check $O(1)$, store with every stacked character how many letters of the pattern match up to it, so that a new character extends or restarts that count. To count the deletions, count the pops. If all copies should be removed in one pass without the cascade, a single `strstr` sweep is right and the stack is wrong, so ask which version is meant.
>
> **Classic mistakes.** Leaving out the `n < m` guard and reading before the start of `out`. Comparing against `s` and not `out`. Deleting with one `strstr` pass and missing the cascade. Building the result with `strcat` or `memmove` on every deletion, which is quadratic again. Forgetting `out[n] = '\0'` before returning.

<Quiz id="q5" />

## Two ways to use a stack on text {#two-uses}

Both problems scan a text once and let a stack remember what is not settled yet. In the bracket problem the stack holds the positions of `(` that may still find a `)`, and the decision to keep or drop a bracket is written down in `drop` and acted on at the end. In the pattern problem the stack is the output, and the decision to remove happens at once, as soon as the top of the stack spells the pattern. When you meet a new text problem, ask whether a character can be judged when it is read. If it can, push and pop the characters. If it needs something from the right, push positions and decide later.

As a last exercise, change `fix_brackets` so that it only counts the brackets that must go, using two counters and no stack, and check it on `a)b(c)d(e(f)g(`, where the answer is 3.
