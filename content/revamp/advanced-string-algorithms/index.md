---
title: "Advanced String Algorithms: the Z-Function, Manacher's Algorithm and String Hashing"
slug: "advanced-string-algorithms"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three tools answer a question about every position of a string at once. This chapter proves why the Z-function runs in linear time and what its array answers, finds every palindrome with Manacher's algorithm, and compares any two substrings in constant time with prefix hashes, including how likely a false match is and how to make it rare."
tags: [data-structures, algorithms, strings, z-algorithm, manacher, palindromes, string-hashing, rolling-hash, c]
series: "Data Structures and Algorithms"
series_order: 109
teaches: [z-box-invariant, z-function-linear-time-proof, z-function-applications, palindromic-radii, manacher-separators, manacher-mirror-argument, manacher-algorithm, prefix-hashes-substring-comparison, polynomial-hash-collision-probability, birthday-bound-for-string-hashes, double-hashing-strings, hashing-modulo-2-64-thue-morse, string-hashing-pitfalls]
mentions: [z-algorithm, kmp-prefix-function, rolling-hash, string-hashing-djb2, pigeonhole-collisions, expand-around-center, binary-search-on-answer, double-hashing, suffix-array, longest-duplicate-substring]
prerequisites: [string-matching, hashing]
merged_from: []
---

Many string problems ask the same question at every position of a string. How far does the start of the string repeat here? What is the longest palindrome centred here? Is the piece starting here equal to the piece starting there? Asking each question from scratch costs time proportional to the length of the answer, and over all positions that adds up to quadratic time. This chapter covers three tools that answer all of them in linear time, or in constant time per question after linear preparation.

The **Z-function** records how far the prefix of a string repeats at each index, and an invariant about one remembered segment makes it linear. **Manacher's algorithm** finds the longest palindrome around every centre with the same kind of invariant, applied to mirror images. **Prefix hashes** turn every substring into a number that can be computed in constant time, so two substrings are compared with one comparison of integers. Hashing is the one tool here that can be wrong, so a large part of its section works out how often that happens and what makes it happen more often.

