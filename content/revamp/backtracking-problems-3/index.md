---
title: "Backtracking 3: All Orderings and Orderings with Duplicates"
slug: "backtracking-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "This chapter writes every ordering of a list of numbers with backtracking, first for different numbers and then for a list in which values repeat and each distinct ordering must appear once."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 154
teaches: [lc46-permutations, lc47-permutations-ii]
mentions: [subsets-permutations-generation]
prerequisites: [backtracking, backtracking-problems-2]
merged_from: []
---

Backtracking builds an answer in one shared array. It [chooses a value, explores the rest, and unchooses the value](/backtracking#choose-explore-unchoose) when the recursive call returns, so the same array serves every branch of the search. The two chapters before this one built selections: a start index kept the chosen values in increasing order, and a skip line removed repeats when the list contained equal values ([subsets of a list with repeats](/backtracking-problems-2#lc90)).

Here the order of the values matters, so any value that has not been used yet may come next. Section 1 lists every ordering of $n$ different numbers, which is the [permutation problem](/backtracking#permutations) from the theory chapter. Section 2 lists every different ordering when some values repeat, using one extra test on top of the same search.

## Every arrangement of distinct numbers {#lc46}

Practise it on LeetCode: 46. Permutations.

Given $n$ different numbers in an array `a`, list every order in which they can be written. Order matters, so `4 6 9` and `6 4 9` are different arrangements. Our example is `a = {4, 6, 9}`. The values are not 0, 1 and 2 on purpose, so that an index and a value cannot be mistaken for each other.

Three numbers can be written in 6 orders, because there are 3 choices for the first place, then 2 for the second and 1 for the third: $3 \times 2 \times 1 = 6$. In general there are $n! = n \times (n-1) \times \dots \times 1$ arrangements. Four numbers give $4! = 24$ and ten numbers give $10! = 3{,}628{,}800$, so the answer is already large for small $n$, and no method can finish faster than the time it takes to write it out.

### Brute force {#lc46-brute}

The most direct method fills each of the $n$ places with any of the $n$ positions of `a`. That gives $n^n$ sequences of positions, which the program walks through like an odometer, with the last place turning fastest. A sequence is a real arrangement only when no position appears twice, which a pair check on the $n$ places decides in $O(n^2)$ time. The total work is $O(n^n \cdot n^2)$ to find $n!$ answers.

For $n = 3$ the odometer makes 27 sequences and keeps 6. For $n = 6$ it makes 46,656 sequences for 720 answers, and for $n = 8$ it makes 16,777,216 sequences for 40,320 answers. Almost every sequence repeats a position, and the program notices only after the whole sequence has been written.

<details><summary>Brute force program</summary>

```c title="permutations_brute.c"
#include <stdio.h>

#define MAXN 8

/* Tries every one of the n^n ways to choose, for each place,
   which position of a to copy (idx works like an odometer),
   and keeps the ways that never use a position twice. */
int permutations_brute(const int a[], int n,
                       int out[][MAXN])
{
    int idx[MAXN] = {0}, cnt = 0, i, j, ok;
    for (;;) {
        ok = 1;
        for (i = 0; i < n; i++)
            for (j = 0; j < i; j++)
                if (idx[i] == idx[j])
                    ok = 0;
        if (ok) {
            for (i = 0; i < n; i++)
                out[cnt][i] = a[idx[i]];
            cnt++;
        }
        i = n - 1;
        while (i >= 0 && idx[i] == n - 1)
            idx[i--] = 0;
        if (i < 0)
            break;
        idx[i]++;
    }
    return cnt;
}

int main(void)
{
    int a[] = {4, 6, 9};
    int out[6][MAXN];
    int cnt = permutations_brute(a, 3, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d arrangements\n", cnt);
    return 0;
}
```

```text output-of="permutations_brute.c"
4 6 9
4 9 6
6 4 9
6 9 4
9 4 6
9 6 4
6 arrangements
```

</details>

### The key observation {#lc46-idea}

A place can be filled only with a value that is not in the arrangement yet, so the search never needs to build a sequence that repeats a position. Keep one flag `used[i]` for each position `i` of `a`, which says whether `a[i]` is already inside the arrangement under construction. At depth `depth`, loop over all positions. For each unused one, mark it used, write `a[i]` into `cur[depth]`, recurse to fill the next place, and mark it unused again when the call returns. That last step restores the situation the loop started from, so the next `i` sees exactly the flags that the previous `i` saw.

When `depth` equals $n$ every place is filled and `cur` holds a complete arrangement, which is copied to the output. Every path of the search is a valid prefix of some arrangement, and no call is wasted on a repeated position. The flags are indexed by position and not by value, so negative values and large values need no special treatment.

### The solution in C {#lc46-code}

The search itself is the recursive function `place`, which fills place number `depth` and everything after it. The wrapper `permutations` shown here sets up the flags, the current arrangement and the counter, and returns the number of arrangements found. The helper `place` is in the full program below.

Read `place` from the top. The test `depth == n` is the base case: all places are filled, so the `n` values of `cur` are copied into row `*cnt` of `out` and the counter grows by one. The loop that follows tries every position from 0 to $n-1$. Positions with `used[i]` set are skipped. For a free position, the three lines `used[i] = 1`, `cur[depth] = a[i]` and the recursive call are the choose and explore steps. The line `used[i] = 0` after the call is the undo. Without it, every later branch would see positions that are marked used although they are no longer in `cur`.

The loop always starts at 0 and not at `depth`, because a value that sits earlier in `a` may well be unused at a later place. The rows come out in order of position in the input, so the first row is `a` itself, and the program never sorts. The next listing is the whole program, and the output on our example follows it.

```c id="lc46-core"
/* Stores every arrangement of the n different values of a.
   Returns how many there are (n factorial). */
int permutations(const int a[], int n,
                 int out[][MAXN])
{
    int used[MAXN] = {0}, cur[MAXN], cnt = 0;
    place(a, n, 0, used, cur, out, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="permutations.c"
#include <stdio.h>

#define MAXN 8

/* Fills place depth of the arrangement with every unused value.
   used[i] says whether a[i] is already inside cur. */
static void place(const int a[], int n, int depth,
                  int used[], int cur[],
                  int out[][MAXN], int *cnt)
{
    int i, j;
    if (depth == n) {
        for (j = 0; j < n; j++)
            out[*cnt][j] = cur[j];
        (*cnt)++;
        return;
    }
    for (i = 0; i < n; i++) {
        if (used[i])
            continue;
        used[i] = 1;
        cur[depth] = a[i];
        place(a, n, depth + 1, used, cur, out, cnt);
        used[i] = 0;
    }
}

/* Stores every arrangement of the n different values of a.
   Returns how many there are (n factorial). */
int permutations(const int a[], int n,
                 int out[][MAXN])
{
    int used[MAXN] = {0}, cur[MAXN], cnt = 0;
    place(a, n, 0, used, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int a[] = {4, 6, 9};
    int out[6][MAXN];
    int cnt = permutations(a, 3, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 3; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d arrangements\n", cnt);
    return 0;
}
```

</details>

```text id="lc46-out" output-of="permutations.c"
4 6 9
4 9 6
6 4 9
6 9 4
9 4 6
9 6 4
6 arrangements
```

<SeeLink src="verify/see/permutations.c" output="lc46-out" label="Step through this in See" />

### Trace on our example {#lc46-trace}

The trace below was produced by the same program with a print statement at each step. A line that starts with `call` and a number announces a new call and shows its `depth`, the `used` flags and the arrangement built so far. The indented lines belong to the call named at their start.

Call 1 has `depth=0`. It tries `i=0`, finds the value 4 free, marks it and calls itself. Call 2 skips `i=0` because 4 is used, takes 6 at `i=1`, and call 3 takes 9, the only free value left. Call 4 sees `depth==n` and saves the first arrangement, `4 6 9`. The lines that follow undo choices from the inside out: `used[2]=0` in call 3 and `used[1]=0` in call 2. Call 2 is then free to try `i=2`, which is the value 9, and it leads through calls 5 and 6 to the second arrangement `4 9 6`.

After that call 2 has tried all of its positions, so call 1 undoes `used[0]` and moves on to `i=1`, the value 6. Calls 7 to 11 give `6 4 9` and `6 9 4`. The last branch, starting with 9 at `i=2` in call 1, runs through calls 12 to 16 and gives `9 4 6` and `9 6 4`. The final line reports 6 arrangements and 16 calls. The 16 calls split by depth as 1 call at depth 0, 3 at depth 1, 6 at depth 2 and 6 at depth 3.

<details><summary>Trace of the run</summary>

```text id="lc46-trace" output-of="trace_permutations.c"
call 1: depth=0 used=[0 0 0] cur=[]
  call 1: i=0 a[i]=4 free, used[0]=1, cur[0]=4
call 2: depth=1 used=[1 0 0] cur=[4]
  call 2: i=0 a[i]=4 used, skip
  call 2: i=1 a[i]=6 free, used[1]=1, cur[1]=6
call 3: depth=2 used=[1 1 0] cur=[4 6]
  call 3: i=0 a[i]=4 used, skip
  call 3: i=1 a[i]=6 used, skip
  call 3: i=2 a[i]=9 free, used[2]=1, cur[2]=9
call 4: depth=3 used=[1 1 1] cur=[4 6 9] -> depth==n, save arrangement number 1, return
  call 3: back, used[2]=0 (undo)
  call 2: back, used[1]=0 (undo)
  call 2: i=2 a[i]=9 free, used[2]=1, cur[1]=9
call 5: depth=2 used=[1 0 1] cur=[4 9]
  call 5: i=0 a[i]=4 used, skip
  call 5: i=1 a[i]=6 free, used[1]=1, cur[2]=6
call 6: depth=3 used=[1 1 1] cur=[4 9 6] -> depth==n, save arrangement number 2, return
  call 5: back, used[1]=0 (undo)
  call 5: i=2 a[i]=9 used, skip
  call 2: back, used[2]=0 (undo)
  call 1: back, used[0]=0 (undo)
  call 1: i=1 a[i]=6 free, used[1]=1, cur[0]=6
call 7: depth=1 used=[0 1 0] cur=[6]
  call 7: i=0 a[i]=4 free, used[0]=1, cur[1]=4
call 8: depth=2 used=[1 1 0] cur=[6 4]
  call 8: i=0 a[i]=4 used, skip
  call 8: i=1 a[i]=6 used, skip
  call 8: i=2 a[i]=9 free, used[2]=1, cur[2]=9
call 9: depth=3 used=[1 1 1] cur=[6 4 9] -> depth==n, save arrangement number 3, return
  call 8: back, used[2]=0 (undo)
  call 7: back, used[0]=0 (undo)
  call 7: i=1 a[i]=6 used, skip
  call 7: i=2 a[i]=9 free, used[2]=1, cur[1]=9
call 10: depth=2 used=[0 1 1] cur=[6 9]
  call 10: i=0 a[i]=4 free, used[0]=1, cur[2]=4
call 11: depth=3 used=[1 1 1] cur=[6 9 4] -> depth==n, save arrangement number 4, return
  call 10: back, used[0]=0 (undo)
  call 10: i=1 a[i]=6 used, skip
  call 10: i=2 a[i]=9 used, skip
  call 7: back, used[2]=0 (undo)
  call 1: back, used[1]=0 (undo)
  call 1: i=2 a[i]=9 free, used[2]=1, cur[0]=9
call 12: depth=1 used=[0 0 1] cur=[9]
  call 12: i=0 a[i]=4 free, used[0]=1, cur[1]=4
call 13: depth=2 used=[1 0 1] cur=[9 4]
  call 13: i=0 a[i]=4 used, skip
  call 13: i=1 a[i]=6 free, used[1]=1, cur[2]=6
call 14: depth=3 used=[1 1 1] cur=[9 4 6] -> depth==n, save arrangement number 5, return
  call 13: back, used[1]=0 (undo)
  call 13: i=2 a[i]=9 used, skip
  call 12: back, used[0]=0 (undo)
  call 12: i=1 a[i]=6 free, used[1]=1, cur[1]=6
call 15: depth=2 used=[0 1 1] cur=[9 6]
  call 15: i=0 a[i]=4 free, used[0]=1, cur[2]=4
call 16: depth=3 used=[1 1 1] cur=[9 6 4] -> depth==n, save arrangement number 6, return
  call 15: back, used[0]=0 (undo)
  call 15: i=1 a[i]=6 used, skip
  call 15: i=2 a[i]=9 used, skip
  call 12: back, used[1]=0 (undo)
  call 12: i=2 a[i]=9 used, skip
  call 1: back, used[2]=0 (undo)
6 arrangements, 16 calls
```

</details>

### Cost and edge cases {#lc46-cost}

At depth $d$ the search has made $d$ choices, with $n$ options for the first, $n-1$ for the second and so on, so the number of calls at depth $d$ is $n(n-1)\cdots(n-d+1)$. For $n = 3$ this is $1 + 3 + 6 + 6 = 16$ calls, which matches the trace. The last two levels both have $n!$ calls, and the total is

$$\sum_{d=0}^{n} \frac{n!}{(n-d)!} = n! \sum_{k=0}^{n} \frac{1}{k!} < e \cdot n!,$$

so the number of calls is under $2.72 \cdot n!$. Each call runs a loop of $n$ steps, and each leaf copies $n$ values, so the time is $O(n \cdot n!)$. This matches the size of the output, which has $n!$ rows of $n$ values, so no method can be asymptotically faster. Apart from the output, the extra space is $O(n)$: the arrays `used` and `cur` and a recursion that is at most $n+1$ calls deep. The brute force needed $O(n^n \cdot n^2)$ time for the same answer.

Edge cases follow from the same reasoning.

- No numbers: `place` meets `depth == n` at once with $n = 0$ and saves one empty arrangement, so the answer is 1 arrangement and not 0. This agrees with $0! = 1$.
- One number: one arrangement.
- Negative numbers and large values such as 1000000 and -1000000 cause no trouble, because values are copied and never compared.
- Equal values are outside the statement. The search treats equal values at different positions as different choices, so a list such as `5 5` is written twice. The next problem repairs this.
- The programs fix `MAXN` at 8, so `out` has room for $8! = 40{,}320$ rows. A larger $n$ needs a larger array, and the factorial grows quickly.

> [!NOTE] Interview corner
> **What to say aloud.** "Every unused value may come next, so at each place I loop over all positions and keep a `used` array. I choose, explore and undo. The state is the depth, the `used` flags and the current arrangement. There are $n!$ answers of length $n$, so $O(n \cdot n!)$ time is optimal, and the extra space is $O(n)$."
>
> **Usual follow-ups.** What if values repeat? (Section 2: sort, then add a skip test.) Only the number of arrangements? (It is $n!$, no search needed.) A version without the `used` array? (Swap `a[depth]` with `a[i]`, recurse, swap back. It uses no flags, though the arrangements then come out in a different order.)
>
> **Classic mistakes.** Forgetting `used[i] = 0` after the call, so later branches see stale flags and arrangements go missing. Storing the pointer to `cur` instead of copying its values into the output. Starting the loop at `depth` instead of 0, which misses arrangements. Indexing `used` by value instead of by position, which breaks for negative or large values. Making `out` too small, since $n!$ grows very fast.

<Quiz id="q1" />

<Quiz id="q2" />

## Every different arrangement when values repeat {#lc47}

Practise it on LeetCode: 47. Permutations II.

You get $n$ numbers in an array `a`, and a value may occur more than once. List every different order in which they can be written. Two orders that read the same count as one arrangement, whichever copies of the equal values were used, and the arrangements are listed in dictionary order. Our example is `a = {6, 4, 4, 6}`, which is not sorted on purpose and has each value twice.

If all four values were different there would be $4! = 24$ orders. Swapping the two 4s changes nothing, and neither does swapping the two 6s, so each arrangement is counted $2! \times 2! = 4$ times among the 24, and there are $24 / 4 = 6$ different ones. In general the count is $n!$ divided by the product of $c!$ over the distinct values, where $c$ is the number of copies of that value.

### Brute force {#lc47-brute}

Run the search of the first problem as if all values were different, and keep an arrangement only when it differs from every arrangement kept earlier. That makes $n!$ arrangements and compares each one with up to $n!$ kept rows of $n$ values, which costs $O(n \cdot n! \cdot n!)$ in the worst case. The program sorts first, so that the output is in dictionary order.

For our example it makes 24 arrangements and keeps 6. With 8 values, four 1s and four 2s, it would make 40,320 arrangements to keep 70. The brute force does all the work of the first problem and then throws most of it away.

<details><summary>Brute force program</summary>

```c title="perm_dups_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 8

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

static int same_row(const int x[], const int y[], int n)
{
    int j;
    for (j = 0; j < n; j++)
        if (x[j] != y[j])
            return 0;
    return 1;
}

/* Makes all n! arrangements as if every value were
   different (used flags, no skipping), and keeps one
   only when no earlier kept arrangement is the same. */
static void place_all(const int a[], int n, int depth,
                      int used[], int cur[],
                      int out[][MAXN], int *cnt,
                      long *made)
{
    int i, j, r;
    if (depth == n) {
        (*made)++;
        for (r = 0; r < *cnt; r++)
            if (same_row(cur, out[r], n))
                return;
        for (j = 0; j < n; j++)
            out[*cnt][j] = cur[j];
        (*cnt)++;
        return;
    }
    for (i = 0; i < n; i++) {
        if (used[i])
            continue;
        used[i] = 1;
        cur[depth] = a[i];
        place_all(a, n, depth + 1, used, cur, out,
                  cnt, made);
        used[i] = 0;
    }
}

/* Sorts a, stores every different arrangement once and
   returns how many; *made gets n!, the number built. */
int perm_dups_brute(int a[], int n, int out[][MAXN],
                    long *made)
{
    int used[MAXN] = {0}, cur[MAXN], cnt = 0;
    *made = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    place_all(a, n, 0, used, cur, out, &cnt, made);
    return cnt;
}

int main(void)
{
    int a[] = {6, 4, 4, 6};
    int out[24][MAXN];
    long made;
    int cnt = perm_dups_brute(a, 4, out, &made);
    printf("%ld arrangements made, %d different\n",
           made, cnt);
    return 0;
}
```

```text output-of="perm_dups_brute.c"
24 arrangements made, 6 different
```

</details>

### The key observation {#lc47-idea}

Sort the array first, so that equal values are neighbours. Keep the search of the first problem with its `used` flags, and add one test: skip `a[i]` when it equals `a[i - 1]` and `a[i - 1]` is not in use. The rule behind it is that among equal copies, the earlier copy always goes first.

Suppose `a[i]` equals `a[i - 1]` and the earlier copy is free. Either the earlier copy was already tried at this place, and everything `a[i]` could produce has been produced from it, or it will be tried later in the same loop. In both cases using `a[i]` now would write an arrangement that appears anyway, so the skip is safe. Suppose instead that the earlier copy is in use. Then `a[i]` is the next copy of that value and is allowed, which is how `4 4` gets built at the start of the first arrangement.

With this rule every call has at least one allowed child, namely the first free copy of any free value. No branch is a dead end and every leaf is a new arrangement.

### The solution in C {#lc47-code}

The helper `place` (in the full program below) is the one from the first problem with the skip test added, and the wrapper `perm_dups` shown here sorts with `qsort` before it starts the search. The sorting changes the caller's array, so a caller that needs the original order should pass a copy.

Compared with the first problem, the loop has one more test. The first test, `used[i]`, is unchanged. The second test, `a[i] == a[i - 1] && !used[i - 1]`, skips an equal value whose earlier copy is free. It is guarded by `i > 0`, which keeps the index `i - 1` inside the array. Because the array is sorted, all equal values sit next to each other, so comparing with the left neighbour is enough. The rest of the function is the same choose, explore and undo.

The whole program is below. On our example it prints the six arrangements in dictionary order, since sorting puts the smallest value first and the loop tries positions in increasing order.

```c id="lc47-core"
/* Sorts a[0..n-1] (values may repeat), then stores every
   different arrangement once, in dictionary order.
   Returns how many there are. */
int perm_dups(int a[], int n, int out[][MAXN])
{
    int used[MAXN] = {0}, cur[MAXN], cnt = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    place(a, n, 0, used, cur, out, &cnt);
    return cnt;
}
```

<details><summary>Full program</summary>

```c title="perm_dups.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXN 8

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Fills place depth with every value not yet used. Among
   equal values the earlier copy must go in first, so each
   different arrangement is made exactly once. */
static void place(const int a[], int n, int depth,
                  int used[], int cur[],
                  int out[][MAXN], int *cnt)
{
    int i, j;
    if (depth == n) {
        for (j = 0; j < n; j++)
            out[*cnt][j] = cur[j];
        (*cnt)++;
        return;
    }
    for (i = 0; i < n; i++) {
        if (used[i])
            continue;
        if (i > 0 && a[i] == a[i - 1]
            && !used[i - 1])
            continue;
        used[i] = 1;
        cur[depth] = a[i];
        place(a, n, depth + 1, used, cur, out, cnt);
        used[i] = 0;
    }
}

/* Sorts a[0..n-1] (values may repeat), then stores every
   different arrangement once, in dictionary order.
   Returns how many there are. */
int perm_dups(int a[], int n, int out[][MAXN])
{
    int used[MAXN] = {0}, cur[MAXN], cnt = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    place(a, n, 0, used, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    int a[] = {6, 4, 4, 6};
    int out[24][MAXN];
    int cnt = perm_dups(a, 4, out), r, j;
    for (r = 0; r < cnt; r++) {
        for (j = 0; j < 4; j++)
            printf(j ? " %d" : "%d", out[r][j]);
        printf("\n");
    }
    printf("%d arrangements\n", cnt);
    return 0;
}
```

</details>

```text id="lc47-out" output-of="perm_dups.c"
4 4 6 6
4 6 4 6
4 6 6 4
6 4 4 6
6 4 6 4
6 6 4 4
6 arrangements
```

<SeeLink src="verify/see/perm_dups.c" output="lc47-out" label="Step through this in See" />

### Trace on our example {#lc47-trace}

The trace starts with the sorted array `4 4 6 6`. It has 19 calls and 6 skips caused by the new test, which show up as lines that say a value equals its left neighbour, which is free.

Call 1 takes the first 4. Call 2 skips `i=0` as used, and takes `i=1`, the second 4: its left neighbour is in use, so the new test lets it through, and `cur` becomes `4 4`. Calls 3 and 4 add the two 6s and call 5 saves `4 4 6 6`. Back in call 3, `i=3` is the second 6 and its left neighbour `a[2]` was just undone, so it is free and the test skips it. That is the first skip: placing the second 6 here would repeat the arrangement just saved.

Call 2 then takes the first 6 at `i=2` and fills the rest with the other values, giving `4 6 4 6` and `4 6 6 4`. Call 1 then finds `a[1]` equal to a free `a[0]` and skips it, and takes the 6 at `i=2`, which starts the second half of the output: `6 4 4 6`, `6 4 6 4` and `6 6 4 4`. The last skip is `i=3` in call 1, and the search ends with 6 arrangements and 19 calls.

Counted by depth, there is 1 call at depth 0, 2 at depth 1 (starting with 4 or with 6), 4 at depth 2, 6 at depth 3 and 6 at depth 4, which is $1 + 2 + 4 + 6 + 6 = 19$. A search for four different values would need $1 + 4 + 12 + 24 + 24 = 65$ calls.

<details><summary>Trace of the run</summary>

```text id="lc47-trace" output-of="perm_dups_trace.c"
sorted a: [4 4 6 6]
call 1: depth=0 used=[0 0 0 0] cur=[]
  call 1: i=0 a[i]=4 free, used[0]=1, cur[0]=4
call 2: depth=1 used=[1 0 0 0] cur=[4]
  call 2: i=0 a[i]=4 used, skip
  call 2: i=1 a[i]=4 free, used[1]=1, cur[1]=4
call 3: depth=2 used=[1 1 0 0] cur=[4 4]
  call 3: i=0 a[i]=4 used, skip
  call 3: i=1 a[i]=4 used, skip
  call 3: i=2 a[i]=6 free, used[2]=1, cur[2]=6
call 4: depth=3 used=[1 1 1 0] cur=[4 4 6]
  call 4: i=0 a[i]=4 used, skip
  call 4: i=1 a[i]=4 used, skip
  call 4: i=2 a[i]=6 used, skip
  call 4: i=3 a[i]=6 free, used[3]=1, cur[3]=6
call 5: depth=4 used=[1 1 1 1] cur=[4 4 6 6] -> depth==n, save arrangement number 1, return
  call 4: back, used[3]=0 (undo)
  call 3: back, used[2]=0 (undo)
  call 3: i=3 a[i]=6 equals a[2] which is free, skip (the earlier copy goes first)
  call 2: back, used[1]=0 (undo)
  call 2: i=2 a[i]=6 free, used[2]=1, cur[1]=6
call 6: depth=2 used=[1 0 1 0] cur=[4 6]
  call 6: i=0 a[i]=4 used, skip
  call 6: i=1 a[i]=4 free, used[1]=1, cur[2]=4
call 7: depth=3 used=[1 1 1 0] cur=[4 6 4]
  call 7: i=0 a[i]=4 used, skip
  call 7: i=1 a[i]=4 used, skip
  call 7: i=2 a[i]=6 used, skip
  call 7: i=3 a[i]=6 free, used[3]=1, cur[3]=6
call 8: depth=4 used=[1 1 1 1] cur=[4 6 4 6] -> depth==n, save arrangement number 2, return
  call 7: back, used[3]=0 (undo)
  call 6: back, used[1]=0 (undo)
  call 6: i=2 a[i]=6 used, skip
  call 6: i=3 a[i]=6 free, used[3]=1, cur[2]=6
call 9: depth=3 used=[1 0 1 1] cur=[4 6 6]
  call 9: i=0 a[i]=4 used, skip
  call 9: i=1 a[i]=4 free, used[1]=1, cur[3]=4
call 10: depth=4 used=[1 1 1 1] cur=[4 6 6 4] -> depth==n, save arrangement number 3, return
  call 9: back, used[1]=0 (undo)
  call 9: i=2 a[i]=6 used, skip
  call 9: i=3 a[i]=6 used, skip
  call 6: back, used[3]=0 (undo)
  call 2: back, used[2]=0 (undo)
  call 2: i=3 a[i]=6 equals a[2] which is free, skip (the earlier copy goes first)
  call 1: back, used[0]=0 (undo)
  call 1: i=1 a[i]=4 equals a[0] which is free, skip (the earlier copy goes first)
  call 1: i=2 a[i]=6 free, used[2]=1, cur[0]=6
call 11: depth=1 used=[0 0 1 0] cur=[6]
  call 11: i=0 a[i]=4 free, used[0]=1, cur[1]=4
call 12: depth=2 used=[1 0 1 0] cur=[6 4]
  call 12: i=0 a[i]=4 used, skip
  call 12: i=1 a[i]=4 free, used[1]=1, cur[2]=4
call 13: depth=3 used=[1 1 1 0] cur=[6 4 4]
  call 13: i=0 a[i]=4 used, skip
  call 13: i=1 a[i]=4 used, skip
  call 13: i=2 a[i]=6 used, skip
  call 13: i=3 a[i]=6 free, used[3]=1, cur[3]=6
call 14: depth=4 used=[1 1 1 1] cur=[6 4 4 6] -> depth==n, save arrangement number 4, return
  call 13: back, used[3]=0 (undo)
  call 12: back, used[1]=0 (undo)
  call 12: i=2 a[i]=6 used, skip
  call 12: i=3 a[i]=6 free, used[3]=1, cur[2]=6
call 15: depth=3 used=[1 0 1 1] cur=[6 4 6]
  call 15: i=0 a[i]=4 used, skip
  call 15: i=1 a[i]=4 free, used[1]=1, cur[3]=4
call 16: depth=4 used=[1 1 1 1] cur=[6 4 6 4] -> depth==n, save arrangement number 5, return
  call 15: back, used[1]=0 (undo)
  call 15: i=2 a[i]=6 used, skip
  call 15: i=3 a[i]=6 used, skip
  call 12: back, used[3]=0 (undo)
  call 11: back, used[0]=0 (undo)
  call 11: i=1 a[i]=4 equals a[0] which is free, skip (the earlier copy goes first)
  call 11: i=2 a[i]=6 used, skip
  call 11: i=3 a[i]=6 free, used[3]=1, cur[1]=6
call 17: depth=2 used=[0 0 1 1] cur=[6 6]
  call 17: i=0 a[i]=4 free, used[0]=1, cur[2]=4
call 18: depth=3 used=[1 0 1 1] cur=[6 6 4]
  call 18: i=0 a[i]=4 used, skip
  call 18: i=1 a[i]=4 free, used[1]=1, cur[3]=4
call 19: depth=4 used=[1 1 1 1] cur=[6 6 4 4] -> depth==n, save arrangement number 6, return
  call 18: back, used[1]=0 (undo)
  call 18: i=2 a[i]=6 used, skip
  call 18: i=3 a[i]=6 used, skip
  call 17: back, used[0]=0 (undo)
  call 17: i=1 a[i]=4 equals a[0] which is free, skip (the earlier copy goes first)
  call 17: i=2 a[i]=6 used, skip
  call 17: i=3 a[i]=6 used, skip
  call 11: back, used[3]=0 (undo)
  call 1: back, used[2]=0 (undo)
  call 1: i=3 a[i]=6 equals a[2] which is free, skip (the earlier copy goes first)
6 arrangements, 19 calls
```

</details>

### Cost and edge cases {#lc47-cost}

Because every call has an allowed child, every call lies on a path to at least one leaf. Each leaf has $n + 1$ calls above and including it, so there are at most $(n+1) \cdot L$ calls in total, where $L$ is the number of different arrangements, which is $n!$ divided by the product of the factorials of the copy counts. Each call runs a loop of $n$ steps and each leaf copies $n$ values, so the time is $O(n^2 \cdot L)$ as a simple bound, plus $O(n \log n)$ for the sort. The early levels hold far fewer calls than $L$, so the real work is close to $n \cdot L$, as in the first problem. The brute force needed up to $O(n \cdot n! \cdot n!)$. The extra space is $O(n)$ for `used`, `cur` and the recursion.

The skip test must say `!used[i - 1]`. If it said `used[i - 1]` the program would still list each arrangement once, but it would walk into branches that cannot be completed. On our example that variant makes 33 calls instead of 19, with the same 6 arrangements.

Edge cases, with the number of arrangements the program finds:

- No numbers: 1 arrangement, the empty one. One number: 1 arrangement.
- All values equal, as in `5 5 5`: 1 arrangement, where the brute force makes 6 arrangements to keep 1.
- `2 2 7`: 3 arrangements, which is $3! / 2! = 3$.
- `1 1 1 1 2`: 5 arrangements, because the 2 can sit in any of 5 places. The brute force makes 120.
- Negative values, as in `3 -3 3 -3 0`: 30 arrangements, which is $120 / (2! \times 2!) = 30$.
- No repeated values, as in `1 2 3 4 5 6`: all 720 arrangements, and the problem is the first problem again.
- `MAXN` is 8, so $n \le 8$, and `out` needs room for the number of arrangements, at most $8! = 40{,}320$ rows.

> [!NOTE] Interview corner
> **What to say aloud.** "I sort first, so equal values are neighbours. Then I use the search for distinct values with a `used` array, and skip `a[i]` when it equals `a[i - 1]` and `a[i - 1]` is not used, so equal copies are always taken in index order. The count is $n!$ divided by the product of the factorials of the repeat counts. No call is a dead end, so the time is proportional to the output size times a factor of $n$, and the extra space is $O(n)$."
>
> **Usual follow-ups.** Why `!used[i - 1]` and not `used[i - 1]`? (Both give each arrangement once. The second explores dead branches.) Only the count? (Use the factorial formula, no search.) Another way to avoid repeats? (Keep the number of copies left of each distinct value and loop over distinct values.)
>
> **Classic mistakes.** Skipping equal values without sorting first, so that equal copies are not neighbours. Forgetting `used[i] = 0` after the call. Dropping the skip and removing repeats at the end, which is the brute force again, with $n!$ work.

<Quiz id="q3" />

<Quiz id="q4" />

## Any unused value next, equal copies in order {#summary}

Both problems use the same search. A shared array `cur` grows by one value per call, a `used` flag per position tells which values are still available, and the flag is cleared when the call returns. With different values every unused position is a valid choice, there are $n!$ arrangements, and the search takes $O(n \cdot n!)$ time, which is the size of its output. With repeated values the array is sorted and one extra test makes equal copies enter in index order, so each different arrangement is built once and the number of arrangements drops to $n!$ divided by the product of the factorials of the copy counts.

A last exercise: write the swap version of the first problem, which swaps `a[depth]` with `a[i]`, recurses and swaps back. Print its output for `4 6 9` and compare the order of the rows with the output above.

<Quiz id="q5" />
