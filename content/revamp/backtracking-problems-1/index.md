---
title: "Backtracking 1: Case Variants and All Subsets"
slug: "backtracking-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two backtracking problems solved with choose, explore and unchoose: listing every upper and lower case variant of a string, and listing every selection that can be made from a list of numbers."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 152
teaches: [lc784-letter-case-permutation, lc78-subsets]
mentions: [subsets-permutations-generation]
prerequisites: [backtracking]
merged_from: []
---

Backtracking builds one answer through a series of decisions. A function makes a choice, explores everything that can follow from it, and then undoes the choice so that the next option starts from the same state. The chapter on [backtracking](/backtracking#choose-explore-unchoose) called this the choose, explore, unchoose shape and showed that the calls form a tree with one level per decision. This chapter applies that shape to two problems whose answer is a list of strings or a list of selections: every way to write the letters of a string in lower or upper case, and every selection that can be made from a list of numbers.

## How to recognise this pattern {#recognise}

A problem statement points to backtracking when several of these signs appear together.

- The task says "list all", "generate every" or "return all possible" arrangements, variants or selections, and the order of the answer does not matter.
- The input is small, for example a string of at most 12 characters or a list of at most 10 numbers. A small bound is a sign that the answer itself is exponentially large, so no algorithm can be fast on large inputs.
- Every position or element offers a small fixed set of options, such as two cases for a letter or take or skip for a number.
- There is no repeated work to remember. The sub-problems that arise are all different.

Several tasks look similar but belong elsewhere. A question that asks only how many ways exist, with a large input, is usually answered by counting with dynamic programming instead of listing. A question that asks for the best or the shortest answer needs a search with a bound or dynamic programming. A question with a single answer rarely needs the whole tree.

The two problems below are the plainest cases. In each of them the choices at one position do not change which choices are available later, so the tree of decisions is easy to draw.

## Every case variant of a string {#lc784}

Practise it on LeetCode: 784. Letter Case Permutation.

A string `s` consists of letters and digits and has at most 12 characters. Each letter may be written in lower case or in upper case, and digits stay as they are. List every different string that can be produced by choosing the case of each letter. The strings may come in any order.

Our example is `m4k`. It has two letters and one digit, so the answer holds the 4 strings `m4k`, `m4K`, `M4k` and `M4K`.

### Brute force {#lc784-brute}

Let $m$ be the number of letters in the string and $n$ its length. Each letter has two forms, so there are $2^m$ results. For the example, $m = 2$ and $2^2 = 4$.

The first idea that comes to mind is to give every character two forms, digits included, and to build all $2^n$ strings. A digit has no upper case, so both forms are the same character and many of the strings are equal. For `m4k` this makes 8 strings of which only 4 are different. For `a1b2c3d4e5f6` it makes 4096 strings of which only 64 are different, and removing the repeats costs more work than building the strings did.

A correct brute force counts a number `mask` from 0 to $2^m - 1$. The bits of `mask` describe one result, read from the leftmost letter to the rightmost: a 1 means upper case and a 0 means lower case. For each mask the program walks over the string once and builds the matching result. This produces $2^m$ strings of $n$ characters each, so the time is $\Theta(n \cdot 2^m)$. The method is correct, but it needs bit operations, and the number of letters must fit in the bits of an unsigned integer.

<details><summary>Brute force program</summary>

```c title="letter_cases_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXLEN 16

/* Same task: with m letters, every number mask from 0 to 2^m - 1 is
   one result; the leftmost letter is the top bit, a 1 means upper case. */
int letter_cases_brute(const char *s, char dest[][MAXLEN])
{
    int len = (int)strlen(s), m = 0, i, j, k;
    unsigned mask;
    for (i = 0; i < len; i++)
        if ((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z'))
            m++;
    for (mask = 0; mask < (1u << m); mask++) {
        j = 0;
        for (i = 0; i < len; i++) {
            if ((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z')) {
                k = (int)((mask >> (m - 1 - j)) & 1);
                dest[mask][i] = k ? (s[i] >= 'a' ? s[i] - 'a' + 'A' : s[i])
                                  : (s[i] >= 'a' ? s[i] : s[i] - 'A' + 'a');
                j++;
            } else
                dest[mask][i] = s[i];
        }
        dest[mask][len] = '\0';
    }
    return 1 << m;
}

int main(void)
{
    static char res[16][MAXLEN];
    int k, i;
    k = letter_cases_brute("m4k", res);
    for (i = 0; i < k; i++)
        printf("%s\n", res[i]);
    printf("%d strings\n", k);
    return 0;
}
```

```text output-of="letter_cases_brute.c"
m4k
m4K
M4k
M4K
4 strings
```

</details>

### The key observation {#lc784-idea}

Every position of the string is a decision. A digit offers one choice and a letter offers two, so the tree of decisions branches into two only at letters. Walk the positions from left to right. At a letter, write the lower case form and continue with the next position, then write the upper case form and continue again, and finally put the original letter back. At a digit, simply continue. When the walk has passed the last position, the buffer holds one complete answer.

This is the take or skip tree from the backtracking chapter in which the two options at a letter are lower and upper instead of take and skip.

### The solution in C {#lc784-code}

The solution keeps one buffer `buf` that holds the string being decided. Three small helpers deal with characters. `is_letter` tells letters from digits, and `lower_of` and `upper_of` return the lower or upper case form of a letter, or the character itself when it is not a letter. They avoid tricks such as flipping a bit, which would change a digit into a different character.

The function `walk(i)` assumes that every position before `i` is decided. It has three parts. If `buf[i]` is the terminating zero, every position is decided, so the buffer is copied into the next free row of the result table. If the character is not a letter, the only choice is to move on to `walk(i + 1)`. Otherwise the function saves the letter in `orig`, writes the lower case form, explores, writes the upper case form, explores again and finally restores `orig`. The restoring step is the unchoose of the pattern. In this particular problem the answers would be the same without it, because both forms are computed from whatever case the buffer holds, but leaving the buffer as the call found it is the habit that keeps backtracking code correct when the choices are less symmetric.

The wrapper, which is the function a caller uses, copies the input into `buf`, sets the result table and the counter and starts the walk at the first position.

```c id="lc784-core"
/* Stores every case variant of s in dest (lower case first at each
   letter, left to right) and returns how many there are. s has at
   most MAXLEN - 1 characters. */
int letter_cases(const char *s, char dest[][MAXLEN])
{
    strcpy(buf, s);
    out = dest;
    count = 0;
    walk(0);
    return count;
}
```

<details><summary>Full program</summary>

```c title="letter_cases.c"
#include <stdio.h>
#include <string.h>

#define MAXLEN 16

/* the string being decided, position by position */
char buf[MAXLEN];
/* where the finished strings are stored */
char (*out)[MAXLEN];
int count;

int is_letter(char c)
{
    return (c >= 'a' && c <= 'z')
        || (c >= 'A' && c <= 'Z');
}

char lower_of(char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 'a';
    return c;
}

char upper_of(char c)
{
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 'A';
    return c;
}

void walk(int i)           /* 0..i-1 are decided */
{
    char orig;
    if (buf[i] == '\0') {      /* a result */
        strcpy(out[count++], buf);
        return;
    }
    if (!is_letter(buf[i])) {  /* one choice */
        walk(i + 1);
        return;
    }
    orig = buf[i];
    buf[i] = lower_of(orig);   /* choose lower */
    walk(i + 1);               /* explore */
    buf[i] = upper_of(orig);   /* choose upper */
    walk(i + 1);               /* explore */
    buf[i] = orig;             /* unchoose */
}

/* Stores every case variant of s in dest (lower case first at each
   letter, left to right) and returns how many there are. s has at
   most MAXLEN - 1 characters. */
int letter_cases(const char *s, char dest[][MAXLEN])
{
    strcpy(buf, s);
    out = dest;
    count = 0;
    walk(0);
    return count;
}

int main(void)
{
    static char res[16][MAXLEN];
    int k, i;
    k = letter_cases("m4k", res);
    for (i = 0; i < k; i++)
        printf("%s\n", res[i]);
    printf("%d strings\n", k);
    return 0;
}
```

</details>

```text id="lc784-out" output-of="letter_cases.c"
m4k
m4K
M4k
M4K
4 strings
```

<SeeLink src="verify/see/letter_cases.c" output="lc784-out" label="Step through this in See" />

### Trace on our example {#lc784-trace}

The trace below lists the calls of `walk` in the order in which they start. The first call is `walk(0)`. The letter `m` is lower case already, so the lower case choice is written first and the second call, `walk(1)`, begins. Its position holds the digit `4`, so it has one choice and starts the third call, `walk(2)`. This call handles the letter `k`: it chooses lower case and starts the fourth call, `walk(3)`. The position of the fourth call is the terminating zero, so it records the first result, `m4k`, and returns. The third call now chooses upper case `K`, and the fifth call records the second result, `m4K`. The third call restores `k` and returns, and the second call returns with it.

Control is back in the first call, which now chooses upper case `M`. The sixth to the ninth call repeat the same story under the new first letter and record `M4k` and `M4K` as the third and fourth results. After the last call returns, the first call restores `m`, and the run ends with 4 strings after 9 calls.

The calls form a tree with one call at the first position, two at the second, two at the third and four after the last character. The tree doubles at each letter and keeps its width at a digit, which is why the digit in the middle of `m4k` adds one call per branch and no more.

<details><summary>Trace of the run</summary>

```text id="lc784-trace" output-of="letter_cases_trace.c"
call 1: walk(0) buf = m4k
        choose lower 'm', orig = 'm'
call 2:   walk(1) buf = m4k
          '4' is not a letter, one choice
call 3:     walk(2) buf = m4k
            choose lower 'k', orig = 'k'
call 4:       walk(3) buf = m4k
              result 1: m4k
            choose upper 'K'
call 5:       walk(3) buf = m4K
              result 2: m4K
            unchoose, buf[2] = 'k'
        choose upper 'M'
call 6:   walk(1) buf = M4k
          '4' is not a letter, one choice
call 7:     walk(2) buf = M4k
            choose lower 'k', orig = 'k'
call 8:       walk(3) buf = M4k
              result 3: M4k
            choose upper 'K'
call 9:       walk(3) buf = M4K
              result 4: M4K
            unchoose, buf[2] = 'k'
        unchoose, buf[0] = 'm'
4 strings, 9 calls
```

</details>

### Cost and edge cases {#lc784-cost}

The tree has at most $n + 1$ levels and at most $2^m$ leaves, so the number of calls is at most $(n + 1) \cdot 2^m$. Each leaf copies a string of at most $n$ characters. The total time is therefore $O(n \cdot 2^m)$, the same order as the brute force, and no method can do better because the output alone holds $2^m$ strings of $n$ characters. The recursion removes the bit tricks and the limit on the number of letters, but it does not change the order of the cost.

The extra space, apart from the result table, is the buffer of $n$ characters and a recursion depth of $n + 1$ calls. The result table needs $2^m$ rows of 16 characters, which for the largest allowed input of 12 letters is 4096 rows.

These edge cases are worth checking.

- The empty string has no decisions, so the answer holds one string, the empty string.
- A string without letters, such as `2024`, also gives 1 string, the input itself.
- A single letter gives 2 strings. The input case does not matter: `q` and `Q` both give `q` followed by `Q`.
- A letter already in upper case still has two forms, so `Ab` gives 4 strings: `ab`, `aB`, `Ab` and `AB`.
- Duplicates cannot arise, because the two forms of a letter always differ.
- With 12 letters, such as `abcdefghijkl`, the answer holds 4096 strings. The buffer holds 15 characters at most, which leaves room for the terminating zero in a row of 16.

> [!NOTE] Interview corner
> **What to say aloud.** "Every position is a decision. A digit has one option and a letter has two, so the tree branches only at letters. I walk the string from left to right with one buffer, write lower, recurse, write upper, recurse, and restore the letter. At the end of the string I copy the buffer into the answer. The output has $2^m$ strings, so $O(n \cdot 2^m)$ time is optimal."
>
> **Usual follow-ups.** Do it without recursion: start with a list holding the input and, for each letter position, double the list by adding the other case. Do it with bit masks, as in the brute force. Return the strings in sorted order, remembering that upper case letters sort before lower case ones in ASCII. Only count the strings, which is $2^m$ with no listing. Handle letters outside ASCII, where arithmetic on character codes no longer works.
>
> **Classic mistakes.** Flipping the case with one bit operation on every character, which turns digits into other characters. Forgetting to restore the buffer when the same buffer serves both branches. Storing a pointer to the buffer in the answer instead of a copy, so that all results show the last string. Forgetting the terminating zero in the copy. Assuming the input is in lower case.

<Quiz id="q1" />

<Quiz id="q2" />

## Every selection from a list {#lc78}

Practise it on LeetCode: 78. Subsets.

A list `a` holds $n$ different whole numbers, with $n$ at most 10. List every selection that can be made from it: every subset, including the empty selection and the full list. Inside a selection the numbers keep their order from the list. The selections may come in any order.

Our example is the list 2, 5, 9. It has $n = 3$ numbers and the answer holds 8 selections: the empty one, three with one number, three with two numbers and one with all three.

### Brute force {#lc78-brute}

Each of the $n$ numbers is either in a selection or out of it, so there are $2^n$ selections. For the example, $2^3 = 8$.

The brute force counts a number `mask` from 0 to $2^n - 1$ and reads its bits. If bit $j$ is set, `a[j]` belongs to the selection. For the list 2, 5, 9 the masks 0 to 7 give the empty selection, then 2, then 5, then 2 and 5, then 9, then 2 and 9, then 5 and 9 and finally all three. Every mask needs a pass over $n$ bits, so the time is $\Theta(n \cdot 2^n)$.

This cost cannot be improved, because the answer is that large. Every number is in half of the selections, so the selections together hold $n \cdot 2^{n-1}$ numbers, which is 12 for our list. The brute force is limited by the width of the integer that holds the mask, and it is hard to extend when later problems add rules that should stop a branch early.

<details><summary>Brute force program</summary>

```c title="subsets_all_brute.c"
#include <stdio.h>

#define MAXN 10

/* Same task: every number mask from 0 to 2^n - 1 is one selection,
   bit j set means a[j] is in it. */
int all_subsets_brute(const int a[], int n,
                      int dest[][MAXN], int destlen[])
{
    unsigned mask;
    int j, k;
    for (mask = 0; mask < (1u << n); mask++) {
        k = 0;
        for (j = 0; j < n; j++)
            if ((mask >> j) & 1)
                dest[mask][k++] = a[j];
        destlen[mask] = k;
    }
    return 1 << n;
}

int main(void)
{
    static int res[1 << MAXN][MAXN], rlen[1 << MAXN];
    int a[] = {2, 5, 9};
    int k, i, j;
    k = all_subsets_brute(a, 3, res, rlen);
    for (i = 0; i < k; i++) {
        printf("[");
        for (j = 0; j < rlen[i]; j++)
            printf(j ? " %d" : "%d", res[i][j]);
        printf("]\n");
    }
    printf("%d selections\n", k);
    return 0;
}
```

```text output-of="subsets_all_brute.c"
[]
[2]
[5]
[2 5]
[9]
[2 9]
[5 9]
[2 5 9]
8 selections
```

</details>

### The key observation {#lc78-idea}

Instead of deciding take or skip for every number and reading the answers off the leaves, let every node of the call tree be an answer. At a node the function already holds a selection, so it stores that selection. Then it extends the selection by one more number, but only by a number that comes later in the list than the last one taken. A start index remembers where the later numbers begin.

The later-only rule is what prevents repeats. A selection such as 2, 9 can only be built in one order, the order of the list, so it appears once. The take or skip tree needs $2^{n+1} - 1$ calls and only its leaves are answers. The start index tree has exactly $2^n$ nodes, one for every selection, which is exactly the number of answers.

### The solution in C {#lc78-code}

The program keeps one array `pick` with the selection built so far and a length `len`. The function `grow(start)` does two things. First it stores the current selection into the next row of the result table. This also stores the empty selection, because the first call starts with `len` equal to zero. Then it loops `i` from `start` to the end of the list. For each `i` it appends `vals[i]` to the selection, calls `grow(i + 1)` so that later numbers only come from beyond `i`, and removes the number again with `len--`.

The wrapper saves the input and the result table in the global variables that `grow` uses, starts with an empty selection and returns the number of stored selections.

```c id="lc78-core"
/* Stores every selection of a[0..n-1] (different values, n <= MAXN),
   elements in list order, and returns how many: 2^n. */
int all_subsets(const int a[], int n,
                int dest[][MAXN], int destlen[])
{
    vals = a, total = n, len = 0;
    sel = dest, sellen = destlen, nsel = 0;
    grow(0);
    return nsel;
}
```

<details><summary>Full program</summary>

```c title="subsets_all.c"
#include <stdio.h>

#define MAXN 10

const int *vals;               /* the input list */
int total;                     /* its length */
/* the selection built so far */
int pick[MAXN], len;
/* finished selections, one row each */
int (*sel)[MAXN];
int *sellen;
int nsel;

void grow(int start)       /* next from start on */
{
    int i, j;
    for (j = 0; j < len; j++)  /* store this node */
        sel[nsel][j] = pick[j];
    sellen[nsel++] = len;
    for (i = start; i < total; i++) {
        pick[len++] = vals[i]; /* choose */
        grow(i + 1);           /* explore */
        len--;                 /* unchoose */
    }
}

/* Stores every selection of a[0..n-1] (different values, n <= MAXN),
   elements in list order, and returns how many: 2^n. */
int all_subsets(const int a[], int n,
                int dest[][MAXN], int destlen[])
{
    vals = a, total = n, len = 0;
    sel = dest, sellen = destlen, nsel = 0;
    grow(0);
    return nsel;
}

int main(void)
{
    static int res[1 << MAXN][MAXN], rlen[1 << MAXN];
    int a[] = {2, 5, 9};
    int k, i, j;
    k = all_subsets(a, 3, res, rlen);
    for (i = 0; i < k; i++) {
        printf("[");
        for (j = 0; j < rlen[i]; j++)
            printf(j ? " %d" : "%d", res[i][j]);
        printf("]\n");
    }
    printf("%d selections\n", k);
    return 0;
}
```

</details>

```text id="lc78-out" output-of="subsets_all.c"
[]
[2]
[2 5]
[2 5 9]
[2 9]
[5]
[5 9]
[9]
8 selections
```

<SeeLink src="verify/see/subsets_all.c" output="lc78-out" label="Step through this in See" />

### Trace on our example {#lc78-trace}

The trace lists 8 calls of `grow`, one for each stored selection.

The first call is `grow(0)` with an empty selection, which it stores as the first selection. The loop picks `a[0]`, the number 2, so `pick` becomes [2] and the second call, `grow(1)`, stores it. In the second call the loop picks `a[1]`, the number 5, which gives [2 5], and the third call stores that. The third call picks `a[2]`, the number 9, giving [2 5 9], and the fourth call stores it. In the fourth call the loop has no numbers left, so the call returns, the 9 is removed from the selection, and then the 5 is removed as the third call returns.

The second call continues with `i = 2`, picks 9 to form [2 9] and the fifth call stores it. When that call returns, the 9 and then the 2 are removed and the first call continues with `i = 1`. Picking 5 gives [5], stored by the sixth call, and picking 9 below it gives [5 9], stored by the seventh call. Finally the first call picks `a[2]`, and the eighth call stores [9].

The stored order is the order in which the nodes are visited: a selection is stored before the selections that extend it.

<details><summary>Trace of the run</summary>

```text id="lc78-trace" output-of="subsets_all_trace.c"
call 1: grow(0) pick = [], len = 0, store selection 1
        i = 0: choose a[0] = 2, pick = [2], len = 1
call 2:   grow(1) pick = [2], len = 1, store selection 2
          i = 1: choose a[1] = 5, pick = [2 5], len = 2
call 3:     grow(2) pick = [2 5], len = 2, store selection 3
            i = 2: choose a[2] = 9, pick = [2 5 9], len = 3
call 4:       grow(3) pick = [2 5 9], len = 3, store selection 4
            unchoose, len = 2
          unchoose, len = 1
          i = 2: choose a[2] = 9, pick = [2 9], len = 2
call 5:     grow(3) pick = [2 9], len = 2, store selection 5
          unchoose, len = 1
        unchoose, len = 0
        i = 1: choose a[1] = 5, pick = [5], len = 1
call 6:   grow(2) pick = [5], len = 1, store selection 6
          i = 2: choose a[2] = 9, pick = [5 9], len = 2
call 7:     grow(3) pick = [5 9], len = 2, store selection 7
          unchoose, len = 1
        unchoose, len = 0
        i = 2: choose a[2] = 9, pick = [9], len = 1
call 8:   grow(3) pick = [9], len = 1, store selection 8
        unchoose, len = 0
8 selections, 8 calls
```

</details>

### Cost and edge cases {#lc78-cost}

The tree has $2^n$ nodes, and a node stores a selection of at most $n$ numbers. The time is therefore $O(n \cdot 2^n)$, which matches the brute force and the size of the output. The extra space is the `pick` array with $n$ entries and a recursion that is at most $n + 1$ calls deep, apart from the result table that holds $2^n$ rows.

Edge cases:

- The empty list has one selection, the empty one, and the loop in the first call does nothing.
- A list with one number gives 2 selections: the empty one and the number itself.
- Negative numbers and zero need no special treatment, because the program only copies values. The list $-3$, 8 gives 4 selections.
- The largest list of 10 numbers gives 1024 selections.
- Equal numbers are not allowed in this problem. With two equal numbers the same selection would be listed twice, as the interview box explains.
- There is no overflow, since no arithmetic happens on the numbers. The mask method needs $n$ smaller than the number of bits of an unsigned integer.

> [!NOTE] Interview corner
> **What to say aloud.** "Every node of the call tree is an answer, so I store the current selection when I enter a call. Then I try each number from the start index on: choose it, explore from the next index, unchoose it. The start index makes sure that each selection is built in list order only, so none appears twice. There are $2^n$ nodes and each copy costs up to $n$, so the time is $O(n \cdot 2^n)$ and that equals the size of the output."
>
> **Usual follow-ups.** The list has repeated values: sort it, and inside the loop skip `a[i]` when `i > start` and it equals `a[i - 1]`, so each different selection appears once. Only selections with exactly $k$ numbers: record only when the length is $k$ and stop deeper calls there. Only selections with a given sum: stop a branch when the sum is too large. Do it iteratively: start with a list that holds the empty selection and, for each number, add a copy of every existing selection with that number appended. Do it with masks, as in the brute force.
>
> **Classic mistakes.** Storing the `pick` array itself in the result instead of a copy, so later changes alter stored selections. Forgetting `len--`, which leaves old numbers in later selections and can overflow the array. Looping from the first index instead of `start`, which lists the same numbers in every order and never stops growing. Starting the loop at `start + 1`. Forgetting the empty selection.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />

## Two searches over a tree of decisions {#shapes}

Both solutions walk a tree of decisions with one shared partial answer. In the case variants problem the answer is complete when every position is decided, so only the leaves are results and the tree doubles at letters only. In the selection problem every node is already a result, and the start index keeps the tree free of repeats. Choose, explore and unchoose appear in both, and the cost in both is the size of the output times the length of one answer.

To check the idea, change `grow` so that it stores a selection only when it holds exactly 2 numbers. For the list 2, 5, 9 the answer is then [2 5], [2 9] and [5 9], which is 3 selections. A list of 4 numbers gives 6.

<Quiz id="q6" />
