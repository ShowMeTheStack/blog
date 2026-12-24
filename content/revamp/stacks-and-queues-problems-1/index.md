---
title: "Stacks and Queues 1: Matching Brackets with a Stack, Comparing Strings After Backspaces and More"
slug: "stacks-and-queues-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four easy problems where a stack, or two, hides inside the statement: matching brackets, comparing lines typed with a back key, knocking out equal neighbours and building a queue from two stacks."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 53
teaches: [lc20-valid-parentheses, lc844-backspace-string-compare, lc1047-remove-all-adjacent-duplicates-in-string, lc232-implement-queue-using-stacks]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues]
merged_from: []
---

A stack gives back the newest item first, and a queue gives back the oldest item first. The chapters on [stacks](/introduction-to-stacks), [queues](/introduction-to-queues) and [deques](/dsa-queues) built both structures from arrays and linked lists and showed that push, pop and the queue operations cost $O(1)$ each, with an occasional resize paying for itself over many operations. This chapter uses a stack on three problems where the stack is never mentioned in the statement, and then builds a queue out of two stacks. The problems are: do the brackets close properly, do two typed lines show the same text after the back key is applied, which word is left after equal neighbours are knocked out, and how to make a queue from two stacks.

## How to recognise this pattern {#recognise}

Several signs in a statement point to a stack.

