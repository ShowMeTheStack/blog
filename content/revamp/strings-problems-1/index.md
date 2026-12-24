---
title: "Strings 1: Roman Numerals to Integer, Adding Binary Strings and More"
slug: "strings-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three single-pass string problems: reading a Roman numeral as a number, and adding two binary or two decimal strings of any length with a carry. Each comes with its brute force, key observation, trace, complexity and interview notes."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 106
teaches: [lc13-roman-to-integer, lc67-add-binary, lc415-add-strings]
mentions: [string-matching-problem, naive-matching, rabin-karp, rolling-hash]
prerequisites: [string-matching]
merged_from: []
---

[String matching](/string-matching) looked for a pattern inside a long text and compared the two strings character by character. The problems in this chapter are simpler in shape. Each one is solved by a single walk along a string, and what happens at a position depends on the character there and on one neighbour or on one carried value.

A few facts about C strings are used throughout. A [C string](/strings-in-c-are-special#null-terminated) is a `char` array that ends with a zero byte, `s[i]` is one character, the expression `d - '0'` turns a digit character `d` into its value, and `strlen` walks to the zero byte to count the characters. Three problems follow: reading a Roman numeral as a number, adding two binary strings, and adding two decimal strings. The last two share one loop that differs in a single base.

## How to recognise this pattern {#recognise}

Several signals in a problem statement point to a single pass over a string.

- The input is a string and the answer comes from visiting each character once, from the left or from the right.
- The meaning of a character depends on its neighbour. In a Roman numeral a letter is added or subtracted according to the letter after it.
- A number is too large for any integer type and is given as a string of digits. The arithmetic is then done by hand, column by column, with a carry.
- The task converts between a text form and a number: Roman numerals, binary strings, decimal strings.
- The answer is built character by character into a buffer, often from the back, and reversed at the end.

The sentence to say in an interview is: "I read `s[i]` and decide with `s[i]` and one neighbour, or with a carry from the right. Each character is handled once, so the time is the length of the string, and I do not convert the whole string to an `int`."

Some problems look similar and are different. Finding one pattern inside a long text is [string matching](/string-matching). A question about letter counts needs a frequency table, and a question about substrings with a property needs a window. When the answer is decided character by character with a neighbour or a carry, the loops below apply.

## Reading a Roman numeral {#lc13}

Practise it on LeetCode: 13. Roman to Integer.

Roman numerals use seven letters: I is 1, V is 5, X is 10, L is 50, C is 100, D is 500 and M is 1000. The letters are written from the largest value to the smallest and their values are added. There is one exception. A smaller letter placed directly before a larger one is subtracted, which gives IV for 4, IX for 9, XL for 40, XC for 90, CD for 400 and CM for 900.

Given a valid numeral for a number from 1 to 3999, return that number. Our example is CMXLVII. It reads as CM, which is 900, then XL, which is 40, then VII, which is 7, so the value is 947. A second example is MMXXIV, which is 2024.

### Brute force {#lc13-brute}

The numeral is a given and the number is unknown, so one way to find it is to write down every number from 1 up and stop at the one whose numeral matches. The brute force below builds the numeral of a number with a greedy table (take the biggest piece that still fits, as many times as it fits) and compares it with the input using `strcmp`.

The cost does not depend on the input. There are 3999 numerals to build and compare, and each has up to 15 letters (the longest, MMMDCCCLXXXVIII, is the number 3888), so one query takes about 60000 letter steps. The program is correct, which is why it is useful later as a reference, but a single pass over seven letters should not need that much work.

<details><summary>Brute force program</summary>

```c title="roman_brute.c"
#include <stdio.h>
#include <string.h>

/* write n (1 to 3999) as a Roman numeral, biggest piece first */
void int_to_roman(int n, char *out)
{
    static const int val[] = { 1000, 900, 500, 400, 100, 90,
                               50, 40, 10, 9, 5, 4, 1 };
    static const char *const sym[] = { "M", "CM", "D", "CD",
        "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I" };
    int k;

    out[0] = '\0';
    for (k = 0; k < 13; k++)
        while (n >= val[k]) {
            strcat(out, sym[k]);
            n -= val[k];
        }
}

/* try every number: whose numeral is s? 0 if none */
int roman_brute(const char *s)
{
    char r[20];
    int n;

    for (n = 1; n <= 3999; n++) {
        int_to_roman(n, r);
        if (strcmp(r, s) == 0)
            return n;
    }
    return 0;
}

int main(void)
{
    printf("CMXLVII = %d\n", roman_brute("CMXLVII"));
    printf("MMXXIV = %d\n", roman_brute("MMXXIV"));
    return 0;
}
```

```text output-of="roman_brute.c"
CMXLVII = 947
MMXXIV = 2024
```

</details>

### The key observation {#lc13-idea}

Read the numeral from left to right. A letter is normally added. It is subtracted exactly when the letter after it is larger. This single rule covers all six pairs IV, IX, XL, XC, CD and CM, so no table of pairs is needed.

Only the immediate neighbour matters. In XIV the X is followed by I, which is smaller, so the X is added. The I is followed by V, which is larger, so the I is subtracted. The value is 10 - 1 + 5 = 14, and the X is not affected by the larger V that comes later.

The last letter has no right neighbour. In C the string ends with a zero byte, so `s[i + 1]` is still a valid read when `s[i]` is the last letter, and it gives `'\0'`. If the helper `value` returns 0 for every character that is not a Roman letter, then the end of the string is smaller than any letter and the last letter is added without a special case.

### The solution in C {#lc13-code}

The helper `value` is a `switch` that maps a letter to its number and returns 0 for anything else, including the terminating zero byte. The function `roman_to_int` keeps a running `total`. For each position it compares `value(s[i])` with `value(s[i + 1])`.

```c id="lc13-core"
static int value(char ch)
{
    switch (ch) {
    case 'I': return 1;
    case 'V': return 5;
    case 'X': return 10;
    case 'L': return 50;
    case 'C': return 100;
    case 'D': return 500;
    case 'M': return 1000;
    default:  return 0;
    }
}

/* a letter smaller than its right neighbour is subtracted */
int roman_to_int(const char *s)
{
    int i, total = 0;

    for (i = 0; s[i] != '\0'; i++) {
        if (value(s[i]) < value(s[i + 1]))
            total -= value(s[i]);
        else
            total += value(s[i]);
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="roman.c"
#include <stdio.h>

/* the value of one Roman letter; 0 for the end */
static int value(char ch)
{
    switch (ch) {
    case 'I': return 1;
    case 'V': return 5;
    case 'X': return 10;
    case 'L': return 50;
    case 'C': return 100;
    case 'D': return 500;
    case 'M': return 1000;
    default:  return 0;
    }
}

/* a letter smaller than its right neighbour is subtracted */
int roman_to_int(const char *s)
{
    int i, total = 0;

    for (i = 0; s[i] != '\0'; i++) {
        if (value(s[i]) < value(s[i + 1]))
            total -= value(s[i]);
        else
            total += value(s[i]);
    }
    return total;
}

int main(void)
{
    printf("CMXLVII = %d\n", roman_to_int("CMXLVII"));
    printf("MMXXIV = %d\n", roman_to_int("MMXXIV"));
    return 0;
}
```

</details>

```text id="lc13-out" output-of="roman.c"
CMXLVII = 947
MMXXIV = 2024
```

<SeeLink src="verify/see/roman.c" output="lc13-out" label="Step through this in See" />

### Trace on our example {#lc13-trace}

The trace below follows CMXLVII. The total is shown before and after each letter.

- C is 100 and the next letter M is 1000. Since 100 is smaller, it is subtracted and the total becomes -100. A negative total in the middle is fine, because the next letter makes up for it.
- M is 1000 and the next letter X is 10, so M is added and the total is 900. The pair CM has contributed 900.
- X is 10 and the next letter L is 50, so X is subtracted and the total is 890.
- L is 50 and the next letter V is 5, so L is added: 940. This completes XL, which is 40.
- V is 5 and the next letter I is 1, so V is added: 945.
- I is 1 and the next letter is another I. The two values are equal and the test is "smaller", so the first I is added: 946.
- The last I has the end of the string as its neighbour, with value 0, so it is added and the total reaches 947.

Equal neighbours are added. The second example, MMXXIV, shows this at the start, where the two M letters and the two X letters are each added, and the only subtraction is the I before the V at the end.

<details><summary>Trace of the run</summary>

```text id="lc13-trace" output-of="roman_trace.c"
roman CMXLVII
  i=0 s[i]=C value 100 < next M 1000: subtract, total 0 -> -100
  i=1 s[i]=M value 1000 >= next X 10: add, total -100 -> 900
  i=2 s[i]=X value 10 < next L 50: subtract, total 900 -> 890
  i=3 s[i]=L value 50 >= next V 5: add, total 890 -> 940
  i=4 s[i]=V value 5 >= next I 1: add, total 940 -> 945
  i=5 s[i]=I value 1 >= next I 1: add, total 945 -> 946
  i=6 s[i]=I value 1, next is the end (0): add, total 946 -> 947
result 947
roman MMXXIV
  i=0 s[i]=M value 1000 >= next M 1000: add, total 0 -> 1000
  i=1 s[i]=M value 1000 >= next X 10: add, total 1000 -> 2000
  i=2 s[i]=X value 10 >= next X 10: add, total 2000 -> 2010
  i=3 s[i]=X value 10 >= next I 1: add, total 2010 -> 2020
  i=4 s[i]=I value 1 < next V 5: subtract, total 2020 -> 2019
  i=5 s[i]=V value 5, next is the end (0): add, total 2019 -> 2024
result 2024
```

</details>

### Cost and edge cases {#lc13-cost}

The loop body runs once for each of the $n$ letters, and each run makes two calls of `value`, each a `switch` with a constant number of tests. The time is $O(n)$ and the extra space is $O(1)$. For valid numerals $n$ is at most 15, so the work is tiny, whereas the brute force does the same large amount of work for every input.

Edge cases that apply here:

- A single letter, such as I. The neighbour is the end of the string, so the letter is added and the answer is 1.
- A subtractive pair alone, such as IV, which gives 4, or a pair at the end of a longer numeral, as in MMXXIV.
- A numeral in strictly descending order, such as MDCLXVI, has no subtraction and gives 1666.
- The largest value, MMMCMXCIX, has three subtractive pairs and gives 3999.
- Invalid numerals such as IIII or IC are outside the statement. If asked, validate separately, for example by converting the result back to a numeral and comparing.

> [!NOTE] Interview corner
> **Say aloud.** "One pass from left to right. A letter is subtracted exactly when the next letter is larger, otherwise it is added. The zero byte at the end has value 0, so the last letter is always added and I never read outside the string. The time is $O(n)$, the space is $O(1)$, and the same rule covers all six subtractive pairs."
>
> **Usual follow-ups.** Number to numeral: that is the greedy table of the brute force, with 13 values from 1000 down to 1, each repeated while it fits. Validating a numeral: compare the input with the numeral written from the computed value. Lowercase letters or spaces: normalise first. Numbers above 3999: a bar over a letter multiplies it by 1000, which adds letters to the alphabet and leaves the scan as it is.
>
> **Classic mistakes.** Checking `i + 1 < n` by hand and making an off-by-one error, where the zero byte avoids the check entirely. Treating a smaller letter anywhere later as a reason to subtract, while only the immediate neighbour counts. Stopping at the first subtraction. Forgetting a letter in a long `if` chain, which a `switch` with a `default` makes visible as a value of 0.

<Quiz id="q1" />

## Adding two binary strings {#lc67}

Practise it on LeetCode: 67. Add Binary.

Two strings consist of the characters 0 and 1. Each is a binary number with no leading zeros, except that the number zero is the string 0. The strings can be thousands of bits long. Return their sum as a string of the same kind.

Our example adds 1011 and 111. In decimal these are 11 and 7, so the sum is 18, which is 10010 in binary. A second example adds 0 and 0 and expects exactly 0. A useful question to ask first is how long the answer can be: it has the length of the longer input, or one more when a carry runs out of the top.

### Brute force {#lc67-brute}

The first idea is to convert both strings to integers with $x \leftarrow 2x + \text{bit}$ for each character, add the integers, and convert the sum back to a string. The brute force below does this. It takes time proportional to the length of the input, the same as the solution, so the problem is not speed.

The problem is overflow. An `unsigned long` holds 32 or 64 bits, and the strings may be thousands of bits long. As soon as the sum or an input exceeds that range, the converted value is wrong and the answer is silently wrong with it. The conversion approach is correct only for short inputs, which is why it is a reference for small tests and not an answer.

<details><summary>Brute force program</summary>

```c title="add_binary_brute.c"
#include <stdio.h>

/* the number a binary string stands for; only while it fits */
unsigned long bin_value(const char *a)
{
    unsigned long x = 0;
    int i;

    for (i = 0; a[i] != '\0'; i++)
        x = x * 2 + (unsigned long)(a[i] - '0');
    return x;
}

/* write x in binary into s */
void bin_string(unsigned long x, char *s)
{
    char rev[40];
    int k = 0, i;

    do {
        rev[k++] = (char)('0' + x % 2);
        x /= 2;
    } while (x > 0);
    for (i = 0; i < k; i++)
        s[i] = rev[k - 1 - i];
    s[k] = '\0';
}

/* convert, add as numbers, convert back: breaks when
   the sum no longer fits in an unsigned long */
void add_binary_brute(const char *a, const char *b, char *s)
{
    bin_string(bin_value(a) + bin_value(b), s);
}

int main(void)
{
    char s[80];

    add_binary_brute("1011", "111", s);
    printf("1011 + 111 = %s\n", s);
    add_binary_brute("0", "0", s);
    printf("0 + 0 = %s\n", s);
    return 0;
}
```

```text output-of="add_binary_brute.c"
1011 + 111 = 10010
0 + 0 = 0
```

</details>

### The key observation {#lc67-idea}

Do what is done on paper. Start at the rightmost bits and add a column at a time: the bit of the first string, the bit of the second string, and the carry from the previous column. The sum of a column is 0, 1, 2 or 3. Write the low bit, which is the sum modulo 2, and carry the high bit, which is the sum divided by 2. A string that has run out of bits contributes 0. The loop stops when both strings are used up and the carry is 0.

The digits come out from the least significant to the most significant, which is the reverse of the order they are written in. They are collected into a buffer and the buffer is reversed once at the end.

### The solution in C {#lc67-code}

The indexes `i` and `j` start at the last character of each string and move left. The expression `a[i--] - '0'` reads the bit and then moves `i` one place to the left. The loop condition has three parts, and the last one, `carry`, keeps the loop running once more when both strings are used up and a carry of 1 is still waiting. Each round writes `sum % 2` as a character into `s` and stores `sum / 2` as the new carry. After the loop the two indexes `lo` and `hi` walk toward each other and swap characters to reverse `s`. The caller provides a buffer with room for the longer length plus two characters (one for the carry and one for the terminating zero byte).

```c id="lc67-core"
void add_binary(const char *a, const char *b, char *s)
{
    int i = (int)strlen(a) - 1, j = (int)strlen(b) - 1;
    int k = 0, carry = 0, sum, lo, hi;
    char t;

    while (i >= 0 || j >= 0 || carry) {
        sum = carry;
        if (i >= 0)
            sum += a[i--] - '0';
        if (j >= 0)
            sum += b[j--] - '0';
        s[k++] = (char)('0' + sum % 2);
        carry = sum / 2;
    }
    s[k] = '\0';
    for (lo = 0, hi = k - 1; lo < hi; lo++, hi--) {
        t = s[lo];
        s[lo] = s[hi];
        s[hi] = t;
    }
}
```

<details><summary>Full program</summary>

```c title="add_binary.c"
#include <stdio.h>
#include <string.h>

/* s = a + b for binary strings; s has room enough */
void add_binary(const char *a, const char *b, char *s)
{
    int i = (int)strlen(a) - 1, j = (int)strlen(b) - 1;
    int k = 0, carry = 0, sum, lo, hi;
    char t;

    while (i >= 0 || j >= 0 || carry) {
        sum = carry;
        if (i >= 0)
            sum += a[i--] - '0';
        if (j >= 0)
            sum += b[j--] - '0';
        s[k++] = (char)('0' + sum % 2);
        carry = sum / 2;
    }
    s[k] = '\0';
    for (lo = 0, hi = k - 1; lo < hi; lo++, hi--) {
        t = s[lo];
        s[lo] = s[hi];
        s[hi] = t;
    }
}

int main(void)
{
    char s[80];

    add_binary("1011", "111", s);
    printf("1011 + 111 = %s\n", s);
    add_binary("0", "0", s);
    printf("0 + 0 = %s\n", s);
    return 0;
}
```

</details>

```text id="lc67-out" output-of="add_binary.c"
1011 + 111 = 10010
0 + 0 = 0
```

<SeeLink src="verify/see/add_binary.c" output="lc67-out" label="Step through this in See" />

### Trace on our example {#lc67-trace}

The trace follows 1011 + 111, with the columns counted from the right.

1. Both strings give a 1 and the carry is 0. The sum is 2, so the program writes 0 and carries 1.
2. The next bits are 1 and 1, with a carry of 1. The sum is 3, so it writes 1 and carries 1.
3. The next bits are 0 and 1, with a carry of 1. The sum is 2, so it writes 0 and carries 1.
4. The second string is used up and counts as 0. The bit of the first string is 1, plus the carry 1, gives 2, so it writes 0 and carries 1.
5. Both strings are used up, and the carry alone gives a sum of 1. It writes 1 and the carry is now 0.

The buffer holds 01001, which is the answer written backwards. After the reversal it is 10010, equal to 18 in decimal. Step 5 exists only because of the `|| carry` in the loop condition. Without it the answer would lose its leading 1 and read 0010.

<details><summary>Trace of the run</summary>

```text id="lc67-trace" output-of="add_binary_trace.c"
1011 + 111: i=3 j=2 carry=0
  step 1: carry in 0, a[3]=1, b[2]=1: sum 2, write s[0]=0, carry out 1
  step 2: carry in 1, a[2]=1, b[1]=1: sum 3, write s[1]=1, carry out 1
  step 3: carry in 1, a[1]=0, b[0]=1: sum 2, write s[2]=0, carry out 1
  step 4: carry in 1, a[0]=1, b used up: sum 2, write s[3]=0, carry out 1
  step 5: carry in 1, a used up, b used up: sum 1, write s[4]=1, carry out 0
  loop ends: i=-1 j=-1 carry=0, s so far (reversed) 01001
  after reversing: 10010
1011 + 111 = 10010
```

</details>

### Cost and edge cases {#lc67-cost}

Each round of the loop uses up one bit of `a`, one bit of `b`, or the last carry, so there are at most $\max(n, m) + 1$ rounds for strings of lengths $n$ and $m$, each with constant work. The reversal visits each character once. The time is $O(n + m)$. The space is the output, at most $\max(n, m) + 1$ characters, besides the constant number of variables.

Edge cases that apply here:

- Both strings are 0. The loop runs once, writes one digit, and the result is 0 with no extra leading zero.
- 1 + 1 gives 10: the final carry creates a new digit.
- 1111 + 1 gives 10000, a carry that runs through every column. The same happens with the strings swapped, since a used-up string counts as 0.
- Adding 0 to a string returns that string.
- Strings of different lengths, which the two separate indexes handle.

> [!NOTE] Interview corner
> **Say aloud.** "I do not convert to an integer, because the strings can be thousands of bits long. I add column by column from the right with a carry, as on paper. The loop runs while either string has bits left or a carry remains, and a used-up string contributes 0. The result comes out reversed, so I reverse the buffer once. The time is $O(n + m)$."
>
> **Usual follow-ups.** Decimal strings, which is the next problem. Any base up to 36, with a function that maps characters to digit values and back. Subtraction, which needs a borrow and a sign. Multiplication of long strings, where the schoolbook method adds one shifted row per digit using this function. Avoiding the reversal by computing the output length first and writing from the back, then skipping a leading 0.
>
> **Classic mistakes.** Dropping the final carry from the loop condition, so that 1 + 1 gives 0. Forgetting to terminate `s` with a zero byte. Starting `i` at `strlen(a)` instead of `strlen(a) - 1`. Making the buffer only as long as the longer input, without the extra place for the carry. Producing a leading zero when both inputs are 0.

<Quiz id="q2" />

## Adding two decimal strings {#lc415}

Practise it on LeetCode: 415. Add Strings.

Two strings of decimal digits have no leading zeros, except for the number 0 itself, and may be thousands of digits long. Return their sum as a string. The strings are not converted to integers and no big-number library is used.

Our example adds 4968 and 357 and expects 5325. Every column of this sum produces a carry except the last one. A second example adds 99 and 1 and expects 100, where the carry creates a new leading digit.

### Brute force {#lc415-brute}

Convert each string with $x \leftarrow 10x + \text{digit}$, add the integers and print the sum with `%lu`. It takes $O(n)$ time but is correct only while the numbers fit in an `unsigned long`, about 9 digits on a 32-bit machine and 19 on a 64-bit one. The problem allows far more digits, so this approach fails for the inputs that matter.

<details><summary>Brute force program</summary>

```c title="add_strings_brute.c"
#include <stdio.h>

/* the number a decimal string stands for; only while it fits */
unsigned long dec_value(const char *a)
{
    unsigned long x = 0;
    int i;

    for (i = 0; a[i] != '\0'; i++)
        x = x * 10 + (unsigned long)(a[i] - '0');
    return x;
}

/* convert, add as numbers, print back: breaks when
   the sum no longer fits in an unsigned long */
void add_strings_brute(const char *a, const char *b, char *s)
{
    sprintf(s, "%lu", dec_value(a) + dec_value(b));
}

int main(void)
{
    char s[80];

    add_strings_brute("4968", "357", s);
    printf("4968 + 357 = %s\n", s);
    add_strings_brute("99", "1", s);
    printf("99 + 1 = %s\n", s);
    return 0;
}
```

```text output-of="add_strings_brute.c"
4968 + 357 = 5325
99 + 1 = 100
```

</details>

### The key observation {#lc415-idea}

This is the binary problem with a different base. Write `sum % 10` as the digit and carry `sum / 10`. Everything else is identical: two indexes starting at the right ends, a used-up string counting as 0, a loop that continues while a carry is left, and a reversal at the end. A column now adds two digits and a carry of at most 1, so the column sum is at most 9 + 9 + 1 = 19 and the carry stays 0 or 1.

### The solution in C {#lc415-code}

Compare the code with `add_binary`. Only two lines differ: `sum % 10` replaces `sum % 2` and `sum / 10` replaces `sum / 2`. The reasoning of the previous section applies line by line. A single function with a `base` parameter would serve both problems, which is a common follow-up.

```c id="lc415-core"
void add_strings(const char *a, const char *b, char *s)
{
    int i = (int)strlen(a) - 1, j = (int)strlen(b) - 1;
    int k = 0, carry = 0, sum, lo, hi;
    char t;

    while (i >= 0 || j >= 0 || carry) {
        sum = carry;
        if (i >= 0)
            sum += a[i--] - '0';
        if (j >= 0)
            sum += b[j--] - '0';
        s[k++] = (char)('0' + sum % 10);
        carry = sum / 10;
    }
    s[k] = '\0';
    for (lo = 0, hi = k - 1; lo < hi; lo++, hi--) {
        t = s[lo];
        s[lo] = s[hi];
        s[hi] = t;
    }
}
```

<details><summary>Full program</summary>

```c title="add_strings.c"
#include <stdio.h>
#include <string.h>

/* s = a + b for decimal strings; s has room enough */
void add_strings(const char *a, const char *b, char *s)
{
    int i = (int)strlen(a) - 1, j = (int)strlen(b) - 1;
    int k = 0, carry = 0, sum, lo, hi;
    char t;

    while (i >= 0 || j >= 0 || carry) {
        sum = carry;
        if (i >= 0)
            sum += a[i--] - '0';
        if (j >= 0)
            sum += b[j--] - '0';
        s[k++] = (char)('0' + sum % 10);
        carry = sum / 10;
    }
    s[k] = '\0';
    for (lo = 0, hi = k - 1; lo < hi; lo++, hi--) {
        t = s[lo];
        s[lo] = s[hi];
        s[hi] = t;
    }
}

int main(void)
{
    char s[80];

    add_strings("4968", "357", s);
    printf("4968 + 357 = %s\n", s);
    add_strings("99", "1", s);
    printf("99 + 1 = %s\n", s);
    return 0;
}
```

</details>

```text id="lc415-out" output-of="add_strings.c"
4968 + 357 = 5325
99 + 1 = 100
```

<SeeLink src="verify/see/add_strings.c" output="lc415-out" label="Step through this in See" />

### Trace on our example {#lc415-trace}

The trace of 4968 + 357 has four steps.

1. The last digits are 8 and 7. The sum is 15, so the program writes 5 and carries 1.
2. The digits are 6 and 5, with a carry of 1. The sum is 12, so it writes 2 and carries 1.
3. The digits are 9 and 3, with a carry of 1. The sum is 13, so it writes 3 and carries 1.
4. The second string is used up. The digit 4 plus the carry 1 gives 5, so it writes 5 and the carry becomes 0.

The buffer holds 5235 and the reversal gives 5325. The second example, 99 + 1, takes three steps. The first two columns each have a sum of 10 and write 0 with a carry of 1. When both strings are used up the carry alone remains, and the third step writes 1. The buffer holds 001 and reversing it gives 100.

<details><summary>Trace of the run</summary>

```text id="lc415-trace" output-of="add_strings_trace.c"
4968 + 357: i=3 j=2 carry=0
  step 1: carry in 0, a[3]=8, b[2]=7: sum 15, write s[0]=5, carry out 1
  step 2: carry in 1, a[2]=6, b[1]=5: sum 12, write s[1]=2, carry out 1
  step 3: carry in 1, a[1]=9, b[0]=3: sum 13, write s[2]=3, carry out 1
  step 4: carry in 1, a[0]=4, b used up: sum 5, write s[3]=5, carry out 0
  loop ends: i=-1 j=-1 carry=0, s so far (reversed) 5235
  after reversing: 5325
4968 + 357 = 5325
99 + 1: i=1 j=0 carry=0
  step 1: carry in 0, a[1]=9, b[0]=1: sum 10, write s[0]=0, carry out 1
  step 2: carry in 1, a[0]=9, b used up: sum 10, write s[1]=0, carry out 1
  step 3: carry in 1, a used up, b used up: sum 1, write s[2]=1, carry out 0
  loop ends: i=-1 j=-1 carry=0, s so far (reversed) 001
  after reversing: 100
99 + 1 = 100
```

</details>

### Cost and edge cases {#lc415-cost}

The analysis is the same as for binary strings. There are at most $\max(n, m) + 1$ rounds with constant work each, and one reversal, so the time is $O(n + m)$ and the output takes $\max(n, m) + 1$ characters at most.

Edge cases that apply here:

- 0 + 0 gives 0 and 0 + 123 gives 123.
- 9 + 1 gives 10, 99 + 1 gives 100 and 1 + 999 gives 1000, so the carry runs through every column and the answer is one digit longer than the longer input.
- Inputs of different lengths, as in the main example.
- Inputs that are far too long for any integer type, for example 99999999999999999999 (twenty nines) plus 1. The carry travels through twenty columns, and the loop needs 21 rounds.

> [!NOTE] Interview corner
> **Say aloud.** "It is the same loop as the binary one with base 10. I never convert the whole string, because the input can be longer than any integer type. One pass from the right with a carry, then one reversal, so $O(n + m)$."
>
> **Usual follow-ups.** A `base` parameter so one function serves both problems. Comparing two such numbers, by length first and then with `strcmp`. Multiplication, where the schoolbook method puts the digit products into an integer array of $n + m$ cells and then resolves the carries. Subtraction with a borrow. Negative inputs, where the sign is removed, the magnitudes are added or subtracted, and the sign is put back. Inputs with leading zeros or spaces, which are normalised first.
>
> **Classic mistakes.** The mistakes of the binary version, and copying `carry = sum / 2` from it, which gives wrong answers as soon as a column sum reaches 10. Storing `sum % 10` without adding `'0'`, which writes an unprintable byte. Converting to `int` because the examples are short.

<Quiz id="q3" />

## What the three loops have in common {#shared}

The Roman numeral problem decides each letter with its right neighbour, and the two addition problems decide each column with a carry from the right. In every case a single pass handles each character once, the time is proportional to the length of the string, and the extra space is a few variables, plus the output buffer when a new string is built.

The two addition problems differ only in the base. A function with the base as a parameter, a digit-to-value helper and a value-to-digit helper would add numbers written in any base up to 36. Rewriting the carry rule for subtraction (a borrow) or the neighbour rule for another numeral system is a good exercise.

<Quiz id="q4" />

<Quiz id="q5" />
