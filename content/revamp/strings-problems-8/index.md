---
title: "Strings, Round 2, 8: Numbers to English Words"
slug: "strings-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Writes a whole number in English words by cutting it into groups of three digits, naming each group with one small function and adding Thousand, Million or Billion after it."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 287
teaches: [lc273-integer-to-english-words]
mentions: [string-matching-problem, naive-matching, rabin-karp, rolling-hash]
prerequisites: [string-matching, strings-problems-7]
merged_from: []
---

The strings pattern treats a C string as an array of characters that ends with a zero byte. We usually walk it once from one end to the other, let each character decide what to do next, and build the answer in a buffer piece by piece. The chapter on [string matching](/string-matching) added three ways to find one string inside another, and the [previous chapter](/strings-problems-7) built justified lines of text one word at a time.

This chapter turns the digits of a number into words. The input is an `int`, the output is a string, and the work is mostly in getting every special case of English right. There is one problem: writing a number in English words.

## A number in English words {#lc273}

Practise it on LeetCode: 273. Integer to English Words.

Given a whole number `n` from 0 up to 2147483647, the largest `int`, write it in English words. Every word starts with a capital letter, words are separated by single spaces, and there is no "and" and no hyphen. For example, 3020452 is written "Three Million Twenty Thousand Four Hundred Fifty Two".

The program in this chapter also writes 0, 115, 1000010 and 2147483647. Two of these show what makes the problem tricky. The number 1000010 has a thousands part that is zero, so the word "Thousand" must not appear: the answer is "One Million Ten". The number 115 ends in 15, which English says with one word, "Fifteen", so "One Hundred Ten Five" would be wrong.

### Brute force {#lc273-brute}

The direct approach looks at each decimal digit from the left and names it by its place. A digit has a place counted from the right: ones, tens, hundreds, then thousands, and so on. The place modulo three tells which position the digit has inside its group of three digits: the hundreds, the tens or the ones of that group.

- A hundreds digit that is not zero gives its name followed by "Hundred".
- A tens digit of 2 to 9 gives "Twenty" to "Ninety".
- A tens digit of 1 has to look at the next digit as well, because the pair is one of "Ten" to "Nineteen". The loop then skips that next digit.
- A ones digit gives "One" to "Nine".
- After the last digit of a group the scale word ("Thousand", "Million" or "Billion") is added, but only if at least one digit of that group was not zero. A flag remembers this.

This works, and it costs constant time because a number has at most ten digits. The price is the code: seven cases, a look-ahead for the teens and a flag for empty groups, and each of them is a place to make a mistake. The program is in the box below, and it prints the same five lines as the solution.

<details><summary>Brute force program</summary>

```c title="number_words_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: walk the decimal digits from the left and name each
   digit by its place (hundreds, tens, ones of its group), with a
   special case for the teens and one for the scale word after a
   group that was not all zeros. An independent implementation of
   number_words, used to cross-check it. */
static const char *b_ones[] = {
    "", "One", "Two", "Three", "Four", "Five",
    "Six", "Seven", "Eight", "Nine" };
static const char *b_teens[] = {
    "Ten", "Eleven", "Twelve", "Thirteen", "Fourteen",
    "Fifteen", "Sixteen", "Seventeen", "Eighteen", "Nineteen" };
static const char *b_tens[] = {
    "", "", "Twenty", "Thirty", "Forty", "Fifty",
    "Sixty", "Seventy", "Eighty", "Ninety" };
static const char *b_scale[] = { "", "Thousand", "Million", "Billion" };

static void b_put(char *out, const char *w)
{
    if (w[0] == '\0')
        return;
    if (out[0] != '\0')
        strcat(out, " ");
    strcat(out, w);
}

void number_words_brute(int n, char *out)
{
    char d[12];
    int len = 0, i, t, pos, slot, group_nonzero = 0;

    out[0] = '\0';
    if (n == 0) {
        strcpy(out, "Zero");
        return;
    }
    t = n;                                  /* digits, most significant first */
    while (t > 0) {
        len++;
        t /= 10;
    }
    t = n;
    for (i = len - 1; i >= 0; i--) {
        d[i] = (char)('0' + t % 10);
        t /= 10;
    }
    d[len] = '\0';
    for (i = 0; i < len; i++) {
        int digit = d[i] - '0';
        pos = len - 1 - i;                  /* place from the right, 0 = ones */
        slot = pos % 3;                     /* 2 hundreds, 1 tens, 0 ones of its group */
        if (digit != 0)
            group_nonzero = 1;
        if (slot == 2) {
            if (digit != 0) {
                b_put(out, b_ones[digit]);
                b_put(out, "Hundred");
            }
        } else if (slot == 1) {
            if (digit == 1) {               /* a teen: use the next digit too */
                b_put(out, b_teens[d[i + 1] - '0']);
                i++;
                pos--;
                slot = 0;
            } else if (digit >= 2)
                b_put(out, b_tens[digit]);
        } else if (digit != 0)
            b_put(out, b_ones[digit]);
        if (slot == 0) {                    /* the group ended here */
            if (group_nonzero)
                b_put(out, b_scale[pos / 3]);
            group_nonzero = 0;
        }
    }
}

int main(void)
{
    static const int x[] = { 3020452, 0, 115, 1000010, 2147483647 };
    char out[128];
    int i;

    for (i = 0; i < 5; i++) {
        number_words_brute(x[i], out);
        printf("%d: %s\n", x[i], out);
    }
    return 0;
}
```