- The newest unfinished thing must be finished first. Brackets, nested tags and a function call that waits for its callee all follow this rule. The [matching brackets](/introduction-to-stacks#balanced-brackets) section of the stack chapter is the model case.
- An undo or an erase removes the last thing that was added: a back key, an undo button, a delete of the previous character.
- Two equal or matching items next to each other cancel, and the cancellation can bring a new pair together. Whatever is now on top of the survivors meets the next arrival.
- The statement says "build X using only Y". Ask what Y does in constant time and which single operation of X is allowed to be slow for a moment. Problem 4 asks for this.

When the task needs the middle of the data or random positions, an array or a binary search fits better. When it asks for the k-th smallest item, sorting or a heap fits better.

## Do the brackets close properly? {#lc20}

Practise it on LeetCode: 20. Valid Parentheses.

The first problem gives a string made only of the six characters `(`, `)`, `[`, `]`, `{` and `}`. The string is proper when every bracket is closed by a bracket of its own kind and brackets are closed in the reverse order in which they were opened, so a pair never crosses another pair. The function returns 1 for a proper string and 0 otherwise, and the empty string is proper.

Our example has three strings. The string `{[()()]}` is proper. The string `([)]` is not proper, although each kind of bracket appears equally often, because the square pair starts inside the round pair and ends outside it. The string `(()` is not proper because one opener is never closed. The code accepts up to 100 characters.

### Brute force {#lc20-brute}

A direct method keeps deleting an adjacent pair `()`, `[]` or `{}` wherever one is found. The string is proper exactly when nothing remains at the end. For `{[()()]}` the deletions give `{[()]}`, then `{[]}`, then `{}`, then the empty string. Each deletion scans the string to find a pair and then shifts the rest of the characters left, so one deletion costs $O(n)$ for $n$ characters. A string of the form `((((....))))` needs $n/2$ deletions, so the total is $\Theta(n^2)$. For 10000 characters this is of the order of 100 million steps.

<details><summary>Brute force program</summary>

```c title="balanced_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* Brute force: keep deleting an adjacent pair () [] {} until none is left.
   The string is valid exactly when nothing remains. */
int balanced_brute(const char *s)
{
    char t[MAXN + 1];
    int n, i, changed = 1;
    strcpy(t, s);
    n = (int)strlen(t);
    while (changed) {
        changed = 0;
        for (i = 0; i + 1 < n; i++) {
            if ((t[i] == '(' && t[i + 1] == ')') ||
                (t[i] == '[' && t[i + 1] == ']') ||
                (t[i] == '{' && t[i + 1] == '}')) {
                memmove(t + i, t + i + 2,
                        (size_t)(n - i - 1));
                n -= 2;
                changed = 1;
                break;
            }
        }
    }
    return n == 0;
}

int main(void)
{
    printf("{[()()]} %s\n", balanced_brute("{[()()]}") ? "valid" : "invalid");
    printf("([)] %s\n", balanced_brute("([)]") ? "valid" : "invalid");
    printf("(() %s\n", balanced_brute("(()") ? "valid" : "invalid");
    return 0;
}
```

```text output-of="balanced_brute.c"
{[()()]} valid
([)] invalid
(() invalid
```

</details>

### The key observation {#lc20-idea}

A closing bracket can only match the bracket that was opened most recently and has not been closed yet. Counting how many brackets of each kind are open is therefore not enough: `([)]` has one of each, and the count never goes wrong, yet the square bracket closes while the round one is still the newest open bracket.

The newest open bracket is the top of a stack. The rule is: push every opener; on a closer, the top of the stack must be its partner, so pop it; if the stack is empty or the top is a different kind, the answer is no. At the end the stack must be empty, otherwise some opener was never closed. Saying the invariant aloud is the clearest way to explain it to an interviewer: after reading a prefix of the string, the stack holds exactly the openers that are still waiting for their closers, oldest at the bottom.

### The solution in C {#lc20-code}

The helper `opener` turns a closer into its partner opener. In `balanced`, the array `st` is the stack and `top` counts its items. An opener is pushed with `st[top++] = c`. For a closer the condition `top == 0 || st[--top] != opener(c)` does three things in one line: it fails when the stack is empty, it pops, and it compares the popped bracket with the wanted one. The short-circuit `||` guarantees that the pop happens only when the stack is not empty. The last line `return top == 0` rejects strings that leave openers behind. The full program, with the three example strings, is in the box below the code.

```c id="lc20-core"
#define MAXN 100

/* s holds only the characters ( ) [ ] { } and has at most MAXN of them.
   Returns 1 if every bracket is closed by its own kind, in the right
   order, and 0 otherwise. */
static char opener(char c)
{
    if (c == ')')
        return '(';
    if (c == ']')
        return '[';
    return '{';
}

int balanced(const char *s)
{
    char st[MAXN];
    int top = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == '(' || c == '[' || c == '{')
            st[top++] = c;
        else if (top == 0 || st[--top] != opener(c))
            return 0;
    }
    return top == 0;
}
```

<details><summary>Full program</summary>

```c title="balanced.c"
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* s holds only the characters ( ) [ ] { } and has at most MAXN of them.
   Returns 1 if every bracket is closed by its own kind, in the right
   order, and 0 otherwise. */
static char opener(char c)
{
    if (c == ')')
        return '(';
    if (c == ']')
        return '[';
    return '{';
}

int balanced(const char *s)
{
    char st[MAXN];
    int top = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == '(' || c == '[' || c == '{')
            st[top++] = c;
        else if (top == 0 || st[--top] != opener(c))
            return 0;
    }
    return top == 0;
}

int main(void)
{
    printf("{[()()]} %s\n", balanced("{[()()]}") ? "valid" : "invalid");
    printf("([)] %s\n", balanced("([)]") ? "valid" : "invalid");
    printf("(() %s\n", balanced("(()") ? "valid" : "invalid");
    return 0;
}
```

</details>

```text id="lc20-out" output-of="balanced.c"
{[()()]} valid
([)] invalid
(() invalid
```

### Trace on our example {#lc20-trace}

For `{[()()]}` the stack grows with each opener. After the first three characters it holds `{`, `[` and `(`, three items with `(` on top. The fourth character `)` pops `(` and the wanted opener `(` matches. The next `(` is pushed and the next `)` pops it again, so the stack is back to two items. The character `]` pops `[`, the character `}` pops `{`, and the stack is empty at the end, so the function returns 1.

For `([)]` the stack holds `(` and `[` when the third character `)` arrives. The top is `[`, but the wanted opener is `(`, so the function returns 0 at once. For `(()` both openers are pushed and the single `)` pops one of them. The loop ends with one item left, `top` is 1 and the function returns 0.

<details><summary>Trace of the run</summary>

```text id="lc20-trace" output-of="balanced_trace.c"
s = "{[()()]}"
i=0 c={ push  stack=[{] top=1
i=1 c=[ push  stack=[{[] top=2
i=2 c=( push  stack=[{[(] top=3
i=3 c=) pop (, wanted ( stack=[{[] top=2
i=4 c=( push  stack=[{[(] top=3
i=5 c=) pop (, wanted ( stack=[{[] top=2
i=6 c=] pop [, wanted [ stack=[{] top=1
i=7 c=} pop {, wanted { stack=[] top=0
end: top=0 -> return 1
s = "([)]"
i=0 c=( push  stack=[(] top=1
i=1 c=[ push  stack=[([] top=2
i=2 c=) pop [, wanted ( mismatch: return 0
s = "(()"
i=0 c=( push  stack=[(] top=1
i=1 c=( push  stack=[((] top=2
i=2 c=) pop (, wanted ( stack=[(] top=1
end: top=1 -> return 0
```

</details>

### Cost and edge cases {#lc20-cost}

Every character is handled once. An opener is pushed once and a closer pops at most once, so there are at most $2n$ stack operations of $O(1)$ each, and the time is $\Theta(n)$. The stack holds at most $n$ openers, so the extra space is $\Theta(n)$. For 10000 characters this is at most 20000 operations against about 100 million for the brute force.

Edge cases follow from the same loop.

- The empty string is proper: the loop does not run and `top == 0`.
- A single opener such as `(` is rejected by the final check, and a single closer such as `)` is rejected because the stack is empty.
- An odd length can never be proper, because every pair uses two characters.
- A string such as `))((` has equal counts of each kind but is rejected at the first character.
- Mixed kinds such as `(]` are rejected by the comparison with `opener`.

> [!NOTE] Interview corner
> **What to say aloud.** "Deleting adjacent pairs again and again works but costs $O(n^2)$. A closing bracket must match the most recent open bracket that is still open, which is last in, first out, so I use a stack. I push openers, and on a closer I pop and compare the kinds. The string is valid when no mismatch occurs and the stack is empty at the end. Time $O(n)$, space $O(n)$."
>
> **Usual follow-ups.** Letters mixed into the string, which are skipped. Only round brackets, where a single counter replaces the stack and the space becomes $O(1)$. The position of the first error, by keeping positions on the stack. The minimum number of brackets to add to make a string proper.
>
> **Classic mistakes.** Popping from an empty stack. Forgetting the final check, which accepts `(()`. Counting each kind of bracket separately, which accepts `([)]`.

<Quiz id="q1" />

## Same text after the back key {#lc844}

Practise it on LeetCode: 844. Backspace String Compare.

The second problem gives two typed lines made of lowercase letters and the character `#`, which is a back key. The back key erases the last character on the screen and does nothing when the screen is empty. After typing both lines, do the two screens show the same text? The function returns 1 or 0. Each line has at most 100 characters in the code.

Our example is `s = ab#cd##e` and `t = #a#ae`. Typing `s` gives a, b, then the back key erases b, then c, d, then two back keys erase d and c, then e, and the screen shows `ae`. In `t` the first back key meets an empty screen and does nothing; then a is typed and erased, and a and e are typed, so the screen also shows `ae`. The answer is yes.

### Brute force {#lc844-brute}

The direct method applies the back keys one at a time: find the first `#`, delete it together with the character before it (alone when it comes first), and repeat until no `#` is left. Then compare the two results. Each deletion scans for the `#` and shifts the rest of the line, which costs $O(n)$, and a line can contain about $n/2$ back keys, so the cost is $\Theta(n^2)$.

<details><summary>Brute force program</summary>

```c title="typed_same_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* Brute force: find the first '#' and delete it together with the character
   before it (alone when there is none). Repeat until no '#' is left. */
static void apply_backs(const char *s, char t[])
{
    int n, k;
    strcpy(t, s);
    n = (int)strlen(t);
    for (;;) {
        for (k = 0; k < n && t[k] != '#'; k++)
            ;
        if (k == n)
            break;
        if (k == 0) {
            memmove(t, t + 1, (size_t)n);
            n -= 1;
        } else {
            memmove(t + k - 1, t + k + 1,
                    (size_t)(n - k));
            n -= 2;
        }
    }
}

int same_text_brute(const char *s, const char *t)
{
    char a[MAXN + 1], b[MAXN + 1];
    apply_backs(s, a);
    apply_backs(t, b);
    return strcmp(a, b) == 0;
}

int main(void)
{
    printf("same: %s\n", same_text_brute("ab#cd##e", "#a#ae") ? "yes" : "no");
    return 0;
}
```

```text output-of="typed_same_brute.c"
same: yes
```

</details>

### The key observation {#lc844-idea}

A screen is changed in only two ways: a letter is added at the end and the back key removes the last letter. Adding at one end and removing from the same end is exactly push and pop, so the screen is a stack. To process a line, push every letter, and on `#` pop only when the stack is not empty. Do this for both lines and compare the two stacks from bottom to top, which means comparing the two resulting strings.

### The solution in C {#lc844-code}

The helper `typed` writes the screen into `out` and returns its length. The variable `top` is both the number of letters on the screen and the index where the next letter goes. A letter is stored with `out[top++] = s[i]`. A back key does `top--` only when `top > 0`, which is the empty-screen rule. The statement `out[top] = '\0'` ends the string so that `strcmp` can compare it. The function `same_text` builds both screens and compares them with `strcmp`.

```c id="lc844-core"
#define MAXN 100

/* '#' is the back key: it erases the last typed character, if there is one.
   Writes into out[] what is on the screen after typing s, and returns its length. */
static int typed(const char *s, char out[])
{
    int top = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] != '#')
            out[top++] = s[i];
        else if (top > 0)
            top--;
    }
    out[top] = '\0';
    return top;
}

int same_text(const char *s, const char *t)
{
    char a[MAXN + 1], b[MAXN + 1];
    typed(s, a);
    typed(t, b);
    return strcmp(a, b) == 0;
}
```

<details><summary>Full program</summary>

```c title="typed_same.c"
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* '#' is the back key: it erases the last typed character, if there is one.
   Writes into out[] what is on the screen after typing s, and returns its length. */
static int typed(const char *s, char out[])
{
    int top = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] != '#')
            out[top++] = s[i];
        else if (top > 0)
            top--;
    }
    out[top] = '\0';
    return top;
}

int same_text(const char *s, const char *t)
{
    char a[MAXN + 1], b[MAXN + 1];
    typed(s, a);
    typed(t, b);
    return strcmp(a, b) == 0;
}

int main(void)
{
    const char *s = "ab#cd##e", *t = "#a#ae";
    char a[MAXN + 1], b[MAXN + 1];
    typed(s, a);
    typed(t, b);
    printf("%s shows %s\n", s, a);
    printf("%s shows %s\n", t, b);
    printf("same: %s\n", same_text(s, t) ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc844-out" output-of="typed_same.c"
ab#cd##e shows ae
#a#ae shows ae
same: yes
```

<SeeLink src="verify/see/typed_same.c" output="lc844-out" label="Step through this in See" />

### Trace on our example {#lc844-trace}

For `ab#cd##e` the screen goes `a`, `ab`, then the back key leaves `a`, then `ac`, `acd`, then two back keys leave `ac` and `a`, and the last letter gives `ae`. For `#a#ae` the first back key finds an empty screen and changes nothing, `a` is typed and erased, and `a` and `e` give `ae`. The two screens are equal, so the function returns 1.

<details><summary>Trace of the run</summary>

```text id="lc844-trace" output-of="typed_same_trace.c"
typing ab#cd##e
i=0 c=a push screen="a" top=1
i=1 c=b push screen="ab" top=2
i=2 c=# pop  screen="a" top=1
i=3 c=c push screen="ac" top=2
i=4 c=d push screen="acd" top=3
i=5 c=# pop  screen="ac" top=2
i=6 c=# pop  screen="a" top=1
i=7 c=e push screen="ae" top=2
typing #a#ae
i=0 c=# back key on empty screen, nothing happens screen="" top=0
i=1 c=a push screen="a" top=1
i=2 c=# pop  screen="" top=0
i=3 c=a push screen="a" top=1
i=4 c=e push screen="ae" top=2
"ae" vs "ae": same
```

</details>

### Cost and edge cases {#lc844-cost}

Each line is read once, every character is pushed at most once and popped at most once, and `strcmp` reads each screen once, so the time is $\Theta(n + m)$ for lines of lengths $n$ and $m$. The two screens need $\Theta(n + m)$ space.

Edge cases:

- Two empty lines, or lines made only of `#`, give empty screens and are equal. The lines `#` and the empty line are the same.
- More back keys than letters, such as `aaa###` against the empty line, leave an empty screen.
- A back key that comes first changes nothing. The check `top > 0` is what prevents reading before the start of `out`.
- The lines `a#b` and `b#` look alike but show `b` and the empty screen, so they differ.
- A line without `#` is its own screen.

> [!NOTE] Interview corner
> **What to say aloud.** "Applying each back key by deleting two characters costs $O(n^2)$. The screen only grows and shrinks at its end, so it is a stack. I push letters, pop on `#` when the stack is not empty, build both screens and compare them. Time and space are $O(n + m)$."
>
> **Usual follow-ups.** Constant extra space: walk both lines from the right with a counter of pending back keys, skipping the characters they erase; the walk must go from the right because a letter at the left may still be erased by a back key that comes later. A clear key that empties the screen, which sets `top = 0`. Other editing keys such as an undo of the undo.
>
> **Classic mistakes.** Popping an empty screen. Forgetting to end `out` with `'\0'` before calling `strcmp`. In the constant-space version, answering "same" when only one of the two lines has been used up.

<Quiz id="q2" />

## Knock out equal neighbours {#lc1047}

Practise it on LeetCode: 1047. Remove All Adjacent Duplicates In String.

The third problem gives a word of lowercase letters. Whenever two equal letters stand side by side, both are removed. Removing them may bring two other equal letters together, and those are removed too. This continues until no two equal neighbours are left, and the function returns the word that remains, which may be empty. The result does not depend on which pair is removed first. The code accepts up to 100 letters.

Our example is `mississippi`, with eleven letters. The pair `ss` goes, then the `ii` that met, then the other `ss`, then `pp`, then the last `ii`, and only `m` is left. A smaller case is `abba`: `bb` goes, then `aa` meet and go, and nothing remains. The word `abab` has no equal neighbours and stays as it is.

### Brute force {#lc1047-brute}

The direct method scans from the left for two equal letters side by side, cuts both out with a shift, and scans again from the start, until a full scan finds nothing. On `mississippi` this takes 5 rounds that each remove one pair, and the program prints the word after every round. A round scans up to $n$ letters and shifts up to $n$, and a word such as `abccba` needs about $n/2$ rounds, so the cost is $\Theta(n^2)$, about 100 million steps for 10000 letters. This has the same shape as the brute force of problem 1: it removes matching pairs and starts again after every removal.

<details><summary>Brute force program</summary>

```c title="collapse_pairs_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* Brute force: scan from the left for 2 equal letters side
   by side, cut both out with memmove, and scan again from
   the start, until a full scan finds nothing. */
int collapse_pairs_brute(const char *s, char out[])
{
    int n, i, found = 1;

    strcpy(out, s);
    n = (int)strlen(out);
    while (found) {
        found = 0;
        for (i = 0; i + 1 < n; i++) {
            if (out[i] == out[i + 1]) {
                memmove(out + i, out + i + 2,
                        (size_t)(n - i - 1));
                n -= 2;
                found = 1;
                break;
            }
        }
    }
    return n;
}

int main(void)
{
    char out[MAXN + 1];
    int n = collapse_pairs_brute("mississippi", out);

    printf("mississippi -> \"%s\", length %d\n", out, n);
    return 0;
}
```

```text output-of="collapse_pairs_brute.c"
mississippi -> "m", length 1
```

</details>

### The key observation {#lc1047-idea}

After the pairs before position $i$ have gone, the only letter that `s[i]` can meet is the last surviving letter, the top of the survivors. So the survivors go on a stack. If the top equals `s[i]`, both vanish and the top is popped. Otherwise `s[i]` survives and is pushed. Every letter is pushed at most once and popped at most once, and the stack read from bottom to top is the answer.

The point that makes this correct is that a pop can expose an older letter, and the next letter is compared with that one. This is exactly what the brute force means by a new pair. In problem 2 the back key did the popping; here a letter pops when it equals the top.

### The solution in C {#lc1047-code}

The function writes the survivors straight into `out`, which doubles as the stack, and `top` is the number of survivors. The test `top > 0 && out[top - 1] == s[i]` compares the incoming letter with the top, and the condition `top > 0` stops the code from reading before the start of `out` when the stack is empty. The final `out[top] = '\0'` ends the string, and the function returns `top`, the length of the answer.

```c title="collapse_pairs.c"
#include <stdio.h>

#define MAXN 100

/* Removes every 2 equal letters standing side by side,
   again and again, until no such pair is left. The
   letters that survive go into out as a C string;
   returns how many there are. */
int collapse_pairs(const char *s, char out[])
{
    int top = 0, i;

    for (i = 0; s[i] != '\0'; i++) {
        if (top > 0 && out[top - 1] == s[i])
            top--;
        else
            out[top++] = s[i];
    }
    out[top] = '\0';
    return top;
}

int main(void)
{
    char out[MAXN + 1];
    int n = collapse_pairs("mississippi", out);

    printf("mississippi -> \"%s\", length %d\n", out, n);
    return 0;
}
```

```text id="lc1047-out" output-of="collapse_pairs.c"
mississippi -> "m", length 1
```

<SeeLink src="verify/see/collapse_pairs.c" output="lc1047-out" label="Step through this in See" />

### Trace on our example {#lc1047-trace}

The word is read from left to right and the stack grows and shrinks. The letters `m`, `i` and `s` are pushed, so the stack holds `mis`. The second `s` equals the top, so the top is popped and the stack is `mi`. The next letter `i` equals the new top, which is the `i` that was exposed by the first pop, so it is popped as well and the stack is `m`. This is the pair that the brute force found in its second round. The following `s` is pushed and the next `s` removes it, then `i` and `p` are pushed, the second `p` pops `p` and the last `i` pops `i`. The stack is `m` at the end and the length is 1.

<details><summary>Trace of the run</summary>

```text id="lc1047-trace" output-of="collapse_pairs_trace.c"
s = "mississippi"
i=0 c=m push out="m" top=1
i=1 c=i push out="mi" top=2
i=2 c=s push out="mis" top=3
i=3 c=s equals the top s: pop  out="mi" top=2
i=4 c=i equals the top i: pop  out="m" top=1
i=5 c=s push out="ms" top=2
i=6 c=s equals the top s: pop  out="m" top=1
i=7 c=i push out="mi" top=2
i=8 c=p push out="mip" top=3
i=9 c=p equals the top p: pop  out="mi" top=2
i=10 c=i equals the top i: pop  out="m" top=1
end: out="m" length 1
brute force rounds on "mississippi":
  round 1: ss at 2 and 3 goes -> "miissippi"
  round 2: ii at 1 and 2 goes -> "mssippi"
  round 3: ss at 1 and 2 goes -> "mippi"
  round 4: pp at 2 and 3 goes -> "mii"
  round 5: ii at 1 and 2 goes -> "m"
  no pair left after 5 rounds
```

</details>

### Cost and edge cases {#lc1047-cost}

Each letter is pushed at most once and popped at most once, so there are at most $2n$ operations of $O(1)$ each and the time is $\Theta(n)$. On our word there are 6 pushes and 5 pops, 11 operations for 11 letters, against 5 rounds of scanning and shifting for the brute force. The stack holds at most $n$ letters and is also the answer, so no space is used beyond the output. For 10000 letters the bound is 20000 operations against about 100 million.

Edge cases:

- The empty word stays empty and a single letter stays.
- Two equal letters vanish. Three equal letters leave one, because pairs are removed and not runs: `aaa` becomes `a`. Four equal letters leave none and five leave one.
- Nested pairs collapse from the inside: `abba` and `abccba` both become empty.
- A word with no equal neighbours, such as `abab`, is returned unchanged.
- A nested block followed by other letters, such as `abcddcbaxy`, leaves `xy`.

> [!NOTE] Interview corner
> **What to say aloud.** "Removing a pair can create a new pair with the letter just before it, so the letter to compare with is always the newest survivor. That is a stack: push when different, pop when equal to the top. Every letter is pushed and popped at most once, so the time is $O(n)$, and the stack is the answer."
>
> **Usual follow-ups.** Removing runs of $k$ equal letters instead of pairs: push the letter with a count and pop the run when the count reaches $k$. Only the length of the result, which is `top`. Doing it in place by writing the survivors into `s` itself with the same index. Why the result is the same whatever pair goes first: the stack process is deterministic, and it gives the final word directly.
>
> **Classic mistakes.** Comparing `s[i]` with `s[i - 1]` instead of the top of the survivors, which misses pairs that a removal creates: on `mississippi` this removes the first `ss` and then never sees the `ii`. Restarting the scan after every removal. Forgetting the `'\0'` at the end. Popping without checking `top > 0`.

<Quiz id="q3" />

## A queue made of two stacks {#lc232}

Practise it on LeetCode: 232. Implement Queue using Stacks.

The fourth problem is a design problem. Build a first-in, first-out queue with `push` (add at the back), `pop` (remove and return the front), `peek` (return the front) and `empty`. The only storage allowed is two stacks, each an array with a counter that is used only at its top. The calls `pop` and `peek` are made only on a non-empty queue. The code holds at most 100 values.

Our example is the sequence: push 1, push 2, push 3, peek (answer 1), push 4, pop (1), pop (2), push 5, pop (3), pop (4), pop (5), empty (yes). The answers 1, 2, 3, 4, 5 come out in the order of arrival.

### Brute force {#lc232-brute}

The obvious version stores the values in one plain array. `push` appends, and `pop` takes `a[0]` and shifts every remaining value one place to the left. When $n$ values are pushed and then popped, the pops shift $(n-1) + (n-2) + \dots + 1 = n(n-1)/2$ values, so the cost is $\Theta(n^2)$. For $n = 10000$ this is about 50 million moves.

<details><summary>Brute force program</summary>

```c title="two_stack_queue_brute.c"
#include <stdio.h>
#include <string.h>

#define CAP 100

/* Brute force: a plain array; pop takes a[0] and shifts everything left. */
typedef struct {
    int a[CAP];
    int n;
} BQueue;

void bq_init(BQueue *q)
{
    q->n = 0;
}

void bq_push(BQueue *q, int x)
{
    q->a[q->n++] = x;
}

int bq_peek(BQueue *q)
{
    return q->a[0];
}

int bq_pop(BQueue *q)
{
    int x = q->a[0];
    memmove(q->a, q->a + 1,
            sizeof(int) * (size_t)(q->n - 1));
    q->n--;
    return x;
}

int bq_empty(const BQueue *q)
{
    return q->n == 0;
}

int main(void)
{
    BQueue q;
    bq_init(&q);
    bq_push(&q, 1);
    bq_push(&q, 2);
    bq_push(&q, 3);
    printf("peek %d\n", bq_peek(&q));
    bq_push(&q, 4);
    printf("pop %d\n", bq_pop(&q));
    printf("pop %d\n", bq_pop(&q));
    bq_push(&q, 5);
    printf("pop %d\n", bq_pop(&q));
    printf("pop %d\n", bq_pop(&q));
    printf("pop %d\n", bq_pop(&q));
    printf("empty %d\n", bq_empty(&q));
    return 0;
}
```

```text output-of="two_stack_queue_brute.c"
peek 1
pop 1
pop 2
pop 3
pop 4
pop 5
empty 1
```

</details>

### The key observation {#lc232-idea}

A stack gives back the newest value first, and the queue needs the oldest. Pouring one stack into another reverses the order: the value that was at the bottom of the first stack ends on top of the second. So the design is one stack `in` that receives every push, and one stack `out` that answers every `pop` and `peek`. When `out` is empty and the front is needed, all of `in` is poured into `out` once. After the pour the oldest value is on top of `out`.

The rule that makes the order right is to pour only when `out` is empty. If `out` still holds older values, they must leave first, and pouring on top of them would put newer values above older ones.

### The solution in C {#lc232-code}

The key part of the code is the test for emptiness, shown above: the queue is empty only when both stacks are empty, because values may be waiting in either. The rest is in the full program. The function `q_push` stores `x` with `in[nin++] = x`. The helper `refill` does nothing unless `nout == 0`, and in that case moves values from `in` to `out` with `out[nout++] = in[--nin]` until `in` is empty. The functions `q_peek` and `q_pop` call `refill` first and then read or remove the top of `out`. Because `peek` also pours, it can change which stack holds the values, but never their order.

```c id="lc232-core"
int q_empty(const Queue *q)
{
    return q->nin == 0 && q->nout == 0;
}
```

<details><summary>Full program</summary>

```c title="two_stack_queue.c"
#include <stdio.h>

#define CAP 100

/* A queue built from two stacks. New values go onto the "in" stack.
   Values come out of the "out" stack. When "out" is empty, everything
   from "in" is moved over, which reverses the order once. */
typedef struct {
    int in[CAP];
    int nin;
    int out[CAP];
    int nout;
} Queue;

void q_init(Queue *q)
{
    q->nin = 0;
    q->nout = 0;
}

void q_push(Queue *q, int x)
{
    q->in[q->nin++] = x;
}

static void refill(Queue *q)
{
    if (q->nout == 0)
        while (q->nin > 0)
            q->out[q->nout++] = q->in[--q->nin];
}

/* q_peek and q_pop need a non-empty queue */
int q_peek(Queue *q)
{
    refill(q);
    return q->out[q->nout - 1];
}

int q_pop(Queue *q)
{
    refill(q);
    return q->out[--q->nout];
}

int q_empty(const Queue *q)
{
    return q->nin == 0 && q->nout == 0;
}

int main(void)
{
    Queue q;
    q_init(&q);
    q_push(&q, 1);
    q_push(&q, 2);
    q_push(&q, 3);
    printf("peek %d\n", q_peek(&q));
    q_push(&q, 4);
    printf("pop %d\n", q_pop(&q));
    printf("pop %d\n", q_pop(&q));
    q_push(&q, 5);
    printf("pop %d\n", q_pop(&q));
    printf("pop %d\n", q_pop(&q));
    printf("pop %d\n", q_pop(&q));
    printf("empty %d\n", q_empty(&q));
    return 0;
}
```

</details>

```text id="lc232-out" output-of="two_stack_queue.c"
peek 1
pop 1
pop 2
pop 3
pop 4
pop 5
empty 1
```

<SeeLink src="verify/see/two_stack_queue.c" output="lc232-out" label="Step through this in See" />

### Trace on our example {#lc232-trace}

The first three pushes put 1, 2, 3 on `in`. The `peek` finds `out` empty and pours: 3 values move and `out` holds 3, 2, 1 with 1 on top, which is the answer. The push of 4 goes on `in`. The pops give 1 and then 2 from `out`, and `out` is left with 3. After the push of 5, `in` holds 4 and 5. The pop gives 3, which empties `out`. The next pop finds `out` empty and pours the 2 values of `in`, so `out` holds 5 and 4 with 4 on top, and it returns 4. The last pop returns 5 and both stacks are empty.

<details><summary>Trace of the run</summary>

```text id="lc232-trace" output-of="two_stack_queue_trace.c"
start    in=[] out=[] nin=0 nout=0
push 1   in=[1] out=[] nin=1 nout=0
push 2   in=[1 2] out=[] nin=2 nout=0
push 3   in=[1 2 3] out=[] nin=3 nout=0
peek=1   in=[] out=[3 2 1] nin=0 nout=3  (moved 3 values from in to out)
push 4   in=[4] out=[3 2 1] nin=1 nout=3
pop=1    in=[4] out=[3 2] nin=1 nout=2
pop=2    in=[4] out=[3] nin=1 nout=1
push 5   in=[4 5] out=[3] nin=2 nout=1
pop=3    in=[4 5] out=[] nin=2 nout=0
pop=4    in=[] out=[5] nin=0 nout=1  (moved 2 values from in to out)
pop=5    in=[] out=[] nin=0 nout=0
```

</details>

### Cost and edge cases {#lc232-cost}

A value takes part in at most four stack operations in its life: it is pushed onto `in`, popped from `in` during a pour, pushed onto `out`, and popped from `out`. So $n$ values cost at most $4n$ stack operations in total, and each queue operation costs $O(1)$ amortised. A single `pop` that triggers a pour costs $O(n)$, but this can only happen after those $n$ values were pushed, and each value is poured only once. In our run there are two pours, of 3 and 2 values, and every one of the 5 values is moved exactly once. The space is $\Theta(n)$.

Edge cases:

- A queue with one value: the push puts it on `in`, and the pop pours and returns it.
- Pushing and popping alternately never moves more than one value at a time.
- The test `empty` must look at both stacks. A queue whose values are all on `in` is not empty, and a queue whose values are all on `out` is not empty either.
- Several `peek` calls in a row return the same value and pour only the first time.
- Duplicate values need no special care, because the order of arrival is kept by the position in the stacks.

> [!NOTE] Interview corner
> **What to say aloud.** "A queue gives the oldest value first and a stack gives the newest. Pouring a stack into another reverses it, so I use two stacks. Pushes go to `in`. For `pop` and `peek`, if `out` is empty I pour all of `in` into `out`, then use the top of `out`. I pour only when `out` is empty. Each value moves once, so every operation is $O(1)$ amortised."
>
> **Usual follow-ups.** Prove the bound: at most four operations per value. Make `push` the expensive operation and `pop` cheap instead, by pouring on every push. Whether `peek` changes the queue: it may pour, and the order stays. The mirror problem of building a stack from queues.
>
> **Classic mistakes.** Pouring on every `pop`, which breaks the order. Writing `empty` so that it looks only at `out`. Forgetting that `peek` also needs the pour.

<Quiz id="q4" />

## The newest open thing goes first {#shapes}

The first three problems hide the same idea. Brackets, the back key and equal neighbours all ask for the newest unfinished item to be handled first, so a stack of survivors replaces repeated rescanning, and each of them drops from $\Theta(n^2)$ to $\Theta(n)$ because every item is pushed and popped at most once. In the brackets, a closer pops its opener and the stack must be empty at the end. In the back key problem, a back key pops. In the neighbours problem, a letter pops when it equals the top.

The fourth problem turns the relation around: with two stacks, one pouring step reverses the order and gives a queue whose operations cost $O(1)$ amortised.

As a last exercise, change problem 3 so that three equal neighbours are removed instead of two. Keep a count beside each stack item and pop an item when its count reaches three, then run it on `mississippi` and on `aaabbbaaa`.

<Quiz id="q5" />