**Prerequisites:** [the Z-algorithm](/string-matching#z-algorithm) and [the rolling hash of Rabin-Karp](/string-matching#rolling-hash) from the string-matching chapter, and [the polynomial string hash](/hashing#string-hashing) and [the birthday problem](/hashing#collisions) from the hashing chapter.

## The Z-box invariant {#z-box}

For a string $S$ of length $n$, $Z[i]$ is the length of the longest common prefix of $S$ and its suffix $S[i..n-1]$, with $Z[0] = n$ by convention. The [string-matching chapter](/string-matching#z-algorithm) computes it with a remembered segment, the Z-box, and uses it to find a pattern $P$ in a text $T$ by computing the Z-array of $P\,\#\,T$. This section states precisely what the box guarantees, and the next one turns that into a proof of the linear running time.

**The invariant.** Before index $i$ is processed, the algorithm holds a box $[l, r)$ with two properties:

- the box is a copy of a prefix: $S[l..r-1] = S[0..r-l-1]$;
- $r$ is the furthest any earlier match reaches: $r = \max_{1 \le j < i} (j + Z[j])$, and $l$ is an index $j$ that attains it. Before the first index, $l = r = 0$.

Inside the box, index $i$ has a **partner** $k = i - l$ in the prefix, and $S[i..r-1] = S[k..r-l-1]$. The partner's Z-value is already known, and four cases arise.

1. **$i \ge r$.** Nothing is known about $S[i..]$, and the comparison starts from scratch.
2. **$i < r$ and $Z[k] < r - i$.** Then $Z[i] = Z[k]$ exactly. The match at $k$ stops at a mismatch that lies inside the copy of the box, and the same mismatch sits at the same offset from $i$.
3. **$i < r$ and $Z[k] > r - i$.** Then $Z[i] = r - i$ exactly. The box ended at $r$ either because $r = n$, and then $Z[i] = n - i = r - i$ trivially, or because $S[r] \ne S[r - l]$. In the second situation, the partner's match is longer than $r - i$, so $S[r - l] = S[r - i]$. Together these give $S[r] \ne S[r - i]$, and the match at $i$ stops at $r$.
4. **$i < r$ and $Z[k] = r - i$.** Then $Z[i] \ge r - i$, and the comparison continues from $S[r]$.

Cases 3 and 4 share the first step: the box supplies $\min(r - i, Z[k])$ characters for free. The C code below handles both the same way, and case 3 then fails at its first comparison.

Take $S$ = `aabaabaaab`, with $n = 10$. The table follows the computation, and Figure 1 shows index 6. In the case column, case 1 compares from scratch, and the other cases compare $Z[k]$ with $r - i$, where $k = i - l$ is the partner.

| $i$ | box | case | $Z[i]$ |
|:--|:--|:--|:--|
| 1 | none | 1 | 1 |
| 2 | $[1, 2)$ | 1 | 0 |
| 3 | $[1, 2)$ | 1 | 5 |
| 4 | $[3, 8)$ | 2: $Z[1] = 1 < 4$ | 1 |
| 5 | $[3, 8)$ | 2: $Z[2] = 0 < 3$ | 0 |
| 6 | $[3, 8)$ | 3: $Z[3] = 5 > 2$ | 2 |
| 7 | $[3, 8)$ | 4: $Z[4] = 1$, +2 | 3 |
| 8 | $[7, 10)$ | 2: $Z[1] = 1 < 2$ | 1 |
| 9 | $[7, 10)$ | 2: $Z[2] = 0 < 1$ | 0 |

The Z-array is $(10, 1, 0, 5, 1, 0, 2, 3, 1, 0)$. Index 3 is the only one where a long match is found by direct comparison, and it sets the box $[3, 8)$ that serves indices 4 to 7. At index 7 the box promises one character, two more comparisons succeed, and the match runs to the end of the string.

![The string aabaabaaab with indices 0 to 9. The box from index 3 up to 8 is shaded, and the prefix aabaa is drawn under it, shifted by 3. Index 6 is outlined; its partner in the prefix is index 3, whose Z-value is 5, but only 2 characters of that match lie inside the box. S[8] differs from the prefix character under it, S[5]. The bottom row is the Z-array 10 1 0 5 1 0 2 3 1 0, and the formula reads Z[6] = min(8 − 6, Z[3]) = min(2, 5) = 2.](figures/z-box.svg)

*Figure 1. The box $[3, 8)$ is a copy of the prefix `aabaa`. Index 6 inherits two characters from its partner, index 3, and the mismatch that ended the box also ends the match at 6.*

<Quiz id="q1" />

### Why the Z-function takes linear time {#z-linear}

The work outside the comparison loop is constant per index, so the running time is decided by the number of character comparisons. Each comparison either succeeds or fails, and the two kinds are counted separately.

- **Failed comparisons.** A failure ends the loop for the current index, so there is at most one per index, at most $n - 1$ in all.
- **Successful comparisons.** At index $i$ the loop starts at position $i$ when $i \ge r$, and at position $r$ in case 4. In cases 2 and 3 the first comparison fails, as the case analysis shows. So every successful comparison matches a character at a position at or beyond the current $r$, and when the loop stops, the new box ends just past the last matched position. So each position of the string is matched successfully at most once in the whole run, and there are at most $n - 1$ successful comparisons.

Together there are at most $2(n - 1)$ comparisons, and the Z-function runs in $\Theta(n)$ time. The direct method, which compares from scratch at every index, makes $n(n-1)/2$ comparisons on a string of $n$ equal letters: 45 for $n = 10$.

```c id="z-core"
// z[i] = length of the longest common prefix of s and s[i..n-1]; z[0] = n
void z_function(const char *s, int n, int z[]) {
    z[0] = n;
    int l = 0, r = 0;                        // the box: s[l..r-1] equals s[0..r-l-1]
    for (int i = 1; i < n; i++) {
        int k = 0;
        if (i < r)                           // inside the box: copy from the prefix
            k = z[i - l] < r - i ? z[i - l] : r - i;
        while (i + k < n) {                  // compare only past what is known
            comparisons++;
            if (s[k] != s[i + k])
                break;
            k++;
        }
        z[i] = k;
        if (i + k > r) {                     // reaches further right: new box
            l = i;
            r = i + k;
        }
    }
}
```

The full program counts the comparisons for three strings of length 10 and then checks the function against the direct method on 10000 random strings.

```text output-of="z.c"
aabaabaaab Z = 10 1 0 5 1 0 2 3 1 0  (16 comparisons, bound 18)
aaaaaaaaaa Z = 10 9 8 7 6 5 4 3 2 1  (9 comparisons, bound 18)
abcdefghij Z = 10 0 0 0 0 0 0 0 0 0  (9 comparisons, bound 18)
10000 random strings: 0 disagreements with brute force
```

<details><summary>Full program</summary>

```c title="z.c"
#include <stdio.h>
#include <string.h>

static long comparisons;                     // character comparisons in z_function

// z[i] = length of the longest common prefix of s and s[i..n-1]; z[0] = n
void z_function(const char *s, int n, int z[]) {
    z[0] = n;
    int l = 0, r = 0;                        // the box: s[l..r-1] equals s[0..r-l-1]
    for (int i = 1; i < n; i++) {
        int k = 0;
        if (i < r)                           // inside the box: copy from the prefix
            k = z[i - l] < r - i ? z[i - l] : r - i;
        while (i + k < n) {                  // compare only past what is known
            comparisons++;
            if (s[k] != s[i + k])
                break;
            k++;
        }
        z[i] = k;
        if (i + k > r) {                     // reaches further right: new box
            l = i;
            r = i + k;
        }
    }
}

static int brute_z(const char *s, int n, int i) {
    int k = 0;
    while (i + k < n && s[k] == s[i + k])
        k++;
    return k;
}

static unsigned rng = 2463534242u;           // xorshift32: the same strings on every run
static unsigned next(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void show(const char *s) {
    int n = (int)strlen(s), z[64];
    comparisons = 0;
    z_function(s, n, z);
    printf("%-10s Z =", s);
    for (int i = 0; i < n; i++)
        printf(" %d", z[i]);
    printf("  (%ld comparisons, bound %d)\n", comparisons, 2 * (n - 1));
}

int main(void) {
    show("aabaabaaab");
    show("aaaaaaaaaa");
    show("abcdefghij");
    int tests = 10000, bad = 0;
    for (int t = 0; t < tests; t++) {        // random strings over {a, b}, lengths 1 to 40
        char s[41];
        int n = 1 + (int)(next() % 40), z[40];
        for (int i = 0; i < n; i++)
            s[i] = (char)('a' + next() % 2);
        s[n] = '\0';
        comparisons = 0;
        z_function(s, n, z);
        for (int i = 1; i < n; i++)
            if (z[i] != brute_z(s, n, i))
                bad++;
        if (comparisons > 2 * (n - 1))
            bad++;
    }
    printf("%d random strings: %d disagreements with brute force\n", tests, bad);
    return 0;
}
```

</details>

The string of ten `a`s is the worst case of the direct method and one of the cheapest here. At index 1 nine comparisons succeed and the box becomes $[1, 10)$, which covers the rest of the string. Every later index falls under case 3 or 4 with $r = n$, so the box supplies the whole answer and the loop makes no comparison at all. The string `aabaabaaab` needs 16 comparisons, 8 successful and 8 failed, within the bound of 18.

<Quiz id="q2" />

### What the Z-array answers {#z-uses}

Pattern matching is the best known use: on $P\,\#\,T$, every index in the text part with $Z[i] = |P|$ is an occurrence, overlapping ones included. The array answers several other questions in one pass.

**Borders and periods.** If $i + Z[i] = n$, the suffix starting at $i$ equals a prefix of $S$, so $S$ has a **border** of length $n - i$, a string that is both a proper prefix and a suffix. The smallest such $i \ge 1$ is the **smallest period** $p$ of $S$, meaning $S[j] = S[j + p]$ for every valid $j$. The string is a repetition of a shorter string exactly when $p < n$ and $p$ divides $n$. For `aabaabaab`, with $n = 9$, the Z-array is $(9, 1, 0, 6, 1, 0, 3, 1, 0)$. The indices with $i + Z[i] = 9$ are 3 and 6, so the borders have lengths 6 and 3, the smallest period is 3, and since 3 divides 9 the string is `aab` three times. The string-matching chapter reaches the same test through the prefix function in [Repeated Substring Pattern](/string-matching#interview).

**How often each prefix occurs.** The prefix of length $q$ occurs at index $i$ exactly when $Z[i] \ge q$. Count how many indices have each Z-value, then add the counts from the largest value down. The running total at $q$ is the number of occurrences of the prefix of length $q$, and all of them come out in $\Theta(n)$ time. In `aabaabaab`, the prefix `a` occurs 6 times, at indices 0, 1, 3, 4, 6 and 7, and the prefix `aab` occurs 3 times, at 0, 3 and 6.

**The Z-function or the prefix function?** The [prefix function](/string-matching#prefix-function) of KMP holds the same information: each can be computed from the other in linear time. The prefix function looks back from each position and suits streaming text, since it never needs characters beyond the current one. The Z-function looks forward from each position, which is the natural form for questions that begin "from here, how much of the start of the string ...". Interviewers accept either for pattern matching. For a question about the start of the string, Z is usually quicker to get right.

> [!DEEPER] Going deeper: more from the Z-array
>
> - **From Z to the prefix function.** A match of length $Z[i]$ starting at $i$ says that, for every $j < Z[i]$, the prefix of length $j + 1$ ends at position $i + j$, so $\pi[i + j] \ge j + 1$. Taking the largest such value at each position gives $\pi$. Scanning each match from its far end and stopping at the first position already set keeps the conversion linear, because each position is set once.
> - **Distinct substrings in $O(n^2)$.** Build the string one character $c$ at a time. The substrings that are new when $c$ is appended are the suffixes of the new string that occurred nowhere before. Reverse the new string and compute its Z-array: the largest Z-value at an index $\ge 1$ is the longest suffix that already occurred, and every longer suffix is new. This gives the count of distinct substrings in $O(n^2)$ time and $O(n)$ space, which is often enough for $n$ in the low thousands. Suffix arrays and suffix automata do it in $O(n \log n)$ or $O(n)$.
> - **Comparing with a reversed string.** The Z-array of $\text{reverse}(P)\,\#\,\text{reverse}(T)$ gives the longest common suffix of $P$ and every prefix of $T$. Combined with the forward Z-array, it decides in linear time where $T$ contains $P$ with at most one character changed: at shift $s$, the prefix match plus the suffix match must reach $|P| - 1$.

<Quiz id="q3" />

## Palindromes around every centre {#palindromes}

A palindrome reads the same in both directions, like `abcba` or `abba`. Every palindrome has a centre: a character for odd length and the gap between two characters for even length. A string of length $n$ has $2n - 1$ possible centres, and around each centre the palindromes are nested: if `abcba` is a palindrome, so are `bcb` and `c`. So one number per centre, the length of the longest palindrome around it, describes every palindromic substring.

The direct method expands around each centre while the characters on both sides agree. It is short, it is the usual first answer in an interview, and its cost is one comparison per palindrome found plus one failure per centre. On a string of $n$ equal letters every substring is a palindrome. With $n = 1000$ the expansion makes 499500 successful comparisons, one for each palindromic substring of length at least 2. Manacher's algorithm, published by Glenn Manacher in 1975, finds the same lengths for every centre in $\Theta(n)$ time.

### Separators make every palindrome odd {#separators}

Odd and even palindromes have different kinds of centre, and handling both normally takes two arrays and two loops. A transformation removes the difference. Put a separator `#` between every two characters and at both ends:

$$
t = \#\,s_0\,\#\,s_1\,\#\,\cdots\,\#\,s_{n-1}\,\#,
$$

a string of length $2n + 1$ with the characters of $s$ at the odd positions, $s_j$ at $2j + 1$. Every palindrome of $s$ becomes an odd-length palindrome of $t$, centred on a letter if its length in $s$ is odd and on a separator if it is even. Its **radius** in $t$, the number of characters on each side of the centre, equals its length in $s$, and it starts in $s$ at index $(x - p[x])/2$, where $x$ is the centre in $t$ and $p[x]$ the radius.

![Two strings with separators. Top: aba becomes # a # b # a #, indices 0 to 6, with radii 0 1 0 3 0 1 0; the palindrome centred on b at index 3 has radius 3, the length of aba. Bottom: abba becomes # a # b # b # a #, indices 0 to 8, with radii 0 1 0 1 4 1 0 1 0; the palindrome centred on the separator at index 4 has radius 4, the length of abba.](figures/separators.svg)

*Figure 2. With separators, `aba` is centred on a letter and `abba` on a separator, and in both cases the radius in $t$ is the length in $s$.*

The separator does not even have to be a character that is missing from $s$. An expansion around $x$ compares $t[x - d]$ with $t[x + d]$, two positions of the same parity, so separators are only ever compared with separators and letters with letters. The program below never builds $t$: a small function returns `#` for an even position of $t$ and $s_j$ for position $2j + 1$.

<Quiz id="q4" />

### The mirror argument {#mirror}

Manacher's algorithm computes the radii $p[0], \dots, p[2n]$ of $t$ from left to right and keeps one remembered palindrome, the one found so far whose right end $r$ is furthest right. Its centre is $c$, so it spans $t[2c - r .. r]$. A palindrome is its own mirror image, so for an index $i$ with $c < i < r$, everything near $i$ inside the span looks exactly like the reflected surroundings of the **mirror index** $j = 2c - i$, whose radius is already known. The cases are the same as for the Z-box.

1. **$i \ge r$.** Nothing is known, and expansion starts from radius 0.
2. **$p[j] < r - i$.** Then $p[i] = p[j]$ exactly. The palindrome around $j$ and the mismatch that ends it lie inside the span, and the reflection carries both to $i$.
3. **$p[j] > r - i$.** Then $p[i] = r - i$ exactly. Let $l = 2c - r$ be the left end of the span. The span stops either at the end of $t$, where $p[i] = r - i$ trivially, or because $t[l - 1] \ne t[r + 1]$. In the second situation, the palindrome around $j$ reaches past $l$, so $t[l - 1]$ equals its reflection about $j$, which lies inside the span; reflecting that position about $c$ lands on $t[2i - r - 1]$. So $t[2i - r - 1] = t[l - 1] \ne t[r + 1]$, and these two positions are at distance $r - i + 1$ on either side of $i$.
4. **$p[j] = r - i$.** Then $p[i] \ge r - i$, and expansion continues from radius $r - i$.

Take $s$ = `ababcba`, so $t$ = `#a#b#a#b#c#b#a#` with 15 characters. Its radii are

$$
p = (0, 1, 0, 3, 0, 3, 0, 1, 0, 5, 0, 1, 0, 1, 0).
$$

At index 3 nothing is known and expansion finds radius 3, the palindrome `aba`, so $c = 3$ and $r = 6$. At index 5 the mirror is index 1 with radius 1, equal to $r - i = 1$, which is case 4; expansion continues and stops at radius 3, the palindrome `bab`, with $c = 5$ and $r = 8$. At index 7 the mirror is index 3, with radius $3 > r - i = 1$, so case 3 gives $p[7] = 1$ with no comparison that succeeds. Index 9 lies at $r$ or beyond, and expansion finds radius 5, the palindrome `abcba`, with $c = 9$ and $r = 14$. At index 11 the mirror is index 7, whose radius 1 is less than $r - i = 3$, so case 2 copies $p[11] = 1$. Figure 3 shows the steps at indices 7 and 11.

![The string # a # b # a # b # c # b # a # with indices 0 to 14, drawn twice. Top panel, labelled copy: the palindrome around centre 9 spans indices 4 to 14; index 7 and index 11 are marked as mirror images, and the radius-1 palindrome around 7 is copied to 11. Bottom panel, labelled cut: the palindrome around centre 5 spans indices 2 to 8; the palindrome around the mirror index 3 spans 0 to 6 and sticks out past index 2, so index 7 gets radius 8 − 7 = 1. The characters t[1] = a and t[9] = c are outlined in red: they differ, which is why the palindrome at 5 stops.](figures/mirror.svg)

*Figure 3. Two cases of the mirror argument on `ababcba`. Top: the mirror's palindrome lies inside the span and is copied. Bottom: the mirror's palindrome sticks out, and the answer is cut at the span's end.*

<Quiz id="q5" />

### Manacher's algorithm in C {#manacher-code}

The proof of linear time is the Z-function's proof again. A failed comparison ends the expansion at its centre, so there are at most $2n + 1$ of them. Every successful comparison extends a palindrome past the current right end $r$, after which $r$ moves at least that far, so each position of $t$ is matched at most once. There are at most $2n$ successful comparisons, the whole algorithm takes $\Theta(n)$ time, and on the string of 1000 equal letters it makes 1999 comparisons instead of 499500.

```c id="manacher-core"
// t = "#s0#s1#...#" has length 2n + 1; read it without building it
static char at(const char *s, int x) { return x % 2 ? s[x / 2] : '#'; }

// p[x] = radius of the longest palindrome of t centred at x. It is also the
// length of the palindrome of s it stands for, which starts at (x - p[x]) / 2.
void manacher(const char *s, int n, int p[]) {
    int m = 2 * n + 1, c = 0, r = 0;        // t[2c-r..r] reaches furthest right
    for (int i = 0; i < m; i++) {
        int k = 0;
        if (i < r) {                         // inside: start from the mirror
            int j = 2 * c - i;
            k = p[j] < r - i ? p[j] : r - i;
        }
        while (i - k - 1 >= 0 && i + k + 1 < m
               && at(s, i - k - 1) == at(s, i + k + 1))
            k++;
        p[i] = k;
        if (i + k > r) {                     // reaches further right: new centre
            c = i;
            r = i + k;
        }
    }
}
```

The program prints the radii for `ababcba` and `abba`, the longest palindrome of each, and the number of palindromic substrings, counted by position. A centre with radius $p[x]$ has palindromes of lengths $p[x], p[x] - 2, \dots$ down to 1 or 2, which makes $\lfloor (p[x] + 1)/2 \rfloor$ of them, and the sum over all centres is the total. The program then checks every radius against direct expansion on 10000 random strings.

```text output-of="manacher.c"
ababcba
  p = 0 1 0 3 0 3 0 1 0 5 0 1 0 1 0
  longest abcba, 11 palindromic substrings
abba
  p = 0 1 0 1 4 1 0 1 0
  longest abba, 6 palindromic substrings
10000 random strings: 0 disagreements with brute force
```

<SeeLink src="verify/see/manacher.c" label="Step through Manacher's algorithm in See" />

<details><summary>Full program</summary>

```c title="manacher.c"
#include <stdio.h>
#include <string.h>

// t = "#s0#s1#...#" has length 2n + 1; read it without building it
static char at(const char *s, int x) { return x % 2 ? s[x / 2] : '#'; }

// p[x] = radius of the longest palindrome of t centred at x. It is also the
// length of the palindrome of s it stands for, which starts at (x - p[x]) / 2.
void manacher(const char *s, int n, int p[]) {
    int m = 2 * n + 1, c = 0, r = 0;        // t[2c-r..r] reaches furthest right
    for (int i = 0; i < m; i++) {
        int k = 0;
        if (i < r) {                         // inside: start from the mirror
            int j = 2 * c - i;
            k = p[j] < r - i ? p[j] : r - i;
        }
        while (i - k - 1 >= 0 && i + k + 1 < m
               && at(s, i - k - 1) == at(s, i + k + 1))
            k++;
        p[i] = k;
        if (i + k > r) {                     // reaches further right: new centre
            c = i;
            r = i + k;
        }
    }
}

static int brute_radius(const char *s, int n, int x) {   // expand around x in t
    int k = 0;
    while (x - k - 1 >= 0 && x + k + 1 < 2 * n + 1 && at(s, x - k - 1) == at(s, x + k + 1))
        k++;
    return k;
}

static unsigned rng = 2463534242u;           // xorshift32: the same strings on every run
static unsigned next(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void show(const char *s) {
    int n = (int)strlen(s), p[129], best = 0;
    long count = 0;
    manacher(s, n, p);
    printf("%s\n  p =", s);
    for (int x = 0; x < 2 * n + 1; x++) {
        printf(" %d", p[x]);
        count += (p[x] + 1) / 2;             // palindromes centred at x
        if (p[x] > p[best])
            best = x;
    }
    printf("\n  longest %.*s, %ld palindromic substrings\n",
           p[best], s + (best - p[best]) / 2, count);
}

int main(void) {
    show("ababcba");
    show("abba");
    int tests = 10000, bad = 0;
    for (int t = 0; t < tests; t++) {        // random strings over {a, b}, lengths 1 to 40
        char s[41];
        int n = 1 + (int)(next() % 40), p[81];
        for (int i = 0; i < n; i++)
            s[i] = (char)('a' + next() % 2);
        s[n] = '\0';
        manacher(s, n, p);
        for (int x = 0; x < 2 * n + 1; x++)
            if (p[x] != brute_radius(s, n, x))
                bad++;
    }
    printf("%d random strings: %d disagreements with brute force\n", tests, bad);
    return 0;
}
```

</details>

For `ababcba` the 11 palindromes are the 7 single letters, `aba`, `bab`, `bcb` and `abcba`. The longest is found at centre 9 with radius 5, and it starts in $s$ at index $(9 - 5)/2 = 2$.

With the radii in hand, the question "is $s[a..b]$ a palindrome?" takes constant time. Its centre in $t$ is $x = a + b + 1$, and it is a palindrome exactly when $p[x] \ge b - a + 1$. For `ababcba`, the substring $s[2..6]$ = `abcba` has centre $x = 9$ and $p[9] = 5 \ge 5$, so it is one. Palindrome partitioning and other dynamic programs over substrings use this test instead of a quadratic table.

> [!DEEPER] Going deeper: two arrays, and what Manacher was after
>
> - Many references write Manacher's algorithm without separators, as two arrays over $s$: $d_1[j]$, the number of odd palindromes centred at $s_j$, and $d_2[j]$, the number of even palindromes whose right half starts at $s_j$. They are the same numbers in another layout: $d_1[j] = (p[2j + 1] + 1)/2$ and $d_2[j] = p[2j]/2$. The two-array form saves the factor 2 in memory and needs two nearly identical loops.
> - Manacher's paper of 1975 is titled after a narrower problem, finding the smallest initial palindrome of a string "on-line", that is, while the string is read one character at a time. The algorithm is **online** in this sense: $p[x]$ is final as soon as the scan has read position $x + p[x] + 1$, the first character that breaks the palindrome, so every character is read in order and only once past the right end, which is why it suits streams.
> - Two other structures answer palindrome questions in linear time. The **palindromic tree** (eertree) stores each distinct palindromic substring once, at most $n$ of them, which makes counting distinct palindromes easy. Suffix structures built on $s\,\#\,\text{reverse}(s)$ answer palindrome queries too, with more machinery.

## Hashing substrings {#hashing}

The Z-function and Manacher's algorithm answer fixed questions about prefixes and centres. Many problems need something more flexible: compare $s[a..a+L-1]$ with $s[b..b+L-1]$ for arbitrary $a$, $b$ and $L$, perhaps a million times. Hashing does that with one integer comparison per question.

### Prefix hashes compare any two substrings in O(1) {#prefix-hashes}

The [polynomial hash](/hashing#string-hashing) of a string $x_0 x_1 \dots x_{L-1}$ with base $B$ and modulus $M$ is $\bigl(\sum_t x_t B^{L-1-t}\bigr) \bmod M$, and Rabin-Karp [rolls it](/string-matching#rolling-hash) along a text one window at a time (that chapter calls the base $d$ and the modulus $q$). To reach every substring, store the hash of every prefix instead. With $v(c)$ the value of character $c$,

$$
\begin{aligned}
H[0] &= 0,\\
H[i+1] &= \bigl(H[i] \cdot B + v(s_i)\bigr) \bmod M,
\end{aligned}
$$

and the powers $B^0, B^1, \dots$ modulo $M$ in a second array. The prefix of length $r$ splits into the prefix of length $l$, shifted left by $r - l$ places, followed by $s[l..r-1]$:

$$
\begin{aligned}
H[r] &\equiv H[l] \cdot B^{r-l}\\
&\quad + h(s[l..r-1]),\\
h(s[l..r-1]) &\equiv H[r]\\
&\quad - H[l] \cdot B^{r-l} \pmod M.
\end{aligned}
$$

Two multiplications and a subtraction give the hash of any substring. With digits, base 10 and $M = 97$, the hash of a digit string is its value modulo 97. For $s$ = `31415926` the prefix hashes are $0, 3, 31, 23, 37, 84, 73, 53, 51$, and the substring $s[2..5]$ = `4159` gets

$$
\begin{aligned}
H[6] - H[2] \cdot 10^4 &\equiv 73 - 31 \cdot 9\\
&= -206 \equiv 85 \pmod{97},
\end{aligned}
$$

using $10^4 \equiv 9$. Directly, $4159 = 97 \cdot 42 + 85$, the same 85.

![The digits 3 1 4 1 5 9 2 6 at indices 0 to 7, with 4159 at indices 2 to 5 shaded. Under each boundary i is H[i]: 0, 3, 31, 23, 37, 84, 73, 53, 51, with H[2] = 31 and H[6] = 73 in bold. Below: H[6] − H[2] · 10⁴ ≡ 73 − 31 · 9 = −206 ≡ 85 (mod 97), and 4159 = 97 · 42 + 85.](figures/prefix-hash.svg)

*Figure 4. The hash of the window `4159` comes from the two prefix hashes at its ends.*

Equal substrings always get equal hashes. Different substrings get different hashes except for an occasional **false match**, the [spurious hit](/string-matching#rabin-karp) of Rabin-Karp, whose probability is the subject of the next three sections. With $n$ characters the preparation takes $\Theta(n)$ time and two arrays of $n + 1$ numbers, and every comparison afterwards takes $O(1)$ time.

Three details decide whether the C code is right. First, every product must fit in its type: with $M = 10^9 + 7 < 2^{30}$, a product of two remainders is below $2^{60}$ and fits in `uint64_t`, while signed `int` arithmetic would overflow, which is [undefined behaviour in C](/math-and-number-theory#overflow). Second, the difference $H[r] - H[l] \cdot B^{r-l}$ can be below zero. With signed types C's `%` then [keeps the sign of the left operand](/math-and-number-theory#modular). With `uint64_t` the subtraction wraps modulo $2^{64}$, which is not a multiple of $M$. Either way the remainder is wrong, so the code adds $M$ before subtracting. Third, the character values must be nonzero and smaller than the base. If `a` had value 0, the strings `b` and `ab` would get the same hash, which does no harm while only substrings of equal length are compared and gives wrong answers as soon as hashes of different lengths go into one set. If the base is not larger than every character value, different strings collide before any modulus is taken: with base 10 and values up to 26, the value pairs $(1, 11)$ and $(2, 1)$ both give 21. For lowercase text, the byte values 97 to 122 with $B = 131$ satisfy both rules; for arbitrary bytes the base must exceed 255.

```c id="hash-core"
#define MAXN 2000
static uint64_t B = 131, M = 1000000007;     // base and prime modulus
static uint64_t h[MAXN + 1], pw[MAXN + 1];

// h[i] = hash of the prefix s[0..i-1], pw[i] = B^i mod M
void build(const char *s, int n) {
    h[0] = 0;
    pw[0] = 1;
    for (int i = 0; i < n; i++) {
        h[i + 1] = (h[i] * B + (unsigned char)s[i]) % M;
        pw[i + 1] = pw[i] * B % M;
    }
}

// hash of s[l..r-1] in O(1); adding M keeps the difference from going below zero
uint64_t sub(int l, int r) {
    return (h[r] + M - h[l] * pw[r - l] % M) % M;
}
```

The program hashes `abracadabra`, then compares 100000 random pairs of substrings, of lengths 20 to 39, of a random string over `a` and `b`. It counts the pairs that are really equal and the different pairs that the hash calls equal, once with the tiny prime 1009 as modulus and once with $10^9 + 7$.

```text output-of="hash.c"
abra at 0: 219761636, abra at 7: 219761636, abrac at 0: 788774219
M = 1009       100000 pairs, 56 equal, 100 false matches
M = 1000000007 100000 pairs, 56 equal, 0 false matches
```

<details><summary>Full program</summary>

```c title="hash.c"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define MAXN 2000
static uint64_t B = 131, M = 1000000007;     // base and prime modulus
static uint64_t h[MAXN + 1], pw[MAXN + 1];

// h[i] = hash of the prefix s[0..i-1], pw[i] = B^i mod M
void build(const char *s, int n) {
    h[0] = 0;
    pw[0] = 1;
    for (int i = 0; i < n; i++) {
        h[i + 1] = (h[i] * B + (unsigned char)s[i]) % M;
        pw[i + 1] = pw[i] * B % M;
    }
}

// hash of s[l..r-1] in O(1); adding M keeps the difference from going below zero
uint64_t sub(int l, int r) {
    return (h[r] + M - h[l] * pw[r - l] % M) % M;
}

static unsigned rng = 2463534242u;           // xorshift32: the same strings on every run
static unsigned next(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void experiment(const char *s, int n, uint64_t mod) {
    M = mod;
    build(s, n);
    rng = 88172645u;                         // the same pairs for every modulus
    int pairs = 100000, same = 0, fake = 0;
    for (int t = 0; t < pairs; t++) {        // two random substrings of length 20 to 39
        int len = 20 + (int)(next() % 20);
        int i = (int)(next() % (unsigned)(n - len + 1));
        int j = (int)(next() % (unsigned)(n - len + 1));
        int eq = memcmp(s + i, s + j, (size_t)len) == 0;
        same += eq;
        if (!eq && sub(i, i + len) == sub(j, j + len))
            fake++;                          // equal hashes, different strings
    }
    printf("M = %-10llu %d pairs, %d equal, %d false matches\n",
           (unsigned long long)mod, pairs, same, fake);
}

int main(void) {
    const char *w = "abracadabra";
    build(w, (int)strlen(w));
    printf("abra at 0: %llu, abra at 7: %llu, abrac at 0: %llu\n",
           (unsigned long long)sub(0, 4), (unsigned long long)sub(7, 11),
           (unsigned long long)sub(0, 5));
    static char s[MAXN + 1];
    for (int i = 0; i < MAXN; i++)           // a random string over {a, b}
        s[i] = (char)('a' + next() % 2);
    experiment(s, MAXN, 1009);
    experiment(s, MAXN, 1000000007);
    return 0;
}
```

</details>

The two copies of `abra` share the hash 219761636, as they must. With the modulus 1009, 100 of the 99944 different pairs were reported equal, close to the 99 expected if one different pair in 1009 collides. With $10^9 + 7$ none were. The same prefix arrays give other answers quickly. The longest common prefix of two suffixes is found by [binary search on the answer](/binary-search#on-the-answer) over the length, because if the first $L$ characters agree, so do the first $L - 1$, and each step costs one hash comparison. A substring is a palindrome when its hash equals the hash of the same piece of the reversed string. The distinct substrings of one length are counted by putting their hashes in a set.

<Quiz id="q6" />

### How likely is a false match? {#collision-probability}

Take two different strings $x$ and $y$ of length $L$, with character values below $M$, and a prime $M$. Their hashes agree exactly when the base $B$ is a root, modulo $M$, of the difference polynomial

$$
D(z) = \sum_{t=0}^{L-1} (x_t - y_t)\, z^{L-1-t}.
$$

$D$ has degree at most $L - 1$ and is not the zero polynomial, because $x$ and $y$ differ somewhere. Modulo a prime, such a polynomial has at most $L - 1$ roots. If the program picks $B$ uniformly at random from $0$ to $M - 1$, independently of the strings, then

$$
\Pr[\text{false match}] \le \frac{L - 1}{M}.
$$

This bound holds for every pair of strings, including ones chosen by an adversary who knows the algorithm but not the base. For $L = 10^5$ and $M = 10^9 + 7$ it is about $1 \times 10^{-4}$ per comparison. On typical inputs the hash behaves like a random function, and a false match has probability close to $1/M$, which is about $1 \times 10^{-9}$. The experiment with $M = 1009$ shows that behaviour.

Over many comparisons the probabilities add up, at most. With $q$ comparisons, the **union bound** gives at most $q(L - 1)/M$ for the chance of any false match. A program that makes $10^6$ comparisons of substrings of length about 1000 cannot promise better than $10^6 \cdot 999 / M \approx 1$, which is no guarantee at all, even though the typical-case estimate $q/M \approx 1 \times 10^{-3}$ is reassuring. The guarantee improves by making $M$ larger, which the next two sections do.

### Many hashes at once: the birthday bound {#birthday}

Putting hashes in a set compares every pair of them at once. With $n$ different strings there are $n(n-1)/2$ pairs, and if each pair collides with probability about $1/M$, the expected number of colliding pairs is

$$
E \approx \frac{n(n-1)}{2M}.
$$

This is the [birthday problem](/hashing#collisions) again. For $n = 10^5$ and $M = 10^9 + 7$, $E \approx 5.00$, and the probability that no pair collides is about $e^{-5} \approx 0.0067$. A collision becomes more likely than not at about $1.18\sqrt{M}$ strings, around 37233 for this modulus. A single modulus near $10^9$ is therefore fine for a few thousand comparisons and unsafe for a set of $10^5$ hashes. The program below hashes 100000 random strings of length 20 and counts the pairs of different strings that share a hash.

```text output-of="birthday.c"
100000 random strings of length 20
one modulus:  9 pairs share a hash (expected 5.00)
two moduli:   0 pairs share both hashes
```

<details><summary>Full program</summary>

```c title="birthday.c"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define N 100000                             // strings
#define L 20                                 // characters each
static char str[N][L + 1];
static uint64_t key[N];
static int idx[N];

static unsigned rng = 2463534242u;           // xorshift32: the same strings on every run
static unsigned next(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static uint64_t poly(const char *s, uint64_t b, uint64_t m) {
    uint64_t h = 0;
    for (int i = 0; s[i]; i++)
        h = (h * b + (unsigned char)s[i]) % m;
    return h;
}

static int by_key(const void *a, const void *b) {
    uint64_t x = key[*(const int *)a], y = key[*(const int *)b];
    return (x > y) - (x < y);
}

// sorts the strings by key and counts pairs of different strings with equal keys
static long colliding_pairs(void) {
    for (int i = 0; i < N; i++)
        idx[i] = i;
    qsort(idx, N, sizeof idx[0], by_key);
    long pairs = 0;
    for (int a = 0, b; a < N; a = b) {
        for (b = a + 1; b < N && key[idx[b]] == key[idx[a]]; b++)
            ;
        for (int x = a; x < b; x++)          // every pair inside a run of equal keys
            for (int y = x + 1; y < b; y++)
                pairs += strcmp(str[idx[x]], str[idx[y]]) != 0;
    }
    return pairs;
}

int main(void) {
    const uint64_t M1 = 1000000007, M2 = 998244353;
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < L; j++)
            str[i][j] = (char)('a' + next() % 26);
        str[i][L] = '\0';
    }
    for (int i = 0; i < N; i++)
        key[i] = poly(str[i], 131, M1);
    printf("%d random strings of length %d\n", N, L);
    printf("one modulus:  %ld pairs share a hash (expected %.2f)\n",
           colliding_pairs(), (double)N * (N - 1) / 2 / (double)M1);
    for (int i = 0; i < N; i++)              // two hashes packed into one 64-bit key
        key[i] = poly(str[i], 131, M1) * M2 + poly(str[i], 137, M2);
    printf("two moduli:   %ld pairs share both hashes\n", colliding_pairs());
    return 0;
}
```

</details>

The count of a rare event is itself random. For this set of strings it came out at 9, and for other sets it lands anywhere from about 1 to 10, but it is almost never 0.

<Quiz id="q7" />

### Double hashing {#double-hashing}

The cure is a larger modulus, and the usual way to get one without wider arithmetic is to compute two independent hashes, with $(B_1, M_1)$ and $(B_2, M_2)$, and treat a pair as equal only when both agree. A false match now needs both hashes to collide, so its probability is about $1/(M_1 M_2)$. With $M_1 = 10^9 + 7$ and $M_2 = 998244353$ that is about $1 \times 10^{-18}$, and the expected number of colliding pairs among $10^5$ strings drops from 5 to about $5 \times 10^{-9}$. The second line of the output above shows no collision. The two remainders pack into one 64-bit key as $h_1 M_2 + h_2$, which is below $2^{60}$, so a set of keys still needs only one comparison per pair. The cost is twice the arithmetic and twice the memory.

The name has a second meaning. In hash tables, [double hashing](/open-addressing#double-hashing) is an open-addressing probe sequence that uses a second hash function to choose the step. The two ideas share only the use of two hash functions.

### Hashing modulo 2^64 {#mod-2-64}

A tempting shortcut skips the modulus and lets `uint64_t` arithmetic wrap, which computes the hash modulo $2^{64}$ for free. The bound on false matches relied on a prime modulus, and $2^{64}$ is not prime, so the bound no longer holds. For an even base the failure is immediate. $B^{64}$ is then a multiple of $2^{64}$, so a character 64 or more places from the end no longer affects the hash at all, and for $B = 256 = 2^8$ only the last 8 characters count.

For an odd base the failure is subtler and just as complete. The **Thue-Morse** string $x$ has `b` at position $t$ when $t$ has an odd number of 1-bits and `a` otherwise, so it begins `abbabaab`; let $y$ be $x$ with `a` and `b` swapped. For length $2^{10} = 1024$, $x$ and $y$ have the same hash modulo $2^{64}$ for every odd base.

```text output-of="thue.c"
x = abbabaabbaababba...  y = baababbaabbabaab...
mod 2^64, base 31: equal
mod 2^64, base 131: equal
mod 2^64, base 12345: equal
mod 2^64, base 1000003: equal
mod 2^64, base 11400714819323198485: equal
mod 1000000007, base 131: different
mod 2^64, base 256, azzzzzzzz and bzzzzzzzz: equal
```

<details><summary>Full program</summary>

```c title="thue.c"
#include <stdio.h>
#include <stdint.h>

#define N 1024                               // 2^10 characters

static uint64_t hash64(const char *s, int n, uint64_t b) {   // wraps modulo 2^64
    uint64_t h = 0;
    for (int i = 0; i < n; i++)
        h = h * b + (unsigned char)s[i];
    return h;
}

static uint64_t hash_mod(const char *s, int n, uint64_t b, uint64_t m) {
    uint64_t h = 0;
    for (int i = 0; i < n; i++)
        h = (h * b + (unsigned char)s[i]) % m;
    return h;
}

int main(void) {
    static char x[N], y[N];
    int bit[N];
    bit[0] = 0;
    for (int i = 1; i < N; i++)              // Thue-Morse: parity of the 1-bits of i
        bit[i] = bit[i / 2] ^ (i % 2);
    for (int i = 0; i < N; i++) {
        x[i] = bit[i] ? 'b' : 'a';
        y[i] = bit[i] ? 'a' : 'b';           // the same string with a and b swapped
    }
    printf("x = %.16s...  y = %.16s...\n", x, y);
    uint64_t odd[] = {31, 131, 12345, 1000003, 11400714819323198485u};
    for (int k = 0; k < 5; k++)
        printf("mod 2^64, base %llu: %s\n", (unsigned long long)odd[k],
               hash64(x, N, odd[k]) == hash64(y, N, odd[k]) ? "equal" : "different");
    printf("mod 1000000007, base 131: %s\n",
           hash_mod(x, N, 131, 1000000007) == hash_mod(y, N, 131, 1000000007)
               ? "equal" : "different");
    char u[] = "azzzzzzzz", v[] = "bzzzzzzzz";   // 256^8 = 2^64: only the last 8 count
    printf("mod 2^64, base 256, %s and %s: %s\n", u, v,
           hash64(u, 9, 256) == hash64(v, 9, 256) ? "equal" : "different");
    return 0;
}
```

</details>

Inputs like these appear on purpose wherever an attacker or a test writer knows the hash. Hash tables in web servers keyed by request parameters were slowed to a crawl this way, and programming contests include such strings to break solutions that hash modulo $2^{64}$.

> [!DEEPER] Going deeper: why Thue-Morse collides, and a 61-bit modulus
>
> - Swapping `a` and `b` changes each character value by $\pm 1$, with the sign given by the Thue-Morse bit. The Thue-Morse signs satisfy $\sum_{t < 2^k} (-1)^{b_t} z^t = \prod_{j < k} \bigl(1 - z^{2^j}\bigr)$, so the difference of the two hashes is, up to sign, $\prod_{j=0}^{k-1} \bigl(B^{2^j} - 1\bigr)$.
> - For odd $B$, $B - 1$ is even, and $B^2 - 1 = (B - 1)(B + 1)$ is a multiple of 8, because one of two consecutive even numbers is a multiple of 4. Each further squaring multiplies by another even factor: $B^{2^j} - 1 = (B^{2^{j-1}} - 1)(B^{2^{j-1}} + 1)$. So $B^{2^j} - 1$ is a multiple of $2^{j+2}$ for $j \ge 1$, and the product for $k = 10$ is a multiple of $2^{1 + 3 + 4 + \cdots + 11} = 2^{64}$. The difference is 0 modulo $2^{64}$.
> - A prime modulus near $2^{64}$ keeps the speed of one hash with the safety of a large modulus. The Mersenne prime $2^{61} - 1$ is the common choice. Products of two remainders need 122 bits, which GCC and Clang provide as the non-standard type `unsigned __int128`, and reducing modulo $2^{61} - 1$ takes a shift, a mask and an addition instead of a division.

<Quiz id="q8" />

### A checklist of what goes wrong {#pitfalls}

Each item below has broken real programs.

- **Treating equal hashes as proof.** A hash comparison can report two different strings as equal. When a wrong answer is costly, confirm each reported match by comparing characters; the answer is then always right, and only the running time depends on luck.
- **Overflow.** The product $H \cdot B$ must fit before the remainder is taken. Use a modulus below $2^{31}$ with 64-bit unsigned products, or $2^{61} - 1$ with 128-bit products. Signed overflow is undefined behaviour.
- **A negative difference.** $H[r] - H[l] \cdot B^{r-l}$ can be below zero: signed `%` keeps the sign and unsigned arithmetic wraps; add $M$ first.
- **Bad character values.** Map characters to values from 1 up, and keep the base above the largest value.
- **A modulus too small for the number of hashes.** With $n$ hashes in one set, $M$ must be much larger than $n^2$; for $n = 10^5$ that means double hashing or a 61-bit modulus.
- **A known base.** Against inputs chosen by someone else, pick the base at random when the program starts, from a source the input cannot predict, and never hash modulo $2^{64}$.

## Choosing among the tools {#choosing}

The table lists which tool fits which question for a string of length $n$ (and a pattern of length $m$).

| The question | The tool | Cost |
|:--|:--|:--|
| every occurrence of a pattern | Z on $P\,\#\,T$, or KMP | $\Theta(n + m)$ |
| borders, periods, how often each prefix occurs | Z-array | $\Theta(n)$ |
| longest palindrome, all palindromes, is $s[a..b]$ one | Manacher | $\Theta(n)$, then $O(1)$ per question |
| equality of arbitrary substrings | prefix hashes | $\Theta(n)$, then $O(1)$ per question |
| longest common prefix of two suffixes | prefix hashes and binary search | $O(\log n)$ per question |
| longest substring that occurs twice | binary search on the length, hash set | $O(n \log n)$ expected |

The last row is the method that [the string-matching chapter](/string-matching#interview) names for Longest Duplicate Substring, with Rabin-Karp as the hash.

The Z-function and Manacher's algorithm are exact and deterministic, and their proofs are short enough to give in an interview: one remembered segment, a copy or a mirror image, and a right end that only moves right. Hashing is the most flexible of the three and the only one that can be wrong. Saying so, and saying how likely it is, is part of a good answer. For palindromes, expanding around each centre costs $O(n^2)$ in the worst case and is the expected first answer; Manacher's algorithm is the follow-up when an interviewer asks for linear time.

Later problem chapters practise these tools: counting palindromic substrings and finding the longest one (LeetCode 647 and 5), and making a string a palindrome by adding the fewest characters in front (LeetCode 214).

## Exercise: the longest common prefix of two suffixes {#exercise}

**Problem.** In $s$ = `mississippi`, find the length of the longest common prefix of the suffixes starting at index 1 and at index 4, using prefix hashes and binary search. How many hash comparisons does the search make?

> [!SOLUTION] Show solution
>
> 1. The suffixes are `ississippi`, of length 10, and `issippi`, of length 7, so the answer lies between 0 and 7. Agreement is monotone: if the first $L$ characters agree, so do the first $L - 1$. So binary search can keep a range $[lo, hi]$ with "the first $lo$ characters agree" known and the answer at most $hi$, starting from $lo = 0$ and $hi = 7$.
> 2. Test the upper middle, $L = \lfloor (lo + hi + 1)/2 \rfloor$, by comparing $h(s[1..L])$ with $h(s[4..L+3])$. With $lo = 0$ and $hi = 7$, $L = 4$: `issi` against `issi`, equal hashes, so $lo = 4$.
> 3. With $lo = 4$ and $hi = 7$, $L = 6$: `ississ` against `issipp`, different hashes, so $hi = 5$.
> 4. With $lo = 4$ and $hi = 5$, $L = 5$: `issis` against `issip`, different hashes, so $hi = 4$.
> 5. Now $lo = hi = 4$. The longest common prefix has length 4, and the search made 3 hash comparisons, one per halving of the 8 possible answers $0, \dots, 7$:
>
>    $$
>    \lceil \log_2 8 \rceil = 3.
>    $$
>
> 6. Each equal hash in the search could in principle be a false match. A program that must be exact compares the 4 characters once at the end; with double hashing the chance of an error is negligible.

## Practice {#practice}

> [!NOTE] Practice
> - Harder: [A palindrome by adding in front](/strings-problems-9#lc214)