```text output-of="number_words_brute.c"
3020452: Three Million Twenty Thousand Four Hundred Fifty Two
0: Zero
115: One Hundred Fifteen
1000010: One Million Ten
2147483647: Two Billion One Hundred Forty Seven Million Four Hundred Eighty Three Thousand Six Hundred Forty Seven
```

</details>

<Quiz id="q1" />

### The key observation {#lc273-idea}

Spoken as one would in an interview: "English repeats every three digits. A group of three digits, from 1 to 999, is said the same way wherever it stands in the number: the hundreds digit and the word Hundred, then either one word for 1 to 19 or a tens word followed by a ones word. After the group comes its scale word. A group that is zero is not said at all, and neither is its scale word. So I write one function for a group, cut the number into groups with `% 1000` and `/ 1000`, and say the groups from the biggest to the smallest. Zero is the only number that needs a word of its own."

Three tables carry the vocabulary. The first holds the words for 1 to 19, with an empty string at position 0 so that a zero digit adds nothing. The second holds "Twenty" to "Ninety" at positions 2 to 9. The third holds the scale words, with an empty string for the last group. Writing the names in tables keeps the spelling in one place, and it removes the chain of `if` statements that the brute force needs.

<Quiz id="q2" />

### The solution in C {#lc273-code}

The function below splits the number and walks the groups. It relies on two helpers that are in the full program box: `put` appends a word to the buffer with a space in front unless the buffer is empty (and ignores an empty word), and `group_words` writes one group from 1 to 999 using the first two tables.

Inside `group_words`, a group of at least 100 gives the hundreds digit as a word and "Hundred", and then keeps only the last two digits. If what remains is 20 or more, the tens table gives a word and only the ones digit remains. The last step looks up the remainder in the first table. A remainder from 10 to 19 is a single table entry, so the teens need no special case, and a remainder of 0 finds the empty string.

The loop in `number_words` stores the groups with the least significant group first: `n % 1000` is the last three digits and `n /= 1000` removes them. Four groups are enough, because a ten-digit number has at most four. The second loop goes from the most significant group down, skips empty groups together with their scale word, and appends the group followed by `scale[i]`.

```c id="lc273-core"
/* n from 0 to 2147483647, in words */
void number_words(int n, char *out)
{
    int g[4], k = 0, i;

    out[0] = '\0';
    if (n == 0) {
        strcpy(out, "Zero");
        return;
    }
    while (n > 0) {       /* g[0]: last 3 */
        g[k++] = n % 1000;
        n /= 1000;
    }
    for (i = k - 1; i >= 0; i--) {
        if (g[i] == 0)   /* empty: no word */
            continue;
        group_words(g[i], out);
        put(out, scale[i]);
    }
}
```

<details><summary>Full program</summary>

