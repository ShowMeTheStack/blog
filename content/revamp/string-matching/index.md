---
title: "String Matching: Naive, Rabin-Karp and KMP"
slug: "string-matching"
date: "2026-12-14"
updated: "2026-12-14"
description: "Finding every place where a pattern occurs in a text is the problem behind strstr, Find and grep. This chapter analyses the naive method, speeds it up with Rabin-Karp's rolling hash, and derives the prefix function that lets Knuth-Morris-Pratt and the Z-algorithm match in linear time."
tags: [data-structures, algorithms, strings, string-matching, rabin-karp, rolling-hash, kmp, z-algorithm, c]
series: "Data Structures and Algorithms"
series_order: 37
teaches: [string-matching-problem, naive-matching, rabin-karp, rolling-hash, kmp-prefix-function, kmp-matching, z-algorithm]
mentions: [strchr-strstr, null-terminated-string, string-hashing-djb2, hash-function, pigeonhole-collisions, big-theta, best-worst-average-case, aggregate-method, trie, edit-distance, binary-search-on-answer, grep-options-regex]
prerequisites: [performance-of-algorithms, hashing, dynamic-arrays-and-amortized-analysis]
merged_from: []
---

Finding a word in a document, a gene in a genome or a virus signature in a file are the same problem: locate every place where a short string, the **pattern**, occurs inside a long one, the **text**. The C library answers it with `strstr`, an editor with its Find command, and `grep` one line at a time.

This chapter builds three answers. The naive method tries every position and costs $\Theta(nm)$ comparisons in the worst case. Rabin-Karp compares a hash of each window first and updates that hash in constant time as the window slides. Knuth-Morris-Pratt (KMP) works out in advance how the pattern overlaps itself, never reads a text character twice, and runs in $\Theta(n + m)$ time in the worst case. The Z-algorithm reaches the same bound by a second route.

