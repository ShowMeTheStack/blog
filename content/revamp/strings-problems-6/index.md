---
title: "Strings, Round 2, 6: Multiplying Digit Strings and Validating Addresses"
slug: "strings-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Multiplying two decimal strings of any length by adding every digit product into its cell and carrying once, and checking whether a piece of text is a valid IPv4 or IPv6 address with a part scanner and a walker. Each problem has its brute force, key observation, trace, cost and interview notes."
tags: [data-structures, algorithms, interview-problems, strings, c]
series: "Data Structures and Algorithms"
series_order: 285
teaches: [lc43-multiply-strings, lc468-validate-ip-address]
mentions: [string-matching-problem, naive-matching, rabin-karp, rolling-hash]
prerequisites: [string-matching, strings-problems-5]
merged_from: []
---

[String matching](/string-matching) compared strings character by character, and the problems of this series that follow it share a simple shape: one pass over a string, where each character is decided with a neighbour, a carry or a counter. Two facts about C strings are used again here. A string is a `char` array that ends with a zero byte, so a loop can stop when it sees `'\0'`, and the expression `d - '0'` turns a digit character `d` into its value.

The earlier chapter on [adding two decimal strings](/strings-problems-1#lc415) wrote the sum column by column with a carry. This chapter has two problems. The first multiplies two decimal strings of any length, and the second decides whether a piece of text is a valid IPv4 address, a valid IPv6 address, or neither. Both are solved by one controlled walk over the characters, with no conversion of the whole string to a number.

## Multiplying two numbers given as digit strings {#lc43}

Practise it on LeetCode: 43. Multiply Strings.

Two non-negative integers are given as strings of decimal digits, with no leading zero except for the number 0 itself. Each string has up to 128 digits. The task is to return their product as a digit string of the same kind, without converting the strings to integers and without a big-number library.

Our example multiplies `"246"` by `"73"`, which is 3 digits by 2 digits and gives 17958. The second example is 99 times 99, which gives 9801. The third multiplies two numbers of 18 digits each. Their product has 36 digits, far more than the 19 digits that an unsigned 64-bit integer is guaranteed to hold, so no integer type can store it.

### Brute force {#lc43-brute}

The first idea is to convert both strings to integers, multiply, and convert the result back to a string. This takes time proportional to the lengths, but it is wrong as soon as a number has more than 19 digits, because the integer overflows.

The honest brute force copies the multiplication taught at school. For every digit of the second number, from the right, write one row: the first number times that digit, followed by as many zeros as the digit's place requires. Then add the rows with the string adder from the earlier chapter. For 246 times 73 the rows are 246 times 3, which is 738, and 246 times 7 followed by one zero, which is 17220. Their sum is 17958.

With $n$ digits in the first number and $m$ in the second, the rows need $nm$ digit products in all, and the $m$ additions each handle a total of up to $n + m$ digits, which adds about $m(n+m)$ steps. For two numbers of 100 digits that is 10000 products and 20000 addition steps, and every row is also built, reversed, shifted and copied. The cost is still $\Theta(nm)$, but the code is long and does much more copying than necessary. The full program is in the box below.

<details><summary>Brute force program</summary>

```c title="multiply_brute.c"
/* Brute force, the paper way: one row per digit of b (a times that digit, shifted by its place),
   and the rows added up with the string adder of the Round 1 episode (add_strings, base 10).
   Theta(n m) digit products too, but m string additions of up to n + m digits each, and a lot of
   copying. (Converting both strings to integers would be faster, but overflows past 19 digits.) */
#include <stdio.h>
#include <string.h>

/* s = a + b for decimal strings (the Round 1 function) */
static void add_strings(const char *a, const char *b, char *s)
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

/* row = a times one digit d, followed by shift zeros */
static void times_digit(const char *a, int d, int shift, char *row)
{
    int n = (int)strlen(a), i, k = 0, carry = 0, x, lo, hi;
    char t;

    if (d == 0 || strcmp(a, "0") == 0) {
        strcpy(row, "0");
        return;
    }
    for (i = n - 1; i >= 0; i--) {
        x = (a[i] - '0') * d + carry;
        row[k++] = (char)('0' + x % 10);
        carry = x / 10;
    }
    if (carry)
        row[k++] = (char)('0' + carry);
    row[k] = '\0';
    for (lo = 0, hi = k - 1; lo < hi; lo++, hi--) {
        t = row[lo];
        row[lo] = row[hi];
        row[hi] = t;
    }
    for (i = 0; i < shift; i++)
        row[k++] = '0';
    row[k] = '\0';
}

void multiply_brute(const char *a, const char *b, char *p)
{
    char row[600], sum[600];
    int m = (int)strlen(b), j;

    strcpy(p, "0");
    for (j = m - 1; j >= 0; j--) {
        times_digit(a, b[j] - '0', m - 1 - j, row);
        add_strings(p, row, sum);
        strcpy(p, sum);
    }
}

int main(void)
{
    char p[128];

    multiply_brute("246", "73", p);
    printf("246 * 73 = %s\n", p);
    multiply_brute("99", "99", p);
    printf("99 * 99 = %s\n", p);
    multiply_brute("123456789123456789", "987654321987654321", p);
    printf("123456789123456789 * 987654321987654321 = %s\n", p);
    return 0;
}
```

```text output-of="multiply_brute.c"
246 * 73 = 17958
99 * 99 = 9801
123456789123456789 * 987654321987654321 = 121932631356500531347203169112635269
```

</details>

### The key observation {#lc43-idea}

Every digit of the first number meets every digit of the second number exactly once, so there are $nm$ products. The only question is where each product belongs, and it can be answered with place values.

Number the digits of `a` from the left, starting at 0. Digit `a[i]` has place value $10^{n-1-i}$, and `b[j]` has place value $10^{m-1-j}$. Their product therefore has place value $10^{n+m-2-i-j}$. The answer has at most $n + m$ digits, because $a < 10^n$ and $b < 10^m$ give $ab < 10^{n+m}$. Take $n + m$ cells counted from the left. Cell $c$ has place value $10^{n+m-1-c}$, and setting this equal to $10^{n+m-2-i-j}$ gives $c = i + j + 1$. The product of `a[i]` and `b[j]` is added into cell `i + j + 1`, and cell 0 is left for a carry out of the top.

Each cell collects the products that share a place value, which can be several of them and a total above 9. The carries are handled once at the end. A single pass from the right, from the last cell to cell 1, divides each cell by 10, adds the quotient to the cell on its left and keeps the remainder. Because the pass moves leftward, a cell has received everything it will get before it is processed. Cell 0 ends as a single digit, since the product has at most $n + m$ digits. Finally the leading zeros are skipped, except that one digit is always kept so that a product of 0 prints as `0`.

The method uses no rows, no string additions and no reversal.

<Quiz id="q1" />

### The solution in C {#lc43-code}

The function writes the answer into `p`, which the caller provides. The limit `MAXD` is 256 cells, so the two strings together may have up to 256 digits, which allows 128 digits each.

The first loop sets the $n + m$ cells to 0. The double loop adds each product into cell `i + j + 1`. The next loop is the carry pass, from the last cell down to cell 1. The `while` loop moves `start` past the leading zeros but stops at the last cell, so the result is never empty. The final loop turns the remaining cells into characters and ends the string.

```c id="lc43-core"
#define MAXD 256

void multiply(const char *a, const char *b, char *p)
{
    int n = (int)strlen(a), m = (int)strlen(b);
    int cell[MAXD], i, j, k, start;

    for (k = 0; k < n + m; k++)
        cell[k] = 0;
    for (i = n - 1; i >= 0; i--) {
        int da = a[i] - '0';
        for (j = m - 1; j >= 0; j--)
            cell[i + j + 1] += da * (b[j] - '0');
    }
    for (k = n + m - 1; k > 0; k--) {
        cell[k - 1] += cell[k] / 10;
        cell[k] %= 10;
    }
    start = 0;
    while (start < n + m - 1 && cell[start] == 0)
        start++;
    for (k = start; k < n + m; k++)
        *p++ = (char)('0' + cell[k]);
    *p = '\0';
}
```

<details><summary>Full program</summary>

```c title="multiply.c"
/* p = a * b for decimal digit strings of any length.
   Digit i of a times digit j of b lands in cell i + j + 1
   of n + m cells (counted from the left); every product is
   added into its cell, then one carry pass runs from the
   right, and leading zeros are dropped (but "0" stays). */
#include <stdio.h>
#include <string.h>

#define MAXD 256

void multiply(const char *a, const char *b, char *p)
{
    int n = (int)strlen(a), m = (int)strlen(b);
    int cell[MAXD], i, j, k, start;

    for (k = 0; k < n + m; k++)
        cell[k] = 0;
    for (i = n - 1; i >= 0; i--) {
        int da = a[i] - '0';
        for (j = m - 1; j >= 0; j--)
            cell[i + j + 1] += da * (b[j] - '0');
    }
    for (k = n + m - 1; k > 0; k--) {
        cell[k - 1] += cell[k] / 10;
        cell[k] %= 10;
    }
    start = 0;
    while (start < n + m - 1 && cell[start] == 0)
        start++;
    for (k = start; k < n + m; k++)
        *p++ = (char)('0' + cell[k]);
    *p = '\0';
}

int main(void)
{
    char p[128];

    multiply("246", "73", p);
    printf("246 * 73 = %s\n", p);
    multiply("99", "99", p);
    printf("99 * 99 = %s\n", p);
    multiply("123456789123456789", "987654321987654321", p);
    printf("123456789123456789 * 987654321987654321 = %s\n", p);
    return 0;
}
```

</details>

```text id="lc43-out" output-of="multiply.c"
246 * 73 = 17958
99 * 99 = 9801
123456789123456789 * 987654321987654321 = 121932631356500531347203169112635269
```

<SeeLink src="verify/see/multiply.c" output="lc43-out" label="Step through this in See" />

### Trace on our example {#lc43-trace}

The trace follows 246 times 73, with $n = 3$, $m = 2$ and 5 cells. The loops walk from the right end of both strings, so the first product is `a[2]` times `b[1]`.

The products arrive in this order. 6 times 3 is 18, which goes into cell 4. 6 times 7 is 42, into cell 3. 4 times 3 is 12, into cell 3 again, which now holds 54. 4 times 7 is 28, into cell 2. 2 times 3 is 6, into cell 2, which now holds 34. Finally 2 times 7 is 14, into cell 1. The cells read 0, 14, 34, 54 and 18.

These cells already hold the product, written with place values: $14 \cdot 1000 + 34 \cdot 100 + 54 \cdot 10 + 18 = 14000 + 3400 + 540 + 18 = 17958$. Only the digits are not yet single digits.

The carry pass starts at cell 4. It keeps 8 and moves a carry of 1 into cell 3, which becomes 55. Cell 3 keeps 5 and moves 5 into cell 2, which becomes 39. Cell 2 keeps 9 and moves 3 into cell 1, which becomes 17. Cell 1 keeps 7 and moves 1 into cell 0. The cells now read 1, 7, 9, 5 and 8. Cell 0 is not zero, so no leading zero is skipped, and the string 17958 is written.

The example 99 times 99 shows a cell that collects several products. With 4 cells, cell 2 receives 9 times 9 twice and holds 162 before the carry pass, and the carries then produce 9801.

<details><summary>Trace of the run</summary>

```text id="lc43-trace" output-of="multiply_trace.c"
246 * 73: n=3 m=2, 5 cells
  i=2 j=1: a[2]=6 times b[1]=3 is 18, into cell 4 (now 18)
  i=2 j=0: a[2]=6 times b[0]=7 is 42, into cell 3 (now 42)
  i=1 j=1: a[1]=4 times b[1]=3 is 12, into cell 3 (now 54)
  i=1 j=0: a[1]=4 times b[0]=7 is 28, into cell 2 (now 28)
  i=0 j=1: a[0]=2 times b[1]=3 is 6, into cell 2 (now 34)
  i=0 j=0: a[0]=2 times b[0]=7 is 14, into cell 1 (now 14)
    cells: 0 14 34 54 18
  carry k=4: cell 4 keeps 8, carry 1 into cell 3 (now 55)
  carry k=3: cell 3 keeps 5, carry 5 into cell 2 (now 39)
  carry k=2: cell 2 keeps 9, carry 3 into cell 1 (now 17)
  carry k=1: cell 1 keeps 7, carry 1 into cell 0 (now 1)
    cells: 1 7 9 5 8
  leading zeros: 0, digits from cell 0
246 * 73 = 17958
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc43-cost}

The double loop runs $nm$ times and does constant work each time. The carry pass and the output loop each visit $n + m$ cells. Since $n + m \le 2nm$ whenever both strings are non-empty, the total time is $\Theta(nm)$. For two numbers of 100 digits this is 10000 products and a few hundred more steps, with no copying of rows. The extra space is the $n + m$ cells. A cell holds at most $81 \cdot \min(n, m)$ plus a carry, which is about 8100 for 100 digits and fits in an `int` for every length the function accepts.

Edge cases that apply here:

- A zero factor. For 0 times 98765 there are 6 cells, all zero, and the `while` loop stops at the last cell, so the answer is `0` and not a string of zeros.
- A factor of 1 returns the other string. Single digits such as 9 times 9 use 2 cells: cell 1 holds 81, keeps 1 and carries 8, and the answer is 81.
- Powers of ten, such as 1000 times 1000. The product has 7 digits in 8 cells, so one leading zero is skipped.
- A product with exactly $n + m$ digits, such as 99 times 99, uses cell 0, and a product with $n + m - 1$ digits leaves it at 0.
- Two long inputs, for example 20 nines times 20 nines, give a product of 40 digits. This is the case where integer conversion fails.
- The order of the factors does not matter: 246 times 73 and 73 times 246 both give 17958.

> [!NOTE] Interview corner
> **Say aloud.** "I do not convert to an integer, since the inputs can be hundreds of digits. The digit `a[i]` times `b[j]` has the place value of cell `i + j + 1` in an array of $n + m$ cells, so I add all $nm$ products into their cells, run one carry pass from the right, and skip the leading zeros but keep one digit. The time is $\Theta(nm)$ and the space is $n + m$ cells. A zero factor gives exactly `0`."
>
> **Usual follow-ups.** A faster method: Karatsuba splits each number in two halves and uses 3 multiplications of half size instead of 4, which gives $O(n^{\log_2 3})$. Negative numbers: remove the signs, multiply, put the sign back, and make sure that -0 becomes 0. Larger limbs: store 9 decimal digits per `int` and use a wider type for the carry, which reduces the number of products by a factor of 81. Division of big numbers: long division with a comparison and a subtraction on strings. Checking an answer quickly: the digit sum modulo 9 of the product equals the product of the digit sums modulo 9.
>
> **Classic mistakes.** Using $n + m - 1$ cells, so that the top carry has nowhere to go. Writing the product into cell `i + j`, which is off by one. Returning `0000` or an empty string for a zero factor, because the leading-zero loop was allowed to reach the end. Carrying after every single addition, which works but is slower and easier to get wrong. Using `char` cells that overflow, when the cells need to be `int`.

<Quiz id="q3" />

## Checking whether text is a valid IPv4 or IPv6 address {#lc468}

Practise it on LeetCode: 468. Validate IP Address.

A piece of text is given. Answer `IPv4` if it consists of exactly 4 decimal numbers from 0 to 255, separated by dots, where no number has a leading zero. So `0` is allowed, and `01` and `007` are not. Answer `IPv6` if it consists of exactly 8 groups separated by colons, where each group has 1 to 4 hexadecimal digits (0 to 9 and a to f, in either case). Leading zeros are allowed in a group, as in `0001`, but the shortened form with a double colon is not. In every other case answer `Neither`. No spaces, signs or other characters may appear anywhere.

Our examples are five texts, listed here with the answer each one should get.

```text
10.0.37.200                   IPv4
fe80:0:0:0:02a1:bc3f:0001:9f  IPv6
10.0.037.200                  Neither  # leading zero
10.0.37.256                   Neither  # 256 is too large
fe80::1                       Neither  # empty group
```

### Brute force {#lc468-brute}

The version most people write first uses the library. Count the separators, copy the text, cut the copy into pieces with `strtok`, and check each piece with `isdigit` and `strtol`. Its time is $O(n)$ for a text of $n$ characters, the same as the final solution, and it needs a copy of the text. The difficulty is correctness, since every library call has a trap that needs its own guard.

- `strtok` merges repeated separators, so `10.0..200` yields three pieces, as if the empty piece were not there. It also hides an empty first or last piece, so the separators must be counted before cutting and the first and last characters must be tested.
- `atoi("12abc")` is 12, and `strtol` accepts leading spaces and a sign, so each character of a piece still has to be checked with `isdigit` or `isxdigit`.
- `strtol` converts `01` without complaint, so the leading-zero rule is a separate test.
- The copy needs a buffer that is large enough, so the length must be checked first.

The brute force is correct and is a useful reference, but it is long, and each guard is easy to forget. The program is in the box below.

<details><summary>Brute force program</summary>

```c title="validate_ip_brute.c"
/* The library way: count the separators, cut the text into pieces on a copy with strtok, and check
   every piece with ctype and strtol. Same O(n), but every step has a trap (strtok merges repeated
   separators, strtol accepts spaces and signs, the copy must fit) so each one needs its own guard. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static int count_char(const char *s, char ch)
{
    int c = 0;
    for (; *s != '\0'; s++)
        c += *s == ch;
    return c;
}

/* 1 if piece is a valid IPv4 part */
static int v4_piece(const char *p)
{
    size_t i, n = strlen(p);
    char *end;
    long v;

    if (n < 1 || n > 3)
        return 0;
    for (i = 0; i < n; i++)
        if (!isdigit((unsigned char)p[i]))
            return 0;
    if (n > 1 && p[0] == '0')
        return 0;
    v = strtol(p, &end, 10);
    return *end == '\0' && v >= 0 && v <= 255;
}

/* 1 if piece is a valid IPv6 part */
static int v6_piece(const char *p)
{
    size_t i, n = strlen(p);

    if (n < 1 || n > 4)
        return 0;
    for (i = 0; i < n; i++)
        if (!isxdigit((unsigned char)p[i]))
            return 0;
    return 1;
}

/* cut on sep and check every piece: 1 if the text is exactly want valid pieces */
static int pieces_ok(const char *s, const char *sep, int want,
                     int (*piece)(const char *))
{
    char copy[256];
    char *tok;
    int count = 0;

    if (strlen(s) >= sizeof copy)
        return 0;
    if (count_char(s, sep[0]) != want - 1)
        return 0;
    if (s[0] == sep[0] ||
        (s[0] != '\0' && s[strlen(s) - 1] == sep[0]))
        return 0;           /* strtok would hide an empty first or last piece */
    strcpy(copy, s);
    for (tok = strtok(copy, sep); tok != NULL;
         tok = strtok(NULL, sep)) {
        if (!piece(tok))
            return 0;
        count++;
    }
    return count == want;   /* fewer pieces: an empty piece was merged away */
}

int ip_kind_brute(const char *s)
{
    if (strchr(s, '.') != NULL && strchr(s, ':') == NULL && pieces_ok(s, ".", 4, v4_piece))
        return 4;
    if (strchr(s, ':') != NULL && strchr(s, '.') == NULL && pieces_ok(s, ":", 8, v6_piece))
        return 6;
    return 0;
}

static const char *name_brute(int kind)
{
    return kind == 4 ? "IPv4" : kind == 6 ? "IPv6" : "Neither";
}

int main(void)
{
    static const char *const t[] = {
        "10.0.37.200", "fe80:0:0:0:02a1:bc3f:0001:9f",
        "10.0.037.200", "10.0.37.256", "fe80::1"
    };
    int i;

    for (i = 0; i < 5; i++)
        printf("%s: %s\n", t[i], name_brute(ip_kind_brute(t[i])));
    return 0;
}
```

```text output-of="validate_ip_brute.c"
10.0.37.200: IPv4
fe80:0:0:0:02a1:bc3f:0001:9f: IPv6
10.0.037.200: Neither
10.0.37.256: Neither
fe80::1: Neither
```

</details>

### The key observation {#lc468-idea}

The check needs no conversion and no library. It splits into two small jobs.

A part scanner reads from a given position and returns the length of the part that starts there, or 0 if the part is not valid. The IPv4 scanner reads decimal digits and keeps the value as it goes. It stops with failure at a fourth digit, so the value stays below 1000 and no overflow is possible. It also rejects an empty part, a value above 255 and a leading zero in a part with more than one digit. The IPv6 scanner counts hexadecimal digits and accepts a length from 1 to 4.

A walker uses a scanner and takes care of everything between the parts. It scans a part, and a length of 0 means failure. After the part it looks at the next character. If that is the end of the text, the text is valid exactly when the number of parts equals the wanted number, 4 or 8. Otherwise the next character must be the separator, and it may only appear if the count is still below the wanted number. Then the walker skips the separator and scans the next part.

The two kinds differ in three things only: the separator, the number of parts and the scanner. The walker therefore takes these three as parameters, and the scanner is passed as a **function pointer**. A parameter written `int (*part)(const char *)` is a pointer to a function that takes a string and returns an `int`, and `part(s + i)` calls whichever function was passed. The same walker serves both kinds. The walker never reads beyond the zero byte, because every scanner stops at the first character that does not belong to a part, and the walker tests for the end of the text before it looks at a separator.

### The solution in C {#lc468-code}

The IPv4 scanner comes first. The `while` loop reads digits and builds `value`. The test `len == 3` runs before a fourth digit is read, which is what keeps `value` small.


```c id="lc468-core"
/* one IPv4 part: its length, or 0 if it is not valid */
static int v4_part(const char *s)
{
    int len = 0, value = 0;

    while (s[len] >= '0' && s[len] <= '9') {
        if (len == 3)
            return 0;              /* a 4th digit */
        value = value * 10 + (s[len] - '0');
        len++;
    }
    if (len == 0 || value > 255)
        return 0;
    if (len > 1 && s[0] == '0')
        return 0;                  /* leading zero */
    return len;
}
```

The IPv6 scanner is shorter, because only the count of hexadecimal digits matters.

```c id="lc468-v6"
/* one IPv6 part: 1 to 4 hex digits, any case */
static int v6_part(const char *s)
{
    int len = 0;

    while ((s[len] >= '0' && s[len] <= '9') ||
           (s[len] >= 'a' && s[len] <= 'f') ||
           (s[len] >= 'A' && s[len] <= 'F'))
        len++;
    return len >= 1 && len <= 4 ? len : 0;
}
```

The walker `parts_ok` follows the description above. The loop is `for (;;)` and it ends with a `return` in one of four places: a bad part, the end of the text, a character that is not the separator, or a separator when all parts have been read.

```c id="lc468-walk"
/* exactly want parts, sep between them, nothing else */
static int parts_ok(const char *s, char sep, int want,
                    int (*part)(const char *))
{
    int count = 0, i = 0, len;

    for (;;) {
        len = part(s + i);
        if (len == 0)
            return 0;
        i += len;
        count++;
        if (s[i] == '\0')
            return count == want;
        if (s[i] != sep || count == want)
            return 0;
        i++;
    }
}
```

`ip_kind` tries IPv4 and then IPv6 and returns 4, 6 or 0. The `main` function of the full program turns these into the words `IPv4`, `IPv6` and `Neither` with a small helper, and the output below is what it prints for the five examples.

```c id="lc468-kind"
int ip_kind(const char *s)
{
    if (parts_ok(s, '.', 4, v4_part))
        return 4;
    if (parts_ok(s, ':', 8, v6_part))
        return 6;
    return 0;
}
```

<details><summary>Full program</summary>

```c title="validate_ip.c"
/* Is the text an IPv4 address (4 decimal parts 0..255,
   dots between, no leading zero), an IPv6 address
   (8 parts of 1 to 4 hex digits, colons between), or
   neither? One pass over the characters, no library:
   a part scanner for each kind and one walker that
   checks the separators and counts the parts.
   ip_kind returns 4, 6 or 0. */
#include <stdio.h>

/* one IPv4 part: its length, or 0 if it is not valid */
static int v4_part(const char *s)
{
    int len = 0, value = 0;

    while (s[len] >= '0' && s[len] <= '9') {
        if (len == 3)
            return 0;              /* a 4th digit */
        value = value * 10 + (s[len] - '0');
        len++;
    }
    if (len == 0 || value > 255)
        return 0;
    if (len > 1 && s[0] == '0')
        return 0;                  /* leading zero */
    return len;
}

/* one IPv6 part: 1 to 4 hex digits, any case */
static int v6_part(const char *s)
{
    int len = 0;

    while ((s[len] >= '0' && s[len] <= '9') ||
           (s[len] >= 'a' && s[len] <= 'f') ||
           (s[len] >= 'A' && s[len] <= 'F'))
        len++;
    return len >= 1 && len <= 4 ? len : 0;
}

/* exactly want parts, sep between them, nothing else */
static int parts_ok(const char *s, char sep, int want,
                    int (*part)(const char *))
{
    int count = 0, i = 0, len;

    for (;;) {
        len = part(s + i);
        if (len == 0)
            return 0;
        i += len;
        count++;
        if (s[i] == '\0')
            return count == want;
        if (s[i] != sep || count == want)
            return 0;
        i++;
    }
}

int ip_kind(const char *s)
{
    if (parts_ok(s, '.', 4, v4_part))
        return 4;
    if (parts_ok(s, ':', 8, v6_part))
        return 6;
    return 0;
}

static const char *name(int kind)
{
    return kind == 4 ? "IPv4" : kind == 6 ? "IPv6" : "Neither";
}

int main(void)
{
    static const char *const t[] = {
        "10.0.37.200", "fe80:0:0:0:02a1:bc3f:0001:9f",
        "10.0.037.200", "10.0.37.256", "fe80::1"
    };
    int i;

    for (i = 0; i < 5; i++)
        printf("%s: %s\n", t[i], name(ip_kind(t[i])));
    return 0;
}
```

</details>

```text id="lc468-out" output-of="validate_ip.c"
10.0.37.200: IPv4
fe80:0:0:0:02a1:bc3f:0001:9f: IPv6
10.0.037.200: Neither
10.0.37.256: Neither
fe80::1: Neither
```

<SeeLink src="verify/see/validate_ip.c" output="lc468-out" label="Step through this in See" />

### Trace on our example {#lc468-trace}

For the first example the walker is called with the separator `.` and 4 wanted parts. At position 0 the scanner reads 2 digits with value 10 and returns length 2. The character at position 2 is a dot, so the walker skips it. At position 3 the scanner reads one digit, 0, and returns length 1. A dot follows at position 4. At position 5 it reads 37, length 2, then a dot at position 7, and at position 8 it reads 200, length 3. After that part the next character is the end of the text with a count of 4, which equals the wanted number, so the text is IPv4.

For the second example the IPv4 attempt fails at once, since the first character `f` is not a digit and the scanner returns length 0. The IPv6 walker, with the separator `:` and 8 wanted parts, finds parts of 4, 1, 1, 1, 4, 4, 4 and 2 digits, separated by 7 colons, and reaches the end of the text with a count of 8. The text is IPv6.

For the third example the IPv4 walker accepts the parts 10 and 0 and then scans 037. The part has 3 digits and starts with a zero, so the scanner returns 0 and the walker returns failure. The IPv6 attempt scans 10 as two hexadecimal digits and then finds a dot where it needs a colon, so it fails too. The answer is Neither.

<details><summary>Trace of the run</summary>

```text id="lc468-trace" output-of="validate_ip_trace.c"
ip_kind("10.0.37.200")
  parts_ok with sep '.', want 4:
  i=0 count=0: scan a part at "10.0.37.200"
    v4 part: 2 digit(s), value 10: ok, length 2
  s[2]='.' is the separator, skip it
  i=3 count=1: scan a part at "0.37.200"
    v4 part: 1 digit(s), value 0: ok, length 1
  s[4]='.' is the separator, skip it
  i=5 count=2: scan a part at "37.200"
    v4 part: 2 digit(s), value 37: ok, length 2
  s[7]='.' is the separator, skip it
  i=8 count=3: scan a part at "200"
    v4 part: 3 digit(s), value 200: ok, length 3
  end of text after 4 part(s) -> 1 (valid)
10.0.37.200: IPv4
ip_kind("fe80:0:0:0:02a1:bc3f:0001:9f")
  parts_ok with sep '.', want 4:
  i=0 count=0: scan a part at "fe80:0:0:0:02a1:bc3f:0001:9f"
    v4 part: 0 digit(s), value 0: invalid (empty)
  -> 0 (bad part)
  parts_ok with sep ':', want 8:
  i=0 count=0: scan a part at "fe80:0:0:0:02a1:bc3f:0001:9f"
    v6 part: 4 hex digit(s): ok
  s[4]=':' is the separator, skip it
  i=5 count=1: scan a part at "0:0:0:02a1:bc3f:0001:9f"
    v6 part: 1 hex digit(s): ok
  s[6]=':' is the separator, skip it
  i=7 count=2: scan a part at "0:0:02a1:bc3f:0001:9f"
    v6 part: 1 hex digit(s): ok
  s[8]=':' is the separator, skip it
  i=9 count=3: scan a part at "0:02a1:bc3f:0001:9f"
    v6 part: 1 hex digit(s): ok
  s[10]=':' is the separator, skip it
  i=11 count=4: scan a part at "02a1:bc3f:0001:9f"
    v6 part: 4 hex digit(s): ok
  s[15]=':' is the separator, skip it
  i=16 count=5: scan a part at "bc3f:0001:9f"
    v6 part: 4 hex digit(s): ok
  s[20]=':' is the separator, skip it
  i=21 count=6: scan a part at "0001:9f"
    v6 part: 4 hex digit(s): ok
  s[25]=':' is the separator, skip it
  i=26 count=7: scan a part at "9f"
    v6 part: 2 hex digit(s): ok
  end of text after 8 part(s) -> 1 (valid)
fe80:0:0:0:02a1:bc3f:0001:9f: IPv6
ip_kind("10.0.037.200")
  parts_ok with sep '.', want 4:
  i=0 count=0: scan a part at "10.0.037.200"
    v4 part: 2 digit(s), value 10: ok, length 2
  s[2]='.' is the separator, skip it
  i=3 count=1: scan a part at "0.037.200"
    v4 part: 1 digit(s), value 0: ok, length 1
  s[4]='.' is the separator, skip it
  i=5 count=2: scan a part at "037.200"
    v4 part: 3 digit(s), value 37: invalid (leading zero)
  -> 0 (bad part)
  parts_ok with sep ':', want 8:
  i=0 count=0: scan a part at "10.0.037.200"
    v6 part: 2 hex digit(s): ok
  s[2]='.': not the separator -> 0
10.0.037.200: Neither
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc468-cost}