```c title="number_words.c"
#include <stdio.h>
#include <string.h>

/* English names of the pieces */
static const char *small[] = {
    "", "One", "Two", "Three", "Four",
    "Five", "Six", "Seven", "Eight", "Nine",
    "Ten", "Eleven", "Twelve", "Thirteen",
    "Fourteen", "Fifteen", "Sixteen",
    "Seventeen", "Eighteen", "Nineteen" };
static const char *tens[] = {
    "", "", "Twenty", "Thirty", "Forty",
    "Fifty", "Sixty", "Seventy", "Eighty",
    "Ninety" };
static const char *scale[] = {
    "", "Thousand", "Million", "Billion" };

/* appends w to out, a space between */
static void put(char *out, const char *w)
{
    if (w[0] == '\0')
        return;
    if (out[0] != '\0')
        strcat(out, " ");
    strcat(out, w);
}

/* the words of one group g, 1 to 999 */
static void group_words(int g, char *out)
{
    if (g >= 100) {
        put(out, small[g / 100]);
        put(out, "Hundred");
        g %= 100;
    }
    if (g >= 20) {
        put(out, tens[g / 10]);
        g %= 10;
    }
    put(out, small[g]);  /* 0 adds nothing */
}

/* n from 0 to 2147483647, in words */
void number_words(int n, char *out)
{
    int g[4], k = 0, i;

    out[0] = '\0';
    if (n == 0) {
        strcpy(out, "Zero");
        return;
    }
    while (n > 0) {       /* g[0]: last 3 */
        g[k++] = n % 1000;
        n /= 1000;
    }
    for (i = k - 1; i >= 0; i--) {
        if (g[i] == 0)   /* empty: no word */
            continue;
        group_words(g[i], out);
        put(out, scale[i]);
    }
}

int main(void)
{
    static const int x[] = { 3020452, 0, 115, 1000010, 2147483647 };
    char out[128];
    int i;

    for (i = 0; i < 5; i++) {
        number_words(x[i], out);
        printf("%d: %s\n", x[i], out);
    }
    return 0;
}
```

</details>

```text id="lc273-out" output-of="number_words.c"
3020452: Three Million Twenty Thousand Four Hundred Fifty Two
0: Zero
115: One Hundred Fifteen
1000010: One Million Ten
2147483647: Two Billion One Hundred Forty Seven Million Four Hundred Eighty Three Thousand Six Hundred Forty Seven
```

<SeeLink src="verify/see/number_words.c" output="lc273-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc273-trace}

Take 3020452. The first loop cuts it into three groups. The last three digits are 452 and n becomes 3020. Then 3020 gives the group 20 and n becomes 3, and the last step gives the group 3 and n becomes 0. So there are three groups, stored as 452, 20 and 3.

The second loop starts at the highest index. The group 3 has the scale word "Million". It is below 20, so one table entry names it, and the buffer holds "Three", then "Three Million". The group 20 comes next. It is not below 20, so the tens table gives "Twenty", and the remainder 0 adds nothing. The scale word "Thousand" follows and the buffer reads "Three Million Twenty Thousand". The last group is 452 with an empty scale word. Its hundreds digit gives "Four Hundred", the remaining 52 gives "Fifty", and the remaining 2 gives "Two".

The second number in the trace, 1000010, shows an empty group. Its groups are 10, 0 and 1. The group 1 gives "One Million". The group 0 in the middle is skipped, so the word "Thousand" never appears. The group 10 is below 20 and one table entry, "Ten", names it. The result is "One Million Ten".

<details><summary>Trace of the run</summary>

