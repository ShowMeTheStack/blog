---
title: "Strings, Round 2, 4: Integer to Roman Numerals and Parsing a Number from Text"
slug: "strings-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two small string problems that run in one pass over a table or a text: writing a number from 1 to 3999 as a Roman numeral by taking the largest value that fits, and reading an integer from the start of a line of text while checking for overflow before every multiplication."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 283
teaches: [lc12-integer-to-roman, lc8-string-to-integer-atoi]
mentions: [string-matching-problem]
prerequisites: [string-matching, strings-problems-3]
merged_from: []
---

A C string is an array of characters that ends with a zero byte, `s[i]` is one character, and the expression `s[i] - '0'` turns a digit character into its value. The [string-matching chapter](/string-matching) compared a word with a text one character at a time. The earlier string chapters in this series used the same tools for other jobs: [reading a Roman numeral as a number](/strings-problems-1#lc13), adding two numbers written as digit strings, converting spreadsheet column titles, and searching for a word with the [naive method](/strings-problems-3#lc28).

This chapter turns the direction around in two ways. The first problem writes a number as letters, and the second reads a number out of text that may be far too large for an `int`. Both walk a string or a small table once and keep a tiny amount of state.

## How to recognise this pattern {#recognise}

A problem belongs to this family of string questions when one of these signals appears.

- **Conversion between a number and its written form.** Roman numerals, digits as characters, or a number spelled in words. A table of values or spellings is walked once, largest first.
- **A number that may not fit in an `int`.** The number is given as text or is built from text, so it is handled digit by digit, and the limit is tested before each step that could pass it.
- **Characters moved into rows or lines.** Zigzag rows and justified lines are of this kind: positions and widths are computed first and a buffer is filled afterwards.
- **A string described by a rule.** A valid address, a run-length description or a balanced string is scanned once with a small state such as a run length, a counter or a depth.

The sentence to say aloud is: "I walk the string once, carrying a little state (a sign, a carry, a run length), and I convert nothing to an `int` before I have checked that it fits."

Other string problems are better served by other tools. One pattern inside a long text calls for [string matching](/string-matching). Many words that share beginnings call for a trie. Anagrams and letter counts call for a frequency table.

The two problems below are the number-to-letters direction (Roman numerals) and the letters-to-number direction (an integer read from text).

## A number as a Roman numeral {#lc12}

Practise it on LeetCode: 12. Integer to Roman.

Roman numerals use seven letters: I is 1, V is 5, X is 10, L is 50, C is 100, D is 500 and M is 1000. The values of the letters are added from left to right, with one exception. The numbers 4 and 9 of each kind are written with a smaller letter in front of a bigger one, and the smaller letter is subtracted: IV is 4, IX is 9, XL is 40, XC is 90, CD is 400 and CM is 900. Given $n$ from 1 to 3999, write $n$ as a Roman numeral.

Take $n = 1949$. It is 1000 + 900 + 40 + 9, and the four parts are written M, CM, XL and IX, so the answer is `MCMXLIX`. The additive spelling MDCCCCXXXXVIIII is not allowed, because no letter may be repeated four times in a row. Our program will also write 3999 as MMMCMXCIX, 58 as LVIII, 4 as IV and 3888 as MMMDCCCLXXXVIII.

### Brute force {#lc12-brute}

The direct method uses one table for each decimal place. The table for the ones has the ten spellings of a digit at that place: nothing, I, II, III, IV, V, VI, VII, VIII, IX. The tables for tens and hundreds follow the same pattern with the letters X, L, C and then C, D, M, and the table for thousands has four entries. The numeral is the thousands entry for `n / 1000`, followed by the hundreds entry for the hundreds digit, then the tens entry and the ones entry. For 1949 these entries are M, CM, XL and IX.

This takes four table lookups and copies at most 15 letters, so the time is constant. It is correct and fast, but it needs 40 strings typed without a slip, and it does not explain why the Roman system follows a rule that a program can generate.

<details><summary>Brute force program</summary>

```c title="int_roman_brute.c"
#include <stdio.h>
#include <string.h>

/* one table per decimal place: the 10 spellings
   of a digit there (the direct way, 40 strings) */
static const char *ones[10] = {
    "", "I", "II", "III", "IV", "V", "VI", "VII",
    "VIII", "IX"
};
static const char *tens[10] = {
    "", "X", "XX", "XXX", "XL", "L", "LX", "LXX",
    "LXXX", "XC"
};
static const char *hund[10] = {
    "", "C", "CC", "CCC", "CD", "D", "DC", "DCC",
    "DCCC", "CM"
};
static const char *thou[4] = {
    "", "M", "MM", "MMM"
};

/* digit by digit: thousands, hundreds, tens, ones */
void int_to_roman_brute(int n, char *out)
{
    strcpy(out, thou[n / 1000]);
    strcat(out, hund[n / 100 % 10]);
    strcat(out, tens[n / 10 % 10]);
    strcat(out, ones[n % 10]);
}

int main(void)
{
    const int nums[] = { 1949, 3999, 58, 4, 3888 };
    char out[16];
    int i;

    for (i = 0; i < 5; i++) {
        int_to_roman_brute(nums[i], out);
        printf("%d = %s\n", nums[i], out);
    }
    return 0;
}
```

```text output-of="int_roman_brute.c"
1949 = MCMXLIX
3999 = MMMCMXCIX
58 = LVIII
4 = IV
3888 = MMMDCCCLXXXVIII
```

</details>

### The key observation {#lc12-idea}

The six subtractive pairs can be treated as symbols of their own: CM is 900, CD is 400, XC is 90, XL is 40, IX is 9 and IV is 4. Together with the seven letters they make a table of 13 values. With this table the Roman rule becomes greedy: take the largest value that is not bigger than $n$, write its symbol, subtract the value from $n$, and repeat until $n$ is 0.

Taking the largest value first is safe because every value in the table is bigger than anything the smaller rows could write in its place. For example the rows below XC (90) write at most 89, which is LXXXIX, so a number of 90 or more can never be improved by skipping XC. The table is the rule.

### The solution in C {#lc12-code}

The two arrays hold the 13 values and their symbols in the same order, largest first. The function walks the table once from the top. The variable `p` is the position where the next symbol is written in `out`. The `while` loop repeats a row as often as it fits, which produces MMM, CCC, XXX and III, and it runs zero times when the value is too big. The `for` loop never goes back to an earlier row.

```c id="lc12-core"
static const int val[13] = {
    1000, 900, 500, 400, 100, 90, 50,
    40, 10, 9, 5, 4, 1
};
static const char *sym[13] = {
    "M", "CM", "D", "CD", "C", "XC", "L",
    "XL", "X", "IX", "V", "IV", "I"
};

/* n (1 to 3999) as a Roman numeral, into out */
void int_to_roman(int n, char *out)
{
    int i, p = 0;

    for (i = 0; i < 13; i++)
        while (n >= val[i]) {
            strcpy(out + p, sym[i]);
            p += (int)strlen(sym[i]);
            n -= val[i];
        }
    out[p] = '\0';
}
```

<details><summary>Full program</summary>

```c title="int_roman.c"
#include <stdio.h>
#include <string.h>

/* the 13 values a numeral is built from, largest
   first: 7 letters and 6 subtractive pairs */
static const int val[13] = {
    1000, 900, 500, 400, 100, 90, 50,
    40, 10, 9, 5, 4, 1
};
static const char *sym[13] = {
    "M", "CM", "D", "CD", "C", "XC", "L",
    "XL", "X", "IX", "V", "IV", "I"
};

/* n (1 to 3999) as a Roman numeral, into out */
void int_to_roman(int n, char *out)
{
    int i, p = 0;

    for (i = 0; i < 13; i++)
        while (n >= val[i]) {
            strcpy(out + p, sym[i]);
            p += (int)strlen(sym[i]);
            n -= val[i];
        }
    out[p] = '\0';
}

int main(void)
{
    const int nums[] = { 1949, 3999, 58, 4, 3888 };
    char out[16];
    int i;

    for (i = 0; i < 5; i++) {
        int_to_roman(nums[i], out);
        printf("%d = %s\n", nums[i], out);
    }
    return 0;
}
```

</details>

```text id="lc12-out" output-of="int_roman.c"
1949 = MCMXLIX
3999 = MMMCMXCIX
58 = LVIII
4 = IV
3888 = MMMDCCCLXXXVIII
```

<SeeLink src="verify/see/int_roman.c" output="lc12-out" label="Step through this in See" />

### Trace on our example {#lc12-trace}

The trace has one line for each row of the table that is tried. For $n = 1949$ the first row is worth 1000, which is at most 1949, so M is written and $n$ becomes 949. The same row is tried again, and 1000 is bigger than 949, so the loop moves on. The row for 900 fits, CM is written and $n$ becomes 49. The rows for 500, 400, 100, 90 and 50 are all bigger than 49 and are skipped. The row for 40 fits, XL is written and $n$ becomes 9. The row for 10 is skipped, the row for 9 fits, IX is written and $n$ becomes 0. The remaining rows 5, 4 and 1 are skipped because 0 is smaller than all of them, and the output is MCMXLIX.

The second number in the trace is 3888, the longest numeral in the range. Here the rows repeat: M is written three times, then D once, C three times, L once, X three times, V once and I three times. That is 15 letters, which is why the output buffer in the program has 16 bytes, one more for the terminating zero.

<details><summary>Trace of the run</summary>

```text id="lc12-trace" output-of="int_roman_trace.c"
n = 1949
i= 0 val 1000 <= n: write M , out "M", n -> 949
i= 1 val  900 <= n: write CM, out "MCM", n -> 49
i= 2 val  500 > n   49: skip
i= 3 val  400 > n   49: skip
i= 4 val  100 > n   49: skip
i= 5 val   90 > n   49: skip
i= 6 val   50 > n   49: skip
i= 7 val   40 <= n: write XL, out "MCMXL", n -> 9
i= 8 val   10 > n    9: skip
i= 9 val    9 <= n: write IX, out "MCMXLIX", n -> 0
i=10 val    5 > n    0: skip
i=11 val    4 > n    0: skip
i=12 val    1 > n    0: skip
done: "MCMXLIX"
n = 3888
i= 0 val 1000 <= n: write M , out "M", n -> 2888
i= 0 val 1000 <= n: write M , out "MM", n -> 1888
i= 0 val 1000 <= n: write M , out "MMM", n -> 888
i= 1 val  900 > n  888: skip
i= 2 val  500 <= n: write D , out "MMMD", n -> 388
i= 3 val  400 > n  388: skip
i= 4 val  100 <= n: write C , out "MMMDC", n -> 288
i= 4 val  100 <= n: write C , out "MMMDCC", n -> 188
i= 4 val  100 <= n: write C , out "MMMDCCC", n -> 88
i= 5 val   90 > n   88: skip
i= 6 val   50 <= n: write L , out "MMMDCCCL", n -> 38
i= 7 val   40 > n   38: skip
i= 8 val   10 <= n: write X , out "MMMDCCCLX", n -> 28
i= 8 val   10 <= n: write X , out "MMMDCCCLXX", n -> 18
i= 8 val   10 <= n: write X , out "MMMDCCCLXXX", n -> 8
i= 9 val    9 > n    8: skip
i=10 val    5 <= n: write V , out "MMMDCCCLXXXV", n -> 3
i=11 val    4 > n    3: skip
i=12 val    1 <= n: write I , out "MMMDCCCLXXXVI", n -> 2
i=12 val    1 <= n: write I , out "MMMDCCCLXXXVII", n -> 1
i=12 val    1 <= n: write I , out "MMMDCCCLXXXVIII", n -> 0
done: "MMMDCCCLXXXVIII"
```

</details>

### Cost and edge cases {#lc12-cost}

The `for` loop runs 13 times. The `while` loop writes a row at most 3 times for M, C, X and I, and at most once for the other nine rows. A fourth M would be worth 4000, which is above 3999. A fourth C would be 400, and that is already the row CD. A second CM is impossible too: twice 900 is 1800, and the rows for M and D already take that amount before CM is reached. The other pairs fail for similar reasons. By this count at most $4 \cdot 3 + 9 = 21$ symbols are written, and the output never exceeds 15 letters. The work is bounded by a constant, so the time is $\Theta(1)$ for any $n$ in the range. The memory is the table of 13 integers and 13 short strings.

Edge cases that apply here:

- The smallest input, 1, gives I, and the largest, 3999, gives MMMCMXCIX.
- The first subtractive numbers, 4, 9, 40, 90, 400 and 900, each give a two-letter symbol.
- A number with no subtractive pair, such as 58, gives LVIII.
- Zero and numbers above 3999 have no classical Roman form, so the problem excludes them.
- The output buffer needs 16 bytes: 15 letters for 3888 plus the zero.

> [!NOTE] Interview corner
> **What to say aloud.** "I treat the six subtractive pairs as symbols, so I have 13 values. I go through them from the largest, and for each one I write its symbol as long as it fits and subtract it. Each row repeats at most 3 times, so the time is constant and the output is at most 15 letters. The digit-table method does the same work with 40 strings, and I prefer the rule."
>
> **Usual follow-ups.** Why the greedy choice is correct (the argument about XC and LXXXIX above). What happens above 3999, where classical Roman numerals have no letter and a bar over a letter would multiply it by 1000. The reverse direction, reading a numeral, which subtracts a letter that is smaller than its right neighbour. How to validate a numeral: convert it to a number and write it back, then compare.
>
> **Classic mistakes.** Using only the seven letters and fixing IIII to IV afterwards, which is easy to get wrong for XC and CM. A wrong value in the table. An output buffer of 15 bytes with no room for the zero. Using `if` instead of `while`, which turns MMM into M.

<Quiz id="q1" />

<Quiz id="q2" />

## Reading an integer from text {#lc8}

Practise it on LeetCode: 8. String to Integer (atoi).

Given a line of text, read the integer at its start in the way the C function `atoi` does. First skip any spaces. Then accept one optional `+` or `-`. Then read digits for as long as they continue, and ignore everything after the first character that is not a digit. If no digit comes, the answer is 0. If the number does not fit in a 32-bit `int`, the answer is the nearest limit, which is 2147483647 (`INT_MAX`) or -2147483648 (`INT_MIN`). Cutting a value to its nearest limit is called clamping.

Our example is the line `   -2048 bytes`. It has 3 spaces, a minus sign, 4 digits and then a space, which stops the reading, so the answer is -2048. The program also reads `+42abc` as 42, `words 123` as 0, `99999999999` as 2147483647 and `-21474836480` as -2147483648. The text 99999999999 has 11 digits, and a 32-bit `int` overflows at the 10th digit. The question is how to find that out before the overflow happens.

### Brute force {#lc8-brute}

The brute force avoids arithmetic until it is safe. It skips the spaces and the sign, skips leading zeros, copies the digit characters into a string and compares that string with the limit as text. The limit text is 2147483647 for a plus sign and 2147483648 for a minus sign. If the digit string has more than 10 characters, or has exactly 10 and is not smaller than the limit text, the answer is clamped. Otherwise the digits are converted with ordinary arithmetic, and that is safe because the value is below the limit.

The time is $\Theta(L)$ for a text of $L$ characters, with one pass and one string comparison, and the digits need an extra buffer. The method is correct, which makes it a good independent check, but it copies and compares strings where one comparison of integers per digit is enough.

<details><summary>Brute force program</summary>

```c title="parse_int_brute.c"
#include <stdio.h>
#include <string.h>
#include <limits.h>

#define MAXD 64     /* digits we agree to copy */

/* the same parse without int arithmetic on the way:
   copy the digits into a string, drop leading zeros,
   compare that string with the limit as text, and
   only then turn a safe string into a number */
int parse_int_brute(const char *s)
{
    char digits[MAXD + 1];
    const char *limit;
    int i = 0, n = 0, neg = 0, total = 0, k;

    while (s[i] == ' ')
        i++;
    if (s[i] == '+' || s[i] == '-') {
        neg = s[i] == '-';
        i++;
    }
    while (s[i] == '0')
        i++;
    while (s[i] >= '0' && s[i] <= '9') {
        if (n < MAXD)
            digits[n] = s[i];
        n++;
        i++;
    }
    if (n > MAXD)
        n = MAXD;
    digits[n] = '\0';
    limit = neg ? "2147483648" : "2147483647";
    if (n > 10
        || (n == 10 && strcmp(digits, limit) >= 0))
        return neg ? INT_MIN : INT_MAX;
    for (k = 0; k < n; k++)
        total = total * 10 + (digits[k] - '0');
    return neg ? -total : total;
}

int main(void)
{
    const char *lines[] = { "   -2048 bytes",
                            "+42abc", "words 123",
                            "99999999999",
                            "-21474836480" };
    int i;

    for (i = 0; i < 5; i++)
        printf("\"%s\" -> %d\n", lines[i],
               parse_int_brute(lines[i]));
    return 0;
}
```

```text output-of="parse_int_brute.c"
"   -2048 bytes" -> -2048
"+42abc" -> 42
"words 123" -> 0
"99999999999" -> 2147483647
"-21474836480" -> -2147483648
```

</details>

### The key observation {#lc8-idea}

The risk is in the step `total = total * 10 + d`. We want to know whether the new value would pass `INT_MAX`, and we want to know it using only numbers that fit. Write $t$ for `total` and $M$ for `INT_MAX`. The new value is larger than $M$ exactly when

$$
\begin{aligned}
10\,t + d > M &\iff 10\,t > M - d \\
&\iff t > \left\lfloor \frac{M - d}{10} \right\rfloor .
\end{aligned}
$$

The last step holds because $t$ is an integer, so dividing by 10 and rounding down does not change the answer. In C the division `(INT_MAX - d) / 10` already rounds down for these positive values. The right-hand side never overflows, because `INT_MAX - d` is smaller than `INT_MAX`.

The test depends on the digit $d$. For $d = 7$ the bound is 214748364, and for $d = 8$ it is 214748363. This is why the text 2147483647 is accepted: its last digit is 7, the total before it is 214748364, and 214748364 is not greater than 214748364. The text 2147483648 is clamped, because with $d = 8$ the bound drops to 214748363.

The program also accumulates the magnitude as a positive number and applies the sign at the end. The negative side reaches one further, to -2147483648, and the number 2147483648 is exactly the case that the test clamps. So the clamp to `INT_MIN` for a minus sign gives the right answer, and one test serves both signs.

### The solution in C {#lc8-code}

The function has three phases. The first loop skips spaces. The `if` accepts one sign and remembers it. The last loop reads digits, and before each multiply-and-add it runs the test above and returns the clamped limit if the test fires. At the end it returns `sign * total`. When the text has no digits, `total` is still 0.

```c id="lc8-core"
int parse_int(const char *s)
{
    int i = 0, sign = 1, total = 0, d;

    while (s[i] == ' ')
        i++;
    if (s[i] == '+' || s[i] == '-') {
        if (s[i] == '-')
            sign = -1;
        i++;
    }
    while (s[i] >= '0' && s[i] <= '9') {
        d = s[i] - '0';
        if (total > (INT_MAX - d) / 10)
            return sign == 1 ? INT_MAX : INT_MIN;
        total = total * 10 + d;
        i++;
    }
    return sign * total;
}
```

<details><summary>Full program</summary>

```c title="parse_int.c"
#include <stdio.h>
#include <limits.h>

/* the integer at the start of s: spaces, one sign,
   digits; stops at anything else; 0 if no digits;
   clamped to the int range */
int parse_int(const char *s)
{
    int i = 0, sign = 1, total = 0, d;

    while (s[i] == ' ')
        i++;
    if (s[i] == '+' || s[i] == '-') {
        if (s[i] == '-')
            sign = -1;
        i++;
    }
    while (s[i] >= '0' && s[i] <= '9') {
        d = s[i] - '0';
        if (total > (INT_MAX - d) / 10)
            return sign == 1 ? INT_MAX : INT_MIN;
        total = total * 10 + d;
        i++;
    }
    return sign * total;
}

int main(void)
{
    const char *lines[] = { "   -2048 bytes",
                            "+42abc", "words 123",
                            "99999999999",
                            "-21474836480" };
    int i;

    for (i = 0; i < 5; i++)
        printf("\"%s\" -> %d\n", lines[i],
               parse_int(lines[i]));
    return 0;
}
```

</details>

```text id="lc8-out" output-of="parse_int.c"
"   -2048 bytes" -> -2048
"+42abc" -> 42
"words 123" -> 0
"99999999999" -> 2147483647
"-21474836480" -> -2147483648
```

<SeeLink src="verify/see/parse_int.c" output="lc8-out" label="Step through this in See" />

### Trace on our example {#lc8-trace}

The trace shows each position of the text and the test that is made there. For `   -2048 bytes` the positions 0, 1 and 2 are spaces and are skipped. Position 3 is the minus sign, so the sign becomes -1. At position 4 the digit is 2, and the test asks whether 0 is greater than 214748364. It is not, so the total becomes 2. The digits 0, 4 and 8 follow with totals 20, 204 and 2048, and none of the tests fires. Position 8 holds a space, which is not a digit, so the loop stops and the function returns $-1 \cdot 2048 = -2048$.

For 99999999999 the first nine digits give the total 999999999 without trouble. At the tenth digit the test asks whether 999999999 is greater than 214748363, which is true, so the function returns `INT_MAX` without looking at the rest.

For -21474836480 the first nine digits give 214748364. At the next digit, 8, the bound is 214748363, and 214748364 is greater than that. The minus sign makes the answer `INT_MIN`. The same digits without the final 0 would have passed, so the test fires on the last significant digit.

<details><summary>Trace of the run</summary>

```text id="lc8-trace" output-of="parse_int_trace.c"
text "   -2048 bytes"
i=0 ' ' space, skip
i=1 ' ' space, skip
i=2 ' ' space, skip
i=3 '-' sign = -1
i=4 '2' d=2: total 0 > (INT_MAX - 2) / 10 = 214748364 ? no, total = 2
i=5 '0' d=0: total 2 > (INT_MAX - 0) / 10 = 214748364 ? no, total = 20
i=6 '4' d=4: total 20 > (INT_MAX - 4) / 10 = 214748364 ? no, total = 204
i=7 '8' d=8: total 204 > (INT_MAX - 8) / 10 = 214748363 ? no, total = 2048
i=8 ' ' not a digit, stop
return -1 * 2048 = -2048
text "99999999999"
i=0 '9' d=9: total 0 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 9
i=1 '9' d=9: total 9 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 99
i=2 '9' d=9: total 99 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 999
i=3 '9' d=9: total 999 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 9999
i=4 '9' d=9: total 9999 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 99999
i=5 '9' d=9: total 99999 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 999999
i=6 '9' d=9: total 999999 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 9999999
i=7 '9' d=9: total 9999999 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 99999999
i=8 '9' d=9: total 99999999 > (INT_MAX - 9) / 10 = 214748363 ? no, total = 999999999
i=9 '9' d=9: total 999999999 > (INT_MAX - 9) / 10 = 214748363 ? yes, overflow: return INT_MAX
text "-21474836480"
i=0 '-' sign = -1
i=1 '2' d=2: total 0 > (INT_MAX - 2) / 10 = 214748364 ? no, total = 2
i=2 '1' d=1: total 2 > (INT_MAX - 1) / 10 = 214748364 ? no, total = 21
i=3 '4' d=4: total 21 > (INT_MAX - 4) / 10 = 214748364 ? no, total = 214
i=4 '7' d=7: total 214 > (INT_MAX - 7) / 10 = 214748364 ? no, total = 2147
i=5 '4' d=4: total 2147 > (INT_MAX - 4) / 10 = 214748364 ? no, total = 21474
i=6 '8' d=8: total 21474 > (INT_MAX - 8) / 10 = 214748363 ? no, total = 214748
i=7 '3' d=3: total 214748 > (INT_MAX - 3) / 10 = 214748364 ? no, total = 2147483
i=8 '6' d=6: total 2147483 > (INT_MAX - 6) / 10 = 214748364 ? no, total = 21474836
i=9 '4' d=4: total 21474836 > (INT_MAX - 4) / 10 = 214748364 ? no, total = 214748364
i=10 '8' d=8: total 214748364 > (INT_MAX - 8) / 10 = 214748363 ? yes, overflow: return INT_MIN
```

</details>

### Cost and edge cases {#lc8-cost}

Every character is looked at once. Each digit costs one subtraction, one division, one comparison and one multiply-add, which are constant work, so the time is $\Theta(L)$ for a text of $L$ characters. The memory is four integers, so the space is $\Theta(1)$. The clamp does not add cost: the function returns at the first digit that would overflow, which is at most the 11th digit.

Edge cases that apply here:

- An empty text and a text of only spaces both give 0.
- A sign with no digit after it, such as `-`, gives 0. Two signs, as in `+-12`, also give 0, because the second sign is not a digit.
- Leading zeros are ordinary digits with value 0, so `007` gives 7 and a text of 17 characters such as `00000000000000012` gives 12.
- A text that starts with letters gives 0 even when digits come later, as in `words 123`.
- The digit loop stops at the first character that is not a digit, so `3.14` gives 3 and `4193 with words` gives 4193.
- `-0` gives 0.
- The text 2147483647 is returned unchanged, and 2147483648 is clamped to 2147483647. On the negative side -2147483648 is returned unchanged and -2147483649 is clamped to -2147483648.

> [!NOTE] Interview corner
> **What to say aloud.** "Skip spaces, accept one sign, read digits and stop at anything else. The only hard part is overflow, and I test for it before the multiply with `total > (INT_MAX - d) / 10`. I keep the magnitude positive and apply the sign at the end, and the clamp to `INT_MIN` covers the extra 1 on the negative side. The time is linear in the length of the text and the space is constant."
>
> **Usual follow-ups.** Why not use a `long` for the total: it moves the limit and does not remove the check, and a `long` has 32 bits on some systems. Why not call `strtol`: it also skips tabs and newlines and reports overflow through `errno`, which is fine in production but not what the interviewer asked for. Which rules to follow for other white space, a `0x` prefix or underscores: choose a rule, say it and stay with it. How to test the function: compare it with the text-based brute force on random texts that lie near the limits.
>
> **Classic mistakes.** Leaving out `d` in the test, as in `total > INT_MAX / 10`, which lets 2147483648 through; the correct test has the digit in it. Applying the sign early and clamping negative values at `INT_MAX`. Accepting two signs, or a sign after the digits have started. Treating a missing number as an error instead of returning 0.

<Quiz id="q3" />

<Quiz id="q4" />

## Two ways of walking a string once {#walks}

The Roman numeral problem walks a table of 13 values from the largest to the smallest and writes a symbol for every value that fits. The integer problem walks a text from the left and builds a number one digit at a time. In both problems the loop never goes back, and the work depends only on the length of the output or the input.

The integer problem shows a habit that is useful beyond it. When a quantity may exceed a type, rewrite the test so that it only uses values that fit, and make it before the step that could overflow. Here that meant moving the term $d$ and the factor 10 to the other side of the inequality and dividing. The same rewrite works for other limits, for example for the sum of two numbers, where $a + b > M$ becomes $a > M - b$.

As a last exercise, extend the reader so that a prefix `0x` selects hexadecimal digits. The test before the multiply changes from a division by 10 to a division by 16, and the digit loop accepts the letters a to f.

<Quiz id="q5" />
