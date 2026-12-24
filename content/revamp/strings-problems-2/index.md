---
title: "Strings 2: Column Number to Title, Title to Column Number and More"
slug: "strings-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three string problems that read letters as numbers or as stretches of a word: the label of a spreadsheet column, its inverse, and counting the stretches of a word that hold all five vowels."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 107
teaches: [lc168-excel-sheet-column-title, lc171-excel-sheet-column-number, lc2062-count-vowel-substrings-of-a-string]
mentions: [string-matching-problem]
prerequisites: [string-matching, strings-problems-1]
merged_from: []
---

A C string is an array of characters that ends with a zero byte, and every character is a small number. The [string-matching chapter](/string-matching#naive) used that view to slide a pattern along a text and compare letter by letter. The three problems here use the same view in a different way. In the first two, the letters of a label are the digits of a number, and the task is to convert in one direction or the other. In the third, two indices `i` and `j` mark a stretch of the word, and the task is to count the stretches that satisfy a condition. The previous chapter, [Strings 1](/strings-problems-1), converted Roman numerals and added numbers written as strings, so reading a string as a number is already familiar.

The problems are the label of a spreadsheet column, the number of a spreadsheet column, and the stretches of a word that hold all five vowels.

## The label of a spreadsheet column {#lc168}

Practise it on LeetCode: 168. Excel Sheet Column Title.

A spreadsheet names its columns with capital letters. The columns 1 to 26 are A to Z. After Z comes AA, then AB, and so on up to AZ, then BA, and on to ZZ, which is column 702. After ZZ the labels get a third letter: AAA, AAB, and so on. Given a column number `n`, write its label. Our example is column 2026, whose label is BYX. A second example worth keeping in mind is column 52, whose label is AZ.

Pause before reading on and work out the labels of columns 27, 52 and 53 by counting. They are AA, AZ and BA. The step from AZ to BA is a carry, exactly like 19 to 20 on a decimal odometer, and it is the step that trips up most first attempts.

### Brute force {#lc168-brute}

The most direct method is to count the way a spreadsheet does. Start at A and move to the next label, `n - 1` times. The next label of a word is found by stepping the last letter forward. A Z rolls over to A and carries one place to the left. If every letter was a Z, the label grows by one letter, so Z becomes AA and ZZ becomes AAA. This is the program below.

Each step costs at most the length of the label, which is at most 7 letters for any column number that fits in a 32-bit `int`. For the largest `int`, about 2 billion steps are needed, so the method is correct but far too slow. It is still useful: the brute force is what the fast version is compared against.

<details><summary>Brute force program</summary>

```c title="col_label_brute.c"
/* col_label_brute.c: brute force. Start at A and count up like an odometer, n - 1 times: A, B, ..., Z, AA, AB, ... */
#include <stdio.h>
#include <string.h>

/* the label after s: B after A, AA after Z, BA after AZ */
void next_label(char *s)
{
    int i = (int)strlen(s) - 1;
    while (i >= 0 && s[i] == 'Z') {     /* a Z rolls over to A and carries */
        s[i] = 'A';
        i--;
    }
    if (i >= 0)
        s[i]++;
    else {                              /* every letter was Z: one letter longer */
        memmove(s + 1, s, strlen(s) + 1);
        s[0] = 'A';
    }
}

int col_label_brute(int n, char *out)
{
    int k;
    strcpy(out, "A");
    for (k = 1; k < n; k++)
        next_label(out);
    return (int)strlen(out);
}

int main(void)
{
    int cols[] = { 1, 26, 27, 52, 702, 703, 2026 };
    char label[16];
    int i;
    for (i = 0; i < 7; i++) {
        col_label_brute(cols[i], label);
        printf("brute %d -> %s\n", cols[i], label);
    }
    return 0;
}
```

```text output-of="col_label_brute.c"
brute 1 -> A
brute 26 -> Z
brute 27 -> AA
brute 52 -> AZ
brute 702 -> ZZ
brute 703 -> AAA
brute 2026 -> BYX
```

</details>

### The key observation {#lc168-idea}

The labels look like numbers written in base 26, where the digits are the letters. The difference from an ordinary base is that there is no zero digit. The 26 letters stand for the values 1 to 26, so A is 1 and Z is 26. An ordinary base 26 number would use the digits 0 to 25.

The remedy is to subtract 1 before every division step. If `n` is replaced by `n - 1`, the values 1 to 26 become 0 to 25, and the usual method for converting to base 26 applies: the remainder `(n - 1) % 26` is the last digit, and `(n - 1) / 26` is what remains. The digit 0 to 25 turns into a letter by adding it to `'A'`. The remainders come out from the last letter to the first, so the letters are collected and reversed at the end.

Here is the check on the carry case. For n = 26, we have n - 1 = 25, the remainder is 25, which is Z, and the quotient is 0, so the label is Z. For n = 52, we have n - 1 = 51, the remainder is 25 (Z), and the quotient is 1; then n - 1 = 0 gives remainder 0 (A) and quotient 0. The letters come out as Z then A, and reversed they read AZ.

<Quiz id="q1" />

### The solution in C {#lc168-code}

The function writes the label into the buffer `out` and returns its length. The array `rev` collects the letters last-first, and `len` counts them.

```c id="lc168-core"
int col_label(int n, char *out)
{
    char rev[16];
    int len = 0, i;
    while (n > 0) {
        n--;                            /* letters mean 1..26, so step down to 0..25 first */
        rev[len++] = (char)('A' + n % 26);
        n /= 26;
    }
    for (i = 0; i < len; i++)           /* the letters came out last first */
        out[i] = rev[len - 1 - i];
    out[len] = '\0';
    return len;
}
```

<details><summary>Full program</summary>

```c title="col_label.c"
/* col_label.c: the spreadsheet label of a column number: 1 is A, 26 is Z, 27 is AA, 52 is AZ, 2026 is BYX. */
#include <stdio.h>

/* writes the label of column n (n >= 1) into out and returns its length */
int col_label(int n, char *out)
{
    char rev[16];
    int len = 0, i;
    while (n > 0) {
        n--;                            /* letters mean 1..26, so step down to 0..25 first */
        rev[len++] = (char)('A' + n % 26);
        n /= 26;
    }
    for (i = 0; i < len; i++)           /* the letters came out last first */
        out[i] = rev[len - 1 - i];
    out[len] = '\0';
    return len;
}

int main(void)
{
    int cols[] = { 1, 26, 27, 52, 702, 703, 2026 };
    char label[16];
    int i;
    for (i = 0; i < 7; i++) {
        col_label(cols[i], label);
        printf("%d -> %s\n", cols[i], label);
    }
    return 0;
}
```

</details>

```text id="lc168-out" output-of="col_label.c"
1 -> A
26 -> Z
27 -> AA
52 -> AZ
702 -> ZZ
703 -> AAA
2026 -> BYX
```

<SeeLink src="verify/see/col_label.c" output="lc168-out" label="Step through this in See" />

The loop runs while `n` is positive. Its first statement, `n--`, is the shift from the values 1 to 26 to the digits 0 to 25. The next statement turns the remainder into a letter and stores it, and `n /= 26` drops that letter from the number. The second loop copies the letters from `rev` into `out` in reverse order and finishes with the zero byte that ends a C string.

The sample run prints the labels of seven columns, including the boundaries 26, 27, 702 and 703. The program writes into a buffer of 16 characters, which is plenty for 7 letters and the zero byte.

### Trace on our example {#lc168-trace}

The trace follows column 2026. In step 1, n is 2026 and n - 1 is 2025. The remainder 2025 % 26 is 23, which is the letter X because A plus 23 is X, and the quotient 2025 / 26 is 77. In step 2, n is 77 and n - 1 is 76; the remainder is 24, the letter Y, and the quotient is 2. In step 3, n is 2 and n - 1 is 1; the remainder is 1, the letter B, and the quotient is 0, so the loop ends. The array `rev` holds XYB, and reversing it gives BYX, with length 3.

The second trace shows the trap case, column 52. The first step produces Z with remainder 25 and leaves n equal to 1. The second step produces A, because n - 1 is 0, and leaves n equal to 0. The array `rev` holds ZA, which reverses to AZ. Without the `n--`, the first step would see 52 % 26 = 0 and produce an A in the wrong place.

<details><summary>Trace of the run</summary>

```text id="lc168-trace" output-of="col_label_trace.c"
== col_label(2026)
step 1: n = 2026, n - 1 = 2025, 2025 % 26 = 23 -> 'X', n = 2025 / 26 = 77
step 2: n = 77, n - 1 = 76, 76 % 26 = 24 -> 'Y', n = 76 / 26 = 2
step 3: n = 2, n - 1 = 1, 1 % 26 = 1 -> 'B', n = 1 / 26 = 0
rev = XYB (last letter first), reversed: BYX, length 3
== col_label(52)
step 1: n = 52, n - 1 = 51, 51 % 26 = 25 -> 'Z', n = 51 / 26 = 1
step 2: n = 1, n - 1 = 0, 0 % 26 = 0 -> 'A', n = 0 / 26 = 0
rev = ZA (last letter first), reversed: AZ, length 2
```

</details>

### Cost and edge cases {#lc168-cost}

Each pass of the first loop divides `n` by 26, so the number of passes is the number of letters of the label. Three letters cover the columns up to 26 + 676 + 17,576 = 18,278, and in general L letters cover up to 26 + 26^2 + ... + 26^L columns. Since 26^7 is 8,031,810,176, which is larger than the largest `int` (2,147,483,647), seven letters always suffice. The time is $O(\log n)$, and for a 32-bit `int` that is at most 7 passes, against about 2 billion steps for the brute force. The extra space is the 16-character buffer, which is constant. The value `n` only shrinks, so nothing can overflow.

The edge cases are the places where a carry happens. Column 1 gives A, column 26 gives Z (the first case where the remainder is 25 and the quotient is 0), column 27 gives AA, column 52 gives AZ, column 53 gives BA, column 702 gives ZZ and column 703 gives AAA. The function expects `n >= 1`; for `n` equal to 0 the loop does not run and the label is empty.

> [!NOTE] Interview corner
> **Say aloud.** "This is base 26 without a zero digit. If I subtract 1 before taking the remainder and the quotient, it becomes an ordinary base 26 conversion with digits 0 to 25. The letters come out last first, so I reverse them. It takes O(log n) time, and an int needs at most 7 letters."
>
> **Usual follow-ups.** The reverse conversion, which is the next problem. A recursive version: the label of `n` is the label of `(n - 1) / 26` followed by the letter for `(n - 1) % 26`, and the recursion prints in the right order without a buffer. The same trick for any alphabet that has no zero symbol.
>
> **Classic mistakes.** Leaving out the `n--`, so that a multiple of 26 gives no letter. Writing `'A' + n % 26 - 1` and then handling the multiples of 26 as a special case with extra branches. Forgetting to reverse. A buffer too small for 7 letters and the zero byte.

<Quiz id="q2" />

## The number of a spreadsheet column {#lc171}

Practise it on LeetCode: 171. Excel Sheet Column Number.

This is the inverse problem. Given a label of capital letters, return its column number. A is 1, Z is 26, AA is 27 and AZ is 52, and we assume at most 7 letters and an answer that fits in an `int`. Our example is the label BYX, whose number is 2026, the same column as in the previous problem. Before reading on, find the number of AZ. The A is the digit 1 in the 26s place and the Z is the digit 26, so it is 1 x 26 + 26 = 52.

### Brute force {#lc171-brute}

Count up from A with the same label-stepping function as before, and stop when the label equals the given one. The count at that moment is the answer. For BYX it takes 2026 steps. For a 7-letter label it can take about 2 billion steps, and each step costs up to the length of the label. The method is correct for any label and serves as the reference answer for the fast version.

<details><summary>Brute force program</summary>

```c title="col_number_brute.c"
/* col_number_brute.c: brute force. Count up from A, label by label, until the label equals s; the count is the number. */
#include <stdio.h>
#include <string.h>

/* the label after s: B after A, AA after Z, BA after AZ */
void step_label(char *s)
{
    int i = (int)strlen(s) - 1;
    while (i >= 0 && s[i] == 'Z') {
        s[i] = 'A';
        i--;
    }
    if (i >= 0)
        s[i]++;
    else {
        memmove(s + 1, s, strlen(s) + 1);
        s[0] = 'A';
    }
}

int col_number_brute(const char *s)
{
    char cur[16];
    int n = 1;
    strcpy(cur, "A");
    while (strcmp(cur, s) != 0) {
        step_label(cur);
        n++;
    }
    return n;
}

int main(void)
{
    const char *labels[] = { "A", "Z", "AA", "AZ", "ZZ", "AAA", "BYX" };
    int i;
    for (i = 0; i < 7; i++)
        printf("brute %s -> %d\n", labels[i], col_number_brute(labels[i]));
    return 0;
}
```

```text output-of="col_number_brute.c"
brute A -> 1
brute Z -> 26
brute AA -> 27
brute AZ -> 52
brute ZZ -> 702
brute AAA -> 703
brute BYX -> 2026
```

</details>

### The key observation {#lc171-idea}

Read the label from left to right and keep a running value `r`. For each letter, multiply `r` by 26 and add the value of the letter, where A is 1 and Z is 26. This is Horner's rule for a base 26 number whose digits run from 1 to 26. No subtraction is needed in this direction, because a digit from 1 to 26 can simply be added. A Z in the last place adds 26, which is why AZ is 1 x 26 + 26 = 52.

The two problems undo each other. For every column `n`, converting its label back gives `n`, and this is a convenient check for both functions.

<Quiz id="q3" />

### The solution in C {#lc171-code}

The whole program is short enough to read at once. The value of a letter `ch` is `ch - 'A' + 1`, and the loop applies the rule until it reaches the zero byte that ends the string.

```c title="col_number.c"
/* col_number.c: the column number of a spreadsheet label: A is 1, Z is 26, AA is 27, AZ is 52, BYX is 2026. */
#include <stdio.h>

int col_number(const char *s)
{
    int r = 0, i;
    for (i = 0; s[i] != '\0'; i++)      /* left to right: each letter is a base 26 digit from 1 to 26 */
        r = r * 26 + (s[i] - 'A' + 1);
    return r;
}

int main(void)
{
    const char *labels[] = { "A", "Z", "AA", "AZ", "ZZ", "AAA", "BYX" };
    int i;
    for (i = 0; i < 7; i++)
        printf("%s -> %d\n", labels[i], col_number(labels[i]));
    return 0;
}
```

```text id="lc171-out" output-of="col_number.c"
A -> 1
Z -> 26
AA -> 27
AZ -> 52
ZZ -> 702
AAA -> 703
BYX -> 2026
```

<SeeLink src="verify/see/col_number.c" output="lc171-out" label="Step through this in See" />

### Trace on our example {#lc171-trace}

The trace reads BYX. The letter B has value 2, so r becomes 0 x 26 + 2 = 2. The letter Y has value 25, so r becomes 2 x 26 + 25 = 77. The letter X has value 24, so r becomes 77 x 26 + 24 = 2026, and that is returned. The middle value 77 is the same 77 that appeared as the quotient after the first step of the previous trace. The two traces are mirror images: one peels letters off the right end, the other builds them up from the left.

The second trace reads AZ. The letter A gives r = 0 x 26 + 1 = 1, and the letter Z gives r = 1 x 26 + 26 = 52.

<details><summary>Trace of the run</summary>

```text id="lc171-trace" output-of="col_number_trace.c"
== col_number("BYX")
step 1: letter 'B' = 2, r = 0 * 26 + 2 = 2
step 2: letter 'Y' = 25, r = 2 * 26 + 25 = 77
step 3: letter 'X' = 24, r = 77 * 26 + 24 = 2026
return 2026
== col_number("AZ")
step 1: letter 'A' = 1, r = 0 * 26 + 1 = 1
step 2: letter 'Z' = 26, r = 1 * 26 + 26 = 52
return 52
```

</details>

### Cost and edge cases {#lc171-cost}

The loop makes one pass over the L letters of the label, so the time is $O(L)$, which is at most 7 steps, and the space is constant. The brute force needs a number of steps equal to the answer itself, so it grows like 26^L. Overflow needs one remark. Seven letters can give values up to 26^7, about 8 billion, which is larger than the largest `int`. The problem promises that the answer fits, so the program is safe. If that promise is dropped, accumulate in a `long long` or compare against the limit before every multiplication.

For the edge cases, a single letter A gives 1 and a single Z gives 26. The labels AA, AZ and ZZ give 27, 52 and 702, and AAA gives 703. Using `ch - 'A'` without the `+ 1` makes A equal to 0, so AZ would come out as 25 and every answer would be wrong.

> [!NOTE] Interview corner
> **Say aloud.** "Horner's rule in base 26, with digits from 1 to 26: r = r * 26 + value, left to right, in O(L) time and constant space."
>
> **Usual follow-ups.** Lower-case or mixed input (convert with `toupper` first, or reject it). Validating the input: letters only, a length limit, no overflow. The inverse problem. The same method for Roman numerals or binary strings, which are other strings read as numbers. Going from the right with a growing power of 26, which costs the same and keeps one more variable.
>
> **Classic mistakes.** `s[i] - 'A'` without the `+ 1`. Multiplying by 25 because the digits seem to be 0 to 25. Using a power of 26 that overflows. Treating the zero byte as part of the label.

## Vowel stretches with all 5 vowels {#lc2062}

Practise it on LeetCode: 2062. Count Vowel Substrings of a String.

Given a word of lower-case letters, count the stretches `s[i..j]` that satisfy two conditions: every letter in the stretch is a vowel, and each of the five vowels a, e, i, o, u appears at least once. A stretch is a run of consecutive letters, and two stretches with different start or end positions count separately even if they read the same. We assume at most 100 letters.

Our example is xaeiouueiaox, which has 14 such stretches. Smaller cases help: aeiou has 1, aeioubaeiou has 2 because the b splits it into two separate vowel stretches, and india has none. As a warm-up, count the stretches in aeiouu. There are 2, namely aeiou and aeiouu, since starting at the e leaves out the a.

### Brute force {#lc2062-brute}

The brute force tries every start `i` and every end `j`. For each pair it scans the stretch from the beginning: a consonant means the stretch is invalid, and otherwise it marks the vowels seen and finally checks that all five are marked. A word of n letters has n(n + 1)/2 pairs, and each scan takes up to n steps, so the time is $O(n^3)$.

<details><summary>Brute force program</summary>

```c title="vowel_runs_brute.c"
/* vowel_runs_brute.c: brute force. For every start i and end j, scan s[i..j] from scratch: only vowels, and all 5 of them. */
#include <stdio.h>
#include <string.h>

int is_full_vowel_run(const char *s, int i, int j)
{
    int seen[5] = { 0, 0, 0, 0, 0 }, k, v;
    for (k = i; k <= j; k++) {
        switch (s[k]) {
        case 'a': seen[0] = 1; break;
        case 'e': seen[1] = 1; break;
        case 'i': seen[2] = 1; break;
        case 'o': seen[3] = 1; break;
        case 'u': seen[4] = 1; break;
        default: return 0;              /* a consonant inside: not a vowel stretch */
        }
    }
    for (v = 0; v < 5; v++)
        if (!seen[v])
            return 0;
    return 1;
}

int vowel_runs_brute(const char *s)
{
    int n = (int)strlen(s), i, j, count = 0;
    for (i = 0; i < n; i++)
        for (j = i; j < n; j++)
            count += is_full_vowel_run(s, i, j);
    return count;
}

int main(void)
{
    const char *words[] = { "xaeiouueiaox", "aeiou", "aeioubaeiou", "india" };
    int i;
    for (i = 0; i < 4; i++)
        printf("brute %s -> %d\n", words[i], vowel_runs_brute(words[i]));
    return 0;
}
```

```text output-of="vowel_runs_brute.c"
brute xaeiouueiaox -> 14
brute aeiou -> 1
brute aeioubaeiou -> 2
brute india -> 0
```

</details>

### The key observation {#lc2062-idea}

Only stretches made of vowels can count, and a consonant ends every stretch that started before it. So fix a start `i` and walk the end `j` to the right, as long as the letters are vowels. While walking, keep the number of distinct vowels seen so far. That number can only grow. Once it reaches 5, it stays 5, and every later end `j` inside the same vowel stretch gives one more valid stretch. At the first consonant, the walk for this start stops.

The state is small: five flags that tell which vowels have appeared, a counter `kinds` of distinct vowels, and the answer `count`. Each start resets the flags and the counter. This is a pair of pointers `i` and `j`, like the shifts in the string-matching chapter, except that `j` moves until the condition fails.

<Quiz id="q4" />

### The solution in C {#lc2062-code}

The helper `vowel_index` maps a, e, i, o and u to 0 to 4 and every other letter to -1, so that a vowel can be used as an index into the array of flags. The function itself has the two nested loops described above.

```c id="lc2062-core"
int vowel_runs(const char *s)
{
    int n = (int)strlen(s), i, j, v;
    int kinds, count = 0, have[5];
    for (i = 0; i < n; i++) {           /* every start i */
        for (v = 0; v < 5; v++)
            have[v] = 0;
        kinds = 0;
        for (j = i; j < n; j++) {       /* extend the end j */
            v = vowel_index(s[j]);
            if (v < 0)
                break;                  /* a consonant ends every stretch from i */
            if (!have[v]) {
                have[v] = 1;
                kinds++;
            }
            if (kinds == 5)
                count++;                /* s[i..j] holds all 5 vowels */
        }
    }
    return count;
}
```

<details><summary>Full program</summary>

```c title="vowel_runs.c"
/* vowel_runs.c: count the stretches of a word that hold only vowels and every one of the 5 vowels a e i o u. */
#include <stdio.h>
#include <string.h>

/* 0 to 4 for a e i o u, -1 for any other letter */
int vowel_index(char ch)
{
    switch (ch) {
    case 'a': return 0;
    case 'e': return 1;
    case 'i': return 2;
    case 'o': return 3;
    case 'u': return 4;
    default: return -1;
    }
}

int vowel_runs(const char *s)
{
    int n = (int)strlen(s), i, j, v;
    int kinds, count = 0, have[5];
    for (i = 0; i < n; i++) {           /* every start i */
        for (v = 0; v < 5; v++)
            have[v] = 0;
        kinds = 0;
        for (j = i; j < n; j++) {       /* extend the end j */
            v = vowel_index(s[j]);
            if (v < 0)
                break;                  /* a consonant ends every stretch from i */
            if (!have[v]) {
                have[v] = 1;
                kinds++;
            }
            if (kinds == 5)
                count++;                /* s[i..j] holds all 5 vowels */
        }
    }
    return count;
}

int main(void)
{
    const char *words[] = { "xaeiouueiaox", "aeiou", "aeioubaeiou", "india" };
    int i;
    for (i = 0; i < 4; i++)
        printf("%s -> %d\n", words[i], vowel_runs(words[i]));
    return 0;
}
```

</details>

```text id="lc2062-out" output-of="vowel_runs.c"
xaeiouueiaox -> 14
aeiou -> 1
aeioubaeiou -> 2
india -> 0
```

<SeeLink src="verify/see/vowel_runs.c" output="lc2062-out" label="Step through this in See" />

### Trace on our example {#lc2062-trace}

The trace for xaeiouueiaox lists one line per start. Start 0 is the consonant x, so it adds nothing. Start 1 is the letter a. Walking right, the distinct vowels grow as a, e, i, o, u reach 1, 2, 3, 4 and 5 at j = 5, which is the first u. The walk continues over the second u, e, i, a and o, and every one of those ends counts. The ends are 5 to 10, which is 6 stretches, and the walk stops at the final x. The total is 6.

Start 2 begins at the letter e. The letters e, i, o and u give 4 kinds, and the 5th kind, a, appears only at j = 9, so the ends 9 and 10 count and the total becomes 8. Starts 3 and 4 behave the same way, each adding 2, so the total goes to 10 and then 12. Start 5 (the first u) needs the o at position 10 and adds 1, and start 6 (the second u) adds 1 as well, which brings the total to 14. Starts 7 to 10 begin at e, i, a and o, which never collect all five vowels before the x, so they add 0. Start 11 is the x itself. The answer is 14.

<details><summary>Trace of the run</summary>

```text id="lc2062-trace" output-of="vowel_runs_trace.c"
s = xaeiouueiaox, n = 12
start  0 ('x'): 'x' is a consonant, stop -> adds 0, total 0
start  1 ('a'): a(kinds 1) e(kinds 2) i(kinds 3) o(kinds 4) u(kinds 5) u(kinds 5) e(kinds 5) i(kinds 5) a(kinds 5) o(kinds 5) 'x' is a consonant, stop -> all 5 at j = 5, ends 5..10 count 6, total 6
start  2 ('e'): e(kinds 1) i(kinds 2) o(kinds 3) u(kinds 4) u(kinds 4) e(kinds 4) i(kinds 4) a(kinds 5) o(kinds 5) 'x' is a consonant, stop -> all 5 at j = 9, ends 9..10 count 2, total 8
start  3 ('i'): i(kinds 1) o(kinds 2) u(kinds 3) u(kinds 3) e(kinds 4) i(kinds 4) a(kinds 5) o(kinds 5) 'x' is a consonant, stop -> all 5 at j = 9, ends 9..10 count 2, total 10
start  4 ('o'): o(kinds 1) u(kinds 2) u(kinds 2) e(kinds 3) i(kinds 4) a(kinds 5) o(kinds 5) 'x' is a consonant, stop -> all 5 at j = 9, ends 9..10 count 2, total 12
start  5 ('u'): u(kinds 1) u(kinds 1) e(kinds 2) i(kinds 3) a(kinds 4) o(kinds 5) 'x' is a consonant, stop -> all 5 at j = 10, ends 10..10 count 1, total 13
start  6 ('u'): u(kinds 1) e(kinds 2) i(kinds 3) a(kinds 4) o(kinds 5) 'x' is a consonant, stop -> all 5 at j = 10, ends 10..10 count 1, total 14
start  7 ('e'): e(kinds 1) i(kinds 2) a(kinds 3) o(kinds 4) 'x' is a consonant, stop -> adds 0, total 14
start  8 ('i'): i(kinds 1) a(kinds 2) o(kinds 3) 'x' is a consonant, stop -> adds 0, total 14
start  9 ('a'): a(kinds 1) o(kinds 2) 'x' is a consonant, stop -> adds 0, total 14
start 10 ('o'): o(kinds 1) 'x' is a consonant, stop -> adds 0, total 14
start 11 ('x'): 'x' is a consonant, stop -> adds 0, total 14
vowel_runs = 14
```

</details>

### Cost and edge cases {#lc2062-cost}

Every start walks to the end of its stretch of vowels, which is at most n steps, so the time is $O(nL)$, where L is the longest stretch of vowels, and $O(n^2)$ in the worst case. For a word of 100 vowels, the walks visit at most 100 + 99 + ... + 1 = 5050 letters, against the brute force's many scans of up to 100 letters for each of 5050 stretches. The space is constant: five flags and three counters.

The edge cases are these. The empty word and a single letter give 0. The five vowels in any order, such as uoiea, give 1. A missing vowel (aeio) gives 0, and so does a consonant inside the stretch (aeixou). Two vowel stretches separated by a consonant, as in aeiouxaeiou, give 1 + 1 = 2. Doubled vowels, as in aaeeiioouu, give 4, because the stretch can start at either a and end at either u, and 2 x 2 = 4. A word without vowels gives 0.

> [!NOTE] Interview corner
> **Say aloud.** "Only stretches of vowels matter. From each start I extend to the right until a consonant, keeping the number of distinct vowels. Once it reaches 5, every further end counts. That takes O(n times the longest vowel stretch) time and constant space."
>
> **Usual follow-ups.** An O(n) version: walk each vowel stretch once and remember the last position of each vowel; for an end `j` where all five have appeared, the number of valid starts is the smallest of the five last positions minus the start of the stretch plus 1. A bitmask of 5 bits in place of the array of flags, where the value 31 means all five. The same question for k given letters, or the longest such stretch instead of the count.
>
> **Classic mistakes.** Forgetting the consonant `break`, so that stretches with consonants are counted. Resetting the flags but not `kinds`. Counting a repeated vowel as a new kind. Treating y as a vowel.

<Quiz id="q5" />

## Letters as numbers {#letters}

Letters are numbers, and the string problems in this chapter apply that in three ways. The column label problem converts a number to base 26 after subtracting 1 so that the digit set 1 to 26 turns into 0 to 25. The column number problem converts back with Horner's rule, adding the letter value directly. The vowel problem fixes a start, extends an end, and stops at the first character that breaks the condition.

A natural next step is to practise the inverse pair on paper with labels of three letters, and then to find the O(n) version of the vowel count using the last-seen positions described in its interview box.