Each scanner reads every character of its part once, and the walker looks at one separator character per part. One attempt therefore reads each character a constant number of times, and `ip_kind` makes at most two attempts, so the time is $O(n)$ for a text of $n$ characters. The extra space is $O(1)$, since only a few integers are kept. A valid address is short, at most 15 characters for IPv4 and at most 39 for IPv6, so an attempt on a long text fails early, but the honest statement in an interview is still $O(n)$.

Edge cases that apply here:

- The extremes of the range. Four parts of 0 and four parts of 255 are IPv4, and a part of 256 makes the text Neither.
- A leading zero, as in the third example, while the single digit 0 is valid.
- A trailing separator, which is a valid IPv4 text followed by one more dot. After the fourth part the count equals the wanted number, and the walker finds a separator, so it fails. A fifth part fails in the same way.
- Too few parts. A text with three numbers ends with a count of 3, which is not 4.
- An empty part, which appears as two dots in a row. The scanner returns length 0.
- A letter in a decimal part, such as 1e1 as the first part. The scanner stops at the `e`, and the walker does not find a dot there.
- Upper-case hexadecimal digits are valid, so the IPv6 example written with capital letters is still IPv6.
- A double colon, as in the fifth example, contains an empty group, and a group of five digits such as `00001` is too long. Both give Neither.
- The empty text. The first scan finds no part, and the answer is Neither.

