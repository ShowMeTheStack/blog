---
title: "Array Basics 3: Third Largest Distinct Value, Shortest Span of the Most Frequent Value and More"
slug: "array-basics-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three single-pass array problems: the third largest distinct value, the shortest stretch that repeats the most frequent value as often as the whole array does, and the smallest distance between two words in a list. Each keeps a small summary while scanning once."
tags: [data-structures, algorithms, interview-problems, array-basics, c]
series: "Data Structures and Algorithms"
series_order: 8
teaches: [lc414-third-maximum-number, lc697-degree-of-an-array, lc243-shortest-word-distance]
mentions: [dynamic-array]
prerequisites: [dynamic-arrays-and-amortized-analysis, array-basics-problems-2]
merged_from: []
---

The last chapter of this array series uses three tools that appeared earlier. A single pass with a running summary gave the best trade in [the first chapter](/array-basics-problems-1). A value used as an index into a second array gave the marking trick in [the second chapter](/array-basics-problems-2). Inserting into a sorted array by shifting the larger cells aside comes from [the array chapter](/dsa-arrays#insert-delete), and the cost of arrays that live in one block of memory is in [dynamic arrays and amortized analysis](/dynamic-arrays-and-amortized-analysis).

Each of the three problems below is solved by exactly one of these tools. The third largest distinct value uses a sorted array of capacity three, the shortest stretch of full degree uses counters indexed by the value, and the closest pair of words uses two running positions. Every solution reads the input once.

## The third largest distinct value {#lc414}

Practise it on LeetCode: 414. Third Maximum Number.

An array holds at least one integer, and repeats are allowed. The task is to return the third largest distinct value. If the array has fewer than three distinct values, the task is to return the largest value.

Take the array 5 9 5 2 9 7. Its distinct values, from largest to smallest, are 9, 7, 5 and 2, so the third largest is 5. Counting the repeats would give 9, 9, 7 and a third largest of 7, which is a different question. The second example is 4 4 6. It has only two distinct values, 6 and 4, so the answer is the largest value, 6.

### Brute force {#lc414-brute}

The direct approach sorts a copy of the array with the largest value first. It then walks the sorted copy and counts a new distinct value each time a cell differs from its left neighbour. The walk returns the cell where the count reaches three, and it returns the first cell if the count never gets there.

The sort in the program below is an insertion sort: it takes each value in turn and slides it left past smaller values until it is in place. The value in cell $i$ may slide past all $i$ values before it, so the number of slides is at most $1 + 2 + \dots + (n-1) = n(n-1)/2$. For the six values of our example that is at most 15. The cost grows as $\Theta(n^2)$, or as $\Theta(n \log n)$ with a library sort, and the copy needs $\Theta(n)$ extra memory. The program prints the same answers as the solution further down.

<details><summary>Brute force program</summary>

```c title="third_max_brute.c"
#include <stdio.h>
#define BMAX 100

/* brute force: sort a copy, biggest first, then walk it counting
   the distinct values until the third one */
int third_max_brute(const int a[], int n)
{
    int b[BMAX], i, j, t, seen;
    for (i = 0; i < n; i++)
        b[i] = a[i];
    for (i = 1; i < n; i++) {
        t = b[i];
        for (j = i - 1; j >= 0 && b[j] < t; j--)
            b[j + 1] = b[j];
        b[j + 1] = t;
    }
    seen = 1;
    for (i = 1; i < n; i++) {
        if (b[i] != b[i - 1])
            seen++;
        if (seen == 3)
            return b[i];
    }
    return b[0];
}

int main(void)
{
    int a[6] = {5, 9, 5, 2, 9, 7};
    int b[3] = {4, 4, 6};
    printf("5 9 5 2 9 7: %d\n", third_max_brute(a, 6));
    printf("4 4 6: %d\n", third_max_brute(b, 3));
    return 0;
}
```

```text output-of="third_max_brute.c"
5 9 5 2 9 7: 5
4 4 6: 6
```

</details>

### The key observation {#lc414-idea}

Sorting everything is more than the question needs, because only the three largest distinct values matter. Suppose the scan has seen some of the array and keeps the three largest distinct values so far in a small array `top`, sorted from largest to smallest, together with a counter `have` that says how many of its cells are filled. A new value falls into one of three cases.

1. It equals a value already in `top`. It is a repeat and changes nothing.
2. It is smaller than all three values in a full `top`. It can never become the third largest, so it is ignored.
3. Otherwise it belongs somewhere in `top`. The smaller values move one cell to the right to make room, the new value is written, and if `top` was full the smallest value drops out.

The third case is the insertion by shifting from [the array chapter](/dsa-arrays#insert-delete), applied to an array whose capacity is three. Each new value costs a constant amount of work, so one pass is enough. The counter `have` is needed because the values may be any `int`, including the smallest one. A starting value such as "minus infinity" in the empty cells would collide with a real input.

### The solution in C {#lc414-code}

The loop in `third_max` handles one value `a[i]` per round.

- The `while` loop moves `j` past every filled cell of `top` that holds a larger value. It stops at the first cell whose value is not larger, or at `have` if all filled cells are larger. This `j` is the place where `a[i]` belongs.
- If `j` is 3, the value is smaller than all three stored values, and `continue` skips it. This can only happen when `have` is 3.
- If `top[j]` equals `a[i]`, the value is a repeat. The test `j < have` comes first so that an unfilled cell is never read.
- Otherwise `have` grows when there was a free cell, the `for` loop shifts `top[j]` to `top[have - 1]` one cell to the right, and `a[i]` is written at `top[j]`. When `top` was full, the shift starts from cell 2 and overwrites the smallest value, which is the one that drops out.
- After the loop, a full `top` has the third largest in `top[2]`. Otherwise fewer than three distinct values were seen, and the largest, `top[0]`, is returned.

The three initial zeros only give the array a defined content. The counter `have` decides which cells are valid.

```c id="lc414-core"
int third_max(const int a[], int n)
{
    int top[3] = {0, 0, 0}, have = 0, i, j, t;
    for (i = 0; i < n; i++) {
        j = 0;
        while (j < have && top[j] > a[i])
            j++;
        if (j == 3)
            continue;
        if (j < have && top[j] == a[i])
            continue;
        if (have < 3)
            have++;
        for (t = have - 1; t > j; t--)
            top[t] = top[t - 1];
        top[j] = a[i];
    }
    return have == 3 ? top[2] : top[0];
}
```

<details><summary>Full program</summary>

```c title="third_max.c"
#include <stdio.h>

/* a holds n >= 1 values, repeats allowed. The third largest
   distinct value; the largest if there are fewer than 3. */
int third_max(const int a[], int n)
{
    int top[3] = {0, 0, 0}, have = 0, i, j, t;
    for (i = 0; i < n; i++) {
        j = 0;
        while (j < have && top[j] > a[i])
            j++;
        if (j == 3)
            continue;
        if (j < have && top[j] == a[i])
            continue;
        if (have < 3)
            have++;
        for (t = have - 1; t > j; t--)
            top[t] = top[t - 1];
        top[j] = a[i];
    }
    return have == 3 ? top[2] : top[0];
}

int main(void)
{
    int a[6] = {5, 9, 5, 2, 9, 7};
    int b[3] = {4, 4, 6};
    printf("5 9 5 2 9 7: %d\n", third_max(a, 6));
    printf("4 4 6: %d\n", third_max(b, 3));
    return 0;
}
```

</details>

```text id="lc414-out" output-of="third_max.c"
5 9 5 2 9 7: 5
4 4 6: 6
```

<SeeLink src="verify/see/third_max.c" output="lc414-out" label="Step through this in See" />

### Trace on our example {#lc414-trace}

The trace shows `top` after each value of the first array, 5 9 5 2 9 7.

1. The value 5 finds `have` equal to 0, so `j` is 0. It is inserted and `top` is 5.
2. The value 9 is larger than 5, so `j` is 0. The 5 shifts to cell 1 and `top` is 9 5.
3. The second 5 gives `j` equal to 1, because 9 is larger and 5 is not. Cell 1 already holds 5, so it is a repeat and is skipped.
4. The value 2 passes both stored values, so `j` is 2. It goes into the free third cell and `top` is 9 5 2.
5. The second 9 gives `j` equal to 0 and matches `top[0]`, so it is skipped.
6. The value 7 gives `j` equal to 1. The 5 moves to cell 2, which overwrites the 2, and `top` becomes 9 7 5.

The answer is `top[2]`, which is 5. For the second array, 4 4 6, the first 4 fills `top` with 4, the second 4 is a repeat, and the 6 goes in front, giving 6 4. Only two cells are filled, so the answer is `top[0]`, which is 6.

<details><summary>Trace of the run</summary>

```text id="lc414-trace" output-of="third_max_trace.c"
a = 5 9 5 2 9 7
i=0 a[i]=5: j=0, insert, have=1, top = 5
i=1 a[i]=9: j=0, insert, have=2, top = 9 5
i=2 a[i]=5: j=1, repeat of top[1], skip
i=3 a[i]=2: j=2, insert, have=3, top = 9 5 2
i=4 a[i]=9: j=0, repeat of top[0], skip
i=5 a[i]=7: j=1, insert (2 drops out), have=3, top = 9 7 5
answer: top[2] = 5
a = 4 4 6
i=0 a[i]=4: j=0, insert, have=1, top = 4
i=1 a[i]=4: j=0, repeat of top[0], skip
i=2 a[i]=6: j=0, insert, have=2, top = 6 4
answer: only 2 distinct, top[0] = 6
```

</details>

### Cost and edge cases {#lc414-cost}

For each value the `while` loop makes at most three comparisons, because `j` cannot go beyond `have`, which is at most 3. The shift moves at most two values. The work per value is therefore bounded by a constant $c$, and the whole scan costs at most $c \cdot n$ steps, which is $\Theta(n)$. The only variables are `top`, `have`, `i`, `j` and `t`, so the extra space is $\Theta(1)$. The brute force needs $\Theta(n^2)$ time with insertion sort and $\Theta(n)$ extra space.

Edge cases:

- One element, such as 7, or all elements equal, such as 3 3 3. Only one distinct value is seen, `have` stays at 1 and the answer is `top[0]`.
- Exactly three distinct values in rising order, such as 1 2 3. Each new value is larger than all stored ones, and the answer is the smallest, 1.
- A repeat in the middle, such as 2 2 3 1. The second 2 is skipped and the answer is 1.
- The values -2147483648, 0 and 2147483647. The answer is the smallest `int`. A sentinel equal to that value would make the function mistake an empty cell for a real one, and the counter `have` avoids the problem.
- All negative values, such as -1 -2 -3 -4. The distinct values from the top are -1, -2 and -3, so the answer is -3.
- An empty array is outside the statement. The code would return 0, so a caller must check the length first.

> [!NOTE] Interview corner
> **What to say aloud.** Sorting a copy costs $n \log n$ time and extra memory. Only the three largest distinct values matter, so I keep a sorted array of three and insert each value by shifting, skipping repeats. That is $O(n)$ time and $O(1)$ space. I count the filled cells instead of using a minus-infinity marker, because the input may contain the smallest `int`.
>
> **Usual follow-ups.**
> - The $k$-th largest distinct value: the same sorted array with capacity $k$. A value costs up to $k$ comparisons and shifts, so the total is $O(nk)$, which suits a small $k$.
> - A stream of values: the same code works, because nothing except `top` and `have` is stored.
> - Repeats counted as separate values: remove the repeat test.
> - A `long` input: the idea is unchanged, and the counter still avoids the sentinel problem.
>
> **Classic mistakes.**
> - Not skipping repeats, so that 4 4 6 returns 4 where the answer is 6.
> - Returning `top[2]` when `have` is below 3.
> - Starting the cells at the smallest `int` and then failing on an input that contains it.
> - Shifting in the wrong direction, so that a cell is overwritten before it has been moved.

<Quiz id="q1" />

<Quiz id="q2" />

## Shortest stretch of full degree {#lc697}

Practise it on LeetCode: 697. Degree of an Array.

The degree of an array is the largest number of times any one value appears in it. Given an array of small non-negative integers, in our version from 0 to 999, the task is to find the length of the shortest contiguous stretch whose degree equals the degree of the whole array.

In the array 3 5 3 5 5 8 3 the value 3 appears 3 times and so does the value 5, while 8 appears once. The degree is 3. A stretch with degree 3 must contain all copies of 3 or all copies of 5. The copies of 3 run from cell 0 to cell 6, a stretch of length 7. The copies of 5 run from cell 1 to cell 4, a stretch of length 4. The answer is 4.

### Brute force {#lc697-brute}

First count every value to find the degree $D$ of the whole array. Then for every start cell $i$, grow a stretch one cell at a time to the right, counting as you go, until the stretch has degree $D$. The first cell $j$ where this happens gives a candidate of length $j - i + 1$, and the smallest candidate wins.

Every start clears all 1000 counters and then visits up to $n$ cells, so the cost is $\Theta(n(n + V))$ with $V = 1000$ the number of possible values. The cell visits alone grow with the square of $n$: doubling the length of the array multiplies them by four. The program prints 4 for our example, the same as the solution below.

<details><summary>Brute force program</summary>

```c title="shortest_span_brute.c"
#include <stdio.h>
#define BMAXV 1000

/* brute force: find the degree D of the whole array; then for every
   start i grow the stretch to the right until its degree reaches D */
int shortest_span_brute(const int a[], int n)
{
    int cnt[BMAXV], i, j, v, deg = 0, d, best = n;
    for (v = 0; v < BMAXV; v++)
        cnt[v] = 0;
    for (i = 0; i < n; i++) {
        cnt[a[i]]++;
        if (cnt[a[i]] > deg)
            deg = cnt[a[i]];
    }
    for (i = 0; i < n; i++) {
        for (v = 0; v < BMAXV; v++)
            cnt[v] = 0;
        d = 0;
        for (j = i; j < n; j++) {
            cnt[a[j]]++;
            if (cnt[a[j]] > d)
                d = cnt[a[j]];
            if (d == deg) {
                if (j - i + 1 < best)
                    best = j - i + 1;
                break;
            }
        }
    }
    return best;
}

int main(void)
{
    int a[7] = {3, 5, 3, 5, 5, 8, 3};
    printf("3 5 3 5 5 8 3: %d\n", shortest_span_brute(a, 7));
    return 0;
}
```

```text output-of="shortest_span_brute.c"
3 5 3 5 5 8 3: 4
```

</details>

### The key observation {#lc697-idea}

A stretch with degree $D$ must contain $D$ copies of some value $v$. The shortest stretch that contains all the copies of $v$ starts at the first copy and ends at the last copy, so its length is the last position minus the first position plus 1. The task therefore reduces to finding, among the values that appear $D$ times, the one whose copies lie closest together.

A single pass can do this if it keeps, for every value, a count and the position of its first copy. When the scan reaches a copy of $v$ at position $i$, the stretch from the first copy of $v$ to $i$ holds `cnt[v]` copies of $v$. Two cases matter.

1. The count of $v$ rises above the best degree seen so far. The degree grows to this count, and the stretch from the first copy to $i$ becomes the best, replacing any shorter stretch that belonged to a lower degree.
2. The count of $v$ equals the current degree. This stretch is a competitor, and it wins if it is shorter.

If $v$ appears again later, its count rises above the degree and the first case discards this stretch. If it does not, the position $i$ was the last copy of $v$, so the stretch was the right one to consider. The counters are indexed by the value, which is the second tool from the introduction.

### The solution in C {#lc697-code}

The function starts by clearing the two arrays `cnt` and `first`, which are indexed by the value. The main loop then processes each cell.

- `cnt[v] == 0` means this is the first copy of `v`, so its position is stored in `first[v]`.
- `cnt[v]++` counts the copy.
- When the count exceeds `deg`, a new degree has been reached. The variable `best` is set to the span `i - first[v] + 1`, which replaces the old best even if the old one was shorter.
- When the count equals `deg` and the span is shorter than `best`, the span replaces `best`.
- Any other copy, with a count below `deg`, changes nothing.

The `+ 1` in the span is the usual difference between a count of cells and a difference of positions. The function assumes that every value lies between 0 and 999, so that it is a valid index.

```c id="lc697-core"
#define MAXV 1000

/* a holds n values from 0 to MAXV - 1. The degree of an array is
   the largest count of any one value. Returns the length of the
   shortest stretch of a whose degree equals the degree of a. */
int shortest_span(const int a[], int n)
{
    int cnt[MAXV], first[MAXV], i, v, deg = 0, best = 0;
    for (v = 0; v < MAXV; v++) {
        cnt[v] = 0;
        first[v] = 0;
    }
    for (i = 0; i < n; i++) {
        v = a[i];
        if (cnt[v] == 0)
            first[v] = i;
        cnt[v]++;
        if (cnt[v] > deg) {
            deg = cnt[v];
            best = i - first[v] + 1;
        } else if (cnt[v] == deg && i - first[v] + 1 < best)
            best = i - first[v] + 1;
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="shortest_span.c"
#include <stdio.h>
#define MAXV 1000

/* a holds n values from 0 to MAXV - 1. The degree of an array is
   the largest count of any one value. Returns the length of the
   shortest stretch of a whose degree equals the degree of a. */
int shortest_span(const int a[], int n)
{
    int cnt[MAXV], first[MAXV], i, v, deg = 0, best = 0;
    for (v = 0; v < MAXV; v++) {
        cnt[v] = 0;
        first[v] = 0;
    }
    for (i = 0; i < n; i++) {
        v = a[i];
        if (cnt[v] == 0)
            first[v] = i;
        cnt[v]++;
        if (cnt[v] > deg) {
            deg = cnt[v];
            best = i - first[v] + 1;
        } else if (cnt[v] == deg && i - first[v] + 1 < best)
            best = i - first[v] + 1;
    }
    return best;
}

int main(void)
{
    int a[7] = {3, 5, 3, 5, 5, 8, 3};
    printf("3 5 3 5 5 8 3: %d\n", shortest_span(a, 7));
    return 0;
}
```

</details>

```text id="lc697-out" output-of="shortest_span.c"
3 5 3 5 5 8 3: 4
```

<SeeLink src="verify/see/shortest_span.c" output="lc697-out" label="Step through this in See" />

### Trace on our example {#lc697-trace}

Each row of the trace reads one cell of 3 5 3 5 5 8 3 and shows the count of its value, the position of that value's first copy, the span, and the degree and best length after the step.

1. Cell 0 holds 3. Its count is 1, so the degree rises from 0 to 1, and the span 1 becomes the best.
2. Cell 1 holds 5 with count 1. The count equals the degree, and a span of 1 is not shorter than 1, so nothing changes.
3. Cell 2 holds 3 again. Its count is 2 and its first copy is at cell 0, so the span is 3. The degree rises to 2 and the best becomes 3.
4. Cell 3 holds 5 with count 2 and first copy at cell 1. The span is 3, which is not shorter than the best of 3, so nothing changes.
5. Cell 4 holds 5 with count 3. The span from cell 1 to cell 4 is 4, the degree rises to 3, and the best becomes 4. The earlier best of 3 belonged to degree 2 and is replaced.
6. Cell 5 holds 8 with count 1, which is below the degree, so it changes nothing.
7. Cell 6 holds 3 with count 3 and first copy at cell 0. The span is 7, which is not shorter than 4.

The answer is 4.

<details><summary>Trace of the run</summary>

```text id="lc697-trace" output-of="shortest_span_trace.c"
a = 3 5 3 5 5 8 3
 i  v  cnt[v]  first[v]  span  deg  best
 0  3       1         0     1    1     1   new degree
 1  5       1         1     1    1     1   same degree, not shorter
 2  3       2         0     3    2     3   new degree
 3  5       2         1     3    2     3   same degree, not shorter
 4  5       3         1     4    3     4   new degree
 5  8       1         5     1    3     4   below the degree
 6  3       3         0     7    3     4   same degree, not shorter
answer 4
```

</details>

### Cost and edge cases {#lc697-cost}

Clearing the two arrays takes $2V$ steps, and the loop does a constant amount of work for each of the $n$ cells. The total is $\Theta(n + V)$, which is $\Theta(n)$ when $V$ is a fixed constant such as 1000. The two arrays hold $V$ integers each, so the extra space is $\Theta(V)$ and does not depend on $n$.

Edge cases:

- An empty array returns 0, because `best` starts at 0 and the loop never runs.
- One element returns 1.
- All values distinct, such as 1 2 3 4. The degree is 1, and any single cell is a stretch of degree 1, so the answer is 1.
- All values equal, such as 2 2 2 2. The answer is the length of the whole array, 4.
- A tie on the degree, such as 1 2 2 1. Both values appear twice. The 1s span the whole array, with length 4, and the 2s span only 2, so the answer is 2. Only the tie rule finds this.
- The value 999 as an input. It is the last valid index of the counter arrays.
- Two values alternating with equal degree, such as 7 1 7 1 7 1. Both spans have length 5.

> [!NOTE] Interview corner
> **What to say aloud.** The degree is the highest frequency. A stretch with that degree must contain every copy of some top value, so it runs from that value's first position to its last. One pass with a count and a first position for each value does it, in $O(n + V)$ time. I update the best length when a count rises above the degree, and also when it ties the degree with a shorter span.
>
> **Usual follow-ups.**
> - Return the stretch itself: store `first[v]` and `i` whenever `best` changes.
> - Negative values: add an offset equal to the smallest possible value so the index is not negative.
> - Values spread over a huge range: two arrays of that size no longer fit, and the lookup from value to count and first position needs a different structure.
> - Why `i` is the last position of `v` when the count ties the degree: the next copy of `v` would raise the degree, and the first case would take over.
>
> **Classic mistakes.**
> - Computing the degree first and then scanning all pairs of positions, which costs $n^2$.
> - Ignoring ties, so that 1 2 2 1 answers 4.
> - Not replacing `best` when the degree grows, so a shorter span of a lower degree survives.
> - Writing `i - first[v]` without the `+ 1`.
> - Using the value as an index without checking that it is in range.

<Quiz id="q3" />

## Closest positions of two words {#lc243}

Practise it on LeetCode: 243. Shortest Word Distance.

A list holds $n$ words, repeats allowed, together with two different words `w1` and `w2` that both occur in it. The task is to find the smallest distance between a position of `w1` and a position of `w2`, where the distance of positions $p$ and $q$ is $|p - q|$.

In the list cat dog owl owl fox cat dog cat fox, numbered from 0, the word dog sits at positions 1 and 6 and fox sits at positions 4 and 8. The four pairs give the distances 3, 7, 2 and 2, so for dog and fox the answer is 2.

### Brute force {#lc243-brute}

Take every position that holds `w1` and compare it with every position that holds `w2`, keeping the smallest distance. In the worst case a large share of the cells hold one word or the other, and the double loop makes about $n^2$ comparisons of words. The cost is $\Theta(n^2)$. The program prints 2 for our example, the same as the solution below.

<details><summary>Brute force program</summary>

```c title="word_gap_brute.c"
#include <stdio.h>
#include <string.h>

/* brute force: every position i of w1 against every position j
   of w2, keep the smallest distance */
int word_gap_brute(const char *words[], int n,
                   const char *w1, const char *w2)
{
    int i, j, d, best = n;
    for (i = 0; i < n; i++) {
        if (strcmp(words[i], w1) != 0)
            continue;
        for (j = 0; j < n; j++) {
            if (strcmp(words[j], w2) != 0)
                continue;
            d = i > j ? i - j : j - i;
            if (d < best)
                best = d;
        }
    }
    return best;
}

int main(void)
{
    const char *w[9] = {"cat", "dog", "owl", "owl", "fox",
                        "cat", "dog", "cat", "fox"};
    printf("dog to fox: %d\n", word_gap_brute(w, 9, "dog", "fox"));
    return 0;
}
```

```text output-of="word_gap_brute.c"
dog to fox: 2
```

</details>

### The key observation {#lc243-idea}

Walk through the list from left to right. At a copy of `w1`, the nearest copy of `w2` on its left is the last `w2` passed so far, because every earlier `w2` is farther away. The nearest copy of `w2` on its right will be found later, when the walk reaches it, and at that moment the `w1` on its left is the last `w1` passed. Every closest pair is therefore noticed at the moment its second member is read.

So the walk keeps only two numbers, the position of the last `w1` and the position of the last `w2`. Whenever it meets either word it updates the matching position and, if both words have been seen, compares the distance between the two positions with the best so far.

### The solution in C {#lc243-code}

The positions `p1` and `p2` start at -1, which means "not seen yet". The value of `best` starts at `n`, because no two positions in a list of $n$ words are $n$ apart, so any real distance replaces it.

- `strcmp(words[i], w1) == 0` compares the text of two words and gives 0 when they are equal. Comparing the pointers with `==` would compare addresses, and two equal words could sit at different addresses.
- A copy of `w1` sets `p1`, a copy of `w2` sets `p2`, and any other word runs `continue` and skips the rest of the round.
- The condition `p1 >= 0 && p2 >= 0` makes sure that both words have been seen, so that -1 is never used as a position.
- The distance is the larger position minus the smaller one. The conditional expression gives the absolute value, because `w2` may come before `w1`.

The solution uses `strcmp`, which is declared in `string.h`, and the complete program includes that header.

```c id="lc243-core"
int word_gap(const char *words[], int n,
             const char *w1, const char *w2)
{
    int i, p1 = -1, p2 = -1, d, best = n;
    for (i = 0; i < n; i++) {
        if (strcmp(words[i], w1) == 0)
            p1 = i;
        else if (strcmp(words[i], w2) == 0)
            p2 = i;
        else
            continue;
        if (p1 >= 0 && p2 >= 0) {
            d = p1 > p2 ? p1 - p2 : p2 - p1;
            if (d < best)
                best = d;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="word_gap.c"
#include <stdio.h>
#include <string.h>

/* words[0..n-1], with repeats. w1 and w2 are different words that
   both occur. The smallest distance between a w1 and a w2. */
int word_gap(const char *words[], int n,
             const char *w1, const char *w2)
{
    int i, p1 = -1, p2 = -1, d, best = n;
    for (i = 0; i < n; i++) {
        if (strcmp(words[i], w1) == 0)
            p1 = i;
        else if (strcmp(words[i], w2) == 0)
            p2 = i;
        else
            continue;
        if (p1 >= 0 && p2 >= 0) {
            d = p1 > p2 ? p1 - p2 : p2 - p1;
            if (d < best)
                best = d;
        }
    }
    return best;
}

int main(void)
{
    const char *w[9] = {"cat", "dog", "owl", "owl", "fox",
                        "cat", "dog", "cat", "fox"};
    printf("dog to fox: %d\n", word_gap(w, 9, "dog", "fox"));
    return 0;
}
```

</details>

```text id="lc243-out" output-of="word_gap.c"
dog to fox: 2
```

<SeeLink src="verify/see/word_gap.c" output="lc243-out" label="Step through this in See" />

### Trace on our example {#lc243-trace}

Our example has nine words, but only four of them change anything.

1. Position 1 holds dog. The value of `p1` becomes 1, `p2` is still -1, and no pair exists yet.
2. Position 4 holds fox. The value of `p2` becomes 4, and the distance between 1 and 4 is 3, so `best` becomes 3.
3. Position 6 holds dog. The value of `p1` becomes 6, and the distance to 4 is 2, so `best` becomes 2.
4. Position 8 holds fox. The value of `p2` becomes 8, and the distance between 6 and 8 is 2, which does not improve `best`.

The remaining cells hold cat or owl and are skipped. The answer is 2.

<details><summary>Trace of the run</summary>

```text id="lc243-trace" output-of="word_gap_trace.c"
words = cat dog owl owl fox cat dog cat fox
w1 = dog, w2 = fox, best starts at n = 9
i=1 dog: p1=1, p2=-1, no pair yet
i=4 fox: p1=1, p2=4, distance 3, best=3
i=6 dog: p1=6, p2=4, distance 2, best=2
i=8 fox: p1=6, p2=8, distance 2, not better
answer 2
```

</details>

### Cost and edge cases {#lc243-cost}

Every cell costs at most two calls of `strcmp` plus a constant amount of other work, so the time is $\Theta(n)$ calls, each of which costs the length of a word. The variables `p1`, `p2`, `d`, `best` and `i` take $\Theta(1)$ space. The brute force needs $\Theta(n^2)$ comparisons.

Edge cases:

- A list of two words, such as cat dog. The distance is 1.
- The two words at the two ends, such as cat owl owl owl dog. The distance is $n - 1$, here 4.
- `w2` before `w1`, such as dog owl cat with `w1` equal to cat. The positions give a negative difference, so the absolute value is needed. Here the answer is 2.
- Runs of equal words, such as cat cat cat dog dog dog. The last cat meets the first dog and the answer is 1.
- A word of one kind on both sides of a run of the other kind, such as dog cat cat cat cat dog. The answer is still 1.

> [!NOTE] Interview corner
> **What to say aloud.** The brute force compares every position of `w1` with every position of `w2`, which is $n^2$. While walking once, the nearest copy of the other word is always the last one passed. I keep the last position of each word, check the distance whenever I meet either word, and finish in $O(n)$ time and $O(1)$ space.
>
> **Usual follow-ups.**
> - Many queries on the same list: record the sorted positions of every word once. For a query, walk the two position lists with one index each and always advance the index that points at the smaller position, which takes time proportional to the two list lengths.
> - The two words may be equal: keep the previous position of that word and compare each new copy with it.
> - A word may be missing: return $n$ or -1 and state the choice.
> - Case or punctuation differences: normalise the words before comparing.
>
> **Classic mistakes.**
> - Comparing strings with `==` instead of `strcmp`.
> - Starting `best` at 0, so that nothing can improve it.
> - Subtracting positions without the absolute value.
> - Reading `p2` while it is still -1.
> - Resetting `p1` or `p2` after a match.

<Quiz id="q4" />

## What the three scans keep {#shared}

Each problem here replaced a sort or a double loop by a small amount of state kept during one scan. The third largest distinct value needed three cells with insertion by shifting. The shortest stretch of full degree needed a count and a first position for every value, indexed by the value. The closest pair of words needed two positions, each overwritten by a later copy of the same word. In all three cases the question to ask is which values from the past can still change the answer, and the answer is a short list.

As a last exercise, change `word_gap` so that it also works when `w1` and `w2` are the same word. The only new information the walk needs is the position of the previous copy of that word.

<Quiz id="q5" />
