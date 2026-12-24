---
title: "Two Pointers, Round 2, 9: Pairing the Heaviest with the Lightest and Run-Length Compression In Place"
slug: "two-pointers-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems on two pointers. The first pairs the lightest and the heaviest passenger to use the fewest boats, and the second compresses runs of equal characters inside the same array."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 201
teaches: [lc881-boats-to-save-people, lc443-string-compression]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, two-pointers-problems-8]
merged_from: []
---

[Two pointers](/array-problem-patterns#two-sum-sorted) uses two indices that only move in one direction each, so the work grows with the length of the array and not with the number of pairs of positions. Two shapes appear again and again. In the first, the indices start at the two ends of a sorted array and move inwards, as in the search for a pair with a given sum. In the second, a [read pointer and a write pointer](/array-problem-patterns#read-write) both move to the right, and the write pointer never gets ahead of the read pointer.

This chapter has one problem for each shape. The first problem uses the two-ends shape with a greedy decision at every step: the lightest and the heaviest person are paired whenever they fit in one boat. The second uses the reader and writer shape, with the twist that the writer may put down more than one character for each group the reader examines.

## Fewest boats, two seats each {#lc881}

Practise it on LeetCode: 881. Boats to Save People.

A group of $n$ people wants to cross a river. The weight of person $k$ is `w[k]`, and every single weight is at most `limit`. A boat carries at most 2 people, and the total weight in a boat must be at most `limit`. The task is to find the fewest boats that carry everyone.

Our example has the weights 6, 2, 5, 3, 7, 4, 1 and `limit` 7. The answer is 4 boats: the person of weight 7 goes alone, then 1 and 6 share a boat, then 2 and 5, then 3 and 4. Three boats cannot work. Each boat holds at most 2 people, so 7 people need at least $\lceil 7/2 \rceil = 4$ boats, and the plan above reaches that bound.

### Brute force {#lc881-brute}

Try every plan. Take the first person still on the shore. That person either rides alone or shares a boat with one of the other people on the shore whose weight still fits. Recurse on whoever is left, and keep the smallest number of boats found. The program below does exactly this.

The number of plans grows like the number of ways to pair people up. If $T(n)$ counts the plans for $n$ people, the first person is alone, leaving $T(n-1)$ plans, or has one of $n-1$ partners, leaving $T(n-2)$ plans each, so $T(n) = T(n-1) + (n-1)\,T(n-2)$. This gives $T(7) = 232$ plans for our example, $T(12) = 140{,}152$ for twelve people, and the growth is exponential after that. The weight limit removes some of these plans, but the search still tries them before it knows they fail. The program is fine for ten people and hopeless for fifty thousand.

<details><summary>Brute force program</summary>

```c title="boats_brute.c"
#include <stdio.h>

/* Brute force: the first person still on the shore goes alone, or with
   any other person who still fits; try every choice, keep the fewest. */
static int fewest(const int w[], int n, int limit, int used[], int left)
{
    int i, j, best;
    if (left == 0)
        return 0;
    for (i = 0; used[i]; i++)
        ;
    used[i] = 1;
    best = 1 + fewest(w, n, limit, used, left - 1);
    for (j = i + 1; j < n; j++)
        if (!used[j] && w[i] + w[j] <= limit) {
            int b;
            used[j] = 1;
            b = 1 + fewest(w, n, limit, used, left - 2);
            if (b < best)
                best = b;
            used[j] = 0;
        }
    used[i] = 0;
    return best;
}

int boats_brute(const int w[], int n, int limit)
{
    int used[64], i;
    for (i = 0; i < n; i++)
        used[i] = 0;
    return fewest(w, n, limit, used, n);
}

int main(void)
{
    int w[] = {6, 2, 5, 3, 7, 4, 1};
    printf("%d boats\n", boats_brute(w, 7, 7));
    return 0;
}
```

```text output-of="boats_brute.c"
4 boats
```

</details>

### The key observation {#lc881-idea}

Sort the weights first. Now look at the heaviest person, `w[j]`, and the lightest, `w[i]`.

If even the lightest person cannot share a boat with the heaviest one, nobody can, because every other partner is at least as heavy as the lightest. The heaviest person goes alone.

If the lightest person fits with the heaviest, then pairing them is never worse than any other plan. Here is the exchange argument. Take any best plan. Suppose the heaviest person rides with $x$ (or alone) and the lightest rides with $y$ (or alone). Swap the partners: put the lightest with the heaviest, and put $x$ with $y$. The new pair of the lightest and the heaviest fits by assumption. The pair $x$ and $y$ weighs `w[x] + w[y]`, and since $y$ is no heavier than the heaviest person, this is at most `w[x] + w[j]`, which was a legal boat. So the swapped plan is legal and uses the same number of boats, and a best plan exists that contains our choice.

Each step of the loop therefore retires the heaviest person, and also the lightest one when they fit together. After the sort, at most $n$ steps are needed.

### The solution in C {#lc881-code}

The function sorts the weights with `qsort`, using a comparison function that returns $-1$, $0$ or $1$ without subtracting the values, so it cannot overflow. Then `i` marks the lightest person still waiting and `j` the heaviest. In each round of the loop, the heaviest person takes a boat, which is the `j--` and the `count++`. If the lightest person fits with them, `i++` sends that person along. The loop condition is `i <= j` so that a last single person, when `i` equals `j`, still gets a boat.

```c id="lc881-core"
static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Sorts w. A boat carries at most 2 people and at most
   limit in weight; every w[i] <= limit. Returns the
   fewest boats that carry everyone. */
int boats(int w[], int n, int limit)
{
    int i = 0, j = n - 1, count = 0;
    qsort(w, n, sizeof w[0], cmp_int);
    while (i <= j) {
        if (w[i] + w[j] <= limit)
            i++;
        j--;
        count++;
    }
    return count;
}
```

<details><summary>Full program</summary>

```c title="boats.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Sorts w. A boat carries at most 2 people and at most
   limit in weight; every w[i] <= limit. Returns the
   fewest boats that carry everyone. */
int boats(int w[], int n, int limit)
{
    int i = 0, j = n - 1, count = 0;
    qsort(w, n, sizeof w[0], cmp_int);
    while (i <= j) {
        if (w[i] + w[j] <= limit)
            i++;
        j--;
        count++;
    }
    return count;
}

int main(void)
{
    int w[] = {6, 2, 5, 3, 7, 4, 1};
    printf("%d boats\n", boats(w, 7, 7));
    return 0;
}
```

</details>

```text id="lc881-out" output-of="boats.c"
4 boats
```

<SeeLink src="verify/see/boats.c" output="lc881-out" label="Step through this in See" />

### Trace on our example {#lc881-trace}

After sorting, the weights are 1 to 7 in order, with `i` at 0 and `j` at 6. In step 1 the lightest and heaviest weigh 1 and 7, a total of 8, which is above the limit 7. The person of weight 7 goes alone, `j` becomes 5 and the count is 1. In step 2 the weights 1 and 6 total 7, exactly the limit, so they share a boat. Both pointers move, so `i` is 1 and `j` is 4, and the count is 2. Step 3 pairs 2 and 5, again with total 7, leaving `i` at 2 and `j` at 3. Step 4 pairs 3 and 4, which total 7 as well, so the count reaches 4. Now `i` is 3 and `j` is 2, the test `i <= j` fails and the loop ends.

<details><summary>Trace of the run</summary>

```text id="lc881-trace" output-of="trace_boats.c"
sorted: 1 2 3 4 5 6 7   limit 7
step  i  j  w[i] w[j]  w[i]+w[j]  boat          count
   1  0  6     1    7          8  7 alone          1
   2  0  5     1    6          7  1 and 6          2
   3  1  4     2    5          7  2 and 5          3
   4  2  3     3    4          7  3 and 4          4
4 boats
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc881-cost}

The sort takes $O(n \log n)$ time. After it, `j` decreases by 1 in every round and never moves back, so there are at most $n$ rounds with constant work each. The sort dominates, and the total is $O(n \log n)$. The extra memory is the few variables `i`, `j` and `count`, which is $O(1)$ if the sort works in place. For $n = 50{,}000$ people this means at most 50,000 pointer steps plus the work of the sort, against an exponential number of plans for the brute force.

Edge cases come from the loop test. With nobody in the group, `j` starts at $-1$, the loop does not run and the answer is 0. With one person, `i` and `j` are both 0, the loop runs once and the answer is 1. When nobody can share, as for the weights 4 4 4 4 with limit 7, every round sends one person alone and four boats are needed. When all the weights are equal and a pair fits, as for 1 1 1 1 with limit 2, the answer is 2 boats, and a pair that weighs exactly the limit still fits because the test uses `<=`. The weights 1 2 3 4 5 6 with limit 7 give a perfect chain of pairs, 1 with 6, 2 with 5 and 3 with 4, so 3 boats. The statement promises that every weight is at most `limit`, and the solution relies on it, so say this promise aloud. Since both weights in a pair are at most `limit`, the sum `w[i] + w[j]` cannot overflow as long as twice the limit fits in an `int`.

> [!NOTE] Interview corner
> **Say aloud:** "Sort. The heaviest person rides alone or with the lightest. If the lightest does not fit with them, nobody does, and if the lightest fits, pairing them is never worse, by an exchange argument. One pass after the sort, so $O(n \log n)$ in total."
>
> **Follow-ups:** the proof of the greedy choice, which is the swap of partners in any best plan; a boat with 3 seats, where this greedy choice no longer works and the problem becomes a much harder packing problem; small integer weights, where a counting sort replaces `qsort` and the time becomes $O(n + \text{limit})$.
>
> **Classic mistakes:** looping while `i < j`, which leaves the last single person without a boat; pairing the heaviest person with the next heaviest instead of the lightest; using `<` instead of `<=` for the limit, which refuses a pair that fits exactly; forgetting to sort first.

<Quiz id="q1" />

## Compressing runs in place {#lc443}

Practise it on LeetCode: 443. String Compression.

A character array `s` has length $n$ and contains only letters. Replace every run of equal consecutive characters by the character followed by the length of the run written in decimal digits. A run of length 1 gets no digit. The work must happen in the same array with constant extra memory, and the function returns the new length. Only `s[0..new-1]` matters afterwards.

Our example is `bbbaacdddd`, with $n = 10$. It becomes `b3a2cd4`, which has 7 characters: `bbb` turns into `b3`, `aa` into `a2`, `c` stays `c`, and `dddd` turns into `d4`. A run of 12 letters `a` followed by one `b` becomes `a12b`, because a count of 10 or more is written with several digits.

### Brute force {#lc443-brute}

The easy way builds the answer in a second buffer. For every run, a second loop finds where the run ends, the character is appended, and the digits of the count are appended after it. The digits come out with the least significant first, so they are reversed. At the end the buffer is copied back into `s`.

This takes $O(n)$ time, so the time is not the problem. The buffer takes $O(n)$ extra memory, and the statement forbids that. The point of this exercise is to do the same job inside the array.

<details><summary>Brute force program</summary>

```c title="compress_brute.c"
#include <stdio.h>

/* Reference: builds the compressed text in a separate buffer out
   (for every run, find its end with a second loop, then write the
   character and its count), then copies it back. Returns the length. */
int compress_brute(char s[], int n)
{
    char out[256];
    int i, j, m = 0;
    for (i = 0; i < n; i = j) {
        int run, p, q;
        char tmp;
        for (j = i; j < n && s[j] == s[i]; j++)
            ;
        run = j - i;
        out[m++] = s[i];
        if (run > 1) {
            p = m;
            while (run > 0) {
                out[m++] = (char)('0' + run % 10);
                run /= 10;
            }
            for (q = m - 1; p < q; p++, q--) {
                tmp = out[p];
                out[p] = out[q];
                out[q] = tmp;
            }
        }
    }
    for (i = 0; i < m; i++)
        s[i] = out[i];
    return m;
}

int main(void)
{
    char s[] = "bbbaacdddd";
    int n = compress_brute(s, 10), t;
    for (t = 0; t < n; t++)
        putchar(s[t]);
    printf("\n%d chars\n", n);
    return 0;
}
```

```text output-of="compress_brute.c"
b3a2cd4
7 chars
```

</details>

### The key observation {#lc443-idea}

Use a reader `i` and a writer `w`, both moving to the right. For each run, the reader counts its length `run` while it passes over the run. Then the writer puts down the character, and when `run` is greater than 1, the digits of `run`.

The question is whether the writer can overtake the reader and destroy characters that have not been read yet. It cannot. A run of length 1 becomes 1 character. A run of length $r \ge 2$ becomes $1 + d(r)$ characters, where $d(r)$ is the number of digits of $r$. For $r = 2$ this is 2 characters, and for $r = 10$ it is 3, and in general $1 + d(r) \le r$ for every $r \ge 2$. So after each run the writer has produced no more characters than the reader has consumed, which means `w <= i`, and every write lands on a cell that was already read.

For the digits, the program peels them off with `run % 10` and `run / 10`. This produces the least significant digit first, so it keeps them in a small array and copies them out backwards.

### The solution in C {#lc443-code}

The first helper, `put_count`, writes the digits of a count at position `w` and returns the position after them. It stores each digit as `'0' + run % 10`, then copies the digits out in reverse order. The array `digits` has room for 10 digits, more than any `int` needs.

```c id="lc443-core"
/* Replaces every run of equal characters in s[0..n-1]
   by the character and, when the run is longer than 1,
   its length in digits. In place; returns the new
   length. */
int compress(char s[], int n)
{
    int i = 0, w = 0;
    while (i < n) {
        char c = s[i];
        int run = 0;
        while (i < n && s[i] == c) {
            i++;
            run++;
        }
        s[w++] = c;
        if (run > 1)
            w = put_count(s, w, run);
    }
    return w;
}
```

<details><summary>Full program</summary>

```c title="compress.c"
#include <stdio.h>

/* Writes the decimal digits of run at s[w..] and
   returns the position after them. */
static int put_count(char s[], int w, int run)
{
    char digits[10];
    int len = 0;
    while (run > 0) {
        digits[len++] = (char)('0' + run % 10);
        run /= 10;
    }
    while (len > 0)
        s[w++] = digits[--len];
    return w;
}

/* Replaces every run of equal characters in s[0..n-1]
   by the character and, when the run is longer than 1,
   its length in digits. In place; returns the new
   length. */
int compress(char s[], int n)
{
    int i = 0, w = 0;
    while (i < n) {
        char c = s[i];
        int run = 0;
        while (i < n && s[i] == c) {
            i++;
            run++;
        }
        s[w++] = c;
        if (run > 1)
            w = put_count(s, w, run);
    }
    return w;
}

int main(void)
{
    char s[] = "bbbaacdddd";
    int n = compress(s, 10), t;
    for (t = 0; t < n; t++)
        putchar(s[t]);
    printf("\n%d chars\n", n);
    return 0;
}
```

</details>

```text id="lc443-out" output-of="compress.c"
b3a2cd4
7 chars
```

<SeeLink src="verify/see/compress.c" output="lc443-out" label="Step through this in See" />

### Trace on our example {#lc443-trace}

The array is `bbbaacdddd`, so $n = 10$. Step 1 starts a run at `i` = 0 with the character `b`. The reader passes three letters, so `run` is 3, and `i` becomes 3. The writer puts `b` at position 0 and the digit 3 at position 1, which makes `w` equal to 2. The writer is behind the reader, since 2 is at most 3. Step 2 starts at `i` = 3 with `a` and a run of 2. The writer writes `a2` at positions 2 and 3, and now `i` is 5 and `w` is 4. Step 3 starts at `i` = 5 with `c` and a run of 1, so only the letter is written, at position 4. Then `i` is 6 and `w` is 5. Step 4 starts at `i` = 6 with `d` and a run of 4. The pair `d4` goes to positions 5 and 6, so `i` is 10 and `w` is 7. The reader has reached the end, the first 7 characters are `b3a2cd4` and the function returns 7. The cells after position 6 still hold old letters, but they are no longer part of the answer, so the program prints only the first 7 characters.

<details><summary>Trace of the run</summary>

```text id="lc443-trace" output-of="trace_compress.c"
s = "bbbaacdddd", n = 10
step  run starts at i  char  run  written at w  s[0..w) after
   1                0     b    3  b3    at 0    b3   (i now 3, w now 2)
   2                3     a    2  a2    at 2    b3a2   (i now 5, w now 4)
   3                5     c    1  c     at 4    b3a2c   (i now 6, w now 5)
   4                6     d    4  d4    at 5    b3a2cd4   (i now 10, w now 7)
b3a2cd4
7 chars
```

</details>

### Cost and edge cases {#lc443-cost}

Every character is read once, because `i` only moves forward, so the reader makes $n$ steps in all. Every output cell is written once, and since `w <= i` there are at most $n$ writes. The digit loop costs as many steps as the count has digits, and a count is at most $n$, so this is a small amount compared with the length of the run it describes. The total time is $O(n)$. The extra memory is `c`, `run`, `i`, `w` and the array `digits`, which is $O(1)$. The easy way also takes $O(n)$ time, and it needs $O(n)$ extra memory.

Edge cases follow from the rule above. An empty array gives length 0 because the loop does not run. A single character stays as it is. A string with no run longer than 1, such as `ab`, does not change. The string `aa` becomes `a2`, which has the same length as the input. A run of 2 is the shortest run that receives a digit, and this shows that the result may be as long as the input but never longer. The string `aaaaaaaaaaaab` gives `a12b`, and `abbbbbbbbbbbb` gives `ab12`, so a count of two digits works at the start and at the end. A run of 100 equal letters gives a letter followed by `100`, which is 4 characters. The statement promises that the input has only letters. If digits were allowed, `a2` could mean a run of 2 or the characters `a` and `2`, and the output would be ambiguous. A run of 1 must not receive a 1, because then the output could be twice as long as the input, and the writer would overtake the reader.

> [!NOTE] Interview corner
> **Say aloud:** "A reader and a writer. For each run I count its length, write the character, and write the digits when the run is longer than 1. A run never gets longer when compressed, since $1 + d(r) \le r$ for $r \ge 2$, so the writer never passes the reader and in place is safe. $O(n)$ time and $O(1)$ extra memory."
>
> **Follow-ups:** why in place is safe, which is the inequality above; runs of 10 or more, which is why the digits are collected and reversed; the decoder, which reads a letter and then the digits that follow it, and which only works when the input has no digits of its own.
>
> **Classic mistakes:** writing a 1 for single characters, which can make the output longer than the input; writing the digits in reverse order, so that 12 comes out as 21; writing the count as the single character `'0' + run`, which fails for runs of 10 or more; returning `n` instead of `w`; calling `strlen` on the array after compression, since there is no terminator at the new end.

<Quiz id="q3" />

## The two pointer shapes again {#shapes}

The boat problem used the two-ends shape. After a sort, the lightest and the heaviest person decide each step, and the exchange argument shows that the greedy choice loses nothing. The loop runs while `i <= j` so that the last single person is counted. The compression problem used the reader and writer shape. The reader counts a run, the writer puts down the character and the digits, and the inequality $1 + d(r) \le r$ keeps the writer from passing the reader.

In both problems each pointer moves in one direction, so the number of steps is at most about $n$, and the brute force or the easy way is replaced by a pass with constant extra space (after the sort, in the first problem). A good way to practise is to print who shares each boat, to write the decoder for the compression and check that decoding gives the original string, and to solve the boat problem for weights up to 100 with a counting array in place of `qsort`. The next chapter reverses the words of a sentence in place and compares dotted version numbers.

<Quiz id="q4" />
