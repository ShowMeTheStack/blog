---
title: "Strings, Round 2, 9: Shortest Palindrome by Prefix Matching"
slug: "strings-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the shortest palindrome that can be made by adding letters only in front of a string. A prefix-function border of the string, a separator and its reverse gives the answer in linear time."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 288
teaches: [lc214-shortest-palindrome]
mentions: [string-matching-problem, naive-matching, kmp-prefix-function, kmp-matching]
prerequisites: [string-matching, advanced-string-algorithms, strings-problems-8]
merged_from: []
---

The [prefix function](/string-matching#prefix-function) of a string $x$ stores, for every position $i$, the length of the longest border of $x[0..i]$, where a border is a proper prefix that is also a suffix. It was built for searching, and the chapter on [advanced string algorithms](/advanced-string-algorithms) shows more uses of the same idea. This chapter uses it for a different job. A question about palindromes turns into a question about a border, and one pass of the prefix function answers it. The chapter has one problem: the shortest palindrome that can be made by adding letters in front of a string.

## A palindrome by adding in front {#lc214}

Practise it on LeetCode: 214. Shortest Palindrome.

A string of lowercase letters is given, with at most 50000 letters. Letters may be added only in front of it, never inside it and never at the end. The task is to return the shortest palindrome that can be made this way. A palindrome reads the same forwards and backwards, like `noon` or `abacaba`.

For `abacab`, a palindrome needs a first letter equal to the last letter `b`, so something must be added. Adding the three letters `bac` gives `bacabacab`, which reads the same from both ends. Nothing shorter works, and the rest of this section shows why. For `race` the answer is `ecarace`, with 3 letters added. For `noon`, `x` and the empty string nothing is added.

### Brute force {#lc214-brute}

Whatever is added in front has to mirror the end of the string. If the final palindrome is $X + s$, where $X$ is the added part, then the last letter of $s$ must equal the first letter of $X$, the second to last letter of $s$ must equal the second letter of $X$, and so on. The part of $s$ that is not mirrored sits in the middle of the final palindrome, so it must be a palindrome itself. That part is a prefix of $s$. Adding fewer letters leaves a longer prefix, so the task is to find the longest prefix of $s$ that is a palindrome. Call its length $L$. The answer is the reverse of $s[L..n-1]$, followed by $s$, and it has $n - L$ added letters.

For `abacab` the prefixes `abacab`, `abaca` and `abac` are not palindromes, but `aba` is, so $L = 3$. The letters `cab` behind it are reversed to `bac` and put in front.

The brute force tries $L = n, n-1, \dots, 1$ and tests each prefix with two pointers that move inwards from both ends, which takes about $L/2$ comparisons. The first length that passes is the longest palindromic prefix. In the worst case, a string such as `baaa` where only the first letter forms a palindromic prefix, every length is tried and fails late. The total is about $n^2/4$ comparisons. For $n = 1000$ that is about 250000 comparisons, and for $n = 50000$ it is more than 600 million. The program below is the full brute force.

<details><summary>Brute force program</summary>

```c title="shortest_pal_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: try the whole string, then one letter shorter,
   and so on, until the prefix s[0..L-1] reads the same backwards.
   Then the letters after it, reversed, go in front. O(n^2). */
static int is_pal(const char *s, int L)
{
    int i = 0, j = L - 1;

    while (i < j) {
        if (s[i] != s[j])
            return 0;
        i++;
        j--;
    }
    return 1;
}

int pal_prefix_brute(const char *s, int n)
{
    int L;

    for (L = n; L > 1; L--)
        if (is_pal(s, L))
            return L;
    return n > 0 ? 1 : 0;  /* one letter */
}

void shortest_palindrome_brute(const char *s, char *out)
{
    int n = (int)strlen(s), L, i, a = 0;

    L = pal_prefix_brute(s, n);
    for (i = n - 1; i >= L; i--)
        out[a++] = s[i];
    strcpy(out + a, s);
}

int main(void)
{
    static const char *s[] = { "abacab", "race", "noon", "x", "" };
    char out[128];
    int i;

    for (i = 0; i < 5; i++) {
        shortest_palindrome_brute(s[i], out);
        printf("%s -> %s (added %d)\n", s[i], out,
               (int)(strlen(out) - strlen(s[i])));
    }
    return 0;
}
```

```text output-of="shortest_pal_brute.c"
abacab -> bacabacab (added 3)
race -> ecarace (added 3)
noon -> noon (added 0)
x -> x (added 0)
 ->  (added 0)
```

</details>

<Quiz id="q1" />

### The key observation {#lc214-idea}

A prefix of $s$ is a palindrome exactly when it equals its own reverse. Write $r$ for the reverse of the whole string $s$. The reverse of the prefix $s[0..L-1]$ is the suffix of $r$ with $L$ letters, because reversing a string turns its beginning into the end of the reversed string. So the prefix of length $L$ is a palindrome exactly when it is both a prefix of $s$ and a suffix of $r$.

That is the definition of a border, once the two strings are glued into one. Build

$$
w = s \; \# \; r
$$

where `#` is a letter that does not occur in $s$. For $s$ = `abacab` this is `abacab#bacaba`, which has $2n + 1 = 13$ letters. A border of $w$ is a prefix that is also a suffix. The prefix lies at the start of $w$, so it is a prefix of $s$. The suffix lies at the end of $w$, so it is a suffix of $r$. The longest border of $w$ is therefore the longest palindromic prefix of $s$, and the prefix function gives it as its last value, `pi[2n]`.

The separator has a purpose. A border of $w$ cannot contain `#`, because `#` occurs once in $w$, and a prefix and a suffix of the same length that both contained it would have to place it at the same offset, which only happens for the whole string. So every border is shorter than $n + 1$, which means it lies completely inside $s$ and inside $r$. Without the separator, $s$ = `aaa` would give `aaaaaa` with a longest border of length 5, which is longer than $s$ itself and makes no sense as a prefix of $s$. With it, `aaa#aaa` has a longest border of length 3, which is right because `aaa` is already a palindrome.

The answer is then the reverse of $s[L..n-1]$ followed by $s$. Everything costs linear time, because the prefix function does.

<Quiz id="q2" />

### The solution in C {#lc214-code}

The solution has three functions in the full program. `prefix_function` is the prefix function from the [string-matching chapter](/string-matching#prefix-function), unchanged. `pal_prefix` builds $w$ in a global array: it copies $s$, writes `#` at index `n`, and then writes the reverse of $s$ after it with `w[n + 1 + i] = s[n - 1 - i]`. It runs `prefix_function` on the $2n + 1$ letters and returns `pi[2 * n]`, the border of the whole string. The arrays have room for the largest input of 50000 letters.

The function shown below uses that value. The loop copies `s[n-1]` down to `s[L]`, which writes the reversed tail into `out`, and `strcpy` then appends $s$ itself. The caller's buffer needs $2n + 1$ characters in the worst case.

```c id="lc214-core"
/* out = reverse of s[L..n-1], then s */
void shortest_palindrome(const char *s,
                         char *out)
{
    int n = (int)strlen(s), L, i, a = 0;

    L = pal_prefix(s, n);
    for (i = n - 1; i >= L; i--)
        out[a++] = s[i];
    strcpy(out + a, s);
}
```

<details><summary>Full program</summary>

```c title="shortest_pal.c"
#include <stdio.h>
#include <string.h>

#define MAXN 50000
static char w[2 * MAXN + 2]; /* s#rev(s) */
static int pi[2 * MAXN + 2];

/* pi[i] = length of the longest border of
   p[0..i]: prefix that is also suffix */
void prefix_function(const char *p, int m,
                     int pi[])
{
    int k = 0, i;

    pi[0] = 0;
    for (i = 1; i < m; i++) {
        while (k > 0 && p[i] != p[k])
            k = pi[k - 1]; /* next border */
        if (p[i] == p[k])
            k++;
        pi[i] = k;
    }
}

/* longest prefix of s (n letters) that
   reads the same backwards: its length */
int pal_prefix(const char *s, int n)
{
    int i;

    strcpy(w, s);
    w[n] = '#';           /* never in s */
    for (i = 0; i < n; i++)
        w[n + 1 + i] = s[n - 1 - i];
    w[2 * n + 1] = '\0';
    prefix_function(w, 2 * n + 1, pi);
    return pi[2 * n];
}

/* out = reverse of s[L..n-1], then s */
void shortest_palindrome(const char *s,
                         char *out)
{
    int n = (int)strlen(s), L, i, a = 0;

    L = pal_prefix(s, n);
    for (i = n - 1; i >= L; i--)
        out[a++] = s[i];
    strcpy(out + a, s);
}

int main(void)
{
    static const char *s[] = { "abacab", "race", "noon", "x", "" };
    char out[128];
    int i;

    for (i = 0; i < 5; i++) {
        shortest_palindrome(s[i], out);
        printf("%s -> %s (added %d)\n", s[i], out,
               (int)(strlen(out) - strlen(s[i])));
    }
    return 0;
}
```

</details>

```text id="lc214-out" output-of="shortest_pal.c"
abacab -> bacabacab (added 3)
race -> ecarace (added 3)
noon -> noon (added 0)
x -> x (added 0)
 ->  (added 0)
```

<SeeLink src="verify/see/shortest_pal.c" output="lc214-out" label="Step through this in See" />

### Trace on our example {#lc214-trace}

For `abacab`, $w$ is `abacab#bacaba`, so $m = 13$. The prefix function starts with `pi[0] = 0`. At `i = 1` the letter `b` differs from `w[0]`, which is `a`, and `k` stays 0. At `i = 2` the letter `a` matches `w[0]`, so `k` becomes 1 and `pi[2] = 1`. At `i = 3` the letter `c` is compared with `w[1]`, a `b`, and differs. The fall `k = pi[0] = 0` leads to a comparison with `w[0]`, which also differs, so `pi[3] = 0`. The letters `a` and `b` at `i = 4` and `i = 5` match `w[0]` and `w[1]`, which raises `k` to 2.

At `i = 6` the separator meets `w[2]`, an `a`, and fails. The fall goes to `pi[1] = 0`, and `#` differs from `w[0]` as well, so `pi[6] = 0`. No border crosses the separator, as the previous section predicted. The second half is the reversed string `bacaba`. At `i = 7` the letter `b` differs from `a`. At `i = 8` the letter `a` matches `w[0]`, so `pi[8] = 1`. At `i = 9` the `c` is compared with `w[1]`, a `b`, and fails, then `k` falls to 0 and fails again. At `i = 10` and `i = 11` the letters `a` and `b` match again and `k` becomes 2. At `i = 12` the last `a` matches `w[2]`, so `k` becomes 3 and `pi[12] = 3`.

The whole array is `0 0 1 0 1 2 0 0 1 0 1 2 3`. The last value gives $L = 3$: the border is `aba`, which is the start of `abacab` and also the end of `bacaba`, so the prefix `aba` reads the same backwards. The output loop starts at `i = 5` and copies `b`, then `a` at `i = 4`, then `c` at `i = 3`, so `out` holds `bac`. Appending `abacab` gives `bacabacab`, with 3 letters added.

For `race`, $w$ is `race#ecar` with 9 letters. Every comparison fails until the final `r` at `i = 8` matches `w[0]`, so `pi[8] = 1` and $L = 1$. A single letter is always a palindrome, so the prefix `r` stays, and `eca` is copied in front to give `ecarace`.

<details><summary>Trace of the run</summary>

```text id="lc214-trace" output-of="shortest_pal_trace.c"
shortest_palindrome(abacab), n = 6
w = abacab#bacaba (length 13)
prefix function of w:
  i=0 w[i]=a k=0 => pi[0]=0
  i=1 w[i]=b k=0 | w[0]=a differs, k stays 0 => pi[1]=0
  i=2 w[i]=a k=0 | w[0]=a matches, k=1 => pi[2]=1
  i=3 w[i]=c k=1 | w[1]=b differs, k=pi[0]=0 | w[0]=a differs, k stays 0 => pi[3]=0
  i=4 w[i]=a k=0 | w[0]=a matches, k=1 => pi[4]=1
  i=5 w[i]=b k=1 | w[1]=b matches, k=2 => pi[5]=2
  i=6 w[i]=# k=2 | w[2]=a differs, k=pi[1]=0 | w[0]=a differs, k stays 0 => pi[6]=0
  i=7 w[i]=b k=0 | w[0]=a differs, k stays 0 => pi[7]=0
  i=8 w[i]=a k=0 | w[0]=a matches, k=1 => pi[8]=1
  i=9 w[i]=c k=1 | w[1]=b differs, k=pi[0]=0 | w[0]=a differs, k stays 0 => pi[9]=0
  i=10 w[i]=a k=0 | w[0]=a matches, k=1 => pi[10]=1
  i=11 w[i]=b k=1 | w[1]=b matches, k=2 => pi[11]=2
  i=12 w[i]=a k=2 | w[2]=a matches, k=3 => pi[12]=3
pi = 0 0 1 0 1 2 0 0 1 0 1 2 3
L = pi[12] = 3: the longest palindromic prefix is aba
  i=5: out[0] = s[5] = b, out so far "b"
  i=4: out[1] = s[4] = a, out so far "ba"
  i=3: out[2] = s[3] = c, out so far "bac"
  then s itself: out = "bacabacab" (3 letters added)
shortest_palindrome(race), n = 4
w = race#ecar (length 9)
prefix function of w:
  i=0 w[i]=r k=0 => pi[0]=0
  i=1 w[i]=a k=0 | w[0]=r differs, k stays 0 => pi[1]=0
  i=2 w[i]=c k=0 | w[0]=r differs, k stays 0 => pi[2]=0
  i=3 w[i]=e k=0 | w[0]=r differs, k stays 0 => pi[3]=0
  i=4 w[i]=# k=0 | w[0]=r differs, k stays 0 => pi[4]=0
  i=5 w[i]=e k=0 | w[0]=r differs, k stays 0 => pi[5]=0
  i=6 w[i]=c k=0 | w[0]=r differs, k stays 0 => pi[6]=0
  i=7 w[i]=a k=0 | w[0]=r differs, k stays 0 => pi[7]=0
  i=8 w[i]=r k=0 | w[0]=r matches, k=1 => pi[8]=1
pi = 0 0 0 0 0 0 0 0 1
L = pi[8] = 1: the longest palindromic prefix is r
  i=3: out[0] = s[3] = e, out so far "e"
  i=2: out[1] = s[2] = c, out so far "ec"
  i=1: out[2] = s[1] = a, out so far "eca"
  then s itself: out = "ecarace" (3 letters added)
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc214-cost}

**Time.** Building $w$ takes $2n + 1$ writes. The prefix function runs on $m = 2n + 1$ letters. The variable `k` grows by at most 1 per letter, so it grows at most $m$ times in total. Every fall `k = pi[k - 1]` lowers it by at least 1, and `k` never goes below 0, so the falls are at most $m$ in total. The comparisons are therefore at most $2m$, and the loop is $O(m) = O(n)$. The output loop writes $n - L$ letters and `strcpy` writes $n$ more. For $n = 1000$ the solution needs at most about 4000 comparisons, against about 250000 for the brute force.

**Space.** The arrays `w` and `pi` hold $2n + 1$ entries each, and the output holds up to $2n$ letters, so the extra memory is $O(n)$.

**Edge cases.**

- The empty string gives $w$ = `#`, and `pi[0] = 0`. Nothing is copied and the output is empty.
- One letter: $w$ = `x#x`, the border has length 1, $L = n$, and nothing is added.
- A string that is already a palindrome, such as `noon` or `abcba`, gives $L = n$ and adds nothing.
- All letters equal, such as `aaaa`, is a palindrome. The separator keeps the border at length 4 instead of 7.
- `ab` needs 1 letter: the answer is `bab`.
- `baaa` is the worst case. Only `b` is a palindromic prefix, so $L = 1$ and 3 letters are added, giving `aaabaaa`.
- `aaab` keeps `aaa` and adds 1 letter, giving `baaab`.

> [!NOTE] Interview corner
> **What to say aloud.** Letters added in front mirror a suffix of the string, so what stays is the longest prefix that is a palindrome. A prefix is a palindrome when it is also a suffix of the reversed string. I build the string, a separator and the reversed string, run the prefix function and read its last value, which is that length. The answer is the reverse of the remaining tail, followed by the string. The time and the memory are both $O(n)$. The separator is needed because a string like `aaa` would otherwise produce a border longer than the string.
>
> **Follow-ups.** The same job can be done with the Z-function of the reversed string, a separator and the string, or with rolling hashes of each prefix and its reverse. Adding letters at the end instead of the front is the same trick applied to the reversed string. Allowing letters to be inserted anywhere is a different problem that needs dynamic programming.
>
> **Classic mistakes.** Leaving out the separator breaks `aaa`. Reading the border of $s$ alone or `pi[2n - 1]` gives the wrong length. Reversing the prefix instead of the tail, or appending the tail at the end, gives a string that is not a palindrome. Setting `k = 0` on a mismatch instead of `k = pi[k - 1]` loses shorter borders, and copying down to `i > L` instead of `i >= L` leaves one letter out.

<Quiz id="q4" />

## Reading a palindrome as a border {#border-view}

The problem looked like a palindrome question and became a border question once the reverse was placed after a separator. The same step works whenever a condition compares a piece of a string with a piece of its reverse. The brute force tests every length with its own scan and costs $O(n^2)$. The prefix function reuses what earlier positions already learned, and costs $O(n)$.

As practice, write the version that adds letters at the end of the string, and compare it with the brute force on random short strings over the letters `a` and `b`. Then solve the original problem again with the Z-function.

<Quiz id="q5" />