**Prerequisites:** [asymptotic notation and best and worst cases](/performance-of-algorithms), [the polynomial string hash](/hashing#string-hashing), and [the aggregate method of amortized analysis](/dynamic-arrays-and-amortized-analysis#aggregate), used to bound KMP's inner loop. C strings and `strstr` are covered in [strings in C](/strings-in-c-are-special) and [searching with the string functions](/string-functions-and-text-processing#searching).

## The string-matching problem {#problem}

The text $T$ has $n$ characters $T[0], \dots, T[n-1]$, and the pattern $P$ has $m$ characters with $1 \le m \le n$. Write $T[i..j]$ for the characters from index $i$ to index $j$ inclusive.

Place the pattern under the text so that $P[0]$ sits under $T[s]$. The number $s$ is a **shift**, and the pattern **occurs with shift $s$** when $T[s..s+m-1] = P$, character by character. The last character of the pattern must stay inside the text, so the candidate shifts are $0, 1, \dots, n - m$, which makes $n - m + 1$ of them. The **string-matching problem** asks for every shift with which $P$ occurs; a common variant asks only for the first.

In the text `abracadabra`, with $n = 11$, the pattern `abra`, with $m = 4$, occurs with shifts 0 and 7, out of $11 - 4 + 1 = 8$ candidate shifts.

**Occurrences may overlap.** The pattern `aa` occurs in `aaaa` with shifts 0, 1 and 2. A search that jumps past each match to the character after it reports only shifts 0 and 2, which is wrong for this problem. Every algorithm in this chapter reports overlapping occurrences.

**Edge cases.** A pattern longer than the text has no occurrence, since no shift fits. An empty pattern occurs with every shift from 0 to $n$, and `strstr(t, "")` returns `t`, the first of them. The programs in this chapter assume $m \ge 1$.

**The alphabet.** The characters come from an alphabet $\Sigma$ of size $\sigma$: 2 for bits, 4 for DNA (A, C, G, T), 26 for lowercase letters and 256 for bytes. The naive method and KMP only test two characters for equality, so they work for any alphabet. Rabin-Karp also treats characters as numbers.

<Quiz id="q1" />

## The naive algorithm {#naive}

The direct method tries the shifts in order. At each shift it compares $P[0]$ with $T[s]$, $P[1]$ with $T[s+1]$, and so on, and stops at the first mismatch. The program counts the character comparisons it makes.

```c title="naive.c"
#include <stdio.h>
#include <string.h>

long naive(const char *t, const char *p) {   // returns the comparisons made
    int n = (int)strlen(t), m = (int)strlen(p);
    long comps = 0;
    for (int s = 0; s <= n - m; s++) {
        int j = 0;
        while (j < m && t[s + j] == p[j])
            j++;
        comps += (j < m) ? j + 1 : m;        // j equal pairs, then the failed one
        if (j == m)
            printf("  match at shift %d\n", s);
    }
    return comps;
}

int main(void) {
    const char *t[] = {"abracadabra", "aaaaaaaaaa"};
    const char *p[] = {"abra", "aaab"};
    for (int i = 0; i < 2; i++) {
        printf("%s in %s:\n", p[i], t[i]);
        printf("  %ld comparisons\n", naive(t[i], p[i]));
    }
    return 0;
}
```

```text output-of="naive.c"
abra in abracadabra:
  match at shift 0
  match at shift 7
  16 comparisons
aaab in aaaaaaaaaa:
  28 comparisons
```

In `abracadabra` most shifts fail on the first or second character. The two matches cost 4 comparisons each, and the 8 shifts together cost 16. The second search is the bad case. The text is ten copies of `a` and the pattern is `aaab`, so at every shift the first three characters match and the fourth fails. Each of the $10 - 4 + 1 = 7$ shifts costs 4 comparisons, which makes $7 \cdot 4 = 28$, as Figure 1 shows.

![The text a a a a a a a a a a with indices 0 to 9 across the top. Below it, seven copies of the pattern a a a b form a staircase, one row per shift from 0 to 6. In each row the three a cells are marked as equal and the b cell as the mismatch. On the right of each row the number of comparisons, 4, is written, and the total reads 7 shifts times 4 comparisons = 28.](figures/naive-worst.svg)

*Figure 1. The worst case of the naive method: every shift matches three characters and fails on the fourth.*

> [!THEOREM] Cost of the naive algorithm
>
> The naive algorithm makes at most $(n - m + 1)\,m$ character comparisons, and exactly that many when the text is $n$ copies of a letter $a$ and the pattern is $m - 1$ copies of $a$ followed by a different letter. Its worst case is $\Theta((n - m + 1)\,m)$, its best case is $\Theta(n - m + 1)$, and it needs $\Theta(1)$ extra space.

Each shift costs at most $m$ comparisons, which gives the bound, and in the example every shift costs exactly $m$. In the best case every shift fails at its first character. As a function of $n$ alone, the product $(n - m + 1)\,m$ is largest when $m$ is about $n/2$: for $n = 1000$ and $m = 500$ it is $501 \cdot 500 = 250{,}500$. So the naive worst case is $\Theta(n^2)$ when the pattern is about half as long as the text.

**On ordinary text the naive method is fast.** Suppose the text characters are random, independent and uniform over $\sigma$ letters. At a shift, the comparison with $P[j]$ happens only if the $j$ comparisons before it all succeeded, which has probability $1/\sigma^{j}$. The expected number of comparisons per shift is therefore at most

$$
1 + \frac{1}{\sigma} + \frac{1}{\sigma^2} + \cdots = \frac{\sigma}{\sigma - 1},
$$

which is 2 for bits and about 1.04 for lowercase letters. This is why a simple `strstr` works well on prose. The trouble comes from texts with long partial matches: long runs in DNA, binary data, or an adversary who chooses the input.

The naive method wastes what it learns. In Figure 1, the comparisons at shift 0 establish that $T[1..3]$ is `aaa`, and shift 1 compares those same characters again. Rabin-Karp makes each shift cheap instead, and KMP uses what the comparisons have shown so that no text character is read twice.

<Quiz id="q2" />

## Rabin-Karp: compare hashes first {#rabin-karp}

Suppose the text and the pattern are strings of decimal digits. Then each window of $m$ digits is a number, and the pattern occurs with shift $s$ exactly when the window at shift $s$ equals the pattern as a number. Comparing two numbers costs one step, but for a long pattern the numbers become too large for a machine word.

Rabin-Karp keeps them small by working modulo a prime $q$. The hash of a window is its value modulo $q$, the polynomial hash from [hashing strings](/hashing#string-hashing) with base $d = 10$. Take the text `314159265358`, the pattern `592` and $q = 13$. Since $592 = 13 \cdot 45 + 7$, the pattern's hash is 7. The ten windows of length 3 have the hashes in Figure 2.

![The text 3 1 4 1 5 9 2 6 5 3 5 8 with indices 0 to 11. Under each shift from 0 to 9 is the hash, modulo 13, of the 3-digit window that starts there: 2, 11, 12, 3, 7, 3, 5, 3, 2, 7. The window 592 at shift 4 and its hash are marked as the match, and the window 358 at shift 9 as a spurious hit. Below, the pattern's hash is 592 mod 13 = 7, and the roll from 314 to 141 drops 3 and adds 1: 2 − 3 · 9 = −25, which is 1 modulo 13, and 10 · 1 + 1 = 11, the hash of 141.](figures/rk-windows.svg)

*Figure 2. Window hashes modulo 13 for the pattern 592, whose hash is 7. Two windows have hash 7, and only one of them is the pattern.*

Equal strings have equal hashes, so a window whose hash differs from 7 cannot match, and one comparison of small integers rejects it. A window whose hash equals the pattern's is a **hit**, and a hit still has to be checked character by character, because many different windows share a remainder. In the example, the window at shift 4 is the pattern itself. The window at shift 9 is 358, and $358 = 13 \cdot 27 + 7$, so it is a **spurious hit**: equal hashes, different strings. The check rejects it.

### The rolling hash {#rolling-hash}

Computing a window's hash from its $m$ digits costs $\Theta(m)$, which is no cheaper than comparing the window with the pattern. The saving comes from the overlap of consecutive windows. The window at shift $s + 1$ is the window at shift $s$ without its leading digit, moved one place left, with one new digit appended. Writing $t_s$ for the value of the window at shift $s$,

$$
t_{s+1} = d\,\bigl(t_s - T[s]\,d^{m-1}\bigr) + T[s+m].
$$

From 314 to 141: $10\,(314 - 3 \cdot 100) + 1 = 141$. The remainder of a sum or a product depends only on the remainders of the operands, so the same update works on hashes. With $h = d^{m-1} \bmod q$ computed once,

$$
\begin{aligned}
t_{s+1} \equiv{}& d\,\bigl(t_s - T[s]\,h\bigr)\\
&+ T[s+m] \pmod{q}.
\end{aligned}
$$

For the example, $h = 100 \bmod 13 = 9$. Starting from the hash 2 of 314, the first step gives $2 - 3 \cdot 9 = -25$, which is $-25 + 26 = 1$ modulo 13, and then $10 \cdot 1 + 1 = 11$, the hash of 141. Each roll costs a constant number of arithmetic operations, whatever $m$ is.

The intermediate value $-25$ is the pitfall in C. Integer division in C truncates toward zero, and `%` follows it, so `-25 % 13` is $-12$, a negative "hash" that never equals a correct one. The program below adds $q$ before taking the remainder, which keeps the value before that remainder between 1 and $2q - 1$, so it is never negative. It also needs every product to fit in its type. With digits and $q = 13$, `int` is plenty. Real implementations use the byte value of each character, a base such as $d = 256$ and a prime near $10^9$, so that products stay below $2^{38}$ and fit in a `uint64_t`.

```c id="rk-core"
#define D 10   // base: the text is a string of decimal digits
#define Q 13   // modulus, a prime

void rabin_karp(const char *t, const char *p) {
    int n = (int)strlen(t), m = (int)strlen(p);
    int h = 1;                               // D^(m-1) mod Q
    for (int i = 1; i < m; i++)
        h = h * D % Q;
    int hp = 0, ht = 0;                      // hashes of p and of t[0..m-1]
    for (int i = 0; i < m; i++) {
        hp = (hp * D + (p[i] - '0')) % Q;
        ht = (ht * D + (t[i] - '0')) % Q;
    }
    for (int s = 0; s <= n - m; s++) {
        if (ht == hp)
            printf("shift %d: hash %d, %s\n", s, ht,
                   strncmp(t + s, p, m) == 0 ? "match" : "spurious hit");
        if (s < n - m) {                     // roll: drop t[s], add t[s+m]
            ht = (ht + Q - (t[s] - '0') * h % Q) % Q;
            ht = (ht * D + (t[s + m] - '0')) % Q;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="rk.c"
#include <stdio.h>
#include <string.h>

#define D 10   // base: the text is a string of decimal digits
#define Q 13   // modulus, a prime

void rabin_karp(const char *t, const char *p) {
    int n = (int)strlen(t), m = (int)strlen(p);
    int h = 1;                               // D^(m-1) mod Q
    for (int i = 1; i < m; i++)
        h = h * D % Q;
    int hp = 0, ht = 0;                      // hashes of p and of t[0..m-1]
    for (int i = 0; i < m; i++) {
        hp = (hp * D + (p[i] - '0')) % Q;
        ht = (ht * D + (t[i] - '0')) % Q;
    }
    for (int s = 0; s <= n - m; s++) {
        if (ht == hp)
            printf("shift %d: hash %d, %s\n", s, ht,
                   strncmp(t + s, p, m) == 0 ? "match" : "spurious hit");
        if (s < n - m) {                     // roll: drop t[s], add t[s+m]
            ht = (ht + Q - (t[s] - '0') * h % Q) % Q;
            ht = (ht * D + (t[s + m] - '0')) % Q;
        }
    }
}

int main(void) {
    const char *t = "314159265358", *p = "592";
    printf("pattern %s, text %s, q = %d\n", p, t, Q);
    rabin_karp(t, p);
    return 0;
}
```

</details>

```text output-of="rk.c"
pattern 592, text 314159265358, q = 13
shift 4: hash 7, match
shift 9: hash 7, spurious hit
```

<SeeLink src="verify/see/rk.c" label="Step through this in See" />

For general text, replace `p[i] - '0'` by the byte value `(unsigned char)p[i]` and $D$ by 256. Nothing else changes.

### Spurious hits and the running time {#rk-cost}

The work splits into three parts: $\Theta(m)$ to compute $h$ and the first two hashes, $\Theta(1)$ for each of the $n - m + 1$ shifts, and $\Theta(m)$ to check each hit. With $v$ real matches and $f$ spurious hits the total is

$$
\Theta\bigl(n + (v + f + 1)\,m\bigr).
$$

**The expected case.** If the hash spreads windows like a random function onto the $q$ remainders, a window that differs from the pattern is a spurious hit with probability about $1/q$, so the expected number of spurious hits is about $(n - m + 1)/q$. In the example that is $10/13 \approx 0.77$, and one occurred. When $q$ is at least $m$, the expected checking cost of the spurious hits is at most about $n$, and the expected running time is $O(n + m + vm)$, which is $O(n + m)$ when there are few matches.

**The worst case.** It is $\Theta((n - m + 1)\,m)$, no better than the naive method, and it happens in two ways. Real matches cost a full check each, so the text of $n$ copies of `a` with a pattern of $m$ copies of `a` makes every window a match that is checked in full. And a badly chosen modulus can make most windows collide. With $d = 10$ and $q = 10$, the hash of a window is its last digit, so every window that ends in the pattern's last digit is a hit. The modulus is a prime that does not divide the base for this reason.

**Always check a hit.** Some implementations report a match as soon as the hashes agree. That version is always fast and occasionally wrong. With the check, the answer is always right and only the running time depends on luck. Interviewers often ask whether Rabin-Karp can return a wrong answer, and this distinction settles it.

**Where Rabin-Karp is the right tool.** KMP beats it for one pattern, but hashing extends where KMP does not. To find any of many patterns of the same length, put their hashes in a hash set and look up each window's hash, in expected time $O(n)$ plus the length of the patterns. A rolling hash also lets a program compare any two substrings in constant time once it has stored prefix hashes, with a small chance of wrongly reporting two different substrings as equal, which is the core of repeated-substring problems, of detecting copied text by its fingerprints, and of matching a small rectangle inside a grid.

> [!DEEPER] Going deeper: how likely is a collision?
>
> - With a fixed prime $q$ and a base $d$ chosen at random from $0$ to $q - 1$, two different strings $x$ and $y$ of length $m$ collide exactly when $d$ is a root of the polynomial $\sum_i (x_i - y_i)\,d^{m-1-i}$ modulo $q$. When every character value is less than $q$, that polynomial is nonzero and has degree at most $m - 1$, and modulo a prime it has at most $m - 1$ roots, so the probability of a collision is at most $(m - 1)/q$. Karp and Rabin's paper of 1987 instead fixes the base and picks the prime at random, and bounds the chance of a collision by counting the primes that can divide the difference of two values.
> - Many programs skip the modulus and let unsigned 64-bit arithmetic wrap, which computes the hash modulo $2^{64}$. That modulus is not prime, and there are well-known pairs of strings, built from the Thue-Morse sequence, that collide for every odd base. Against chosen inputs, use a prime modulus with a random base, or two independent hashes.
> - Rolling hashes also drive the `rsync` file-transfer tool, which finds the blocks two versions of a file share by sliding a cheap weak checksum over one of them.

<Quiz id="q3" />

<Quiz id="q4" />

## KMP: never read a text character twice {#kmp}

Take the text `aabaabaaab` and the pattern `aabaaab`. At shift 0 the first five characters match, and then $T[5]$, which is `b`, differs from $P[5]$, which is `a`. The naive method moves to shift 1 and compares $T[1]$ again. But the comparisons have already established that $T[0..4]$ is `aabaa`, the first five characters of the pattern, so the next useful shift can be found without looking at the text.

Shifting the pattern by $j$ positions puts $P[0..4-j]$ under $T[j..4]$, the last $5 - j$ characters of `aabaa`. That shift can succeed only if the first $5 - j$ characters of `aabaa` equal its last $5 - j$ characters. The longest such overlap is `aa`, of length 2, so the smallest possible shift is $5 - 2 = 3$. At shift 3 the first two pattern characters already sit on a known `aa` of the text, and the search continues by comparing $T[5]$ with $P[2]$, without moving back in the text. The next section calls such an overlap a **border** and writes its length, here 2, as $\pi[4]$; Figure 3 already uses both names to show the jump.

![Top: the text a a b a a b a a a b with indices 0 to 9. Middle: the pattern at shift 0, with P[0] to P[4] marked equal to the text and P[5] = a marked as the mismatch against T[5] = b. A bracket marks a a at the start and the end of the matched part a a b a a. Bottom: the pattern at shift 3, whose first two characters lie under T[3] and T[4], already known to match, and whose P[2] = b is compared next with T[5].](figures/kmp-shift.svg)

*Figure 3. After matching aabaa and failing at T[5], the longest overlap of aabaa with itself, aa, gives the next shift 3. The comparison continues at T[5].*

### The prefix function {#prefix-function}

The overlap that decided the jump depends only on the pattern, because the matched part of the text is always a prefix of the pattern. KMP therefore computes all such overlaps once, before reading the text.

> [!DEFINITION] Border and prefix function
>
> A **border** of a string $x$ is a string that is both a proper prefix and a suffix of $x$, where proper means shorter than $x$. The empty string is a border of every string. The **prefix function** of a pattern $P$ is the array
>
> $$
> \begin{aligned}
> \pi[i] = {}&\text{length of the longest}\\
> &\text{border of } P[0..i],
> \end{aligned}
> $$
>
> for $0 \le i < m$. In particular $\pi[0] = 0$.

The string `aabaa` has the borders `aa`, `a` and the empty string, so $\pi[4] = 2$ for the pattern `aabaaab`. Figure 4 lists the whole prefix function of this pattern.

![The pattern a a b a a a b with indices 0 to 6 and, below each character, its prefix-function value: 0, 1, 0, 1, 2, 2, 3. For index 6 the prefix a a b at positions 0 to 2 and the suffix a a b at positions 4 to 6 are bracketed, showing the border of length 3.](figures/prefix-function.svg)

*Figure 4. The prefix function of aabaaab. The longest border of the whole pattern is aab, so the last value is 3.*

**Computing the prefix function.** Suppose $\pi[i-1] = k$, so $P[0..k-1]$ is the longest border of $P[0..i-1]$. If $P[k] = P[i]$, that border extends by one character and $\pi[i] = k + 1$. If not, the next candidate is the next-longest border of $P[0..i-1]$. Every border of $P[0..i-1]$ that is shorter than $k$ is also a border of $P[0..k-1]$, so the next candidate has length $\pi[k-1]$. The algorithm sets $k = \pi[k-1]$ and tries again, until the characters agree or $k$ reaches 0.

For `aabaaab` at $i = 5$: $\pi[4] = 2$, and $P[5]$, an `a`, differs from $P[2]$, a `b`. The next border has length $\pi[1] = 1$, and $P[1]$ is an `a`, equal to $P[5]$, so $\pi[5] = 2$. At $i = 6$, $P[6]$ is a `b`, equal to $P[2]$, so $\pi[6] = 3$.

```c id="pi-core"
// pi[i] = length of the longest proper prefix of p[0..i] that is also its suffix
void prefix_function(const char *p, int m, int pi[]) {
    pi[0] = 0;
    int k = 0;
    for (int i = 1; i < m; i++) {
        while (k > 0 && p[i] != p[k])
            k = pi[k - 1];                   // fall back to a shorter border
        if (p[i] == p[k])
            k++;
        pi[i] = k;
    }
}
```

> [!THEOREM] Cost of the prefix function
>
> `prefix_function` runs in $\Theta(m)$ time and uses $\Theta(m)$ space for the array.

> [!PROOF]
>
> The variable $k$ starts at 0, never goes below 0, and grows by at most 1 in each of the $m - 1$ iterations of the `for` loop, so its total growth is at most $m - 1$. Each iteration of the `while` loop lowers $k$ by at least 1, because $\pi[k-1] < k$. The total decrease cannot exceed the total growth, so the `while` body runs at most $m - 1$ times over the whole computation. This is the aggregate method of amortized analysis: one iteration may fall back several times, but the falls are paid for by earlier rises.

<Quiz id="q5" />

### Matching with the prefix function {#kmp-matching}

The search runs the same loop over the text. The variable $k$ is the number of pattern characters matched so far, and the loop keeps this invariant: after reading $T[i]$, $P[0..k-1]$ is the longest prefix of $P$ that is a suffix of $T[0..i]$. On a mismatch, $k$ falls back through the borders exactly as before. When $k$ reaches $m$, the pattern ends at $T[i]$, so it occurs with shift $i - m + 1$. The search then sets $k = \pi[m-1]$, the longest border of the whole pattern, so that an overlapping occurrence is still found.

```c id="kmp-core"
void kmp_search(const char *t, const char *p, const int pi[]) {
    int n = (int)strlen(t), m = (int)strlen(p);
    int k = 0;                               // characters of p matched so far
    for (int i = 0; i < n; i++) {
        while (k > 0 && t[i] != p[k])
            k = pi[k - 1];
        if (t[i] == p[k])
            k++;
        if (k == m) {
            printf("  match at shift %d\n", i - m + 1);
            k = pi[k - 1];                   // keep going: matches may overlap
        }
    }
}
```

<details><summary>Full program</summary>

```c title="kmp.c"
#include <stdio.h>
#include <string.h>

// pi[i] = length of the longest proper prefix of p[0..i] that is also its suffix
void prefix_function(const char *p, int m, int pi[]) {
    pi[0] = 0;
    int k = 0;
    for (int i = 1; i < m; i++) {
        while (k > 0 && p[i] != p[k])
            k = pi[k - 1];                   // fall back to a shorter border
        if (p[i] == p[k])
            k++;
        pi[i] = k;
    }
}

void kmp_search(const char *t, const char *p, const int pi[]) {
    int n = (int)strlen(t), m = (int)strlen(p);
    int k = 0;                               // characters of p matched so far
    for (int i = 0; i < n; i++) {
        while (k > 0 && t[i] != p[k])
            k = pi[k - 1];
        if (t[i] == p[k])
            k++;
        if (k == m) {
            printf("  match at shift %d\n", i - m + 1);
            k = pi[k - 1];                   // keep going: matches may overlap
        }
    }
}

int main(void) {
    const char *p = "aabaaab";
    int m = (int)strlen(p), pi[16];
    prefix_function(p, m, pi);
    printf("pi:");
    for (int i = 0; i < m; i++)
        printf(" %d", pi[i]);
    printf("\n");
    const char *t[] = {"aabaabaaab", "aabaaabaaab"};
    for (int j = 0; j < 2; j++) {
        printf("text %s\n", t[j]);
        kmp_search(t[j], p, pi);
    }
    return 0;
}
```

</details>

```text output-of="kmp.c"
pi: 0 1 0 1 2 2 3
text aabaabaaab
  match at shift 3
text aabaaabaaab
  match at shift 0
  match at shift 4
```

<SeeLink src="verify/see/kmp.c" label="Step through this in See" />

In the first text, $k$ climbs to 5 while reading $T[0..4]$. At $i = 5$ the text has a `b` and $P[5]$ is an `a`, so $k$ falls back to $\pi[4] = 2$; now $P[2]$ is a `b` and matches, and $k$ becomes 3. The next four characters match, $k$ reaches 7 at $i = 9$, and the program reports shift $9 - 7 + 1 = 3$. KMP read each of the 10 text characters once and never moved back in the text. Only $T[5]$ was compared twice, first with $P[5]$ and then, after the one fallback, with $P[2]$; reading a character once does not mean comparing it once, which is why the bound below counts up to $2n$ comparisons. The naive method needs 16 comparisons on the same input, and it reads $T[1]$ to $T[5]$ again at later shifts.

In the second text the pattern occurs with shifts 0 and 4. After the first match, $k$ becomes $\pi[6] = 3$, because the border `aab` at the end of the first occurrence is the start of the second; the two occurrences share three characters.

> [!THEOREM] Cost of KMP
>
> With the prefix function computed, the search runs in $\Theta(n)$ time and makes at most $2n$ character comparisons. Together with the preprocessing, KMP takes $\Theta(n + m)$ time in the worst case and $\Theta(m)$ extra space.

The proof repeats the argument for the prefix function. Each comparison of $T[i]$ with $P[k]$ either is the last one made for $T[i]$, and there are $n$ of those, or fails and is followed by a fallback. Since $k$ rises by at most 1 per text character and each fallback lowers it, there are at most $n$ fallbacks, and so at most $2n$ comparisons. (The code tests the last pair twice, once to leave the `while` loop and once in the `if`; both tests compare the same two characters.)

The text index $i$ only moves forward. KMP can therefore search a stream, such as characters arriving from `getchar` or a network connection, while keeping only the pattern and $\pi$ in memory.

**The concatenation trick.** Compute the prefix function of $P$, a separator `#` that occurs in neither string, and $T$, all joined into one string. A value equal to $m$ at index $j$ marks an occurrence of $P$ that ends there, and the separator keeps every value at most $m$. This costs $\Theta(n + m)$ space instead of $\Theta(m)$, but it is a single function call, and several interview problems below use it.

> [!DEEPER] Going deeper: automata, many patterns and history
>
> - KMP simulates a finite automaton with states $0$ to $m$, the number of pattern characters matched. Building the full transition table, with $\sigma$ entries per state, makes every text character exactly one table lookup with no fallback loop, at the cost of $\Theta(\sigma m)$ space.
> - To search for many patterns at once, the Aho-Corasick algorithm puts the patterns in a [trie](/tries#shape) and adds to each node a failure link, the longest proper suffix of its string that is also a path in the trie. A failure link is the prefix function generalised to a trie, and the search runs in time linear in the text plus the number of matches.
> - Knuth, Morris and Pratt published the algorithm together in 1977; Morris and Pratt had found the linear-time search earlier, and Knuth independently through automata theory.

<Quiz id="q6" />

## The Z-algorithm {#z-algorithm}

The Z-algorithm records the same overlap information from a different angle. For a string $S$ of length $n$, $Z[i]$ is the length of the longest common prefix of $S$ and its suffix $S[i..n-1]$; by convention $Z[0] = n$. For `aabaaab` the Z-array is

$$
Z = (7, 1, 0, 2, 3, 1, 0).
$$

$Z[4] = 3$ because `aab` starts both the string and the suffix at index 4, and $Z[3] = 2$ because the suffix `aaab` agrees with `aabaaab` for two characters.

**Matching with Z.** Form $S = P\,\#\,T$, with a separator `#` that occurs in neither string. The separator stops every common prefix after at most $m$ characters, so $Z[i] = m$ at an index $i$ inside the text part means that $P$ occurs there, with shift $i - m - 1$.

**Computing Z in linear time.** Comparing at each index from scratch costs $\Theta(n^2)$ in the worst case. The fast method keeps the **Z-box** $[l, r)$, the segment $S[l..r-1]$ that equals a prefix of $S$ and reaches furthest to the right so far. For an index $i$ inside the box, $S[i..r-1]$ equals $S[i-l..r-l-1]$, whose Z-value is already known, so

$$
Z[i] \ge \min\bigl(r - i,\; Z[i - l]\bigr),
$$

and direct comparison continues only past $r$. For `aabaaab`, index 3 gives $Z[3] = 2$ and the box $[3, 5)$. At $i = 4$ the box promises $\min(1, Z[1]) = 1$, two more comparisons succeed, and $Z[4] = 3$ with the box $[4, 7)$. At $i = 5$ the box promises $\min(2, Z[1]) = 1$, and one failed comparison ends it.

```c id="z-core"
// z[i] = length of the longest common prefix of s and s[i..n-1]; z[0] = n
void z_function(const char *s, int n, int z[]) {
    z[0] = n;
    int l = 0, r = 0;                        // [l, r) is the Z-box reaching furthest right
    for (int i = 1; i < n; i++) {
        z[i] = 0;
        if (i < r)                           // s[i..r-1] equals s[i-l..r-l-1]
            z[i] = (r - i < z[i - l]) ? r - i : z[i - l];
        while (i + z[i] < n && s[z[i]] == s[i + z[i]])
            z[i]++;
        if (i + z[i] > r) {
            l = i;
            r = i + z[i];
        }
    }
}
```

When the box gives $r - i$, direct comparison starts at position $r$, so every successful comparison moves $r$ to the right, and $r$ never exceeds $n$. When it gives $Z[i-l] < r - i$, the first comparison fails at once, because the character that ended the match at $i - l$ is repeated inside the box at $i$. Each index has at most one failed comparison, so the total is $\Theta(n)$. On $S = P\,\#\,T$ that is $\Theta(n + m)$, the same bound as KMP.

<details><summary>Full program</summary>

```c title="z.c"
#include <stdio.h>
#include <string.h>

// z[i] = length of the longest common prefix of s and s[i..n-1]; z[0] = n
void z_function(const char *s, int n, int z[]) {
    z[0] = n;
    int l = 0, r = 0;                        // [l, r) is the Z-box reaching furthest right
    for (int i = 1; i < n; i++) {
        z[i] = 0;
        if (i < r)                           // s[i..r-1] equals s[i-l..r-l-1]
            z[i] = (r - i < z[i - l]) ? r - i : z[i - l];
        while (i + z[i] < n && s[z[i]] == s[i + z[i]])
            z[i]++;
        if (i + z[i] > r) {
            l = i;
            r = i + z[i];
        }
    }
}

int main(void) {
    const char *p = "aabaaab", *t = "aabaabaaab";
    char s[64];
    int m = (int)strlen(p), z[64];
    z_function(p, m, z);
    printf("Z of %s:", p);
    for (int i = 0; i < m; i++)
        printf(" %d", z[i]);
    printf("\n");
    snprintf(s, sizeof s, "%s#%s", p, t);    // pattern, separator, text
    int n = (int)strlen(s);
    z_function(s, n, z);
    for (int i = m + 1; i < n; i++)
        if (z[i] == m)
            printf("match at shift %d\n", i - m - 1);
    return 0;
}
```

```text output-of="z.c"
Z of aabaaab: 7 1 0 2 3 1 0
match at shift 3
```

</details>

The full program finds the pattern `aabaaab` in `aabaabaaab` with shift 3, the same answer as KMP. The two arrays carry the same information and each can be computed from the other in linear time. The prefix function looks backward from each position, and Z looks forward, which some problems find more natural: "how far does the start of the string match here?" is a Z question.

<Quiz id="q7" />

## Choosing a method {#choosing}

The table compares the methods for one pattern of length $m$ in a text of length $n$ over an alphabet of size $\sigma$.

| Method | Preprocessing | Search, worst case | Extra space | Strength |
|:--|:--|:--|:--|:--|
| Naive | none | $\Theta((n-m+1)\,m)$ | $\Theta(1)$ | simple; fast on ordinary text |
| Rabin-Karp | $\Theta(m)$ | $\Theta((n-m+1)\,m)$, expected $O(n + m)$ | $\Theta(1)$ | many patterns of one length; substring hashes |
| KMP | $\Theta(m)$ | $\Theta(n)$ | $\Theta(m)$ | guaranteed linear time; streams |
| Z-algorithm | none | $\Theta(n + m)$ | $\Theta(n + m)$ | prefix questions |
| Boyer-Moore | $\Theta(m + \sigma)$ | linear with Galil's rule | $\Theta(m + \sigma)$ | long patterns: often reads only a fraction of the text |

In C, `strstr` searches a string and stops at the terminating zero byte. For data that may contain zero bytes, the GNU and BSD C libraries provide `memmem`, which searches a buffer of given length. The GNU C library uses the Two-Way algorithm for longer needles, which runs in linear time with constant extra space. The `grep` tool from [the Linux text-processing chapter](/linux-pipes-and-text-processing) searches for a fixed string with a Boyer-Moore-style skip loop.

In an interview, the naive method is the expected first answer, with its $\Theta(nm)$ worst case stated. When linear time is asked for, KMP or Z is the answer, and Rabin-Karp is the answer for questions about repeated or equal substrings. Matching with mistakes allowed, such as the suggestions a spelling corrector makes, is a different problem, solved by [edit distance](/dynamic-programming-patterns#edit-distance).

> [!DEEPER] Going deeper: Boyer-Moore
>
> - Boyer-Moore (1977) compares the pattern with the text from right to left. When the text character $c$ under the pattern's last position does not occur in the pattern at all, the pattern can move $m$ places at once, past $c$. This **bad-character rule** with a table of the last position of each character in the pattern is the whole of the simpler Boyer-Moore-Horspool variant.
> - With a large alphabet and a long pattern most windows are skipped after one comparison, so Boyer-Moore typically reads only about $n/m$ characters of the text. That is why it wins in editors and in `grep`.
> - The full algorithm adds a **good-suffix rule**, a prefix-function-like table that shifts by how the matched suffix recurs in the pattern. Even so, finding all occurrences can take $\Theta(nm)$ on texts like long runs of `a`, and Galil's rule, which remembers how much of the pattern is already known to match after a full match, restores a linear bound.

## Worked examples {#interview}

Finding the first occurrence of a pattern is the problem itself: return the first shift or $-1$. Finding the longest border of a string is $\pi[m-1]$. Deciding whether $B$ is a rotation of $A$ comes down to a search: it is exactly when the two have equal length and $B$ occurs in $A$ joined with itself. Finding the longest substring that occurs twice combines a [binary search on the answer](/binary-search#on-the-answer) with Rabin-Karp: if some substring of length $L$ occurs twice, so does one of every shorter length. Four more follow with solutions.

**Problem 1. Repeated Substring Pattern.** Is a string $s$ a substring repeated two or more times? Try `abcabcabc` and `abcab`.

> [!SOLUTION] Show solution
>
> 1. If $s$ of length $n$ is $u$ repeated $n/|u|$ times, then $s$ without its first copy of $u$ equals $s$ without its last copy, so $s$ has a border of length $n - |u|$. The shortest period is $p = n - \pi[n-1]$, and $s$ is a repetition exactly when $\pi[n-1] > 0$ and $p$ divides $n$.
>
> 2. For `abcabcabc`, $n = 9$ and the prefix function ends in $\pi[8] = 6$, so
>
>    $$
>    p = 9 - 6 = 3,
>    $$
>
>    which divides 9. The answer is yes: `abc` three times.
>
> 3. For `abcab`, $\pi[4] = 2$ and $p = 5 - 2 = 3$, which does not divide 5. The answer is no.
>
> 4. The test costs $\Theta(n)$. A popular one-line alternative searches for $s$ inside $s + s$ with its first and last characters removed, which is correct for the same reason and is linear with a linear-time search.

**Problem 2. Shortest Palindrome.** Add the fewest characters to the front of $s$ to make a palindrome. Try $s$ = `aacecaaa`.

> [!SOLUTION] Show solution
>
> 1. The characters that need not be added form the longest prefix of $s$ that is a palindrome. If that prefix has length $L$, the answer is the reverse of $s[L..n-1]$ followed by $s$.
>
> 2. A prefix of $s$ is a palindrome exactly when it equals a suffix of the reversed string. So compute the prefix function of $s$, a separator and the reverse of $s$:
>
>    $$
>    \texttt{aacecaaa\#aaacecaa}.
>    $$
>
>    Its last value is the length of the longest prefix of $s$ that is also a suffix of the reverse, which is $L = 7$; the separator keeps the border from spanning both halves.
>
> 3. The palindromic prefix is `aacecaa`, the rest is `a`, and the answer is `aaacecaaa`, with one added character, in $\Theta(n)$ time.

**Problem 3. Repeated DNA Sequences.** Return every substring of length 10 that occurs more than once in a DNA string. Try `AAAAACCCCCAAAAACCCCCCAAAAAGGGTTT`.

> [!SOLUTION] Show solution
>
> 1. Encode A, C, G and T as 0, 1, 2 and 3, two bits each. A window of 10 letters then fits in 20 bits, and the encoding is one to one, so equal codes mean equal strings and no check is needed.
>
> 2. Roll the code: shift left by two bits, add the new letter, and keep the low 20 bits with a mask. Each step is $O(1)$.
>
> 3. Count the codes in a hash map, or in an array of $2^{20}$ counters, and report a window when its count reaches 2, so each repeated sequence is reported once.
>
> 4. The example has 23 windows, and two sequences occur twice: `AAAAACCCCC` with shifts 0 and 10, and `CCCCCAAAAA` with shifts 5 and 16. The time is $O(n)$.

**Problem 4. Repeated String Match.** How many copies of $a$ must be joined so that $b$ occurs in the result? Try $a$ = `abcd` and $b$ = `cdabcdab`.

> [!SOLUTION] Show solution
>
> 1. The result must be at least as long as $b$, so it needs at least $c = \lceil |b| / |a| \rceil$ copies. An occurrence of $b$ can start anywhere inside the first copy, so one more copy is always enough if any number is.
>
> 2. Search for $b$ in $c$ copies, then in $c + 1$ copies, with KMP; if both fail, answer $-1$.
>
> 3. Here $c = \lceil 8/4 \rceil = 2$. Two copies, `abcdabcd`, do not contain `cdabcdab`. Three copies, `abcdabcdabcd`, contain it with shift 2, so the answer is 3.
>
> 4. The search costs $\Theta(|a| + |b|)$ for each of the two tries, and the program never needs more than $c + 1$ copies in memory.

<Quiz id="q8" />

Stored prefix hashes work like the [prefix sums](/prefix-sums-and-subarray-problems#prefix-sums) of an array of numbers, and they share its weakness: when one character changes, every prefix hash after it is out of date. The next chapter, [range queries](/segment-trees-and-fenwick-trees#range-queries), keeps range sums correct under such changes with two trees in which an update and a query each cost $\Theta(\log n)$.

> [!NOTE] Practice
> - [Reading a Roman numeral](/strings-problems-1#lc13); [Adding two binary strings](/strings-problems-1#lc67); [Adding two decimal strings](/strings-problems-1#lc415)
> - [The label of a spreadsheet column](/strings-problems-2#lc168); [The number of a spreadsheet column](/strings-problems-2#lc171); [Vowel stretches with all 5 vowels](/strings-problems-2#lc2062)
> - [The first place a word appears in a text](/strings-problems-3#lc28); [Is one word a rotation of the other](/strings-problems-3#lc796); [Is the word a block written again and again](/strings-problems-3#lc459)
> - Harder: [A palindrome by adding in front](/strings-problems-9#lc214), and the all [7 Round 2 chapters](/strings-problems-4) of this pattern.
