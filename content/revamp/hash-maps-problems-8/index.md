---
title: "Hash Maps, Round 2, 8: Minimum Rabbits from Their Answers and Smallest Rectangle from Points"
slug: "hash-maps-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two hash-map problems solved in C: the fewest animals that can have given a list of answers about their colour, and the smallest axis-parallel rectangle whose four corners are all given points. Each comes with a brute force, the key observation, a traced example and an interview box."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 242
teaches: [lc781-rabbits-in-forest, lc939-minimum-area-rectangle]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, hash-maps-problems-7]
merged_from: []
---

A hash map answers the question "is this key here, and what is stored with it?" in constant expected time. [Hashing](/hashing#hash-functions) turns a key into a home slot, and [open addressing](/open-addressing#linear-probing) settles a collision by trying the next slot until it finds the key or an empty slot. Both problems below use that tool, in two different shapes. When the key is a small number, the table can be an array indexed by the key itself. When the key is a pair of numbers, the pair is packed into one number and stored in an open-addressing table.

The first problem asks for the fewest animals in a park that can have produced a list of answers about their colours. The second asks for the smallest rectangle, with sides along the axes, whose four corners all belong to a given set of points.

## Fewest animals behind answers {#lc781}

Practise it on LeetCode: 781. Rabbits in Forest.

Every animal in a park has exactly one colour. Some of the animals were asked "how many other animals have your colour?", and their answers are stored in an array `a`. Every answer is between 0 and 999, and the animals that were not asked are not recorded. We want the smallest total number of animals in the park for which all the recorded answers can be true.

Take the answers 1, 1, 2, 2, 2, 2, 0. The two animals that answered 1 can share a colour: each has exactly one other animal of its colour, so that colour has 2 animals. An animal that answered 2 lives in a colour of 3 animals. Four animals answered 2, which is more than one such colour can hold, so two colours of 3 are needed, 6 animals in all, and two of them were never asked. The animal that answered 0 is alone in its colour. The total is $2 + 6 + 1 = 9$.

### Brute force {#lc781-brute}

The direct approach tries every way to split the asked animals into colour groups. A group is legal when all its members gave the same answer $k$ and it has at most $k + 1$ members, because a colour with answer $k$ has exactly $k + 1$ animals. A legal group stands for $k + 1$ animals in the park, whether or not all of them were asked. The program keeps the smallest total over all legal splits, and on our example it prints 9.

The number of ways to split $n$ items into groups is the Bell number. It is 877 for our 7 answers and 115,975 for 10 answers, and it grows faster than any exponential after that. The program stops a branch as soon as its total reaches the best total found so far, which helps in practice but does not change the growth, so an array of 1000 answers is far out of reach.

<details><summary>Brute force program</summary>

```c title="fewest_animals_brute.c"
#include <stdio.h>

/* Brute force: try every way to split the answering
   animals into colour groups. A group is legal when all
   its members gave the same answer k and it has at most
   k + 1 members; it then stands for k + 1 animals in all.
   Keep the smallest legal total. */
static int ans[16], group[16], gsize[16], gans[16], best;

static void split(int i, int n, int ngroups, int total)
{
    int g;
    if (total >= best && best >= 0)
        return;
    if (i == n) {
        best = total;
        return;
    }
    for (g = 0; g < ngroups; g++)      /* join an existing group */
        if (gans[g] == ans[i] && gsize[g] < gans[g] + 1) {
            gsize[g]++;
            group[i] = g;
            split(i + 1, n, ngroups, total);
            gsize[g]--;
        }
    gans[ngroups] = ans[i];            /* or open a new one */
    gsize[ngroups] = 1;
    group[i] = ngroups;
    split(i + 1, n, ngroups + 1, total + ans[i] + 1);
}

int fewest_animals_brute(const int a[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        ans[i] = a[i];
    best = -1;
    split(0, n, 0, 0);
    return best;
}

int main(void)
{
    int a[] = {1, 1, 2, 2, 2, 2, 0};
    printf("%d animals\n", fewest_animals_brute(a, 7));
    return 0;
}
```

```text output-of="fewest_animals_brute.c"
9 animals
```

</details>

### The key observation {#lc781-idea}

Each answer says something about the size of the colour. An animal that answered $k$ states that its colour has exactly $k + 1$ animals. Two animals with different answers therefore cannot share a colour, because that colour would have two different sizes. Animals with the same answer $k$ can share a colour, but a colour holds at most $k + 1$ of them.

The different answers are independent problems. If $c$ animals answered $k$, they must be packed into colours of $k + 1$ places, and the fewest colours is $\lceil c / (k + 1) \rceil$. Each of those colours adds $k + 1$ animals to the park, filled or not, because the unasked members exist anyway. Fewer colours would not have room for all $c$ animals, and more colours would only add animals, so packing greedily is optimal.

One pass over the array does this packing. For each answer $k$ keep the number of empty places in the newest colour of that answer. An animal that answered $k$ takes a place if one is free. Otherwise it opens a new colour, which adds $k + 1$ to the total and leaves $k$ empty places.

<Quiz id="q1" />

### The solution in C {#lc781-code}

The array `seats` is the hash map. Its key is the answer and its hash function is the identity, so key $k$ lives in slot $k$ and no collision can happen. This is the [direct addressing](/hashing#direct-addressing) of the hashing chapter, and it works because every answer is below 1000. The array is `static` so that 1000 integers do not sit on the stack, and the first loop clears it at the start of each call.

In the main loop, `seats[k] > 0` means that the newest colour of answer `k` still has a free place, so the animal joins it and the count drops by one. Otherwise the animal opens a new colour: `total` grows by `k + 1` and the remaining `k` places are recorded in `seats[k]`. For the answer 0 the new colour has no place left, which is correct, because that animal is alone.

```c id="lc781-core"
#define MAXA 1000  /* every answer is below MAXA */

/* a[i] is the answer of animal i to "how many OTHER
   animals have your colour". Returns the fewest animals
   that can give exactly these answers. seats[k] = empty
   places left in the newest colour group of answer k. */
int fewest_animals(const int a[], int n)
{
    static int seats[MAXA];
    int i, k, total = 0;
    for (k = 0; k < MAXA; k++)
        seats[k] = 0;
    for (i = 0; i < n; i++) {
        k = a[i];
        if (seats[k] > 0) {
            seats[k]--;        /* joins an open group */
        } else {
            total += k + 1;    /* a new group of k + 1 */
            seats[k] = k;      /* the other k seats */
        }
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="fewest_animals.c"
#include <stdio.h>

#define MAXA 1000  /* every answer is below MAXA */

/* a[i] is the answer of animal i to "how many OTHER
   animals have your colour". Returns the fewest animals
   that can give exactly these answers. seats[k] = empty
   places left in the newest colour group of answer k. */
int fewest_animals(const int a[], int n)
{
    static int seats[MAXA];
    int i, k, total = 0;
    for (k = 0; k < MAXA; k++)
        seats[k] = 0;
    for (i = 0; i < n; i++) {
        k = a[i];
        if (seats[k] > 0) {
            seats[k]--;        /* joins an open group */
        } else {
            total += k + 1;    /* a new group of k + 1 */
            seats[k] = k;      /* the other k seats */
        }
    }
    return total;
}

int main(void)
{
    int a[] = {1, 1, 2, 2, 2, 2, 0};
    printf("%d animals\n", fewest_animals(a, 7));
    return 0;
}
```

</details>

```text id="lc781-out" output-of="fewest_animals.c"
9 animals
```

<SeeLink src="verify/see/fewest_animals.c" output="lc781-out" label="Step through this in See" />

### Trace on our example {#lc781-trace}

The trace prints one row per animal: its answer, the free places found for that answer, what happened, the running total and the places left for the answers 0, 1 and 2.

The first animal answered 1 and finds no place, so it opens a colour of 2 animals. The total becomes 2 and one place is left for the answer 1. The second animal answered 1 and takes that place, so the total stays 2. The third animal answered 2, finds no place and opens a colour of 3, which makes the total 5 and leaves two places. The fourth and fifth animals answered 2 and fill those two places, so the total stays 5. The sixth animal answered 2 and finds no place, so a second colour of 3 begins: the total reaches 8 with two places left. The last animal answered 0 and opens a colour of 1, which brings the total to 9. The two places still free in the second colour of 3 stand for animals that exist but were never asked.

<details><summary>Trace of the run</summary>

```text id="lc781-trace" output-of="fewest_animals_trace.c"
answers: 1 1 2 2 2 2 0
step i a[i] seats[a[i]] before  action                      total  seats[0] seats[1] seats[2]
   1 0   1        0          new group of 2, total + 2       2         0        1        0
   2 1   1        1          joins the open group            2         0        0        0
   3 2   2        0          new group of 3, total + 3       5         0        0        2
   4 3   2        2          joins the open group            5         0        0        1
   5 4   2        1          joins the open group            5         0        0        0
   6 5   2        0          new group of 3, total + 3       8         0        0        2
   7 6   0        0          new group of 1, total + 1       9         0        0        2
9 animals
```

</details>

### Cost and edge cases {#lc781-cost}

The loop makes one pass over the $n$ answers and does a constant amount of work for each: one read of `seats` and one update. The time is $\Theta(n)$, and clearing the array adds a fixed 1000 steps. The extra space is the 1000 integers of `seats`. If answers could be as large as a billion, a real hash map from the answer to its free places would replace the array and the pass would stay the same. The brute force examines a Bell number of splits instead.

The edge cases that matter:

- No animals were asked: the total is 0.
- Every answer is 0: each animal is alone, so the total equals the number of animals. The answers 0, 0, 0 give 3.
- A single animal answers 5: its colour has 6 animals, so the total is 6, although only one was asked.
- Exactly $k + 1$ animals with answer $k$ fill one colour: four animals answering 3 give 4. One more animal needs a second colour, so five animals answering 3 give 8 and not 5.
- The largest answer, given twice, as in 999 and 999: one colour of 1000.
- All answers different, as in 0, 1, 2, 3: every animal needs its own colour, and the total is $1 + 2 + 3 + 4 = 10$.

> [!NOTE] Interview corner
> **What to say aloud.** "An answer of $k$ means a colour of exactly $k + 1$ animals, so different answers mean different colours. I group equal answers and pack them $k + 1$ to a colour, which needs $\lceil c / (k + 1) \rceil$ colours for $c$ animals, each worth $k + 1$. One pass with a map from the answer to the free places of its open colour gives linear time."
>
> **Usual follow-ups.** Why is greedy packing optimal? Each colour of answer $k$ costs $k + 1$ whatever its fill, and fewer colours than the ceiling cannot hold all the animals. What if the largest possible total is wanted? Every animal can be in its own colour, so the sum of $k + 1$ over all animals. What if answers go up to a billion? Use a hash map from the answer to the free places and keep the same pass.
>
> **Classic mistakes.** Adding $k$ instead of $k + 1$ for a new colour, which forgets the animal that answered. Giving a new colour $k + 1$ free places after the animal has joined, which allows $k + 2$ animals. Returning the number of asked animals, or the sum of the answers.

<Quiz id="q2" />

## Smallest rectangle from points {#lc939}

Practise it on LeetCode: 939. Minimum Area Rectangle.

A set of $n$ distinct points on a grid is given. Every coordinate is between 0 and 40000, and $n$ is at most 500. A rectangle counts when its sides are parallel to the axes and all four corners are given points. We want the smallest area of such a rectangle, or 0 when there is none.

Our example has the seven points (1,1), (1,3), (3,1), (3,3), (2,2), (4,1) and (4,3). Three rectangles exist. The corners (1,1), (1,3), (3,1) and (3,3) give the area $2 \times 2 = 4$. The corners (1,1), (1,3), (4,1) and (4,3) give $3 \times 2 = 6$. The corners (3,1), (3,3), (4,1) and (4,3) give $1 \times 2 = 2$. The answer is 2. The point (2,2) is in no rectangle, because its partners (1,2), (2,1), (2,3) and (3,2) are missing.

### Brute force {#lc939-brute}

The direct approach takes every group of 4 points and checks whether they use exactly 2 different x values and 2 different y values. Four distinct points that do so are the four corners of an axis-parallel rectangle. A set of 7 points has 35 such groups, which is easy. For $n = 500$ the number of groups is $\binom{500}{4}$, about 2.57 billion, and each one needs a dozen comparisons, which is far too slow. The brute force program below prints 2 for our example.

<details><summary>Brute force program</summary>

```c title="small_rect_brute.c"
#include <stdio.h>

/* 1 if the 4 points p, q, r, s are the 4 corners of a
   rectangle with sides along the axes; *area gets its
   area. The points are distinct. */
static int corners(const int x[], const int y[],
                   int p, int q, int r, int s, int *area)
{
    int id[4], xs[2], ys[2], t, u, nx = 0, ny = 0;
    id[0] = p; id[1] = q; id[2] = r; id[3] = s;
    for (t = 0; t < 4; t++) {       /* collect the distinct x and y values */
        for (u = 0; u < nx && xs[u] != x[id[t]]; u++)
            ;
        if (u == nx) {
            if (nx == 2) return 0;
            xs[nx++] = x[id[t]];
        }
        for (u = 0; u < ny && ys[u] != y[id[t]]; u++)
            ;
        if (u == ny) {
            if (ny == 2) return 0;
            ys[ny++] = y[id[t]];
        }
    }
    if (nx != 2 || ny != 2)
        return 0;
    /* 4 distinct points, only 2 x values and 2 y values: they are the 4 corners */
    *area = (xs[0] > xs[1] ? xs[0] - xs[1] : xs[1] - xs[0]) *
            (ys[0] > ys[1] ? ys[0] - ys[1] : ys[1] - ys[0]);
    return 1;
}

/* Brute force: try every 4 points. */
int small_rect_brute(const int x[], const int y[], int n)
{
    int p, q, r, s, area, best = 0;
    for (p = 0; p < n; p++)
        for (q = p + 1; q < n; q++)
            for (r = q + 1; r < n; r++)
                for (s = r + 1; s < n; s++)
                    if (corners(x, y, p, q, r, s, &area) &&
                        (best == 0 || area < best))
                        best = area;
    return best;
}

int main(void)
{
    int x[] = {1, 1, 3, 3, 2, 4, 4};
    int y[] = {1, 3, 1, 3, 2, 1, 3};
    printf("smallest area %d\n", small_rect_brute(x, y, 7));
    return 0;
}
```

```text output-of="small_rect_brute.c"
smallest area 2
```

</details>

### The key observation {#lc939-idea}

Two opposite corners fix a rectangle. Call the point $i$ the lower left corner and the point $j$ the upper right corner, which means $x_i < x_j$ and $y_i < y_j$. The rectangle exists exactly when the other two corners, $(x_i, y_j)$ at the upper left and $(x_j, y_i)$ at the lower right, are also given points. Asking whether a point is given is a set lookup, so the plan is to put all points into a hash set first.

A point $(x, y)$ becomes the single key $x \cdot 40001 + y$. This is a row-major numbering of a grid whose rows have 40001 cells, and it is one to one because $y$ is at most 40000. Different points never get the same key, so a lookup of the key answers the question about the point.

Every axis-parallel rectangle has exactly one lower left and one upper right corner, so each one is found exactly once, as the pair $(i, j)$ with $i$ the lower left corner. No other pair passes both lookups. There are $n^2$ ordered pairs and two lookups for each.

<Quiz id="q3" />

### The solution in C {#lc939-code}

The table is the open-addressing table of the [linear probing](/open-addressing#linear-probing) section. It has 2053 slots, a prime number, and holds at most 500 points, so its load is at most about 0.24. The helper `find` is in the Full program box below. It forms the key $k = x \cdot 40001 + y$, starts at slot $k \bmod 2053$ and moves forward while the slot is used by another key. It returns the slot that holds the key, or the empty slot where the key would be stored.

The first block clears the table and inserts every point.

```c id="lc939-core"
/* n distinct points (x[i], y[i]). Returns the smallest
   area of a rectangle with sides along the axes whose 4
   corners are given points, or 0 when there is none. */
int small_rect(const int x[], const int y[], int n)
{
    int i, j, h, best = 0, area;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(x[i], y[i]);
        used[h] = 1;
        key[h] = x[i] * W + y[i];
    }
```

The second block tries every ordered pair of points as lower left and upper right corner.

```c id="lc939-core2"
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++) {
            if (x[i] >= x[j] || y[i] >= y[j])
                continue;     /* i must be lower left */
            if (!used[find(x[i], y[j])])
                continue;     /* no upper left corner */
            if (!used[find(x[j], y[i])])
                continue;     /* no lower right corner */
            area = (x[j] - x[i]) * (y[j] - y[i]);
            if (best == 0 || area < best)
                best = area;
        }
    return best;
}
```

<details><summary>Full program</summary>

```c title="small_rect.c"
#include <stdio.h>

#define M 2053    /* table size, prime; n <= 500 */
#define W 40001   /* coordinates are 0..40000 */
static int key[M], used[M];

/* the slot of point (x, y), or the empty slot for it */
static int find(int x, int y)
{
    int k = x * W + y;
    int h = (int)((unsigned)k % M);
    while (used[h] && key[h] != k)
        h = (h + 1) % M;
    return h;
}

/* n distinct points (x[i], y[i]). Returns the smallest
   area of a rectangle with sides along the axes whose 4
   corners are given points, or 0 when there is none. */
int small_rect(const int x[], const int y[], int n)
{
    int i, j, h, best = 0, area;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(x[i], y[i]);
        used[h] = 1;
        key[h] = x[i] * W + y[i];
    }
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++) {
            if (x[i] >= x[j] || y[i] >= y[j])
                continue;     /* i must be lower left */
            if (!used[find(x[i], y[j])])
                continue;     /* no upper left corner */
            if (!used[find(x[j], y[i])])
                continue;     /* no lower right corner */
            area = (x[j] - x[i]) * (y[j] - y[i]);
            if (best == 0 || area < best)
                best = area;
        }
    return best;
}

int main(void)
{
    int x[] = {1, 1, 3, 3, 2, 4, 4};
    int y[] = {1, 3, 1, 3, 2, 1, 3};
    printf("smallest area %d\n", small_rect(x, y, 7));
    return 0;
}
```

</details>

```text id="lc939-out" output-of="small_rect.c"
smallest area 2
```

<SeeLink src="verify/see/small_rect.c" output="lc939-out" label="Step through this in See" />

### Trace on our example {#lc939-trace}

The trace first lists the 7 points with their keys and slots. The point (1,1) has the key $1 \cdot 40001 + 1 = 40002$, and $40002 \bmod 2053 = 995$ is its home slot. No two of the 7 points collide, so each sits in its home slot.

Then the pairs that pass the first test are tried, six in all. Step 1 takes (1,1) and (3,3). The corners (1,3) and (3,1) are both in the set, so the area is 4 and `best` is 4. Step 2 takes (1,1) and (2,2). The corner (1,2) is missing, so the pair is dropped, and the second lookup is not made. Step 3 takes (1,1) and (4,3). Both corners are present and the area 6 is not smaller than 4. Step 4 takes (3,1) and (4,3). The corners (3,3) and (4,1) are present, the area is 2 and `best` becomes 2. Steps 5 and 6 start from (2,2), and the corner (2,3) is missing in both, so they change nothing.

The other 43 ordered pairs fail the test $x_i < x_j$ and $y_i < y_j$ and are skipped at once. The final answer is 2.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc939-trace" output-of="small_rect_trace.c"
points into the set:
  (1,1) key 40002  slot 995
  (1,3) key 40004  slot 997
  (3,1) key 120004  slot 930
  (3,3) key 120006  slot 932
  (2,2) key 80004  slot 1990
  (4,1) key 160005  slot 1924
  (4,3) key 160007  slot 1926
pairs i, j with x[i] < x[j] and y[i] < y[j]:
step  i  j  lower left  upper right  (x[i],y[j]) in set?  (x[j],y[i]) in set?  area  best
   1  0  3  (1,1)       (3,3)        (1,3) yes            (3,1) yes              4     4
   2  0  4  (1,1)       (2,2)        (1,2) no             not looked up           -     4
   3  0  6  (1,1)       (4,3)        (1,3) yes            (4,1) yes              6     4
   4  2  6  (3,1)       (4,3)        (3,3) yes            (4,1) yes              2     2
   5  4  3  (2,2)       (3,3)        (2,3) no             not looked up           -     2
   6  4  6  (2,2)       (4,3)        (2,3) no             not looked up           -     2
43 ordered pairs skipped (i not lower left of j)
smallest area 2
```

</details>

### Cost and edge cases {#lc939-cost}

Building the set takes $n$ insertions, each $O(1)$ in expectation at a load below 0.25. The two nested loops visit $n^2$ ordered pairs. Each pair costs two comparisons and at most two lookups, so the total is $\Theta(n^2)$ expected time. For $n = 500$ that is 250,000 pairs and at most 500,000 lookups, against 2.57 billion groups for the brute force. The extra space is the two arrays of 2053 integers.

The numbers fit in an `int`. The largest area is $40000 \times 40000 = 1{,}600{,}000{,}000$ and the largest key is $40000 \cdot 40001 + 40000 = 1{,}600{,}080{,}000$, both below $2{,}147{,}483{,}647$.

The edge cases that matter:

- No points or one point: no rectangle, so the answer is 0.
- Points on a diagonal, such as (0,0), (1,1), (2,2), (3,3): no rectangle, answer 0.
- Only three corners present, such as (0,0), (0,5), (5,0): the fourth lookup fails, answer 0.
- The smallest possible rectangle has area 1, for the points (0,0), (0,1), (1,0), (1,1).
- The largest possible rectangle has the corners (0,0), (0,40000), (40000,0), (40000,40000) and area 1,600,000,000.
- A pair with the same x or the same y is not a rectangle. It has area 0, and since 0 also means "none", it has to be skipped by the test `x[i] >= x[j] || y[i] >= y[j]`.
- Two rows holding the x values 0, 2, 3 at y = 0 and at y = 7: the rectangles have areas 14, 21 and 7, so the answer is 7.

> [!NOTE] Interview corner
> **What to say aloud.** "Two opposite corners fix the rectangle, and the other two must be given points, so I need a set of points. I pack $(x, y)$ into the key $x \cdot 40001 + y$ and use an open-addressing table. For every ordered pair with the first point to the lower left of the second I look up the two other corners. That is $n^2$ pairs against $n^4$ for trying every group of four points."
>
> **Usual follow-ups.** Why 40001? So that different points never pack to the same key, since $y$ is at most 40000. Can it be faster? Sort the points by x, and for every two points in one column remember the last column where that pair of y values appeared. The worst case is still about $n^2$ but far fewer pairs are looked at in practice. What if the rectangles may be rotated? Match the diagonals by their midpoint and length with a map from that pair to the list of diagonals.
>
> **Classic mistakes.** Checking only one of the two missing corners. Letting through pairs with equal x or equal y, so that area 0 looks like "no rectangle". Hashing $x + y$ or $x \cdot y$ as the key, which sends different points to the same key, so a lookup can say yes for a point that is not there.

<Quiz id="q5" />

## Two shapes of key {#shapes}

Both problems keep a table that answers "what do I know about this key?" in constant time. In the first, the key is a small answer, the table is an array indexed by the answer, and the stored value is the number of free places in the newest colour. In the second, the key is a pair of coordinates packed into one integer, and an open-addressing table tells whether a point is present. In each case the table turns an expensive search into a single lookup: the Bell-number search for colour groups becomes one pass, and the search over groups of four points becomes two lookups per pair.

As practice, find the largest possible total for the animals (every animal in its own colour), and change the rectangle program to count all rectangles instead of finding the smallest.
