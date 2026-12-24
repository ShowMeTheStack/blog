---
title: "Strings 3: Naive Substring Search, Rotation Check by Doubling and More"
slug: "strings-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three small problems on strings, all solved with one searching function: where a word first appears in a text, whether one word is a rotation of another, and whether a word is a shorter block written several times."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 108
teaches: [lc28-find-the-index-of-the-first-occurrence-in-a-string, lc796-rotate-string, lc459-repeated-substring-pattern]
mentions: [string-matching-problem, naive-matching]
prerequisites: [string-matching, strings-problems-2]
merged_from: []
---

The chapter on [string matching](/string-matching) introduced the idea of a **shift**. The word is placed under the text so that its first letter sits under position $s$ of the text, and the word occurs at shift $s$ when every letter agrees. The [naive algorithm](/string-matching#naive) tries the shifts one after another and stops at the first mismatch of each. Faster algorithms exist ([Rabin-Karp and KMP](/string-matching#kmp) in the same chapter), but the naive search is short enough to write from memory in an interview, and that makes it a good tool to build on.

This chapter writes the naive search once, as a function called `find_word`, and then uses it twice more. The first problem is the search itself. The second asks whether one word is a rotation of another, and the third asks whether a word is a shorter block repeated. Both of those become a single call of `find_word` after the word is written twice in a row.

## The first place a word appears in a text {#lc28}

Practise it on LeetCode: 28. Find the Index of the First Occurrence in a String.

Given a text `t` and a word `p`, return the smallest shift at which `p` occurs in `t`, or -1 when `p` does not occur. The empty word occurs at shift 0.

Our text is `abracadabra`, which has 11 letters. The word `cad` occurs at shift 4, so the answer is 4. The word `cab` does not occur anywhere, so the answer is -1. The word `abra` occurs twice, at shifts 0 and 7, and the answer is the first of them, 0.

### Brute force {#lc28-brute}

The most direct method copies the letters under the word at every shift into a buffer and compares the buffer with the word as a whole string. The word `cad` has 3 letters and the text has 11, so the word fits at shifts 0 to 8, which is 9 shifts. Each shift copies 3 letters, so 27 letters are copied before the search is finished. In general there are $n - m + 1$ shifts for a text of $n$ letters and a word of $m$ letters, each costing $m$ letters of copying, so the cost is always $(n - m + 1)\,m$. The copy is done even when the first letter already differs, which is the usual case.

<details><summary>Brute force program</summary>

```c title="find_word_brute.c"
/* find_word_brute.c: brute force. At every shift copy the window of the text out and compare it with the word as a
   whole string: always m letters copied, no early stop. */
#include <stdio.h>
#include <string.h>

int find_word_brute(const char *t, const char *p)
{
    char win[256];
    int n = (int)strlen(t), m = (int)strlen(p), s;
    for (s = 0; s + m <= n; s++) {
        memcpy(win, t + s, (size_t)m);  /* the m letters under the word */
        win[m] = '\0';
        if (strcmp(win, p) == 0)
            return s;
    }
    return -1;
}

int main(void)
{
    printf("brute cad in abracadabra: %d\n", find_word_brute("abracadabra", "cad"));
    printf("brute cab in abracadabra: %d\n", find_word_brute("abracadabra", "cab"));
    printf("brute abra in abracadabra: %d\n", find_word_brute("abracadabra", "abra"));
    return 0;
}
```

```text output-of="find_word_brute.c"
brute cad in abracadabra: 4
brute cab in abracadabra: -1
brute abra in abracadabra: 0
```

</details>

### The key observation {#lc28-idea}

The copy is not needed. The letters can be compared where they are, from left to right, and the comparison can stop at the first letter that differs. On ordinary text most shifts fail on the first letter, so the search costs close to one comparison per shift, which is close to $n$ comparisons for the whole text.

Three details decide whether the loop is right. The loop runs only over shifts where the word still fits in the text, which means $s + m \le n$. It returns inside the loop at the first full match, so the smallest shift is the one reported. And when the word is empty, the comparison loop does nothing and the count of matched letters equals the word length, 0, at once, so shift 0 matches without a special case.

### The solution in C {#lc28-code}

The function keeps the two lengths in `n` and `m`. The outer loop over `s` covers every shift where the word fits. For each shift, `j` counts how many letters agree so far, and the `while` loop advances `j` until the word is used up or a letter differs. If `j` reaches `m` the whole word matched and `s` is the answer. If the loop over shifts finishes, no shift matched and the function returns -1.

The lengths are `int` values on purpose. With an unsigned type such as `size_t`, the expression `n - m` would wrap around to a huge number whenever the word is longer than the text, and the loop would run far past the end of the text. Writing the bound as `s + m <= n` has no subtraction and is safe for every input.

```c title="find_word.c"
/* find_word.c: the first position where the word p occurs in the text t, or -1 when it never does. */
#include <stdio.h>
#include <string.h>

int find_word(const char *t, const char *p)
{
    int n = (int)strlen(t);
    int m = (int)strlen(p), s, j;
    for (s = 0; s + m <= n; s++) {      /* every shift where p still fits */
        j = 0;
        while (j < m && t[s + j] == p[j])
            j++;                        /* stop at the first mismatch */
        if (j == m)
            return s;                   /* the first match wins */
    }
    return -1;
}

int main(void)
{
    printf("cad in abracadabra: %d\n", find_word("abracadabra", "cad"));
    printf("cab in abracadabra: %d\n", find_word("abracadabra", "cab"));
    printf("abra in abracadabra: %d\n", find_word("abracadabra", "abra"));
    return 0;
}
```

```text id="lc28-out" output-of="find_word.c"
cad in abracadabra: 4
cab in abracadabra: -1
abra in abracadabra: 0
```

<SeeLink src="verify/see/find_word.c" output="lc28-out" label="Step through this in See" />

### Trace on our example {#lc28-trace}

The trace lists every shift and says how many letters were compared. For `cad`, shifts 0 to 3 compare only the first letter, because the text letters `a`, `b`, `r` and `a` all differ from `c`. Shift 4 starts at the `c` of `abracadabra`, and the letters `c`, `a` and `d` all agree, so the function returns 4 after 7 comparisons in all: 4 for the failed shifts and 3 for the match. The limit for this word is 27 letter copies in the brute force, so the comparison in place does much less work.

For `cab` the first four shifts fail at once in the same way. At shift 4 the letters `c` and `a` agree and the third letter differs, `d` against `b`, which costs 3 comparisons. Shifts 5 to 8 fail on the first letter. The total is 8 shifts with one comparison and one shift with 3, which is 11 comparisons, and the function returns -1.

<details><summary>Trace of the run</summary>

```text id="lc28-trace" output-of="find_word_trace.c"
== find_word("abracadabra", "cad"): n = 11, m = 3, shifts 0 to 8
shift 0: a!=c -> mismatch after 1 comparison
shift 1: b!=c -> mismatch after 1 comparison
shift 2: r!=c -> mismatch after 1 comparison
shift 3: a!=c -> mismatch after 1 comparison
shift 4: c=c a=a d=d -> match, return 4 (7 comparisons in all)
== find_word("abracadabra", "cab"): n = 11, m = 3, shifts 0 to 8
shift 0: a!=c -> mismatch after 1 comparison
shift 1: b!=c -> mismatch after 1 comparison
shift 2: r!=c -> mismatch after 1 comparison
shift 3: a!=c -> mismatch after 1 comparison
shift 4: c=c a=a d!=b -> mismatch after 3 comparisons
shift 5: a!=c -> mismatch after 1 comparison
shift 6: d!=c -> mismatch after 1 comparison
shift 7: a!=c -> mismatch after 1 comparison
shift 8: b!=c -> mismatch after 1 comparison
no shift matched, return -1 (11 comparisons in all)
```

</details>

### Cost and edge cases {#lc28-cost}

In the worst case every shift compares almost the whole word before it fails. A text of 100 letters `a` and a word of 50 letters `a` followed by `b` gives 51 shifts, each reading 50 letters, which is 2550 comparisons. So the time is $O((n - m + 1)\,m)$, which is $O(nm)$. On ordinary text the time is close to $O(n)$, as the 7 and 11 comparisons above show. The extra space is $O(1)$. The guaranteed linear time of KMP, $O(n + m)$, costs an extra table of $m$ numbers; that is the answer to give when the interviewer asks for a worst-case bound.

Edge cases that apply here:

- A word at the start of the text, such as `abra`, returns 0. A word at the very end, such as `bra` in `abracadabra`, must still be found, which is why the bound is $s + m \le n$ and not $s + m < n$. The word `bra` also occurs at shift 1, and the answer is 1, the first place.
- The empty word returns 0, as `strstr` does.
- A word longer than the text, such as `abc` in `ab`, has no shift that fits, so the loop never runs and the answer is -1.
- Overlapping copies are fine: `aaa` in `aaaa` returns 0. The search `aab` in `aaab` is the worst shape: shift 0 reads 3 letters and fails on the last one, and shift 1 matches.

> [!NOTE] Interview corner
> **What to say aloud.** "For every shift where the word fits, I compare left to right and stop at the first mismatch. The first full match is returned, otherwise -1. This takes $O(nm)$ in the worst case and about $O(n)$ on ordinary text, with constant extra space. If a worst-case guarantee matters, I would use KMP for $O(n + m)$."
>
> **Usual follow-ups.** Return every occurrence: record the shift and keep going instead of returning, and overlapping copies are then counted too. Make the search case-insensitive: convert both letters with `tolower` before comparing. Name the library function `strstr` and what it does for an empty word (it returns the text itself). For a buffer that may contain zero bytes, `strstr` stops at the first zero, and `memmem` is the function that fits.
>
> **Classic mistakes.** Writing the bound with `size_t` so that `n - m` wraps around. Stopping the shifts one early, which misses a word at the very end. Forgetting the empty word. Returning the number of matched letters `j` instead of the shift `s`.

<Quiz id="q1" />

## Is one word a rotation of the other {#lc796}

Practise it on LeetCode: 796. Rotate String.

Two words `a` and `b` are given. The word `b` is a **rotation** of `a` when moving some front part of `a` to its back gives `b`. Moving no letters at all counts, so every word is a rotation of itself. Return 1 if `b` is a rotation of `a` and 0 otherwise.

Take `a = kolkata`. Moving the front part `kol` to the back gives `katakol`, so `katakol` is a rotation of `kolkata` (a rotation by 3). The word `katalok` uses the same letters, but no rotation of `kolkata` produces it, so the answer is 0. The word `kolkata` itself is a rotation by 0 and the answer is 1.

### Brute force {#lc796-brute}

A word of $n$ letters has $n$ rotations, one for each number of letters moved, from 0 to $n - 1$. The brute force builds each of them, with letter $i$ of the rotation by $k$ taken from position $(k + i) \bmod n$ of `a`, and compares it with `b`. For `kolkata` that is 7 rotations of 7 letters. In general it is $n$ rotations of $n$ letters each, so the time is $O(n^2)$, and the buffer for one rotation takes $O(n)$ space.

<details><summary>Brute force program</summary>

```c title="rotation_brute.c"
/* rotation_brute.c: brute force. Build every rotation of a (move k front letters to the back, k = 0 .. n - 1) and
   compare each one with b. */
#include <stdio.h>
#include <string.h>

#define MAXN 100

int is_rotation_brute(const char *a, const char *b)
{
    char r[MAXN + 1];
    int n = (int)strlen(a), k, i;
    if (n != (int)strlen(b))
        return 0;
    if (n == 0)
        return 1;                       /* two empty strings */
    for (k = 0; k < n; k++) {
        for (i = 0; i < n; i++)
            r[i] = a[(k + i) % n];      /* the rotation that starts at a[k] */
        r[n] = '\0';
        if (strcmp(r, b) == 0)
            return 1;
    }
    return 0;
}

int main(void)
{
    printf("brute kolkata, katakol: %d\n", is_rotation_brute("kolkata", "katakol"));
    printf("brute kolkata, katalok: %d\n", is_rotation_brute("kolkata", "katalok"));
    printf("brute kolkata, kolkata: %d\n", is_rotation_brute("kolkata", "kolkata"));
    return 0;
}
```

```text output-of="rotation_brute.c"
brute kolkata, katakol: 1
brute kolkata, katalok: 0
brute kolkata, kolkata: 1
```

</details>

### The key observation {#lc796-idea}

Write `a` twice in a row. For `kolkata` this gives `kolkatakolkata`, which has 14 letters. The rotation by $k$ starts at position $k$ of this doubled word and is the next $n$ letters, because after position $n - 1$ the doubled word continues with the front of `a`, exactly the part that a rotation moves to the back. So every rotation of `a` is a window of $n$ letters inside `a + a`, and every window of $n$ letters that starts at a position from 0 to $n - 1$ is a rotation.

It follows that `b` is a rotation of `a` exactly when the two lengths are equal and `b` occurs somewhere in `a + a`. The occurrence can be found with `find_word` from the first problem. The length test is necessary: without it, `ab` occurs inside `abcabc` and would be reported as a rotation of `abc`.

### The solution in C {#lc796-code}

The code repeats `find_word` unchanged, so that the program is complete, and adds the function `is_rotation`. After the length test, `strcpy` puts `a` in a buffer and `strcat` appends `a` again, which builds `a + a`. The buffer holds $2n$ letters plus the terminating zero, so it is declared with `2 * MAXN + 1` places for words of at most `MAXN` letters. The answer is whether `find_word` finds `b` in the buffer.

```c id="lc796-core"
#define MAXN 100

/* the first position of p in t, or -1 (problem 1) */
int find_word(const char *t, const char *p)
{
    int n = (int)strlen(t);
    int m = (int)strlen(p), s, j;
    for (s = 0; s + m <= n; s++) {
        j = 0;
        while (j < m && t[s + j] == p[j])
            j++;
        if (j == m)
            return s;
    }
    return -1;
}

int is_rotation(const char *a, const char *b)
{
    char aa[2 * MAXN + 1];
    if (strlen(a) != strlen(b))
        return 0;                       /* different lengths: never */
    strcpy(aa, a);
    strcat(aa, a);                      /* a + a holds every rotation of a */
    return find_word(aa, b) >= 0;
}
```

<details><summary>Full program</summary>

```c title="rotation.c"
/* rotation.c: is b a rotation of a? A rotation moves some front part of a to its back: kolkata -> katakol. */
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* the first position of p in t, or -1 (problem 1) */
int find_word(const char *t, const char *p)
{
    int n = (int)strlen(t);
    int m = (int)strlen(p), s, j;
    for (s = 0; s + m <= n; s++) {
        j = 0;
        while (j < m && t[s + j] == p[j])
            j++;
        if (j == m)
            return s;
    }
    return -1;
}

int is_rotation(const char *a, const char *b)
{
    char aa[2 * MAXN + 1];
    if (strlen(a) != strlen(b))
        return 0;                       /* different lengths: never */
    strcpy(aa, a);
    strcat(aa, a);                      /* a + a holds every rotation of a */
    return find_word(aa, b) >= 0;
}

int main(void)
{
    printf("kolkata, katakol: %d\n", is_rotation("kolkata", "katakol"));
    printf("kolkata, katalok: %d\n", is_rotation("kolkata", "katalok"));
    printf("kolkata, kolkata: %d\n", is_rotation("kolkata", "kolkata"));
    return 0;
}
```

</details>

```text id="lc796-out" output-of="rotation.c"
kolkata, katakol: 1
kolkata, katalok: 0
kolkata, kolkata: 1
```

<SeeLink src="verify/see/rotation.c" output="lc796-out" label="Step through this in See" />

### Trace on our example {#lc796-trace}

The trace first lists the 7 rotations of `kolkata`, one for each shift of the window from 0 to 6: `kolkata`, `olkatak`, `lkatako`, `katakol`, `atakolk`, `takolka` and `akolkat`. The brute force would compare each of them with `b` in turn. The window method sees the same 7 words as windows of `kolkatakolkata`.

For `katakol`, `find_word` tries shifts 0, 1 and 2 of the doubled word, which fail on their first letters, and at shift 3 the window reads `katakol`. The shift is found at 3, which is the rotation by 3 listed above, and the function returns 1. For `katalok` no window of 7 letters equals the word, `find_word` returns -1 and the answer is 0. The shift found also tells how far `a` was rotated.

<details><summary>Trace of the run</summary>

```text id="lc796-trace" output-of="rotation_trace.c"
== is_rotation("kolkata", "katakol")
lengths 7 and 7
rotation by 0: kolkata
rotation by 1: olkatak
rotation by 2: lkatako
rotation by 3: katakol
rotation by 4: atakolk
rotation by 5: takolka
rotation by 6: akolkat
a + a = kolkatakolkata
find_word finds katakol at 3: rotation by 3, return 1
== is_rotation("kolkata", "katalok")
lengths 7 and 7
rotation by 0: kolkata
rotation by 1: olkatak
rotation by 2: lkatako
rotation by 3: katakol
rotation by 4: atakolk
rotation by 5: takolka
rotation by 6: akolkat
a + a = kolkatakolkata
find_word returns -1: not a rotation, return 0
```

</details>

### Cost and edge cases {#lc796-cost}

Building `a + a` takes $O(n)$ time and $O(n)$ space. The search then looks for a word of $n$ letters in a text of $2n$ letters, which is $O(n^2)$ with the naive `find_word` and $O(n)$ with KMP. The brute force is also $O(n^2)$, so the doubling does not help with the naive search, but it replaces two nested loops by one search call, and a linear search algorithm turns the whole method linear.

Edge cases that apply here:

- Two empty words are rotations of each other. The empty word is found at shift 0, so the function returns 1.
- A word is a rotation of itself, so `kolkata` with `kolkata` gives 1.
- Words of different lengths are never rotations: `ab` and `abc` give 0 at the length test.
- The same letters in another order may fail: `abc` and `acb` give 0, because `acb` does not occur in `abcabc`.
- Equal letters such as `aaa` and `aaa` give 1. Two letters swapped, `ab` and `ba`, are a rotation by 1.

> [!NOTE] Interview corner
> **What to say aloud.** "A rotation of `a` is a window of `a + a`. If the lengths differ the answer is no. Otherwise I build `a + a` and search for `b` in it. That is $O(n)$ extra space, and $O(n)$ time with KMP or $O(n^2)$ with the naive search."
>
> **Usual follow-ups.** Avoid the extra buffer by comparing `b[i]` with `a[(k + i) % n]` for each start `k`, which is the brute force. Report how many positions `a` was rotated: it is the shift that `find_word` returns. Rotate an array in place by $k$ positions. Find the smallest rotation in dictionary order (a known algorithm exists for it, and it is enough to name it).
>
> **Classic mistakes.** Leaving out the length test. Declaring the buffer with `2 * MAXN` places and no room for the terminating zero. Calling `strcat` on a buffer that was never filled by `strcpy`. Treating two empty words as not rotations.

<Quiz id="q2" />

## Is the word a block written again and again {#lc459}

Practise it on LeetCode: 459. Repeated Substring Pattern.

Given a word `s`, decide whether it is some shorter block written two or more times in a row. Return the length of the shortest such block, or 0 when there is none. A word of one letter has no shorter block, so its answer is 0.

Our examples are `patnapatna`, which is `patna` written 2 times, so the answer is 5, and `patnapatn`, which is not a repetition, so the answer is 0. The word `aaaa` is `a` written 4 times, so the answer is 1. The word `abcabcabc` is `abc` written 3 times, so the answer is 3, and `abaababaab` is `abaab` written 2 times, so the answer is 5.

### Brute force {#lc459-brute}

A block of length $L$ can only fill the word if $L$ divides $n$. The brute force tries every length $L$ from 1 up to $n / 2$ that divides $n$, and checks that `s[i] == s[i % L]` for every position `i`. The first length that passes is the shortest block. For `patnapatna` the candidates are 1, 2 and 5, and only 5 passes. Every candidate costs up to $n$ comparisons, and a number $n$ has at most about $2\sqrt{n}$ divisors, so the time is $O(n\sqrt{n})$. If the code tries every $L$ without the divisibility test, it is $O(n^2)$.

<details><summary>Brute force program</summary>

```c title="repeated_brute.c"
/* repeated_brute.c: brute force. Try every block length L that divides n (L < n) and check s[i] == s[i % L] for every
   i; the first L that works is the shortest block. */
#include <stdio.h>
#include <string.h>

int repeated_block_brute(const char *s)
{
    int n = (int)strlen(s), L, i, ok;
    for (L = 1; L <= n / 2; L++) {
        if (n % L != 0)
            continue;
        ok = 1;
        for (i = L; i < n && ok; i++)
            if (s[i] != s[i % L])
                ok = 0;
        if (ok)
            return L;
    }
    return 0;
}

int main(void)
{
    const char *words[] = { "patnapatna", "patnapatn", "aaaa", "abcabcabc", "abaababaab" };
    int i;
    for (i = 0; i < 5; i++)
        printf("brute %s -> block %d\n", words[i], repeated_block_brute(words[i]));
    return 0;
}
```

```text output-of="repeated_brute.c"
brute patnapatna -> block 5
brute patnapatn -> block 0
brute aaaa -> block 1
brute abcabcabc -> block 3
brute abaababaab -> block 5
```

</details>

### The key observation {#lc459-idea}

Write `s` twice in a row. If `s` is a block `u` written several times, then moving by the length of `u` inside `s + s` shows `s` again. For `patnapatna` the doubled word is `patnapatnapatnapatna`, and the 10 letters starting at position 5 read `patnapatna`. So `s` occurs in `s + s` at a shift strictly between 0 and $n$.

The converse also holds. Suppose `s` occurs in `s + s` at a shift $k$ with $0 < k < n$. Then `s` equals its own rotation by $k$. The rotations of `s` that equal `s` form a set that is closed under adding two such amounts, because rotating by $k$ twice is rotating by $2k$, and the amounts count modulo $n$. The smallest positive amount $d$ in this set therefore generates the others, and $d$ divides $n$, since otherwise the remainder of $n$ divided by $d$ would be a smaller positive amount. A word equal to its rotation by a divisor $d$ of $n$ is the block of its first $d$ letters written $n / d$ times. Hence the smallest shift at which `s` occurs strictly inside `s + s` is the shortest block length.

The shifts 0 and $n$ always match, because they show `s` itself. To exclude them, the code drops the first and the last letter of `s + s` and searches `s` in what remains. A match at position `pos` of the shortened text is the shift `pos + 1` of `s + s`.

### The solution in C {#lc459-code}

The function first answers 0 for a word shorter than 2 letters. Then it builds `s + s` in a buffer, writes a terminating zero at position `2 * n - 1` to drop the last letter, and passes `t + 1` to `find_word`, which is a pointer to the second letter and so drops the first letter. If nothing is found the answer is 0, and otherwise the answer is `pos + 1`.

```c id="lc459-core"
int repeated_block(const char *s)
{
    char t[2 * MAXN + 1];
    int n = (int)strlen(s), pos;
    if (n < 2)
        return 0;
    strcpy(t, s);
    strcat(t, s);                       /* s + s */
    t[2 * n - 1] = '\0';                /* drop its last letter */
    pos = find_word(t + 1, s);          /* and skip its first letter */
    if (pos < 0)
        return 0;
    return pos + 1;                     /* s sits at shift pos + 1 of s + s: the block length */
}
```

<details><summary>Full program</summary>

```c title="repeated.c"
/* repeated.c: is s a shorter block written 2 or more times (patnapatna, abcabcabc)? Returns the block length, or 0. */
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* the first position of p in t, or -1 (problem 1) */
int find_word(const char *t, const char *p)
{
    int n = (int)strlen(t);
    int m = (int)strlen(p), s, j;
    for (s = 0; s + m <= n; s++) {
        j = 0;
        while (j < m && t[s + j] == p[j])
            j++;
        if (j == m)
            return s;
    }
    return -1;
}

int repeated_block(const char *s)
{
    char t[2 * MAXN + 1];
    int n = (int)strlen(s), pos;
    if (n < 2)
        return 0;
    strcpy(t, s);
    strcat(t, s);                       /* s + s */
    t[2 * n - 1] = '\0';                /* drop its last letter */
    pos = find_word(t + 1, s);          /* and skip its first letter */
    if (pos < 0)
        return 0;
    return pos + 1;                     /* s sits at shift pos + 1 of s + s: the block length */
}

int main(void)
{
    const char *words[] = { "patnapatna", "patnapatn", "aaaa", "abcabcabc", "abaababaab" };
    int i;
    for (i = 0; i < 5; i++)
        printf("%s -> block %d\n", words[i], repeated_block(words[i]));
    return 0;
}
```

</details>

```text id="lc459-out" output-of="repeated.c"
patnapatna -> block 5
patnapatn -> block 0
aaaa -> block 1
abcabcabc -> block 3
abaababaab -> block 5
```

<SeeLink src="verify/see/repeated.c" output="lc459-out" label="Step through this in See" />

### Trace on our example {#lc459-trace}

For `patnapatna` the doubled word has 20 letters, and after dropping both ends 18 letters remain, `atnapatnapatnapatn`, with the shifts 0 to 8. Shifts 0 to 3 each fail on the first letter: the text letters `a`, `t`, `n` and `a` against `p`. At shift 4 all 10 letters agree. That makes 4 comparisons for the failures and 10 for the match, which is 14 comparisons in all. Shift 4 of the shortened text is shift 5 of `s + s`, so the block length is 5, and `patna` is written 2 times.

For `patnapatn`, with 9 letters, the shortened text has 16 letters and the shifts 0 to 7. The interesting shift is 4: the first 4 letters `patn` agree and then `p` meets `a`, so the shift fails after 5 comparisons. No shift matches, so the function returns 0. The word starts and ends with `patn`, which is as close to a repetition as it comes, but a repetition needs a block that fills the word exactly.

<details><summary>Trace of the run</summary>

```text id="lc459-trace" output-of="repeated_trace.c"
== repeated_block("patnapatna"): n = 10
s + s = patnapatnapatnapatna
drop both ends: atnapatnapatnapatn (18 letters, shifts 0 to 8)
shift 0: 0 letters agree, then a != p
shift 1: 0 letters agree, then t != p
shift 2: 0 letters agree, then n != p
shift 3: 0 letters agree, then a != p
shift 4: match (14 comparisons in all)
found at shift 5 of s + s: block length 5, patna written 2 times
== repeated_block("patnapatn"): n = 9
s + s = patnapatnpatnapatn
drop both ends: atnapatnpatnapat (16 letters, shifts 0 to 7)
shift 0: 0 letters agree, then a != p
shift 1: 0 letters agree, then t != p
shift 2: 0 letters agree, then n != p
shift 3: 0 letters agree, then a != p
shift 4: 4 letters agree, then p != a
shift 5: 0 letters agree, then a != p
shift 6: 0 letters agree, then t != p
shift 7: 0 letters agree, then n != p
no match: return 0, not a repetition
```

</details>

### Cost and edge cases {#lc459-cost}

Doubling takes $O(n)$. The naive search then looks for a word of $n$ letters in a text of $2n - 2$ letters, which is $O(n^2)$ in the worst case and $O(n)$ with KMP. The space is $O(n)$ for the buffer. A different linear method uses the prefix function from the [KMP section](/string-matching#prefix-function): with $p = n - \pi[n-1]$ the word is a repetition exactly when $p < n$ and $p$ divides $n$, and it needs no doubled buffer.

Edge cases that apply here:

- A single letter returns 0, which the test for `n < 2` handles. An empty word also returns 0.
- Two equal letters, `aa`, return 1. Two different letters, `ab`, return 0.
- A palindrome such as `aba` is not a repetition: the only block length that divides 3 and is shorter than the word is 1, and `a` written 3 times is `aaa`.
- A word of 7 equal letters returns 1. The number 7 is prime, so the only block that can divide it is the single letter.
- Searching in the full `s + s` instead of the shortened text finds `s` at shift 0 and reports every word as a repetition. Dropping only one end leaves shift $n$, which has the same effect.

> [!NOTE] Interview corner
> **What to say aloud.** "The word is a repetition exactly when it appears inside `s + s` at a shift strictly between 0 and $n$. I drop the first and last letter of `s + s`, search for `s`, and the position found plus 1 is the block length. This takes $O(n)$ with KMP and $O(n^2)$ with the naive search, and $O(n)$ extra space."
>
> **Usual follow-ups.** The prefix-function solution, which needs no extra buffer and also gives the shortest period of any string. Why the first shift found is the shortest block (the argument about rotations above). How many times the block is repeated: $n$ divided by the block length. The smallest number of copies of a word `a` that must be written in a row so that `b` becomes a substring of the result.
>
> **Classic mistakes.** Searching `s + s` without dropping the ends. Dropping one end only. Returning a block for a one-letter word. Declaring the buffer without room for the terminating zero. Checking only that `s[0] == s[L]` for a divisor `L`, instead of every letter.

<Quiz id="q3" />

<Quiz id="q4" />

## One search function, three uses {#search-uses}

All three problems reduce to the same naive search. The first problem is the search itself: try every shift where the word fits, compare left to right, stop at the first mismatch, and return the first full match. It costs $O(nm)$ in the worst case and close to $O(n)$ on ordinary text.

The second and third problems write a word twice, so that a question about a whole word becomes a question about where a word occurs. Every rotation of `a` is a window of `a + a`, and a word is a repetition of a shorter block when it occurs inside `s + s` away from the two ends. In each case the guarantee for the whole solution comes from the search. With the naive `find_word` the doubling solutions take $O(n^2)$ time in the worst case, and replacing it by KMP makes them linear without changing the rest of the code.

When you meet a new string question, ask whether it can be rephrased as the question where one word occurs in another, possibly after writing one of the words twice. If it can, the solution is `find_word` plus a few lines.

<Quiz id="q5" />
