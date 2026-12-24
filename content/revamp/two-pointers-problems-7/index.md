---
title: "Two Pointers, Round 2, 7: Quadruplets Summing to a Target and Widest Container"
slug: "two-pointers-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Lists every set of four values that adds up to a target by fixing two numbers and running a two-pointer pair search, then finds the largest tank of water between two walls by always dropping the shorter wall."
tags: [data-structures, algorithms, interview-problems, two-pointers, c]
series: "Data Structures and Algorithms"
series_order: 199
teaches: [lc18-4sum, lc11-container-with-most-water]
mentions: [two-sum-sorted, three-sum]
prerequisites: [array-problem-patterns, two-pointers-problems-6]
merged_from: []
---

A sorted array lets one pointer at each end search for a pair with a given sum. If the two values add up to less than the target, the left pointer moves right, and if they add up to more, the right pointer moves left. The [pair search](/array-problem-patterns#two-sum-sorted) works in a single pass because each move discards a value that cannot belong to any pair still to be found. The [previous chapter](/two-pointers-problems-6#lc15) fixed one number and ran that search on the rest of the array to list triples. This chapter goes one level deeper by fixing two numbers, and then it uses two pointers in a different way to decide which of two walls to give up.

The first problem lists every set of four values with a given sum. The second asks for the largest tank of water that fits between two vertical walls.

## Quadruples with a given sum {#lc18}

Practise it on LeetCode: 18. 4Sum.

You get a list of integers in any order and a target. List every set of four values, taken from four different positions, whose sum equals the target. Each set of values is listed once and written in increasing order, and the sets themselves are listed in increasing order. Two equal values at different positions may both be used, but the same set of values never appears twice.

Our example has the seven numbers 5, 2, -1, 1, 2, 0, 3 and the target 6. The answer has three quadruples: (-1, 0, 2, 5), (-1, 2, 2, 3) and (0, 1, 2, 3). The second one uses both 2s, which sit at different positions in the input. There is no fourth quadruple. For instance, a set containing 1, 2 and 2 would need a fourth value $x$ with $1 + 2 + 2 + x = 6$, so $x = 1$, and the list has only one 1.

### Brute force {#lc18-brute}

Try every choice of four positions $i < j < k < l$ with four nested loops. When the four values add up to the target, sort them and append them to the answer list unless the list already holds that set. The loops visit $\binom{n}{4}$ sets of positions. For our 7 numbers that is 35 sets. For 200 numbers it is 64,684,950 sets, and every hit also scans the list built so far. The running time grows as $n^4$, which is far too slow for the input sizes that interviews use.

<details><summary>Brute force program</summary>

```c title="four_sum_brute.c"
#include <stdio.h>

/* Brute force: tries every i < j < k < l, sorts the four values,
   and keeps the quadruple if it is not in out already. Returns the count. */
int four_sum_brute(const int a[], int n, int target, int out[][4])
{
    int i, j, k, l, m, t, cnt = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            for (k = j + 1; k < n; k++)
                for (l = k + 1; l < n; l++) {
                    int v[4], x, y;
                    if (a[i] + a[j] + a[k] + a[l] != target)
                        continue;
                    v[0] = a[i];
                    v[1] = a[j];
                    v[2] = a[k];
                    v[3] = a[l];
                    for (x = 0; x < 3; x++)
                        for (y = 0; y < 3 - x; y++)
                            if (v[y] > v[y + 1]) {
                                t = v[y];
                                v[y] = v[y + 1];
                                v[y + 1] = t;
                            }
                    for (m = 0; m < cnt; m++)
                        if (out[m][0] == v[0] && out[m][1] == v[1] &&
                            out[m][2] == v[2] && out[m][3] == v[3])
                            break;
                    if (m == cnt) {
                        out[cnt][0] = v[0];
                        out[cnt][1] = v[1];
                        out[cnt][2] = v[2];
                        out[cnt][3] = v[3];
                        cnt++;
                    }
                }
    return cnt;
}

int main(void)
{
    int a[] = {5, 2, -1, 1, 2, 0, 3};
    int out[64][4];
    int k = four_sum_brute(a, 7, 6, out), t;
    for (t = 0; t < k; t++)
        printf("%d %d %d %d\n", out[t][0], out[t][1], out[t][2], out[t][3]);
    printf("%d quadruples\n", k);
    return 0;
}
```

```text output-of="four_sum_brute.c"
-1 0 2 5
-1 2 2 3
0 1 2 3
3 quadruples
```

</details>

### The key observation {#lc18-idea}

Sort the array first. Sorting places equal values next to each other, which makes duplicates easy to skip, and it is what the pair search needs. For triples the previous chapter fixed one number and searched the rest for a pair. For quadruples, fix two numbers `a[i]` and `a[j]` with $i < j$ by using two loops. The other two values must add up to $want = target - a[i] - a[j]$, and they come from the part of the array to the right of position `j`. That part is searched with the ordinary pair search for the sum `want`. Each choice of `i` and `j` costs one pair search, so the work is about $n^2$ pair searches of at most $n$ steps each.

Duplicates need a rule at each of the three levels.

- Skip `a[i]` when it equals `a[i - 1]`. Every quadruple that starts with this value was already listed when the earlier copy was the first value.
- Skip `a[j]` when it equals `a[j - 1]`, but only when `j > i + 1`. For `j == i + 1` the value `a[j]` may legitimately equal `a[i]`, and an answer such as four equal values needs both copies. The same reasoning allows our quadruple (-1, 2, 2, 3): the first 2 is `a[j]`, and the second 2 is found by the pair search.
- After the pair search finds a hit, move both pointers inward and then move `lo` past every value equal to the one just used. No such loop is needed for `hi`: once `lo` stands on a larger value, the old value at `hi` is too large for it, and the ordinary rule moves `hi` left.

### The solution in C {#lc18-code}

The code has two functions. `add_pairs` is the pair search on the sorted range `a[lo..hi]` for the sum `want`. It stores every pair it finds after the two fixed values `x` and `y`, and `four_sum` runs the two loops and calls it. The listing below shows `four_sum`, and the full program after it adds `add_pairs`, the comparison function for `qsort` and a `main` that runs our example.

In `four_sum`, `qsort` sorts the array in place. The outer loop runs while `i + 3 < n`, which leaves room for three more positions after `i`, and the inner loop runs while `j + 2 < n`, which leaves room for the pair. With fewer than four numbers the outer loop never runs. The two `continue` lines are the skip rules from the previous section. The call hands `add_pairs` the range that starts at `j + 1` and ends at `n - 1`, the sum `target - a[i] - a[j]` and the two fixed values, so the helper can write whole quadruples into `out`.

In `add_pairs`, a sum below `want` moves `lo` right and a sum above it moves `hi` left. On a hit the helper stores the quadruple, moves both pointers and skips the values equal to the one just used on the left.

```c id="lc18-core"
/* Sorts a, then stores every quadruple of values with
   sum target once in out[k][0..3], smallest first.
   Returns the number found. */
int four_sum(int a[], int n, int target, int out[][4])
{
    int i, j, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (i = 0; i + 3 < n; i++) {
        if (i > 0 && a[i] == a[i - 1])
            continue;
        for (j = i + 1; j + 2 < n; j++) {
            if (j > i + 1 && a[j] == a[j - 1])
                continue;
            k = add_pairs(a, j + 1, n - 1,
                          target - a[i] - a[j],
                          a[i], a[j], out, k);
        }
    }
    return k;
}
```

<details><summary>Full program</summary>

```c title="four_sum.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* Pair search on a[lo..hi] (sorted) for the sum want.
   Every pair found is stored after x and y in out[k],
   each pair of values once. Returns the new k. */
static int add_pairs(const int a[], int lo, int hi,
                     int want, int x, int y,
                     int out[][4], int k)
{
    while (lo < hi) {
        int s = a[lo] + a[hi];
        if (s < want)
            lo++;
        else if (s > want)
            hi--;
        else {
            out[k][0] = x;
            out[k][1] = y;
            out[k][2] = a[lo];
            out[k][3] = a[hi];
            k++;
            lo++;
            hi--;
            while (lo < hi && a[lo] == a[lo - 1])
                lo++;
        }
    }
    return k;
}

/* Sorts a, then stores every quadruple of values with
   sum target once in out[k][0..3], smallest first.
   Returns the number found. */
int four_sum(int a[], int n, int target, int out[][4])
{
    int i, j, k = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (i = 0; i + 3 < n; i++) {
        if (i > 0 && a[i] == a[i - 1])
            continue;
        for (j = i + 1; j + 2 < n; j++) {
            if (j > i + 1 && a[j] == a[j - 1])
                continue;
            k = add_pairs(a, j + 1, n - 1,
                          target - a[i] - a[j],
                          a[i], a[j], out, k);
        }
    }
    return k;
}

int main(void)
{
    int a[] = {5, 2, -1, 1, 2, 0, 3};
    int out[64][4];
    int k = four_sum(a, 7, 6, out), t;
    for (t = 0; t < k; t++)
        printf("%d %d %d %d\n", out[t][0], out[t][1],
               out[t][2], out[t][3]);
    printf("%d quadruples\n", k);
    return 0;
}
```

</details>

```text id="lc18-out" output-of="four_sum.c"
-1 0 2 5
-1 2 2 3
0 1 2 3
3 quadruples
```

<SeeLink src="verify/see/four_sum.c" output="lc18-out" label="Step through this in See" />

### Trace on our example {#lc18-trace}

The trace first sorts the example into -1 0 1 2 2 3 5 and then lists the steps of every pair search. A numbered row shows the positions `i`, `j`, `lo` and `hi`, the four values, their sum $s$ and the action. The unnumbered lines mark a new pair of fixed values or a skipped `j`.

The first pair of fixed values is -1 and 0, at positions 0 and 1, so the pair search needs the sum 7 from the values to their right. Step 1 meets 1 and 5, a full sum of 5, which is too small, so `lo` moves right. Step 2 meets 2 and 5, and the full sum is $-1 + 0 + 2 + 5 = 6$, so the first quadruple is stored. Both pointers move inward, and `lo` also skips the second 2 because it equals the value just used. That ends the search.

For -1 and 1 the pair search needs 6. Step 3 meets 2 and 5, a full sum of 7, so `hi` moves left. Steps 4 and 5 meet 2 and 3, a full sum of 5, so `lo` moves right twice and the search ends without a hit. For -1 and the first 2 the search needs 5. Step 6 meets 2 and 5, which is too large, and step 7 meets 2 and 3, a full sum of 6, so (-1, 2, 2, 3) is stored. The next candidate for `j` is the second 2. It equals the value before it and is skipped.

For 0 and 1 the search needs 5. Step 8 meets 2 and 5, which is too large, and step 9 meets 2 and 3, so (0, 1, 2, 3) is stored. The pairs that start with 0 and 2 (steps 10 and 11) and with 1 and 2 (steps 12 and 13) both find the sums too large, and the last pair of fixed values, 2 and 2, ends with step 14. The second 2 is skipped as a value of `j` three times, once for each of the first three values of `i`. In all there are 14 pointer steps and 3 hits. No value of `i` is skipped, because the values at positions 0 to 3 are all different.

<details><summary>Trace of the run</summary>

```text id="lc18-trace" output-of="trace_four_sum.c"
sorted: -1 0 1 2 2 3 5   target 6
step  i  j lo hi   a[i] a[j] a[lo] a[hi]    s  action
      i = 0, j = 1: pair search on lo..hi for 7
   1  0  1  2  6     -1    0     1     5    5  lo++
   2  0  1  3  6     -1    0     2     5    6  found (-1 0 2 5), lo++ hi--, skip equal a[lo]
      i = 0, j = 2: pair search on lo..hi for 6
   3  0  2  3  6     -1    1     2     5    7  hi--
   4  0  2  3  5     -1    1     2     3    5  lo++
   5  0  2  4  5     -1    1     2     3    5  lo++
      i = 0, j = 3: pair search on lo..hi for 5
   6  0  3  4  6     -1    2     2     5    8  hi--
   7  0  3  4  5     -1    2     2     3    6  found (-1 2 2 3), lo++ hi--
      i = 0, j = 4: a[j] = 2 equals a[j-1], skip j
      i = 1, j = 2: pair search on lo..hi for 5
   8  1  2  3  6      0    1     2     5    8  hi--
   9  1  2  3  5      0    1     2     3    6  found (0 1 2 3), lo++ hi--
      i = 1, j = 3: pair search on lo..hi for 4
  10  1  3  4  6      0    2     2     5    9  hi--
  11  1  3  4  5      0    2     2     3    7  hi--
      i = 1, j = 4: a[j] = 2 equals a[j-1], skip j
      i = 2, j = 3: pair search on lo..hi for 3
  12  2  3  4  6      1    2     2     5   10  hi--
  13  2  3  4  5      1    2     2     3    8  hi--
      i = 2, j = 4: a[j] = 2 equals a[j-1], skip j
      i = 3, j = 4: pair search on lo..hi for 2
  14  3  4  5  6      2    2     3     5   12  hi--
-1 0 2 5
-1 2 2 3
0 1 2 3
3 quadruples
```

</details>

### Cost and edge cases {#lc18-cost}

**Time.** Sorting costs $\Theta(n \log n)$. The pair search for fixed `i` and `j` runs over the range from `j + 1` to `n - 1`, and each of its steps moves one pointer, so it takes fewer than $n - 1 - j$ steps. Summing over all pairs $i < j$ counts the triples $i < j < m$, where $m$ is any later position. There are $\binom{n}{3}$ of them, which is below $n^3 / 6$. The whole algorithm is $\Theta(n^3)$ and the sort does not matter. For 200 numbers the pair searches take at most 1,313,400 steps, compared with 64,684,950 sets of positions for the brute force. The same trick extends to any number $k$ of values: fix $k - 2$ of them with nested loops and finish with a pair search, for a total of $n^{k-1}$.

**Space.** The sort is in place and the pair search keeps two indices, so apart from the answer list the extra space is $\Theta(1)$.

**Edge cases.**

- Fewer than four numbers, or an empty list: the outer loop never runs and the count is 0.
- Exactly four numbers: only one quadruple is possible. The list 1 2 3 4 gives one answer for the target 10 and none for the target 11.
- Many equal values: five zeros with target 0 give one quadruple, and six copies of 2 with target 8 give one. The skip rules keep a single copy of the answer.
- Negative numbers need no special case, because the pair search only compares sums.
- Overflow: the sum of four values near a billion does not fit in a 32-bit `int`. Add in a wider type such as `long long` when the values can be that large.

> [!NOTE] Interview corner
> **Say aloud.** "Checking every quadruple takes time proportional to $n^4$. I sort the array, fix the first two numbers with two loops, and search the rest with the pair search for the remaining sum. That gives $n^3$. I skip equal values at every level so each set comes out once."
>
> **Follow-ups.** For $k$ numbers, fix $k - 2$ of them and finish with a pair search, which costs $n^{k-1}$. A hash map from pair sums to positions needs about $n^2$ memory, and removing repeated quadruples from it is awkward. To return positions instead of values, sort pairs of value and position.
>
> **Classic mistakes.** Skipping `a[j]` when `j == i + 1` loses answers with repeated values. Moving only one pointer after a hit, or forgetting to skip equal values after it, lists a quadruple twice. Looping while `i < n` reads past the end of the array. Summing four large values in an `int` overflows.

<Quiz id="q1" />

<Quiz id="q2" />

## The tank between two walls {#lc11}

Practise it on LeetCode: 11. Container With Most Water.

Nine vertical walls stand on a flat floor at positions 0 to 8. Their heights are 3, 9, 2, 7, 4, 8, 5, 1 and 6. Choose two walls. The water between them forms a rectangle whose width is the distance between the two walls and whose height is the lower of the two, because water above the lower wall would spill over it. The walls in between are ignored. Find the largest area that two walls can hold.

In our example, the walls at positions 1 and 8 have heights 9 and 6. The width is 7, the height is 6, and the area is 42. No other pair holds more.

### Brute force {#lc11-brute}

Try every pair of walls $i < j$ and compute the area `(j - i) * min(h[i], h[j])`. Keep the largest. There are $\binom{n}{2}$ pairs: 36 for our nine walls, and 4,999,950,000 for 100,000 walls. The brute force is $\Theta(n^2)$.

<details><summary>Brute force program</summary>

```c title="most_water_brute.c"
#include <stdio.h>

/* Brute force: every pair of lines i < j. */
int most_water_brute(const int h[], int n)
{
    int i, j, best = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            int low = h[i] < h[j] ? h[i] : h[j];
            if ((j - i) * low > best)
                best = (j - i) * low;
        }
    return best;
}

int main(void)
{
    int h[] = {3, 9, 2, 7, 4, 8, 5, 1, 6};
    printf("most water = %d\n", most_water_brute(h, 9));
    return 0;
}
```

```text output-of="most_water_brute.c"
most water = 42
```

</details>

### The key observation {#lc11-idea}

Start with the widest pair, the first and the last wall, and record its area. Suppose the left wall is the shorter one. Any other pair that uses this left wall has its other wall somewhere to the left of the right end, so its width is smaller, and its height cannot exceed the height of the left wall, because the height is the minimum of the two. Its area is therefore no larger than the area just recorded. The left wall cannot be part of a better pair, so it can be discarded and the left pointer moves right. When the right wall is the shorter one, the same argument discards it and the right pointer moves left.

Each round records one area and discards one wall. The pair that holds the maximum is never discarded before it is examined, because a wall is discarded only when every pair containing it is already known to be no better than a pair that was recorded.

### The solution in C {#lc11-code}

The program keeps `i` at the left wall and `j` at the right wall. Each round it computes the width `j - i` and the height `low`, which is the smaller of the two walls, updates `best` with the area and then moves the pointer of the shorter wall. When the two walls are equally high, either may move, and the code moves `j`. The loop stops when the pointers meet.

```c title="most_water.c"
#include <stdio.h>

/* h[i] is the height of a line at x = i. Returns the most
   water two lines (and the floor) can hold. */
int most_water(const int h[], int n)
{
    int i = 0, j = n - 1, best = 0;
    while (i < j) {
        int low = h[i] < h[j] ? h[i] : h[j];
        int area = (j - i) * low;
        if (area > best)
            best = area;
        if (h[i] < h[j])
            i++;
        else
            j--;
    }
    return best;
}

int main(void)
{
    int h[] = {3, 9, 2, 7, 4, 8, 5, 1, 6};
    printf("most water = %d\n", most_water(h, 9));
    return 0;
}
```

```text id="lc11-out" output-of="most_water.c"
most water = 42
```

<SeeLink src="verify/see/most_water.c" output="lc11-out" label="Step through this in See" />

### Trace on our example {#lc11-trace}

Step 1 pairs the walls of heights 3 and 6 at the two ends. The width is 8, the height is 3, and the area is 24, so `best` becomes 24. The left wall is shorter, so `i` moves right. Step 2 pairs the heights 9 and 6 with width 7 and height 6, an area of 42, which is the answer. The right wall is shorter now, so `j` moves left.

From step 3 on, the wall of height 9 stays at the left and `j` moves left in every round, because every wall on the right is lower than 9 or ties with it. Their areas are 6, 25, 32, 12, 14 and 2, and none of them beats 42. The closest is 32, from the walls of heights 9 and 8 at width 4. The search ends after 8 rounds, when `j` has come down to position 2 and the next move meets `i`.

<details><summary>Trace of the run</summary>

```text id="lc11-trace" output-of="trace_most_water.c"
step  i  j  h[i] h[j] width low area best  move
   1  0  8     3    6     8   3   24   24  i++
   2  1  8     9    6     7   6   42   42  j--
   3  1  7     9    1     6   1    6   42  j--
   4  1  6     9    5     5   5   25   42  j--
   5  1  5     9    8     4   8   32   42  j--
   6  1  4     9    4     3   4   12   42  j--
   7  1  3     9    7     2   7   14   42  j--
   8  1  2     9    2     1   2    2   42  j--
most water = 42
```

</details>

### Cost and edge cases {#lc11-cost}

**Time.** The pointers start $n - 1$ positions apart and each round moves one of them one position closer, so the loop runs exactly $n - 1$ rounds and the time is $\Theta(n)$. The space is $\Theta(1)$: only `i`, `j` and `best` are kept. For 100,000 walls that is 99,999 rounds against nearly five billion pairs.

**Edge cases.**

- Fewer than two walls: the loop never runs and the answer is 0.
- Two walls of height 5: the width is 1 and the area is 5.
- All walls of height 0: every area is 0.
- Heights 1 to 6 in increasing order: the best pair is the walls of heights 3 and 6, a width of 3 and an area of 9.
- Five walls of height 4: the outer pair has width 4, so the area is 16.
- A tall wall at each end with low walls between them: the walls of heights 9 and 9 with width 7 give 63.
- Overflow: width times height can exceed what a 32-bit `int` holds when both are around 100,000. Use `long long` for the area when the input can be that large.

> [!NOTE] Interview corner
> **Say aloud.** "Checking every pair takes $n^2$. I start with the widest pair. The area is limited by the shorter wall, and any other pair that uses it is narrower, so it cannot do better. I move the pointer of the shorter wall inward and keep the best area. That is one pass, $n$ steps."
>
> **Follow-ups.** Print the two positions of the best tank by saving `i` and `j` whenever `best` changes. If the water must also be held by the walls between, the problem becomes a different one that adds up the water over every position.
>
> **Classic mistakes.** Moving the taller wall's pointer, which can skip the best pair. Using the sum or the larger of the two heights instead of the smaller. Using `j - i + 1` as the width. Computing the area in an `int` when it can exceed the `int` range.

<Quiz id="q3" />

<Quiz id="q4" />

## Fixing numbers and dropping losers {#fix-and-drop}

Both problems rest on two pointers that start at the ends of a sorted or ordered range and move inward. In the quadruple problem, fixing two numbers in front reduces the rest to the pair search from the earlier chapters, and sorting turns every duplicate into a neighbour that can be skipped. In the tank problem, the shorter wall limits every pair that contains it, so that wall can be dropped as soon as its widest pair has been recorded. Fixing one more number adds a loop and a factor of $n$ to the running time, and dropping a wall at each step keeps the pass linear.

<Quiz id="q5" />