> [!NOTE] Interview corner
> **Say aloud.** "I write a part scanner that returns the length of the part or 0, and a walker that counts parts and checks that exactly the separator stands between them and that the text ends after the wanted number of parts. I avoid `atoi` and `strtol`, since they accept signs, spaces and trailing characters. The IPv4 scanner stops after 3 digits, so the value cannot overflow. The time is $O(n)$ and the space is $O(1)$."
>
> **Usual follow-ups.** The shortened IPv6 form: at most one double colon, standing for one or more groups of zeros, so count the groups on both sides and require at most 7 in total. An IPv4 address in the last two groups of an IPv6 address. Returning the parsed bytes as well, by filling an array of 4 or 16 bytes while scanning. Why a function pointer is used: one walker serves both kinds, and in C this is how behaviour is passed to a function.
>
> **Classic mistakes.** Splitting with `strtok` and missing empty parts. Accepting `01` or `12abc` through `atoi`. Reading unlimited digits and testing `value > 255` afterwards, which can overflow an `int`. Treating `00` as valid when only `0` is. Counting at least 4 parts instead of exactly 4, so that a fifth part or a trailing separator passes. Accepting the letters a to f in an IPv4 part, or a dot inside an IPv6 text.

<Quiz id="q5" />

## Cells and parts {#shared}

Both problems replace a conversion that would break on long input by a walk with explicit positions. The multiplication decides, from the indices `i` and `j` alone, which cell each digit product belongs in, and leaves the carries to one pass at the end. The validation decides, from a position and a count, which part comes next and what may follow it. In both, each character is touched a constant number of times, so the time follows the length of the input, and the extra space is a small array or a few integers.

A last exercise: extend `ip_kind` to accept the shortened IPv6 form with a double colon. Work out first how many groups may stand on each side of the double colon, and then try the cases `::`, `::1` and `1::` and the texts `1::2::3` and `1:2:3:4:5:6:7:8::`, which must be rejected.