```text id="lc273-trace" output-of="number_words_trace.c"
number_words(3020452)
  g[0] = 452, n becomes 3020
  g[1] = 20, n becomes 3
  g[2] = 3, n becomes 0
  k = 3 groups
  i = 2, g[i] = 3, scale[i] = "Million"
  group_words(3):
    g < 100: no hundreds
    g < 20: small[3] names it whole
    put(Three): out = "Three"
    put(Million): out = "Three Million"
  i = 1, g[i] = 20, scale[i] = "Thousand"
  group_words(20):
    g < 100: no hundreds
    g >= 20: tens digit 2
    put(Twenty): out = "Three Million Twenty"
    g %= 10 -> g = 0
    put(""): nothing added
    put(Thousand): out = "Three Million Twenty Thousand"
  i = 0, g[i] = 452, scale[i] = ""
  group_words(452):
    g >= 100: hundreds digit 4
    put(Four): out = "Three Million Twenty Thousand Four"
    put(Hundred): out = "Three Million Twenty Thousand Four Hundred"
    g %= 100 -> g = 52
    g >= 20: tens digit 5
    put(Fifty): out = "Three Million Twenty Thousand Four Hundred Fifty"
    g %= 10 -> g = 2
    put(Two): out = "Three Million Twenty Thousand Four Hundred Fifty Two"
    put(""): nothing added
  result: "Three Million Twenty Thousand Four Hundred Fifty Two"
number_words(1000010)
  g[0] = 10, n becomes 1000
  g[1] = 0, n becomes 1
  g[2] = 1, n becomes 0
  k = 3 groups
  i = 2, g[i] = 1, scale[i] = "Million"
  group_words(1):
    g < 100: no hundreds
    g < 20: small[1] names it whole
    put(One): out = "One"
    put(Million): out = "One Million"
  i = 1, g[i] = 0, scale[i] = "Thousand"
    empty group: skip, no scale word
  i = 0, g[i] = 10, scale[i] = ""
  group_words(10):
    g < 100: no hundreds
    g < 20: small[10] names it whole
    put(Ten): out = "One Million Ten"
    put(""): nothing added
  result: "One Million Ten"
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc273-cost}

The first loop runs once per group and the second loop runs once per group, and a group needs at most five calls to `put`: the hundreds digit, "Hundred", a tens word, a ones word and the scale word. An `int` has at most ten digits, so there are at most four groups and the whole function takes a constant number of steps. Counted in the number of digits $d$ the time is proportional to $d$, because every three digits add one group. The extra space is the array of four groups plus the output buffer. The longest answer, for 2147483647, has 102 characters, so a buffer of 128 characters is large enough.

Edge cases to test:

- Zero is the only number whose answer is the word "Zero". In every other number a zero digit or a zero group says nothing, so the function returns early for 0 and never mentions it again.
- Teens such as 10, 11 and 115. The group 15 is one word, and a loop that treats the tens digit and the ones digit separately would produce "Ten Five".
- Round tens such as 20 and 90 leave a zero ones digit. The empty string at position 0 of the first table handles it.
- Empty groups inside the number, such as 1000010, where a zero group between two other groups must say nothing, scale word included.
- Round powers of a thousand such as 1000 and 1000000, which give "One Thousand" and "One Million" with nothing after the scale word.
- The largest `int`, 2147483647. The input is an `int`, so there is no overflow, and the number of groups is four.

> [!NOTE] Interview corner
> **Say aloud:** English repeats every three digits, so I handle one group of 1 to 999 with a helper, split the number with `% 1000` and `/ 1000`, and say the groups from the biggest. Empty groups are skipped together with their scale word, and zero is returned as "Zero" before anything else. The time is constant for a 32-bit integer and proportional to the number of digits in general.
>
> **Usual follow-ups:** What changes for negative numbers (print "Negative" first and handle the smallest `int` separately, because its negation overflows)? How would you add "Trillion" (one more entry in the scale table and a larger group array)? How would you write the output with "and" or hyphens (a small change in `group_words`)? How would you test it (compare with a second implementation over many numbers, and list the special cases by hand)?
>
> **Classic mistakes:** treating 10 to 19 like a tens digit followed by a ones digit; printing "Thousand" after a group that is zero; saying "Zero" inside a number such as 1000010; leaving a double space or a leading space when a word is empty; writing the groups from the least significant end.

<Quiz id="q5" />

## What carries over to the next problem {#carry}

A conversion between numbers and text usually goes through a repeating unit: three digits for English words, a fixed set of value pairs for Roman numerals, one digit for a column of arithmetic. Finding that unit turns a long list of cases into one small function and a loop around it. In this chapter the unit is the group of three digits, the tables hold all the vocabulary, and the zero cases are handled once, at the top of the function and in the skip for empty groups.

The next chapter goes back to string matching and builds the shortest palindrome by adding letters at the front, which uses the prefix function from KMP.
