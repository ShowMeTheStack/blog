---
title: "Heaps 4: Ugly Numbers by Merging Streams and Rearranging So Neighbours Differ"
slug: "heaps-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two heap problems: producing the n-th number whose only prime factors are 2, 3 and 5 by merging three streams with a min-heap, and rearranging the letters of a string so that no two neighbours are equal with a max-heap of letter counts."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 96
teaches: [lc264-ugly-number-ii, lc767-reorganize-string]
mentions: [binary-heap, shape-property, heap-order-property, array-index-math]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-3]
merged_from: []
---

A [heap](/heaps-priority-queues-and-heapsort#binary-heap) stored in an array has its root at index 0, the children of index `i` at `2i + 1` and `2i + 2`, and the parent at `(i - 1) / 2`. A new value is appended and moved up with [sift up](/heaps-priority-queues-and-heapsort#sift-up). The root is removed by moving the last value to the front and pushing it down with [sift down](/heaps-priority-queues-and-heapsort#sift-down). Both take $O(\log n)$ time. A min-heap that holds the next unread value of each of several sorted streams always has the next value of the merged output at its root, which is the idea of [merging k sorted lists](/heaps-priority-queues-and-heapsort#k-way-merge). A max-heap serves a greedy rule of the form "always take the item with the most of something".

The first problem generates numbers in increasing order by merging three streams that are defined in terms of the output itself. The second one places the letters of a string with a max-heap so that equal letters never touch.

## The n-th 2-3-5 number {#lc264}

Practise it on LeetCode: 264. Ugly Number II.

A positive integer is called an ugly number when its only prime factors are 2, 3 and 5. The number 1 has no prime factors and counts as the first ugly number. The sequence therefore starts 1, 2, 3, 4, 5, 6, 8, 9, 10, 12, 15, 16, and so on. The numbers 7, 11, 13 and 14 are missing because each of them has a prime factor outside the set {2, 3, 5}. Given $n$ between 1 and 1690, the task is to return the $n$-th ugly number.

For $n = 10$ the answer is 12, the last number of the list 1, 2, 3, 4, 5, 6, 8, 9, 10, 12. The bound 1690 is chosen because the 1690th ugly number is 2123366400, the largest one that fits in a 32-bit `int`.

### Brute force {#lc264-brute}

The direct method tests the integers 1, 2, 3, and so on, one at a time. To test $x$, the function `is_ugly` divides out every factor 2, then every factor 3, then every factor 5, and the number is ugly when 1 is left. The counter `count` goes up for every ugly number found, and the loop stops when it reaches $n$.

The number of tests is the value of the answer itself. For $n = 10$ that is 12 tests, which is harmless. The sequence grows quickly, though: the 60th ugly number is 384 and the 300th is 82944. For $n = 1690$ the loop would test 2123366400 integers, and each test needs a few divisions, so the brute force is far too slow even for the largest allowed input.

<details><summary>Brute force program</summary>

```c title="ugly_brute.c"
/* brute force: test the integers 1, 2, 3, ... one by one and
   count the ones whose only prime factors are 2, 3 and 5 */
#include <stdio.h>

static int is_ugly(int x)
{
    while (x % 2 == 0)
        x /= 2;
    while (x % 3 == 0)
        x /= 3;
    while (x % 5 == 0)
        x /= 5;
    return x == 1;
}

int nth_ugly_brute(int n)
{
    int x = 0, count = 0;

    while (count < n) {
        x++;
        if (is_ugly(x))
            count++;
    }
    return x;
}

int main(void)
{
    int n;

    printf("n = 10: %d\n", nth_ugly_brute(10));
    printf("the first 15:");
    for (n = 1; n <= 15; n++)
        printf(" %d", nth_ugly_brute(n));
    printf("\n");
    return 0;
}
```

```text output-of="ugly_brute.c"
n = 10: 12
the first 15: 1 2 3 4 5 6 8 9 10 12 15 16 18 20 24
```

</details>

### The key observation {#lc264-idea}

Every ugly number except 1 is 2, 3 or 5 times a smaller ugly number $u$, because dividing out one prime factor leaves a number that still has only the primes 2, 3 and 5. The ugly numbers are therefore the merge of three sorted streams: all the ugly numbers multiplied by 2, all multiplied by 3, and all multiplied by 5. Each stream is sorted because multiplying by a fixed positive number keeps the order.

A min-heap performs this merge. Start with 1 in the heap. Pop the smallest value, which is the next ugly number, and push its three multiples $2u$, $3u$ and $5u$. Every ugly number is pushed at some point, because it is a multiple of a smaller ugly number that was popped earlier, and the heap always pops the smallest value that is waiting. The popped values therefore come out in increasing order and none is missed.

One detail needs care. The number 6 equals $2 \cdot 3$ and also $3 \cdot 2$, so it is pushed once when 3 is popped and once when 2 is popped. The same happens for every number with more than one way to be written as a product. Equal values sit next to each other in the sorted output, so a popped value that equals the previous one is a duplicate and is skipped.

### The solution in C {#lc264-code}

The listing shows `nth_ugly`. It uses the min-heap functions `push` and `pop` from the full program below, which are the usual sift up and sift down on an `int` array. The array `f` holds the three factors, `last` is the previously accepted value, and `count` is the number of ugly numbers found so far. The loop pops the smallest value `x`. If `x` equals `last`, the `continue` skips it, so a duplicate neither counts nor produces multiples again, which is correct because its multiples were pushed when the first copy was handled. Otherwise `x` is the next ugly number, and its three multiples go into the heap.

The test `x <= INT_MAX / f[t]` checks that `x * f[t]` fits in an `int` before the multiplication is done, because signed overflow is undefined behaviour in C. A multiple that is too large is dropped. This loses nothing: for $n \le 1690$ every answer is at most 2123366400, and a multiple that does not fit in an `int` is larger than that. The array `h` has room for `CAP` values. Every accepted number pushes 3 values and every pop removes 1, so the heap never holds more than $2n + 1$ values, and `CAP` of 4096 covers $n = 1690$, which needs 3381.

```c id="lc264-core"
/* the n-th number whose only prime factors are 2, 3
   and 5; the 1st is 1. Valid for n up to 1690 */
int nth_ugly(int n)
{
    static const int f[3] = {2, 3, 5};
    int h[CAP], size = 0, x = 1, last = 0, count = 0;
    int t;

    push(h, &size, 1);
    while (count < n) {
        x = pop(h, &size);
        if (x == last)      /* 6 = 2 * 3 = 3 * 2 */
            continue;
        last = x;
        count++;
        for (t = 0; t < 3; t++)
            if (x <= INT_MAX / f[t])
                push(h, &size, x * f[t]);
    }
    return x;
}
```

<details><summary>Full program</summary>

```c title="ugly.c"
#include <stdio.h>
#include <limits.h>

#define CAP 4096  /* the heap holds at most 2n + 1 */

static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

/* min-heap of ints in h[0..*n-1] */
static void push(int h[], int *n, int x)
{
    int i = *n, p;

    h[i] = x;
    (*n)++;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] <= h[i])
            break;
        swap(&h[p], &h[i]);
        i = p;
    }
}

static int pop(int h[], int *n)
{
    int top = h[0], i = 0, c;

    (*n)--;
    h[0] = h[*n];
    while (2 * i + 1 < *n) {
        c = 2 * i + 1;
        if (c + 1 < *n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
    return top;
}

/* the n-th number whose only prime factors are 2, 3
   and 5; the 1st is 1. Valid for n up to 1690 */
int nth_ugly(int n)
{
    static const int f[3] = {2, 3, 5};
    int h[CAP], size = 0, x = 1, last = 0, count = 0;
    int t;

    push(h, &size, 1);
    while (count < n) {
        x = pop(h, &size);
        if (x == last)      /* 6 = 2 * 3 = 3 * 2 */
            continue;
        last = x;
        count++;
        for (t = 0; t < 3; t++)
            if (x <= INT_MAX / f[t])
                push(h, &size, x * f[t]);
    }
    return x;
}

int main(void)
{
    int n;

    printf("n = 10: %d\n", nth_ugly(10));
    printf("the first 15:");
    for (n = 1; n <= 15; n++)
        printf(" %d", nth_ugly(n));
    printf("\n");
    printf("n = 1690: %d\n", nth_ugly(1690));
    return 0;
}
```

</details>

```text id="lc264-out" output-of="ugly.c"
n = 10: 12
the first 15: 1 2 3 4 5 6 8 9 10 12 15 16 18 20 24
n = 1690: 2123366400
```

<SeeLink src="verify/see/ugly.c" output="lc264-out" label="Step through this in See" />

### Trace on our example {#lc264-trace}

The trace uses $n = 10$. It prints the heap in array order after every pop.

- The heap starts as `[1]`. Pop 1: it is the first ugly number, and 2, 3, 5 are pushed.
- Pop 2 is the second number and pushes 4, 6, 10. Pop 3 is the third number and pushes 6, 9, 15. The value 6 is now in the heap twice.
- Pop 4 and pop 5 give the fourth and fifth numbers. They push 8, 12, 20 and 10, 15, 25.
- Pop 6 is the sixth number and pushes 12, 18, 30. The next pop is 6 again, which equals `last`, so it is skipped and pushes nothing.
- Pop 8 is the seventh number. The value 7 never appeared in the heap, because it is not 2, 3 or 5 times any ugly number. Pop 9 is the eighth number.
- Pop 10 is the ninth number. A second 10 follows, because $10 = 2 \cdot 5 = 5 \cdot 2$ was pushed when 2 was popped and again when 5 was popped, so it is skipped.
- Pop 12 is the tenth number, and the loop ends.

In all there are 12 pops, 10 accepted numbers and 2 skipped duplicates. The largest size of the heap during the run is 19.

<details><summary>Trace of the run</summary>

```text id="lc264-trace" output-of="ugly_trace.c"
start: heap [1]
pop 1: number 1, push 2 3 5  heap [2 3 5]
pop 2: number 2, push 4 6 10  heap [3 5 4 6 10]
pop 3: number 3, push 6 9 15  heap [4 5 9 6 6 10 15]
pop 4: number 4, push 8 12 20  heap [5 6 8 12 6 10 9 15 20]
pop 5: number 5, push 10 15 25  heap [6 6 8 10 15 10 9 15 12 20 25]
pop 6: number 6, push 12 18 30  heap [6 10 8 12 12 10 9 15 25 20 15 18 30]
pop 6: same as the last one, skip        heap [8 10 9 12 12 10 30 15 25 20 15 18]
pop 8: number 7, push 16 24 40  heap [9 10 10 12 12 16 30 15 25 20 15 18 24 40]
pop 9: number 8, push 18 27 45  heap [10 12 10 15 12 16 18 40 25 20 15 18 24 30 27 45]
pop 10: number 9, push 20 30 50  heap [10 12 16 15 12 18 18 20 25 20 15 45 24 30 27 40 30 50]
pop 10: same as the last one, skip        heap [12 12 16 15 15 18 18 20 25 20 50 45 24 30 27 40 30]
pop 12: number 10, push 24 36 60  heap [12 15 16 20 15 18 18 24 25 20 50 45 24 30 27 40 30 36 60]
the 10th number is 12
largest heap size for n = 10: 19
```

</details>

### Cost and edge cases {#lc264-cost}

Each accepted number pushes three values, so the heap receives at most $3n + 1$ values in all, counting the initial 1. Every pop removes a value that was pushed, so there are at most $3n + 1$ pops as well. The heap holds at most $2n + 1$ values, and a push or a pop moves one value along one path of height $O(\log n)$. The time is $O(n \log n)$ and the space is $O(n)$. For $n = 1690$ this means at most 5071 pushes and 5071 pops on a heap of at most 3381 values, which is a few tens of thousands of steps, against 2123366400 tests for the brute force.

Edge cases:

- $n = 1$: the first pop returns 1 and the loop ends, so the answer is 1.
- $n = 7$: the answer is 8, the first place where the sequence has a gap, because 7 is missing.
- $n = 11$: the answer is 15, because 13 and 14 are missing.
- Fast growth: $n = 60$ gives 384 and $n = 300$ gives 82944.
- $n = 1690$: the answer 2123366400 fits in an `int`, and the guard `x <= INT_MAX / f[t]` keeps the multiples of the last values from overflowing.
- Values of $n$ below 1 or above 1690 are outside the problem. In an interview, say that the function would reject them, because the 1691st ugly number does not fit in a 32-bit `int`.

> [!NOTE] Interview corner
> **What to say aloud.** "Every ugly number after 1 is 2, 3 or 5 times a smaller one, so the ugly numbers are the merge of three sorted streams. I merge them with a min-heap: pop the smallest, which is the next ugly number, push its three multiples, and skip a popped value that equals the previous one. The time is $O(n \log n)$, the space is $O(n)$, and I guard the multiplication against overflow."
>
> **Usual follow-ups.** Can it be done in $O(n)$ time? Yes, with three indices into the sequence being built: the next number is the smallest of $2u[i_2]$, $3u[i_3]$ and $5u[i_5]$, and every index whose candidate equals that smallest value moves forward by one, which also removes the duplicates. What if the primes are given in a list of $m$ primes? The same heap works with $m$ multiples per pop, or $m$ indices without a heap. How can duplicates be avoided without comparing with `last`? Push a multiple only when it has not been pushed before, which needs a set of the values seen, or use the three indices rule.
>
> **Classic mistakes.** Counting a duplicate such as 6 twice; testing the integers one by one for large $n$; multiplying without the overflow guard; a heap array that is too small; and confusing the $n$-th ugly number with the ugly numbers up to $n$.

<Quiz id="q1" />
<Quiz id="q2" />
<Quiz id="q3" />

## Rearrange so neighbours differ {#lc767}

Practise it on LeetCode: 767. Reorganize String.

A string of lowercase letters is given. Rearrange its letters so that no two letters standing next to each other are equal, and return the new string. Any valid arrangement is accepted. If no arrangement exists, the function reports failure and returns the empty string.

Take `banana`, which has three a, one b and two n. One valid arrangement is `anaban`. The string `aaab` has three a and one b, and it cannot be arranged: the three a need at least two other letters between them, and only one other letter exists.

### Brute force {#lc767-brute}

The direct method tries the arrangements one by one in alphabetical order. At each position it tries the letters from `a` to `z` that still have copies and differ from the previous letter, and it goes deeper by recursion. When all positions are filled it stops, and when a position has no usable letter it goes back and tries the next letter at the position before. This finds the alphabetically first valid arrangement, `abanan` for `banana`, which is valid and different from the answer of the heap solution.

The cost is the number of arrangements visited, up to $n!$ for $n$ letters. A string of 6 letters has at most 720 arrangements, and 10 letters have up to 3628800. A string of 100000 letters is out of reach, so the brute force is only useful for tiny inputs.

<details><summary>Brute force program</summary>

```c title="rearrange_brute.c"
/* brute force: try the arrangements of the letters one by one
   (in alphabetical order, each distinct arrangement once) and
   stop at the first one with no 2 equal neighbours */
#include <stdio.h>
#include <string.h>

static int n;
static int count[26];
static char buf[64];

/* fill buf[pos..n-1]; 1 once a valid one is done */
static int extend(int pos)
{
    int c;

    if (pos == n)
        return 1;
    for (c = 0; c < 26; c++) {
        if (count[c] == 0)
            continue;
        if (pos > 0 && buf[pos - 1] == 'a' + c)
            continue;     /* would repeat a letter */
        count[c]--;
        buf[pos] = (char)('a' + c);
        if (extend(pos + 1))
            return 1;
        count[c]++;
    }
    return 0;
}

int rearrange_brute(const char *s, char out[])
{
    int c;

    for (c = 0; c < 26; c++)
        count[c] = 0;
    for (n = 0; s[n] != '\0'; n++)
        count[s[n] - 'a']++;
    if (extend(0)) {
        buf[n] = '\0';
        strcpy(out, buf);
        return 1;
    }
    out[0] = '\0';
    return 0;
}

int main(void)
{
    static const char *tests[] = {"banana", "aaab", "aab", "a"};
    char out[64];
    int t;

    for (t = 0; t < 4; t++) {
        if (rearrange_brute(tests[t], out))
            printf("%s -> %s\n", tests[t], out);
        else
            printf("%s -> impossible\n", tests[t]);
    }
    return 0;
}
```

```text output-of="rearrange_brute.c"
banana -> abanan
aaab -> impossible
aab -> aba
a -> a
```

</details>

### The key observation {#lc767-idea}

The letter in danger is the one with the most copies left, because it has the fewest ways to avoid touching itself. A greedy rule handles it: at every position, place the letter with the most copies left, except the letter placed just before. A max-heap ordered by copies left returns that letter in time proportional to the logarithm of its size, and the size is at most 26.

The rule needs one extra piece. After a letter is placed, it must not be chosen for the next position. It is therefore taken out of the heap and held aside for one step. At the next step, the held letter goes back into the heap with its reduced count, after the new letter has been chosen. If the heap runs empty while the held letter still has copies, nothing else can separate them, and no arrangement exists.

There is also a quick test of feasibility. Copies of one letter must stand on positions that are not adjacent, and a string of $n$ positions has room for at most $(n + 1) / 2$ such positions (integer division). For `banana`, $n = 6$ and the most frequent letter a has 3 copies, which equals $(6 + 1) / 2 = 3$, so an arrangement can exist. For `aaab`, $n = 4$ allows at most $(4 + 1) / 2 = 2$ copies, and a has 3. The greedy rule succeeds exactly when this condition holds. The reason is that the letter with the most copies never has more than half of the remaining positions, rounded up, and placing it first keeps that true for the rest of the string.

### The solution in C {#lc767-code}

Each heap entry is a `struct letter` with the letter `ch` and the number of copies `left`. The function `before` defines the order of the max-heap: the entry with more copies left comes out first, and entries with equal counts are ordered by the smaller letter, which only makes the output deterministic. The functions `sift_up` and `sift_down` are the usual ones with `before` as the comparison and appear in the full program.

The function `rearrange` first counts the letters of `s` in `count`. It then pushes one entry for every letter that occurs, so the heap has at most 26 entries. The variable `prev` is the held letter, and it starts with `left` equal to 0 so that nothing is held. Every round of the main loop takes the root into `cur`, removes it from the heap with the last entry and a `sift_down`, appends its letter to `out`, and lowers its count. Only then is `prev` pushed back, if it still has copies, and `cur` becomes the new `prev`. The order matters: the held letter returns to the heap after the choice has been made, so the letter just placed cannot be chosen again at once. When the loop ends because the heap is empty, a `prev` with copies left means that the string cannot be arranged, and the function returns 0 with an empty `out`.

```c id="lc767-fill"
/* write the letters of s into out so that no 2
   neighbours are equal: 1 if done, 0 if impossible
   (out is then the empty string) */
int rearrange(const char *s, char out[])
{
    struct letter h[26], cur, prev;
    int count[26], size = 0, pos = 0, c;

    for (c = 0; c < 26; c++)
        count[c] = 0;
    for (pos = 0; s[pos] != '\0'; pos++)
        count[s[pos] - 'a']++;
    for (c = 0; c < 26; c++)
        if (count[c] > 0) {
            h[size].ch = (char)('a' + c);
            h[size].left = count[c];
            sift_up(h, size);
            size++;
        }
```

The second part is the main loop, which takes the most frequent letter that is not the one just placed.

```c id="lc767-place"
    prev.ch = '-';
    prev.left = 0;
    pos = 0;
    while (size > 0) {
        cur = h[0];
        h[0] = h[size - 1];
        size--;
        sift_down(h, size, 0);
        out[pos++] = cur.ch;
        cur.left--;
        if (prev.left > 0) {
            h[size] = prev;
            sift_up(h, size);
            size++;
        }
        prev = cur;
    }
    out[pos] = '\0';
    if (prev.left > 0) {
        out[0] = '\0';
        return 0;
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="rearrange.c"
#include <stdio.h>

struct letter {
    char ch;
    int left;      /* copies still to place */
};

/* 1 if x comes out of the heap before y: more copies
   left, or the same number and the smaller letter */
static int before(const struct letter *x,
                  const struct letter *y)
{
    if (x->left != y->left)
        return x->left > y->left;
    return x->ch < y->ch;
}

static void swap(struct letter *x, struct letter *y)
{
    struct letter t = *x;
    *x = *y;
    *y = t;
}

/* max-heap by before: the root has most left */
static void sift_up(struct letter h[], int i)
{
    int p;

    while (i > 0) {
        p = (i - 1) / 2;
        if (!before(&h[i], &h[p]))
            break;
        swap(&h[i], &h[p]);
        i = p;
    }
}

static void sift_down(struct letter h[], int n,
                      int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && before(&h[c + 1], &h[c]))
            c++;
        if (!before(&h[c], &h[i]))
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

/* write the letters of s into out so that no 2
   neighbours are equal: 1 if done, 0 if impossible
   (out is then the empty string) */
int rearrange(const char *s, char out[])
{
    struct letter h[26], cur, prev;
    int count[26], size = 0, pos = 0, c;

    for (c = 0; c < 26; c++)
        count[c] = 0;
    for (pos = 0; s[pos] != '\0'; pos++)
        count[s[pos] - 'a']++;
    for (c = 0; c < 26; c++)
        if (count[c] > 0) {
            h[size].ch = (char)('a' + c);
            h[size].left = count[c];
            sift_up(h, size);
            size++;
        }
    prev.ch = '-';
    prev.left = 0;
    pos = 0;
    while (size > 0) {
        cur = h[0];
        h[0] = h[size - 1];
        size--;
        sift_down(h, size, 0);
        out[pos++] = cur.ch;
        cur.left--;
        if (prev.left > 0) {
            h[size] = prev;
            sift_up(h, size);
            size++;
        }
        prev = cur;
    }
    out[pos] = '\0';
    if (prev.left > 0) {
        out[0] = '\0';
        return 0;
    }
    return 1;
}

int main(void)
{
    static const char *tests[] = {"banana", "aaab", "aab", "a"};
    char out[64];
    int t;

    for (t = 0; t < 4; t++) {
        if (rearrange(tests[t], out))
            printf("%s -> %s\n", tests[t], out);
        else
            printf("%s -> impossible\n", tests[t]);
    }
    return 0;
}
```

</details>

```text id="lc767-out" output-of="rearrange.c"
banana -> anaban
aaab -> impossible
aab -> aba
a -> a
```

<SeeLink src="verify/see/rearrange.c" output="lc767-out" label="Step through this in See" />

### Trace on our example {#lc767-trace}

The trace prints the heap as `letter:copies left`. For `banana` the counts are a 3, b 1, n 2, and the heap built from them has a:3 at the root.

- Step 1: take a. Two copies are left, the output is `a`, and a:2 is held. The heap contains n:2 and b:1.
- Step 2: the root is n:2. Take n, output `an`, put the held a:2 back, and hold n:1. The heap is a:2 and b:1.
- Step 3: take a, output `ana`, put n:1 back, and hold a:1. Now b:1 and n:1 have the same count, so the smaller letter b is the root.
- Step 4: take b, output `anab`, put a:1 back, and hold b:0.
- Step 5: the heap has a:1 and n:1, and a is smaller. Take a, output `anaba`. The held b has no copies left and is not returned. The held entry is now a:0.
- Step 6: take n, output `anaban`. The held entry is n:0 and the heap is empty. Nothing is left over, so the answer is `anaban`.

For `aaab` the heap starts as a:3 and b:1. Step 1 takes a and holds a:2. Step 2 takes b, output `ab`, puts a:2 back and holds b:0. Step 3 takes a, output `aba`, and holds a:1. The heap is now empty while a still has 1 copy, so the function reports that the arrangement is impossible.

<details><summary>Trace of the run</summary>

```text id="lc767-trace" output-of="rearrange_trace.c"
rearrange banana
  counts: a 3 b 1 n 2 (n = 6, a letter may have at most 3 copies)
  built: heap [a:3 b:1 n:2]
  step 1: take a (2 left after this), out = a, hold a:2, heap [n:2 b:1]
  step 2: take n (1 left after this), out = an, put a:2 back, hold n:1, heap [a:2 b:1]
  step 3: take a (1 left after this), out = ana, put n:1 back, hold a:1, heap [b:1 n:1]
  step 4: take b (0 left after this), out = anab, put a:1 back, hold b:0, heap [a:1 n:1]
  step 5: take a (0 left after this), out = anaba, b has no copies left, hold a:0, heap [n:1]
  step 6: take n (0 left after this), out = anaban, a has no copies left, hold n:0, heap []
  done: anaban
rearrange aaab
  counts: a 3 b 1 (n = 4, a letter may have at most 2 copies)
  built: heap [a:3 b:1]
  step 1: take a (2 left after this), out = a, hold a:2, heap [b:1]
  step 2: take b (0 left after this), out = ab, put a:2 back, hold b:0, heap [a:2]
  step 3: take a (1 left after this), out = aba, b has no copies left, hold a:1, heap []
  the heap is empty but a still has 1 copy: impossible
```

</details>

### Cost and edge cases {#lc767-cost}

Counting the letters takes $O(n)$ time. The heap never has more than 26 entries, so it has at most 5 levels, and each of the $n$ rounds makes one removal and at most one insertion, each of constant cost. The total time is $O(n)$, and the extra space is the 26 counters and the heap, apart from the output. The brute force is $O(n!)$ in the worst case. For a string of 100000 letters the heap solution makes about 100000 rounds of two operations on at most 5 levels.

Edge cases:

- The empty string: the loop does not run, nothing is held, and the result is the empty string with success.
- One letter, `a`: the answer is `a`.
- Two equal letters, `aa`: the letter a has 2 copies and the limit is $(2 + 1) / 2 = 1$, so the answer is impossible.
- The boundary case: `aab` has 2 copies of a and a limit of $(3 + 1) / 2 = 2$, and the answer is `aba`. The string `aaaabbcc` has 4 copies of a and a limit of 4, so a takes every other position and the answer is `abacabac`.
- Equal counts, as in `aabb`, give `abab`.
- Only lowercase letters are allowed. A capital letter or a digit would make `s[pos] - 'a'` index outside `count`, so an interview answer should say that other characters are rejected first. The array `out` needs room for the letters and the terminating zero.

> [!NOTE] Interview corner
> **What to say aloud.** "I use a greedy rule with a max-heap ordered by copies left: place the letter with the most copies left, except the one I just placed, which waits one step. The heap has at most 26 entries, so the whole algorithm is $O(n)$. If the heap is empty while the held letter still has copies, no arrangement exists, and that happens exactly when some letter occurs more than $(n + 1) / 2$ times."
>
> **Usual follow-ups.** Prove the limit $(n + 1) / 2$: equal letters need gaps between them, so the copies fit only in positions 1, 3, 5, and so on. Can it be done without a heap? Yes: sort the letters by count, fill the even positions 0, 2, 4, and so on with the most frequent letter and then the others in order, and then continue with the odd positions. What if equal letters must be at least $k$ apart? Use the same greedy rule with a queue of the $k - 1$ letters that are waiting, instead of a single held letter. Does the greedy rule give the alphabetically smallest arrangement? No, as the brute force shows with `abanan` against `anaban`; that needs backtracking.
>
> **Classic mistakes.** Pushing the held letter back before taking the root, which lets the same letter come out twice in a row; forgetting the held letter when the loop ends, which loses copies; using $n / 2$ instead of $(n + 1) / 2$ as the limit, which makes `aab` look impossible; returning a partial string when the answer is impossible; and putting a letter back into the heap without its reduced count.

<Quiz id="q4" />
<Quiz id="q5" />

## What the heap decides in each problem {#decides}

Both problems let a heap make a choice that would otherwise need a scan. In the first problem the heap holds the next candidates of three streams, and its root is the smallest of them, so the output is produced in order without testing the integers in between. In the second problem the heap holds the letters ordered by copies left, and its root is the most urgent letter. In the first problem a min-heap of up to $2n + 1$ values gives $O(n \log n)$ time. In the second the heap is limited to 26 letters, so every operation costs a constant and the total is $O(n)$.

As exercises, find the $n$-th number whose only prime factors come from a given list of primes, first with a heap and then with one index per prime. Then rearrange a string so that equal letters are at least $k$ places apart, and try the even and odd positions method on `banana` by hand.
