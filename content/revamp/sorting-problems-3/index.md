---
title: "Sorting 3: Ordering Numbers to Form the Largest Number and Ordering Characters by Count"
slug: "sorting-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems where the sort order is a rule of our own: join numbers into the largest number with a custom comparison, and group characters by how often they occur by counting first."
tags: [data-structures, algorithms, interview-problems, sorting, c]
series: "Data Structures and Algorithms"
series_order: 100
teaches: [lc179-largest-number, lc451-sort-characters-by-frequency]
mentions: [comparison-sort-lower-bound, counting-sort, stable-counting-sort-prefix-sums, radix-sort-lsd]
prerequisites: [sorting-lower-bound-and-linear-sorts, sorting-problems-2]
merged_from: []
---

Library sorting gives an order, and the order comes from the comparison function we hand to `qsort`. The library only calls that function on pairs of items, so the rule inside it is ours to choose. This is the idea behind the [comparison model of sorting](/sorting-lower-bound-and-linear-sorts#decision-tree): a comparison sort needs about $n \log n$ questions of the form "which of these two comes first?", and we decide what the question means. When the keys are small integers, [counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort) skips comparisons entirely and tallies how often each key occurs.

The first problem uses a comparison function with an unusual rule, to join numbers into the largest possible number. The second counts the characters of a text first, and then sorts only the distinct characters by their counts.

## Join the numbers into the largest number {#lc179}

Practise it on LeetCode: 179. Largest Number.

We are given $n$ non-negative integers. Writing them one after another in some order gives one long number, for example 8, 89 and 82 written in that order give 88982. We want the order that gives the largest long number, and we return it as text, because the result can have far more digits than an `int` holds.

Our example is the five numbers 8, 89, 82, 5 and 50. The best order is 89, 8, 82, 5, 50, which gives 89882550. Neither of the two obvious orders works. Sorting by numeric value, largest first, would put 89 before 82 before 50 before 8 before 5, giving 89825085, which is smaller. Sorting as plain text, largest first, puts 89 and 82 before 8, because the text "8" is a prefix of "82" and a prefix is smaller, which gives 89828505 and is also wrong. We need a rule that looks at how two numbers fit together.

### Brute force {#lc179-brute}

A direct method is to try every order of the numbers, write each order as text, and keep the largest text. All orders produce texts of the same length, so comparing them as text agrees with comparing them as numbers. The program below does this with a swap-and-recurse loop.

There are $n!$ orders and joining one costs about $n$ steps. For our 5 numbers that is 5! = 120 orders, which is instant. For 10 numbers it is 3,628,800 orders, and for 100 numbers, a usual size limit, the count has 158 digits, so no machine finishes it.

<details><summary>Brute force program</summary>

```c title="largest_number_brute.c"
#include <stdio.h>
#include <string.h>
#define MAXN 8
#define DIG 12

static char best[MAXN * DIG];

static void swap_text(char *a, char *b)
{
    char t[DIG];
    if (a == b)
        return;
    strcpy(t, a);
    strcpy(a, b);
    strcpy(b, t);
}

/* Tries every order of s[0..n-1] (swap recursion) and keeps
   the largest joined text. Every order has the same length. */
static void permute(char s[][DIG], int n, int k)
{
    char joined[MAXN * DIG];
    int i;
    if (k == n) {
        joined[0] = 0;
        for (i = 0; i < n; i++)
            strcat(joined, s[i]);
        if (strcmp(joined, best) > 0)
            strcpy(best, joined);
        return;
    }
    for (i = k; i < n; i++) {
        swap_text(s[k], s[i]);
        permute(s, n, k + 1);
        swap_text(s[k], s[i]);
    }
}

/* Brute force: n! orders, each joined and compared. */
void largest_brute(const int a[], int n, char out[])
{
    static char s[MAXN][DIG];
    int i;
    for (i = 0; i < n; i++)
        sprintf(s[i], "%d", a[i]);
    best[0] = 0;
    permute(s, n, 0);
    strcpy(out, best);
    if (out[0] == '0')
        strcpy(out, "0");
}

int main(void)
{
    int a[] = {8, 89, 82, 5, 50};
    char out[MAXN * DIG];
    largest_brute(a, 5, out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="largest_number_brute.c"
89882550
```

</details>

### The key observation {#lc179-idea}

Compare two numbers at a time. Number $a$ should stand before number $b$ exactly when the text $ab$ (a followed by b) is larger than the text $ba$. Take 8 and 89: the two joins are 889 and 898, so 89 goes first. Take 8 and 82: the joins are 882 and 828, so 8 goes first. Take 5 and 50: the joins are 550 and 505, so 5 goes first. In each case the answer is a pair order that a numeric comparison or a plain text comparison would miss.

This rule is a comparison function, so we can give it to `qsort`. An interviewer will ask whether it is a consistent order, because `qsort` relies on transitivity. It is, and the reason is short. Let $a$ have $p$ digits and $b$ have $q$ digits. Then $ab = a \cdot 10^{q} + b$ and $ba = b \cdot 10^{p} + a$. The condition $ab > ba$ becomes $a(10^{q} - 1) > b(10^{p} - 1)$, which is the same as

$$\frac{a}{10^{p} - 1} > \frac{b}{10^{q} - 1}.$$

The fraction $a / (10^p - 1)$ is the number $a$ written over and over after the decimal point. For 8 it is 8/9, which is 0.8888 and so on. For 89 it is 89/99, which is 0.8989 and so on. For 82 it is 82/99, for 5 it is 5/9 and for 50 it is 50/99. So the rule sorts these repeating decimals from largest to smallest, and ordinary decimal numbers are always consistently ordered. The order 0.8989 > 0.8888 > 0.8282 > 0.5555 > 0.5050 gives 89, 8, 82, 5, 50, which is our answer.

<Quiz id="q1" />

### The solution in C {#lc179-code}

The plan has three steps. Convert each number to its digits with `sprintf`, sort the texts with `qsort` and the joining rule, and write the sorted texts one after another. The comparison function is shown in the full program below. Its body copies the two texts into `ab` and `ba` by `strcpy` and `strcat`, and returns `strcmp(ba, ab)`. That value is negative when $ab$ is larger, and `qsort` reads a negative value as "the first argument goes first".

The main function follows. Every number gets at most 10 digits plus the end-of-text byte, so a width of 12 bytes per text is enough.

```c id="lc179-core"
/* Writes into out the largest number that the n values of a
   can form when they are written one after another. */
void largest_number(const int a[], int n, char out[])
{
    static char s[MAXN][DIG];
    int i;
    for (i = 0; i < n; i++)
        sprintf(s[i], "%d", a[i]);
    qsort(s, n, DIG, cmp_join);
    out[0] = 0;
    for (i = 0; i < n; i++)
        strcat(out, s[i]);
    if (out[0] == '0')      /* all zeros: one 0 */
        strcpy(out, "0");
}
```

<details><summary>Full program</summary>

```c title="largest_number.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXN 100
#define DIG 12                  /* an int has at most 10 digits */

/* Puts a before b when the joined text ab is larger than ba. */
static int cmp_join(const void *x, const void *y)
{
    const char *a = (const char *)x;
    const char *b = (const char *)y;
    char ab[2 * DIG], ba[2 * DIG];
    strcpy(ab, a);
    strcat(ab, b);
    strcpy(ba, b);
    strcat(ba, a);
    return strcmp(ba, ab);
}

/* Writes into out the largest number that the n values of a
   can form when they are written one after another. */
void largest_number(const int a[], int n, char out[])
{
    static char s[MAXN][DIG];
    int i;
    for (i = 0; i < n; i++)
        sprintf(s[i], "%d", a[i]);
    qsort(s, n, DIG, cmp_join);
    out[0] = 0;
    for (i = 0; i < n; i++)
        strcat(out, s[i]);
    if (out[0] == '0')      /* all zeros: one 0 */
        strcpy(out, "0");
}

int main(void)
{
    int a[] = {8, 89, 82, 5, 50};
    char out[MAXN * DIG];
    largest_number(a, 5, out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc179-out" output-of="largest_number.c"
89882550
```

<SeeLink src="verify/see/largest_number.c" output="lc179-out" label="Step through this in See" />

### Trace on our example {#lc179-trace}

The five texts are 8, 89, 82, 5 and 50. The sort made five comparisons, and each one shows both joins.

1. 8 against 89: the joins are 889 and 898, so 89 goes first.
2. 5 against 50: the joins are 550 and 505, so 5 goes first.
3. 82 against 5: the joins are 825 and 582, so 82 goes first.
4. 89 against 82: the joins are 8982 and 8289, so 89 goes first.
5. 8 against 82: the joins are 882 and 828, so 8 goes first.

Together these facts settle the whole order. The sorted texts are 89, 8, 82, 5, 50. The join then appends one text at a time, and the result grows as 89, 898, 89882, 898825 and finally 89882550, the same answer the brute force found. The exact comparisons that happen depend on the sorting algorithm inside `qsort`, but the sorted result does not.

<details><summary>Trace of the run</summary>

```text id="lc179-trace" output-of="largest_number_trace.c"
texts: 8 89 82 5 50
compare 1: a = 8, b = 89: ab = 889, ba = 898 -> 89 first
compare 2: a = 5, b = 50: ab = 550, ba = 505 -> 5 first
compare 3: a = 82, b = 5: ab = 825, ba = 582 -> 82 first
compare 4: a = 89, b = 82: ab = 8982, ba = 8289 -> 89 first
compare 5: a = 8, b = 82: ab = 882, ba = 828 -> 8 first
sorted: 89 8 82 5 50
join 1: out = 89
join 2: out = 898
join 3: out = 89882
join 4: out = 898825
join 5: out = 89882550
result: 89882550
```

</details>

### Cost and edge cases {#lc179-cost}

**Time.** Sorting $n$ texts takes $O(n \log n)$ comparisons. Each comparison copies and compares texts of at most 10 digits each, so it costs a constant number of steps, at most about 20 characters. The conversion and the join are $O(n)$. The total is $O(n \log n)$, with a constant that depends on the digit count. Compare this with the $n!$ orders of the brute force.

**Space.** The texts take $n$ slots of 12 bytes each, so the extra space is $O(n)$.

**Edge cases.**
- One number: the sort does nothing and the result is that number's digits.
- All zeros, such as 0, 0, 0: the join is 000, which is not a proper number, so the code returns the single text 0. A non-zero number anywhere makes the best order start with a non-zero digit, so only an all-zero input needs this fix.
- Numbers that end in zeros: 3 and 30 give 330 against 303, so 3 goes first.
- Equal numbers: the two joins are equal and either order is fine.
- Large values: the numbers are never added, only compared as text, so there is no overflow. The result is text for exactly that reason.

> [!NOTE] Interview corner
> **What to say aloud.** Numeric order and text order both fail, so I compare two numbers by the two ways to join them. $a$ goes before $b$ when $ab > ba$. I give that rule to a sort and join the result. The rule is a consistent order because it ranks the numbers by their repeating decimals. The cost is $O(n \log n)$ comparisons, each on short texts.
>
> **Follow-ups.** Why is the rule transitive? Show the repeating-decimal argument. What happens for all zeros? Return the text 0. Could you do it without converting to text? Yes, by comparing $a \cdot 10^{q} + b$ with $b \cdot 10^{p} + a$, but those products can overflow a 32-bit `int`, so use a wider type or text. How would you return the smallest number instead? Reverse the comparison, and remember that a leading zero then becomes a concern.
>
> **Classic mistakes.** Sorting by numeric value or by plain text. Returning 000 for an all-zero input. Writing the comparison with `strcmp(ab, ba)`, which gives the smallest number. Building the joined numbers as `int`, which overflows.

<Quiz id="q2" />

## Group the letters, most frequent first {#lc451}

Practise it on LeetCode: 451. Sort Characters By Frequency.

We are given a text. We rewrite it so that equal characters stand together and the character that occurs most often comes first, then the next most frequent, and so on. Characters with equal counts may come in any order, and our program puts them in the order of their character codes.

Our example is "mississippi". The letter i occurs 4 times, s occurs 4 times, p occurs 2 times and m occurs once. The answer is "iiiissssppm". The letters i and s tie at 4, and i is first because its character code is smaller.

A useful question before any code is how many different characters a text can contain, whatever its length. A `char` holds one of 256 values, so there are at most 256 kinds.

### Brute force {#lc451-brute}

A direct way is to sort all $n$ characters with `qsort`, and let the comparison function decide by looking up how often each character occurs. Without a table, the function counts them by scanning the whole text, and it does so for both characters at every comparison.

A sort makes about $n \log_2 n$ comparisons, and each costs about $2n$ steps for the two scans. The total is on the order of $n^2 \log n$. For a text of 100,000 characters that is about $10^{10}$ scans times 17, which is far too slow. The answer is correct, since it uses the same tie rule, and the cost is the only problem.

<details><summary>Brute force program</summary>

```c title="sort_by_count_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXLEN 200

static char orig[MAXLEN];

/* Counts ch in the original text: a full scan every time. */
static int count_of(int ch)
{
    int i, c = 0;
    for (i = 0; orig[i]; i++)
        if ((unsigned char)orig[i] == ch)
            c++;
    return c;
}

static int cmp_slow(const void *x, const void *y)
{
    int a = *(const unsigned char *)x;
    int b = *(const unsigned char *)y;
    int ca = count_of(a), cb = count_of(b);
    if (ca != cb)
        return cb - ca;
    return a - b;
}

/* Brute force: sort all n characters, and count again at every
   comparison. About n * n * log n steps. */
void sort_by_count_brute(char s[])
{
    strcpy(orig, s);
    qsort(s, strlen(s), 1, cmp_slow);
}

int main(void)
{
    char s[] = "mississippi";
    sort_by_count_brute(s);
    printf("%s\n", s);
    return 0;
}
```

```text output-of="sort_by_count_brute.c"
iiiissssppm
```

</details>

### The key observation {#lc451-idea}

Count once. One pass over the text fills a table `cnt` with a counter for each of the 256 character codes. After that the counts are known, and there is no need to sort all $n$ characters. Equal characters are interchangeable, so it is enough to sort the distinct characters, at most 256 of them, by their counts from largest to smallest. Then we write each character as many times as its count says.

The sort touches at most 256 items, which is a constant for any text length. The whole job is one pass to count and one pass to write, so it is linear in the length of the text. This is the tally step of [counting sort](/sorting-lower-bound-and-linear-sorts#counting-sort), followed by a short sort on the tally.

### The solution in C {#lc451-code}

The solution has four steps: clear the table and tally every character, collect the characters that occurred into `kinds`, sort `kinds` by count, and write the text back in place.

The table `cnt` is a file-level array because `qsort` passes no extra argument to its comparison function, which therefore reads `cnt` directly. The comparison puts the larger count first and breaks ties by character code. Subtracting two counts cannot overflow, since a count is at most the length of the text. The cast to `unsigned char` matters, because a plain `char` can be negative and would index before the start of the table.

The function with its four steps is below.

```c id="lc451-core"
/* Rewrites s with its characters grouped, the most frequent
   group first. */
void sort_by_count(char s[])
{
    unsigned char kinds[256];
    int i, c, k = 0, w = 0;
    memset(cnt, 0, sizeof cnt);
    for (i = 0; s[i]; i++)
        cnt[(unsigned char)s[i]]++;
    for (c = 0; c < 256; c++)
        if (cnt[c] > 0)
            kinds[k++] = (unsigned char)c;
    qsort(kinds, k, 1, cmp_count);
    for (i = 0; i < k; i++)
        for (c = 0; c < cnt[kinds[i]]; c++)
            s[w++] = (char)kinds[i];
}
```

<details><summary>Full program</summary>

```c title="sort_by_count.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cnt[256];            /* how often each character occurs */

/* More frequent characters first; equal counts by character code. */
static int cmp_count(const void *x, const void *y)
{
    int a = *(const unsigned char *)x;
    int b = *(const unsigned char *)y;
    if (cnt[a] != cnt[b])
        return cnt[b] - cnt[a];
    return a - b;
}

/* Rewrites s with its characters grouped, the most frequent
   group first. */
void sort_by_count(char s[])
{
    unsigned char kinds[256];
    int i, c, k = 0, w = 0;
    memset(cnt, 0, sizeof cnt);
    for (i = 0; s[i]; i++)
        cnt[(unsigned char)s[i]]++;
    for (c = 0; c < 256; c++)
        if (cnt[c] > 0)
            kinds[k++] = (unsigned char)c;
    qsort(kinds, k, 1, cmp_count);
    for (i = 0; i < k; i++)
        for (c = 0; c < cnt[kinds[i]]; c++)
            s[w++] = (char)kinds[i];
}

int main(void)
{
    char s[] = "mississippi";
    sort_by_count(s);
    printf("%s\n", s);
    return 0;
}
```

</details>

```text id="lc451-out" output-of="sort_by_count.c"
iiiissssppm
```

<SeeLink src="verify/see/sort_by_count.c" output="lc451-out" label="Step through this in See" />

### Trace on our example {#lc451-trace}

The text "mississippi" has 11 characters, so the tally takes 11 steps. The counters grow like this: m becomes 1, i becomes 1, s becomes 1, then 2, then i becomes 2, s becomes 3 and 4, i becomes 3, p becomes 1 and 2, and the last i becomes 4. The final table is i = 4, m = 1, p = 2, s = 4.

The collection pass reads the 256 slots in code order, so `kinds` holds the 4 characters i, m, p, s. The sort over these 4 made five comparisons. The pair i and m put i first because 4 is more than 1. The pair p and s put s first. The pair i and s tie at 4, and i wins on its smaller code. The pair m and s puts s first, and m against p puts p first. The sorted kinds are i = 4, s = 4, p = 2, m = 1.

The write pass then puts down 4 copies of i, then 4 of s, then 2 of p and 1 of m. The text grows to iiii, iiiissss, iiiisssspp and finally iiiissssppm, which uses all 11 positions.

<details><summary>Trace of the run</summary>

```text id="lc451-trace" output-of="sort_by_count_trace.c"
tally 1: s[0] = m, cnt[m] becomes 1
tally 2: s[1] = i, cnt[i] becomes 1
tally 3: s[2] = s, cnt[s] becomes 1
tally 4: s[3] = s, cnt[s] becomes 2
tally 5: s[4] = i, cnt[i] becomes 2
tally 6: s[5] = s, cnt[s] becomes 3
tally 7: s[6] = s, cnt[s] becomes 4
tally 8: s[7] = i, cnt[i] becomes 3
tally 9: s[8] = p, cnt[p] becomes 1
tally 10: s[9] = p, cnt[p] becomes 2
tally 11: s[10] = i, cnt[i] becomes 4
kinds (4): i=4 m=1 p=2 s=4
compare 1: i (count 4) and m (count 1) -> i first
compare 2: p (count 2) and s (count 4) -> s first
compare 3: i (count 4) and s (count 4) -> i first
compare 4: m (count 1) and s (count 4) -> s first
compare 5: m (count 1) and p (count 2) -> p first
sorted kinds: i=4 s=4 p=2 m=1
write 1: i x 4, s[0..3] = iiii
write 2: s x 4, s[0..7] = iiiissss
write 3: p x 2, s[0..9] = iiiisssspp
write 4: m x 1, s[0..10] = iiiissssppm
result: iiiissssppm
```

</details>

### Cost and edge cases {#lc451-cost}

**Time.** The tally is one pass of $n$ steps. Collecting the kinds scans 256 slots. The sort handles $k \le 256$ items in $O(k \log k)$ steps, which is at most about $256 \times 8$, a constant. The write pass is $n$ steps. The total is $O(n + 256)$, which is linear in $n$. Compare this with $n^2 \log n$ for the brute force.

**Space.** The tables `cnt` and `kinds` have a fixed size, so the extra space is $O(1)$ in $n$.

**Edge cases.**
- An empty text: all counts are 0, `kinds` is empty and the text stays empty.
- One character repeated, such as "aaaa": one kind and nothing to sort.
- All characters different: every count is 1, and the result is the characters in code order.
- Uppercase and lowercase letters have different codes, so "A" and "a" are different kinds. If the problem treats them as equal, convert them first.
- Ties: any order is allowed by the problem, and the code order makes the result predictable.

> [!NOTE] Interview corner
> **What to say aloud.** Sorting all the characters with a counting comparison is quadratic. I count once, so each count is a table lookup. Since there are only 256 kinds of character, I sort the kinds, not the characters, and write each kind out by its count. That is linear in the length of the text.
>
> **Follow-ups.** Can you avoid the comparison sort entirely? Yes. Make buckets indexed by the count, where a count is at most $n$, put each kind in its bucket, and read the buckets from $n$ down to 1. That is linear with no sort at all. What about Unicode? The table is then as large as the number of symbols, or use a hash map. Is the result stable? Equal-count characters follow the tie rule you choose.
>
> **Classic mistakes.** Indexing the table with a plain `char`, which may be negative. Sorting the characters instead of the kinds. Forgetting to clear `cnt` between calls. Writing the result into a buffer too short for the text.

<Quiz id="q3" />

## What both problems rely on {#rules-and-counts}

Both solutions start by asking what the sort key really is. In the first problem the key is a pair rule, $ab$ against $ba$, and the work is to show that the rule is a consistent order, after which the library sort does the rest. In the second the key is a count, and the work is to make counting cheap by tallying once and sorting only the kinds.

The comparison rule costs $O(n \log n)$ comparisons, and the counting version costs a pass over the text because the number of kinds is bounded. When a problem says "sort by", it is worth asking whether the key can be computed once, whether two items can be compared directly by a rule, and whether the keys come from a small range.

<Quiz id="q4" />
