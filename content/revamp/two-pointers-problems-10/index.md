---
title: "Two Pointers, Round 2, 10: Reversing Word Order and Comparing Dotted Version Numbers"
slug: "two-pointers-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two ways of reversing the order of the words in a sentence, with one reading pass and in place, and a comparison of dotted version numbers with one reader on each string."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 202
teaches: [lc151-reverse-words-in-a-string, lc165-compare-version-numbers]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-9]
merged_from: []
---

Two pointers come in two shapes. In the first, one pointer starts at each end and every step settles one end, as in the [pair with a given sum in a sorted array](/array-problem-patterns#two-sum-sorted). In the second, a read pointer visits every element and a write pointer marks the end of the part that is kept, as in [removing duplicates in place](/array-problem-patterns#read-write). The [previous chapter](/two-pointers-problems-9) used both. This chapter uses both again, and the swaps from both ends are the same ones that [reverse an array in place](/dsa-arrays#reverse).

The first problem puts the words of a sentence in reverse order inside the same character array. A read and write pass cleans up the spaces, and swaps from both ends do the reordering. The second problem compares two dotted version numbers with one reader walking along each string.

## Words in reverse order, in place {#lc151}

Practise it on LeetCode: 151. Reverse Words in a String.

A character array holds words separated by spaces. There may be extra spaces: several between two words, and some at the start or at the end. Rearrange the array so that the words come in reverse order, separated by exactly one space, with no space at either end. Do it inside the same array and return the new length.

Our example is `" big  cat  runs "`. It has 16 characters: a leading space, two spaces between the words, and a trailing space. The answer is `"runs cat big"`, which has 12 characters.

### Brute force {#lc151-brute}

The direct way is to cut the sentence into words while scanning once, store the words in a table, and then write them back from the last word to the first with one space between neighbours. Every character is read about twice and written once, so the running time grows in proportion to the length $n$ of the string, which is as good as any method can do.

The cost is memory. The table holds a second copy of every letter, so the extra space also grows with $n$, and in C the table needs a size that must be guessed in advance (the program below uses a fixed grid of rows for words). The method is not slow. It is heavy, and the usual interview question asks for the same result with a constant amount of extra memory.

<details><summary>Brute force program</summary>

```c title="reverse_words_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXW 40
#define MAXL 80

/* Simple way: cut the words into a table,
   then write them back from the last to the
   first. The table is the extra memory, as
   large as the string itself. */
int reverse_words_brute(char s[])
{
    static char words[MAXW][MAXL];
    int k = 0, len = 0, i, n = 0, t;
    for (i = 0;; i++) {
        if (s[i] != ' ' && s[i] != '\0') {
            words[k][len++] = s[i];
        } else if (len > 0) {
            words[k++][len] = '\0';
            len = 0;
        }
        if (s[i] == '\0')
            break;
    }
    for (t = k - 1; t >= 0; t--) {
        if (n > 0)
            s[n++] = ' ';
        strcpy(s + n, words[t]);
        n += (int)strlen(words[t]);
    }
    s[n] = '\0';
    return n;
}

int main(void)
{
    char s[] = " big  cat  runs ";
    int n = reverse_words_brute(s);
    printf("[%s] length %d\n", s, n);
    return 0;
}
```

```text output-of="reverse_words_brute.c"
[runs cat big] length 12
```

</details>

### The key observation {#lc151-idea}

Reverse the whole string and look at what happens to our example after the spaces are cleaned: `big cat runs` becomes `snur tac gib`. The words stand in the correct order, with `runs` first, but every word is spelled backwards. Reversing each word on its own repairs the spelling and leaves the order alone. So the plan has three passes, and all of them work inside the array.

1. Squeeze the spaces with a read pointer and a write pointer, so that the string has single spaces and no space at either end.
2. Reverse the whole string with two pointers that start at the two ends and move towards each other.
3. Find each word and reverse it back with the same swap.

The squeeze is done first because the word boundaries must be clean when the third pass looks for them. The rule for the squeeze is short. A letter is always copied. A space is copied only when the kept part is not empty and does not already end with a space. A space that is still last when the pass ends is dropped. With this rule the kept part never starts with a space and never has two spaces in a row, and the last step removes the only way it could end with one.

### The solution in C {#lc151-code}

The helper `rev` swaps `s[i]` with `s[j]` and moves the two indices towards each other until they meet. It is the reversal from the arrays chapter, and the full program below shows it above `reverse_words`. The main function has three parts. The first block is the squeeze.

```c id="lc151-core"
/* Words separated by spaces, any number of
   them, also at the ends. Puts the words in
   reverse order with single spaces, in place,
   and returns the new length. */
int reverse_words(char s[])
{
    int r, w = 0, i, j;
    /* 1. squeeze the spaces: w writes, r reads */
    for (r = 0; s[r] != '\0'; r++)
        if (s[r] != ' ')
            s[w++] = s[r];
        else if (w > 0 && s[w - 1] != ' ')
            s[w++] = ' ';
    if (w > 0 && s[w - 1] == ' ')
        w--;
    s[w] = '\0';
```

In a `for` loop the read pointer `r` visits every character. A letter is copied to position `w`, and `w` moves up by one. A space is copied only when `w > 0`, which says that something has been kept, and `s[w - 1] != ' '`, which says that the last kept character is a letter. After the loop one more test removes a trailing space, and `s[w] = '\0'` ends the shorter string. The write pointer never overtakes the read pointer, so no character is overwritten before it has been read.

The second block reverses the whole string and then each word.

```c id="lc151-core-2"
    /* 2. reverse the whole string */
    rev(s, 0, w - 1);
    /* 3. reverse each word back */
    for (i = 0; i < w; i = j + 1) {
        j = i;
        while (j < w && s[j] != ' ')
            j++;
        rev(s, i, j - 1);
    }
    return w;
}
```

The call `rev(s, 0, w - 1)` turns the whole string around. In the loop, `i` stands at the first letter of a word and `j` runs forward to the space after it (or to the end of the string). The call `rev(s, i, j - 1)` reverses the letters from `i` to `j - 1`, and the update `i = j + 1` jumps over the space to the start of the next word. The upper bound is `j - 1` because `s[j]` is the space, which must stay where it is. The function returns `w`, the new length, because the array became shorter. The complete program is in the box below it, and its output on our example follows.

<details><summary>Full program</summary>

```c title="reverse_words.c"
#include <stdio.h>

/* reverses s[i..j] in place */
static void rev(char s[], int i, int j)
{
    while (i < j) {
        char t = s[i];
        s[i] = s[j];
        s[j] = t;
        i++;
        j--;
    }
}

/* Words separated by spaces, any number of
   them, also at the ends. Puts the words in
   reverse order with single spaces, in place,
   and returns the new length. */
int reverse_words(char s[])
{
    int r, w = 0, i, j;
    /* 1. squeeze the spaces: w writes, r reads */
    for (r = 0; s[r] != '\0'; r++)
        if (s[r] != ' ')
            s[w++] = s[r];
        else if (w > 0 && s[w - 1] != ' ')
            s[w++] = ' ';
    if (w > 0 && s[w - 1] == ' ')
        w--;
    s[w] = '\0';
    /* 2. reverse the whole string */
    rev(s, 0, w - 1);
    /* 3. reverse each word back */
    for (i = 0; i < w; i = j + 1) {
        j = i;
        while (j < w && s[j] != ' ')
            j++;
        rev(s, i, j - 1);
    }
    return w;
}

int main(void)
{
    char s[] = " big  cat  runs ";
    int n = reverse_words(s);
    printf("[%s] length %d\n", s, n);
    return 0;
}
```

</details>

```text id="lc151-out" output-of="reverse_words.c"
[runs cat big] length 12
```

<SeeLink src="verify/see/reverse_words.c" output="lc151-out" label="Step through this in See" />

### Trace on our example {#lc151-trace}

Here is the first pass on `" big  cat  runs "`, with `r` reading and `w` writing. The position `r = 0` holds a space and nothing has been kept, so it is skipped and `w` stays at zero. The positions 1 to 3 hold `b`, `i` and `g`, which are copied, so `w` is 3. At `r = 4` there is a space after a letter, so it is copied and `w` becomes 4. At `r = 5` the second space of the pair finds a space at the end of the kept part and is skipped. The word `cat` is copied at positions 6 to 8, which brings `w` to 7. The space at 9 is copied (`w` is 8) and the extra space at 10 is skipped. The word `runs` is copied from 11 to 14, so `w` reaches 12. The last character, at position 15, is a space that follows a letter, so the rule copies it and `w` is 13. The final test then sees the trailing space and lowers `w` to 12. The cleaned string is `big cat runs`.

The second pass reverses these 12 characters and gives `snur tac gib`. The third pass finds the words at `s[0..3]`, `s[5..7]` and `s[9..11]`. Reversing them one after another gives `runs tac gib`, then `runs cat gib`, and finally `runs cat big`.

<details><summary>Trace of the run</summary>

```text id="lc151-trace" output-of="trace_reverse_words.c"
s = [ big  cat  runs ] (16 characters)
1. squeeze the spaces, w writes, r reads
 r s[r] action           w  kept part s[0..w-1]
 0  _   extra space, skip  0  []
 1  b   letter, copy       1  [b]
 2  i   letter, copy       2  [bi]
 3  g   letter, copy       3  [big]
 4  _   first space, copy  4  [big ]
 5  _   extra space, skip  4  [big ]
 6  c   letter, copy       5  [big c]
 7  a   letter, copy       6  [big ca]
 8  t   letter, copy       7  [big cat]
 9  _   first space, copy  8  [big cat ]
10  _   extra space, skip  8  [big cat ]
11  r   letter, copy       9  [big cat r]
12  u   letter, copy      10  [big cat ru]
13  n   letter, copy      11  [big cat run]
14  s   letter, copy      12  [big cat runs]
15  _   first space, copy 13  [big cat runs ]
trailing space dropped: w = 12
after squeeze: [big cat runs] length 12
2. reverse the whole string: [snur tac gib]
3. reverse each word
   word s[0..3] reversed: [runs tac gib]
   word s[5..7] reversed: [runs cat gib]
   word s[9..11] reversed: [runs cat big]
result [runs cat big] length 12
```

</details>

### Cost and edge cases {#lc151-cost}

**Time.** The squeeze reads each of the $n$ characters once. The whole-string reversal makes $\lfloor w/2 \rfloor$ swaps, which is 6 swaps for our 12 characters. The third pass moves $j$ over every character once more and swaps inside each word. The words do not overlap, so all their swaps together are at most $w/2$; here they are 2, 1 and 1. In total the work is about three touches per character, which is $\Theta(n)$.

**Space.** The function keeps `r`, `w`, `i`, `j` and the temporary of the swap, so the extra memory is $\Theta(1)$. The table method has the same running time and needs $\Theta(n)$ extra memory.

**Edge cases.**

- An empty string, or a string of spaces only: nothing is ever kept, `w` stays at zero, and the function returns zero. The call `rev(s, 0, -1)` does nothing because `i < j` is false at once. The test `w > 0` guards every read of `s[w - 1]`.
- One word, with or without spaces around it: the squeeze leaves the word, and the two reversals give back the original spelling.
- A string that is already clean, such as `ab cd`, only changes its word order.
- Words of one letter, such as `a b c d e`: the third pass has nothing to change.
- No overflow can happen, since all values are indices below the string length.

> [!NOTE] Interview corner
> **Say aloud.** "I do three passes, all in place. First a read pointer and a write pointer squeeze the spaces. Then I reverse the whole string, which fixes the order of the words and spoils their spelling. Then I reverse each word. The time is linear, the extra memory is constant, and I return the new length because the array got shorter."
>
> **Follow-ups.**
> - Why not split into words? In a language with string lists that is fine, but it copies the whole string, and the question asks for constant extra memory.
> - Reverse the letters of each word and keep the word order? That is the third pass alone.
> - Rotate an array by $k$ positions? The same idea works: reverse the first part, reverse the second part, then reverse everything. The [arrays chapter](/dsa-arrays#rotate) shows it.
> - Keep the original spacing between the words? Ask what the interviewer wants first, because the squeeze no longer applies and the rule needs a definition.
>
> **Classic mistakes.**
> - Forgetting the trailing space. The squeeze copies the space after the last word, so `w` has to be checked at the end.
> - Reversing the words before squeezing, which makes the extra spaces part of the word boundaries.
> - Calling `rev(s, i, j)` in the third pass. That drags the space into the word.
> - Not writing the terminator after the string became shorter, or returning the old length.

<Quiz id="q1" />

<Quiz id="q2" />

## Comparing dotted versions {#lc165}

Practise it on LeetCode: 165. Compare Version Numbers.

A version string is a list of revisions separated by dots, such as `1.02` or `4.7`. Compare them revision by revision, reading each revision as a whole number, so leading zeros do not count and `02` is the number 2. When one version has fewer revisions, its missing revisions count as 0. The function returns -1 if the first version is lower, 1 if it is higher and 0 if the two are the same version.

Our example compares a version `a` with four revisions, 1, 02, 3 and 0 written with dots between them, and a version `b` with the three revisions 1, 2 and 3. As numbers, the revisions of `a` are 1, 2, 3 and 0, and those of `b` are 1, 2, 3 and a missing fourth one that counts as 0. The versions are the same, so the answer is 0. The first line of the program output below shows the two strings.

A comparison of the two strings with `strcmp` fails in two ways. It compares characters, so `1.02` looks different from `1.2`, and `1.10` looks smaller than `1.2` because the character `1` comes before `2`. It also treats a longer string as larger, so a version with a trailing zero revision would be above the same version without it, although the two are equal.

### Brute force {#lc165-brute}

Cut each string at the dots into a table of integers with `atoi` on each piece, pad the shorter table with zeros, and compare the tables place by place. Two passes over the input are needed before the first comparison, so even `3.1` against `2.9` would read everything. With $n$ and $m$ characters in the two strings the time is proportional to $n + m$, and the tables and the piece buffer take memory proportional to the input.

<details><summary>Brute force program</summary>

```c title="compare_version_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXR 40
#define MAXD 24

/* Simple way: cut each version at the dots
   into a table of numbers (atoi on each piece),
   pad the shorter table with zeros, then
   compare the tables place by place. */
static int split(const char v[], int r[])
{
    char piece[MAXD];
    int k = 0, len = 0, i;
    for (i = 0;; i++) {
        if (v[i] != '.' && v[i] != '\0') {
            piece[len++] = v[i];
            continue;
        }
        piece[len] = '\0';
        r[k++] = atoi(piece);
        len = 0;
        if (v[i] == '\0')
            break;
    }
    return k;
}

int compare_version_brute(const char a[],
                          const char b[])
{
    int ra[MAXR], rb[MAXR], k;
    int na = split(a, ra), nb = split(b, rb);
    int n = na > nb ? na : nb;
    for (k = na; k < n; k++)
        ra[k] = 0;
    for (k = nb; k < n; k++)
        rb[k] = 0;
    for (k = 0; k < n; k++) {
        if (ra[k] < rb[k])
            return -1;
        if (ra[k] > rb[k])
            return 1;
    }
    return 0;
}

int main(void)
{
    printf("1.02.3.0 vs 1.2.3: %d\n",
           compare_version_brute("1.02.3.0",
                                 "1.2.3"));
    printf("1.2 vs 1.10: %d\n",
           compare_version_brute("1.2",
                                 "1.10"));
    printf("3.1 vs 2.9.9: %d\n",
           compare_version_brute("3.1",
                                 "2.9.9"));
    return 0;
}
```

```text output-of="compare_version_brute.c"
1.02.3.0 vs 1.2.3: 0
1.2 vs 1.10: -1
3.1 vs 2.9.9: 1
```

</details>

### The key observation {#lc165-idea}

Use two readers in lockstep, `i` on the first string and `j` on the second. In every round each reader builds one revision as a number, up to the next dot or the end of its string. If the two numbers differ the answer is known at once. Otherwise both readers step past their dot and the next round begins.

A reader that has reached the end of its string builds the number 0 in every later round and stays where it is. That is exactly the rule for missing revisions. Leading zeros need no special code either: reading `02` gives $0 \cdot 10 + 2 = 2$. There are no tables and no copies, and the function can return at the first difference.

### The solution in C {#lc165-code}

The function reads both strings from left to right, one revision per round, and it never stores a revision.

```c id="lc165-core"
int compare_version(const char a[],
                    const char b[])
{
    int i = 0, j = 0;
    while (a[i] != '\0' || b[j] != '\0') {
        int x = 0, y = 0;
        while (a[i] != '\0' && a[i] != '.')
            x = x * 10 + (a[i++] - '0');
        while (b[j] != '\0' && b[j] != '.')
            y = y * 10 + (b[j++] - '0');
        if (x != y)
            return x < y ? -1 : 1;
        if (a[i] == '.')
            i++;
        if (b[j] == '.')
            j++;
    }
    return 0;
}
```

The outer loop continues while either string has characters left, which is why a shorter version is padded with zeros. Inside it, `x` and `y` start at zero and each inner loop reads digits until a dot or the end of the string. Each digit extends the number by `x = x * 10 + (a[i++] - '0')`. A finished reader never enters its inner loop, so its number stays zero.

After the two numbers are built, a difference decides the answer: `x < y ? -1 : 1`. When they are equal, a reader that stands on a dot steps past it, and a finished reader does not move. If the loop ends, both strings are used up and no revision differed, so the function returns 0. The program prints three comparisons. The last two are decided by the first revision that differs.

<details><summary>Full program</summary>

```c title="compare_version.c"
#include <stdio.h>

/* Versions like "1.02.3": revisions separated
   by dots, each compared as a number (leading
   zeros do not count); a missing revision
   counts as 0. Returns -1, 0 or 1 as a is
   below, equal to or above b. */
int compare_version(const char a[],
                    const char b[])
{
    int i = 0, j = 0;
    while (a[i] != '\0' || b[j] != '\0') {
        int x = 0, y = 0;
        while (a[i] != '\0' && a[i] != '.')
            x = x * 10 + (a[i++] - '0');
        while (b[j] != '\0' && b[j] != '.')
            y = y * 10 + (b[j++] - '0');
        if (x != y)
            return x < y ? -1 : 1;
        if (a[i] == '.')
            i++;
        if (b[j] == '.')
            j++;
    }
    return 0;
}

int main(void)
{
    printf("1.02.3.0 vs 1.2.3: %d\n",
           compare_version("1.02.3.0",
                           "1.2.3"));
    printf("1.2 vs 1.10: %d\n",
           compare_version("1.2", "1.10"));
    printf("3.1 vs 2.9.9: %d\n",
           compare_version("3.1", "2.9.9"));
    return 0;
}
```

</details>

```text id="lc165-out" output-of="compare_version.c"
1.02.3.0 vs 1.2.3: 0
1.2 vs 1.10: -1
3.1 vs 2.9.9: 1
```

<SeeLink src="verify/see/compare_version.c" output="lc165-out" label="Step through this in See" />

### Trace on our example {#lc165-trace}

On our example the loop makes four rounds. In round 1 both readers read the digit 1, so $x = 1$ and $y = 1$, and both step past the dot, which moves `i` to 2 and `j` to 2. In round 2 the first reader reads `02` and the second reads `2`. Both give 2, since $0 \cdot 10 + 2 = 2$, so the leading zero has disappeared. The pointers move to $i = 5$ and $j = 4$. In round 3 both read 3. The second string has no dot after the 3, so `j` stays at its end, 5, while `i` steps past its dot to 7. In round 4 the first reader reads the digit 0 and the second reader is finished and gives 0. The numbers are equal again and `i` ends at 8. Both strings are used up and the function returns 0.

<details><summary>Trace of the run</summary>

```text id="lc165-trace" output-of="trace_compare_version.c"
a = 1.02.3.0, b = 1.2.3
round  i  j  piece of a  x  piece of b  y  decision
    1  0  0  1          1  1          1  equal, go on (i = 2, j = 2)
    2  2  2  02         2  2          2  equal, go on (i = 5, j = 4)
    3  5  4  3          3  3          3  equal, go on (i = 7, j = 5)
    4  7  5  0          0  (none)     0  equal, go on (i = 8, j = 5)
both strings used up: return 0
```

</details>

### Cost and edge cases {#lc165-cost}

**Time.** Every character of both strings is read once and the pointers never move back, so the time is $\Theta(n + m)$. The function may stop earlier, at the first revision that differs: `3.1` against `2.9` ends in round 1. **Space.** The function keeps `i`, `j`, `x` and `y`, so the extra memory is $\Theta(1)$.

**Edge cases.**

- A trailing `.0` or several missing revisions: `1.0` against `1` gives 0, and so does a version with any number of extra zero revisions, because every missing revision is 0.
- Leading zeros: `1.01` and `1.001` are the same version.
- Numbers of different length: `10` is above `9`, and `1.2` is below `1.10`, which is exactly where `strcmp` goes wrong.
- Equal single revisions, such as `7` and `7`: one round and the result is 0.
- Overflow: a revision of up to nine digits always fits in an `int`, and `int` holds about two billion. A longer revision overflows `x * 10 + digit`. For such input do not build the number. Skip the leading zeros of each piece, compare the lengths of the digit strings, and compare equal-length strings with `strcmp`.

> [!NOTE] Interview corner
> **Say aloud.** "I walk one reader along each string. In every round each reader parses one revision as a number up to the next dot, and a difference ends the comparison. A reader that has run out reads 0, which is the rule for missing revisions. The time is linear in the two lengths, the extra memory is constant, and nothing is split or copied."
>
> **Follow-ups.**
> - Revisions longer than an `int`? Strip the leading zeros and compare the digit strings by length, then character by character.
> - Letters, as in `1.2b` or `1.0-rc1`? Fix the order of the suffixes first, then parse a suffix after the number of each revision.
> - Sort many versions? Use `qsort` with this function as the comparator.
> - Why is `1.0` equal to `1`? State the rule aloud: a missing revision counts as 0.
>
> **Classic mistakes.**
> - Using `strcmp`, or reading the whole string as a decimal number, where `1.10` becomes the number 1.1.
> - Ending the loop as soon as one string ends, which lets `1.0` lose against `1`.
> - Forgetting to step past the dot, which gives a loop that never ends.
> - Returning `x - y` when the question asks for -1, 0 or 1.

<Quiz id="q3" />

<Quiz id="q4" />

## What the two problems have in common {#together}

Both solutions walk through the data once and keep only a few indices. In the word problem the read and write pointers clean the string, and two pointers moving inwards fix the order. The three passes together cost about $3n$ character visits and no extra array, while the table method costs an array as long as the input. In the version problem a pair of readers advances through two strings in step, and a reader that has reached its end contributes the value 0, so the rule for missing revisions is built into the loop. The comparison finishes at the first revision that differs.

For practice, reverse only the letters inside each word and keep the order of the words, rotate an array by $k$ places with three reversals, and sort an array of version strings with `qsort` and `compare_version` as the comparator.

<Quiz id="q5" />
