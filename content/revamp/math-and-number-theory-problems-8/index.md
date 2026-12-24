---
title: "Math and Number Theory, Round 2, 8: Most Collinear Points by Reduced Slopes"
slug: "math-and-number-theory-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find the largest set of points that lie on one straight line. Fix each point as an anchor, reduce every direction with the gcd and a sign rule so equal slopes look identical, then sort and count equal directions."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 196
teaches: [lc149-max-points-on-a-line]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-7]
merged_from: []
---

The [math and number theory chapter](/math-and-number-theory) shows that dividing two whole numbers by their greatest common divisor gives one standard form for a fraction: 2/4, 3/6 and 1/2 all reduce to the same pair, as in [Euclid's algorithm](/math-and-number-theory#euclid). The previous chapter used Euclid's remainder step backwards to decide whether one pair can grow into another. This chapter uses the same gcd for a different job, which is to recognise equal slopes exactly, with whole numbers only.

There is one problem here. It asks for the largest number of points that lie on a single straight line, and the solution combines a gcd, a sign rule and a sort.

## Most Points on One Straight Line {#lc149}

Practise it on LeetCode: 149. Max Points on a Line.

Several points with whole-number coordinates $(x, y)$ are drawn on a flat sheet. A line may be slanted, flat or upright. The task is to find the largest number of the given points that lie on one straight line.

Our example has seven points: (1, 1), (3, 2), (5, 3), (7, 4), (2, 5), (4, 1) and (6, 6). The points (1, 1), (3, 2), (5, 3) and (7, 4) lie on one line, because each step from one to the next goes 2 to the right and 1 up. No line holds five of the seven points, so the answer is 4.

A few small cases fix the conventions. With no points the answer is 0, with one point it is 1, and with two points it is 2, since any two points lie on a line. If the same point is listed several times, every copy counts as a separate point, and all copies lie on every line through that point. The code below assumes at most 300 points and coordinates between -10000 and 10000.

### Brute force {#lc149-brute}

For every pair of different points, take the line through them and count how many of the points lie on it. To test whether a point $(x_k, y_k)$ is on the line through $(x_i, y_i)$ and $(x_j, y_j)$, compare the cross products

$$(x_j - x_i)(y_k - y_i) = (y_j - y_i)(x_k - x_i).$$

This uses multiplication only, so there is no division and no rounding. The best count over all pairs is the answer; if every point is the same, the answer is simply the number of points.

The cost is the number of pairs times the number of points tested for each pair. For our 7 points that is $7 \cdot 6 / 2 = 21$ pairs and $21 \cdot 7 = 147$ tests. For 300 points it is 44850 pairs and $44850 \cdot 300 = 13455000$ tests. This is $O(n^3)$: fine for a few hundred points, and hopeless for 3000 points, which would need about 13 billion tests. It is a correct first answer to give an interviewer, and the program below prints 4 on our example.

<details><summary>Brute force program</summary>

```c title="slopes_brute.c"
#include <stdio.h>

/* Brute force: for every pair of different
   points, count the points on the line through
   them with the cross product (no division,
   no slopes). O(n cubed). */
int most_on_line_brute(const int x[],
                       const int y[], int n)
{
    int i, j, k, cnt, best = 0, distinct = 0;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++) {
            if (x[i] == x[j] && y[i] == y[j])
                continue;
            distinct = 1;
            cnt = 0;
            for (k = 0; k < n; k++)
                if ((x[j] - x[i]) * (y[k] - y[i]) ==
                    (y[j] - y[i]) * (x[k] - x[i]))
                    cnt++;
            if (cnt > best)
                best = cnt;
        }
    return distinct ? best : n;
}

int main(void)
{
    int x[] = {1, 3, 5, 7, 2, 4, 6};
    int y[] = {1, 2, 3, 4, 5, 1, 6};
    printf("most on one line: %d\n",
           most_on_line_brute(x, y, 7));
    return 0;
}
```

```text output-of="slopes_brute.c"
most on one line: 4
```

</details>

### The key observation {#lc149-idea}

Fix one point as the anchor and look only at the points after it in the list. Each of those points lies on exactly one line through the anchor, and two of them lie on the same line through the anchor exactly when they lie in the same direction from it. So the best line through this anchor is found by counting equal directions: the size of the largest group of equal directions, plus 1 for the anchor itself. The answer is the best value over all anchors. Looking only at later points is enough, because a line whose first point in the list is the anchor is found when that point is the anchor.

A direction is the pair $(dx, dy) = (x_j - x_i, \; y_j - y_i)$, but different pairs can describe one direction. The pairs (2, 1), (4, 2) and (6, 3) are the same slope, and so are (1, 2) and (-1, -2), which are the same line seen from the other side. Two steps make equal directions look equal.

1. Divide $dx$ and $dy$ by $\gcd(|dx|, |dy|)$, which turns (4, 2) into (2, 1).
2. Fix the sign so that $dx > 0$, or $dx = 0$ and $dy > 0$, which turns (-1, -2) into (1, 2).

After these steps, two points have the same direction from the anchor exactly when their reduced pairs are equal as pairs of integers.

Computing the slope $dy / dx$ as a floating-point number would be a mistake here. An upright line has $dx = 0$, which is a division by zero, and two different slopes can be so close that they round to the same double, while two equal slopes can come out with different last digits. Reduced integer pairs have neither problem.

To count equal pairs without a lookup table, put the reduced pairs of one anchor into an array, sort it, and count runs of equal neighbours. A point identical to the anchor has $dx = dy = 0$, which is not a direction. It is counted separately in `same` and added to every line through the anchor. (A [hash table](/hashing) could count the pairs in constant time each, but sorting is enough here.)

<Quiz id="q1" />

### The solution in C {#lc149-code}

The program has three small helpers and the main function. `gcd` is Euclid's loop. `reduce` divides a pair by its gcd and then applies the sign rule. `cmp_dir` orders two pairs by `dx` and then by `dy`, which is what `qsort` needs. The main function `most_on_line` is shown in two parts. The first part builds, for one anchor `i`, the array `d` of reduced directions to all later points, and counts the copies of the anchor in `same`.

```c id="lc149-core"
/* How many of the n points (x[i], y[i]) lie
   on one straight line, at most? n <= MAXP and
   every coordinate is within 10000 in size. */
int most_on_line(const int x[], const int y[],
                 int n)
{
    struct dir d[MAXP];
    int i, j, k, m, run, same, best = 0;
    for (i = 0; i < n; i++) {
        m = 0;
        same = 1;
        for (j = i + 1; j < n; j++) {
            struct dir t;
            t.dx = x[j] - x[i];
            t.dy = y[j] - y[i];
            if (t.dx == 0 && t.dy == 0) {
                same++;
                continue;
            }
            reduce(&t.dx, &t.dy);
            d[m++] = t;
        }
```

The second part sorts the directions of the anchor, scans for runs of equal neighbours and updates the best answer. The first line of the part below sits inside the loop over `i` from the first part.

```c id="lc149-core2"
        qsort(d, (size_t)m, sizeof d[0], cmp_dir);
        if (same > best)
            best = same;
        run = 0;
        for (k = 0; k < m; k++) {
            if (k > 0 && cmp_dir(&d[k - 1], &d[k]) == 0)
                run++;
            else
                run = 1;
            if (same + run > best)
                best = same + run;
        }
    }
    return best;
}
```

<details><summary>Full program</summary>

```c title="slopes.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXP 300

struct dir {
    int dx, dy;
};

static int gcd(int a, int b)
{
    while (b != 0) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* shrink (dx, dy) by their gcd and give it
   one sign, so equal slopes look identical */
static void reduce(int *dx, int *dy)
{
    int g = gcd(abs(*dx), abs(*dy));
    *dx /= g;
    *dy /= g;
    if (*dx < 0 || (*dx == 0 && *dy < 0)) {
        *dx = -*dx;
        *dy = -*dy;
    }
}

static int cmp_dir(const void *p, const void *q)
{
    const struct dir *u = (const struct dir *)p;
    const struct dir *v = (const struct dir *)q;
    if (u->dx != v->dx)
        return u->dx < v->dx ? -1 : 1;
    if (u->dy != v->dy)
        return u->dy < v->dy ? -1 : 1;
    return 0;
}

/* How many of the n points (x[i], y[i]) lie
   on one straight line, at most? n <= MAXP and
   every coordinate is within 10000 in size. */
int most_on_line(const int x[], const int y[],
                 int n)
{
    struct dir d[MAXP];
    int i, j, k, m, run, same, best = 0;
    for (i = 0; i < n; i++) {
        m = 0;
        same = 1;
        for (j = i + 1; j < n; j++) {
            struct dir t;
            t.dx = x[j] - x[i];
            t.dy = y[j] - y[i];
            if (t.dx == 0 && t.dy == 0) {
                same++;
                continue;
            }
            reduce(&t.dx, &t.dy);
            d[m++] = t;
        }
        qsort(d, (size_t)m, sizeof d[0], cmp_dir);
        if (same > best)
            best = same;
        run = 0;
        for (k = 0; k < m; k++) {
            if (k > 0 && cmp_dir(&d[k - 1], &d[k]) == 0)
                run++;
            else
                run = 1;
            if (same + run > best)
                best = same + run;
        }
    }
    return best;
}

int main(void)
{
    int x[] = {1, 3, 5, 7, 2, 4, 6};
    int y[] = {1, 2, 3, 4, 5, 1, 6};
    printf("most on one line: %d\n",
           most_on_line(x, y, 7));
    return 0;
}
```

</details>

```text id="lc149-out" output-of="slopes.c"
most on one line: 4
```

<SeeLink src="verify/see/slopes.c" output="lc149-out" label="Step through this in See" />

### Trace on our example {#lc149-trace}

The trace prints the work for every anchor. Anchor 0 is the point (1, 1), and its six later points give these directions.

- (3, 2) gives (2, 1), which is already reduced.
- (5, 3) gives (4, 2), the gcd is 2, and the reduced pair is (2, 1).
- (7, 4) gives (6, 3), the gcd is 3, and the reduced pair is (2, 1).
- (2, 5) gives (1, 4).
- (4, 1) gives (3, 0), the gcd is 3, and the reduced pair is (1, 0), so a flat line reduces to (1, 0).
- (6, 6) gives (5, 5), the gcd is 5, and the reduced pair is (1, 1).

After sorting, the list is (1,0) (1,1) (1,4) (2,1) (2,1) (2,1). The scan keeps `run`, the length of the current block of equal pairs. It is 1 for each of the first four entries and then 2 and 3 on the second and third copies of (2, 1). With `same` equal to 1, the value `same + run` reaches 4 at the last entry, and `best` becomes 4. Those three copies of (2, 1) are the points (3, 2), (5, 3) and (7, 4), and the anchor makes the fourth point.

Anchor 1 is (3, 2). The points (5, 3) and (7, 4) again give (2, 1), so that anchor finds only 3 points on its best line. The point (2, 5) gives $dx = -1$ and $dy = 3$, and the sign rule turns it into (1, -3). The remaining anchors have fewer later points and never beat 4, so every "best so far" line after anchor 0 still says 4 and the answer is 4, as the program printed.

<details><summary>Trace of the run</summary>

```text id="lc149-trace" output-of="slopes_trace.c"
anchor i = 0, point (1, 1)
  j = 1, (3, 2): dx = 2, dy = 1, g = 1, reduced (2, 1)
  j = 2, (5, 3): dx = 4, dy = 2, g = 2, reduced (2, 1)
  j = 3, (7, 4): dx = 6, dy = 3, g = 3, reduced (2, 1)
  j = 4, (2, 5): dx = 1, dy = 4, g = 1, reduced (1, 4)
  j = 5, (4, 1): dx = 3, dy = 0, g = 3, reduced (1, 0)
  j = 6, (6, 6): dx = 5, dy = 5, g = 5, reduced (1, 1)
  sorted: (1,0) (1,1) (1,4) (2,1) (2,1) (2,1)
  k = 0, (1,0): run = 1, same + run = 2
  k = 1, (1,1): run = 1, same + run = 2
  k = 2, (1,4): run = 1, same + run = 2
  k = 3, (2,1): run = 1, same + run = 2
  k = 4, (2,1): run = 2, same + run = 3
  k = 5, (2,1): run = 3, same + run = 4
  best so far = 4 (anchor 0)
anchor i = 1, point (3, 2)
  j = 2, (5, 3): dx = 2, dy = 1, g = 1, reduced (2, 1)
  j = 3, (7, 4): dx = 4, dy = 2, g = 2, reduced (2, 1)
  j = 4, (2, 5): dx = -1, dy = 3, g = 1, reduced (1, -3)
  j = 5, (4, 1): dx = 1, dy = -1, g = 1, reduced (1, -1)
  j = 6, (6, 6): dx = 3, dy = 4, g = 1, reduced (3, 4)
  sorted: (1,-3) (1,-1) (2,1) (2,1) (3,4)
  k = 0, (1,-3): run = 1, same + run = 2
  k = 1, (1,-1): run = 1, same + run = 2
  k = 2, (2,1): run = 1, same + run = 2
  k = 3, (2,1): run = 2, same + run = 3
  k = 4, (3,4): run = 1, same + run = 2
  best so far = 4 (anchor 0)
anchor i = 2, point (5, 3)
  j = 3, (7, 4): dx = 2, dy = 1, g = 1, reduced (2, 1)
  j = 4, (2, 5): dx = -3, dy = 2, g = 1, reduced (3, -2)
  j = 5, (4, 1): dx = -1, dy = -2, g = 1, reduced (1, 2)
  j = 6, (6, 6): dx = 1, dy = 3, g = 1, reduced (1, 3)
  sorted: (1,2) (1,3) (2,1) (3,-2)
  k = 0, (1,2): run = 1, same + run = 2
  k = 1, (1,3): run = 1, same + run = 2
  k = 2, (2,1): run = 1, same + run = 2
  k = 3, (3,-2): run = 1, same + run = 2
  best so far = 4 (anchor 0)
anchor i = 3, point (7, 4)
  j = 4, (2, 5): dx = -5, dy = 1, g = 1, reduced (5, -1)
  j = 5, (4, 1): dx = -3, dy = -3, g = 3, reduced (1, 1)
  j = 6, (6, 6): dx = -1, dy = 2, g = 1, reduced (1, -2)
  sorted: (1,-2) (1,1) (5,-1)
  k = 0, (1,-2): run = 1, same + run = 2
  k = 1, (1,1): run = 1, same + run = 2
  k = 2, (5,-1): run = 1, same + run = 2
  best so far = 4 (anchor 0)
anchor i = 4, point (2, 5)
  j = 5, (4, 1): dx = 2, dy = -4, g = 2, reduced (1, -2)
  j = 6, (6, 6): dx = 4, dy = 1, g = 1, reduced (4, 1)
  sorted: (1,-2) (4,1)
  k = 0, (1,-2): run = 1, same + run = 2
  k = 1, (4,1): run = 1, same + run = 2
  best so far = 4 (anchor 0)
anchor i = 5, point (4, 1)
  j = 6, (6, 6): dx = 2, dy = 5, g = 1, reduced (2, 5)
  sorted: (2,5)
  k = 0, (2,5): run = 1, same + run = 2
  best so far = 4 (anchor 0)
anchor i = 6, point (6, 6)
  sorted:
  best so far = 4 (anchor 0)
answer 4
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc149-cost}

There are $n$ anchors. Anchor $i$ looks at the $n - 1 - i$ later points, and each needs one gcd. Euclid's algorithm takes at most about 20 remainder steps for numbers up to 20000, which is $O(\log C)$ for coordinates of size up to $C$. Then one `qsort` of $m = n - 1 - i$ entries costs $O(m \log m)$, and the scan costs $m$ steps. Adding over all anchors gives $O(n^2 \log n)$ for the sorts plus $O(n^2 \log C)$ for the gcds. For 300 points that is 44850 gcds and 300 sorts of at most 299 entries, a few hundred thousand basic operations, against 13455000 tests for the brute force. The array `d` holds at most $n$ pairs, so the extra space is $O(n)$.

The edge cases from the tests behave as follows.

| Points | Answer | Why |
|---|---|---|
| none | 0 | the anchor loop never runs |
| (5, 7) | 1 | `same` starts at 1 |
| (1, 1), (2, 5) | 2 | any two points share a line |
| (3, 4) four times | 4 | every copy is counted in `same` |
| (0, 1), (0, 2), (0, 3), (5, 3) | 3 | an upright line: $dx = 0$ reduces to (0, 1) |
| (1, 1), (2, 1), (2, 1), (3, 1) | 4 | a flat line with a repeated point |
| (-10000, -10000), (10000, 10000), (0, 0), (-10000, 10000), (10000, -10000) | 3 | the diagonal through the origin |

Overflow needs a thought. The brute force multiplies two differences, each at most 20000 in size, so a product is at most 400000000, which fits in an `int` whose limit is about 2.1 billion. With coordinates beyond roughly 23000 a cross product could overflow, which is why the statement fixes the range. The reduced-slope solution only subtracts and divides, so it is safe for any coordinates whose differences fit in an `int`.

> [!NOTE] Interview corner
> **Say aloud.** "I take each point as the anchor and count how many later points share a direction with it. I reduce the direction by the gcd and fix its sign, so equal slopes are equal integer pairs, with no floating point and no division by zero. Brute force is cubic with the cross product. This is quadratic times a logarithm because of the sort."
>
> **Follow-ups.** Count the equal pairs with a hash table to reach $O(n^2)$. Print the line itself by remembering the anchor and the direction. Handle points in three dimensions with the gcd of three numbers. Count the lines that hold at least 3 points. Explain why starting the inner loop at `i + 1` is enough.
>
> **Classic mistakes.** Using a `double` slope, which fails on upright lines and on close slopes. Forgetting the sign rule, so that (1, 2) and (-1, -2) differ. Comparing only `dx` or only `dy` after reducing. Forgetting the +1 for the anchor, or forgetting to reset the count for the next anchor. Returning the number of pairs instead of the number of points. Mishandling repeated points, and the cases with fewer than 3 points, where the answer is the number of points.

<Quiz id="q3" />

## What carries over {#carry}

Points on one line are points with one direction from a common anchor, and the gcd turns a direction into a single exact pair of integers once the sign is fixed. The rest is counting equal items: collect the pairs for one anchor, sort them and read off the longest run. The same recipe, fix one element, normalise the rest relative to it and count equal results, applies whenever many objects must be grouped by a ratio.

<Quiz id="q4" />
