---
title: "Greedy 1: Matching Cookies to Children, Loading the Truck with the Best Boxes and More"
slug: "greedy-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four greedy problems on one sorted-order idea: giving cookies to children, loading a truck with the most units, planting flowers with no two side by side, and giving change at a lemonade stall."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 140
teaches: [lc455-assign-cookies, lc1710-maximum-units-on-a-truck, lc605-can-place-flowers, lc860-lemonade-change]
mentions: [task-scheduler-with-cooldown, greedy-failure-coin-change]
prerequisites: [greedy-algorithms]
merged_from: []
---

A greedy algorithm builds its answer one step at a time. At each step it takes the choice that looks best by a fixed rule, and it never takes a choice back. The chapter on [greedy algorithms](/greedy-algorithms#greedy-idea) showed that such a rule is only trusted after an [exchange argument](/greedy-algorithms#exchange-argument): take any best answer, swap in the greedy choice, and check that the answer does not get worse. This chapter applies that routine to four small problems. Cookies are given to children, boxes are loaded onto a truck, flowers are planted in a bed, and change is handed out at a lemonade stall.

## How to recognise a greedy problem {#recognise}

Four signs in a problem statement point to a greedy solution.

- The question asks for a largest or smallest count, or asks whether something is possible at all, and each step offers a simple choice.
- The items can be ordered by one key, such as size, greed, units per box, or position from left to right.
- A choice that has been made never has to be taken back later.
- Other rules break on a small input, and the reason the chosen rule works fits into one sentence. That sentence is the exchange argument.

A problem that fails the last sign needs a different method. With coins of value 4, 3 and 1, the amount 6 is paid by greedy as 4, 1 and 1, which is 3 coins, while 3 and 3 needs only 2. The [coin example](/greedy-algorithms#coin-change) of the earlier chapter shows why the exchange argument fails there.

The four problems below follow the same routine. The first one sorts two lists and walks through them with two pointers. The second sorts one list by a key and takes as much as fits. The third scans a row once and decides each cell on the spot. The fourth keeps two counters and chooses between two ways of paying.

## Match cookies to children {#lc455}

Practise it on LeetCode: 455. Assign Cookies.

A plate holds some cookies and a group of children wait for them. Child $i$ has a greed value `g[i]`, and the child is content only with a cookie of size at least `g[i]`. Every cookie goes to at most one child, and every child gets at most one cookie. The task is to make as many children content as possible and return how many.

Our example has four children with greed 5, 2, 7 and 3, and four cookies of sizes 3, 6, 2 and 2. The answer is 3: the child with greed 2 gets a cookie of size 2, the child with greed 3 gets the cookie of size 3, and the child with greed 5 gets the cookie of size 6. The child with greed 7 gets nothing, because no cookie is that large.

### Brute force {#lc455-brute}

The direct method tries every way of handing out the cookies. For each child there is one choice to give nothing, and one choice for every cookie that is still unused and big enough. With $n$ children and $m$ cookies that is up to $(m + 1)^n$ plans. Our example has at most $5^4 = 625$ plans, which is easy, but 10 children and 10 cookies already allow up to $11^{10}$, about 26 billion.

<details><summary>Brute force program</summary>

```c title="cookies_brute.c"
/* cookies_brute.c: try every way to hand out the cookies. Child i gets no cookie, or any unused
   cookie that is big enough. Cost: up to (m + 1)^n ways for n children and m cookies. */
#include <stdio.h>

static int give(const int g[], int ng, const int s[], int ns, int i, int used)
{
    int best, j, t;
    if (i == ng)
        return 0;
    best = give(g, ng, s, ns, i + 1, used);                 /* child i gets nothing */
    for (j = 0; j < ns; j++)
        if (!(used & (1 << j)) && s[j] >= g[i]) {
            t = 1 + give(g, ng, s, ns, i + 1, used | (1 << j));
            if (t > best)
                best = t;
        }
    return best;
}

int content_children_brute(const int g[], int ng, const int s[], int ns)
{
    return give(g, ng, s, ns, 0, 0);
}

int main(void)
{
    int g[] = {5, 2, 7, 3}, s[] = {3, 6, 2, 2};
    printf("content children: %d\n", content_children_brute(g, 4, s, 4));
    return 0;
}
```

```text output-of="cookies_brute.c"
content children: 3
```

</details>

### The key observation {#lc455-idea}

Look at the child with the smallest greed among those still waiting, and at the smallest cookie that is left. There are two cases.

If the cookie is large enough for this child, give it to this child. Every other cookie is at least as large, so each of them would also do for this child, and a large cookie is only worth keeping for a child with a larger greed. The exchange argument makes this precise. Take any best plan. If the small cookie is unused in it, give it to this child in place of whatever cookie the child had, and the count stays the same. If it goes to another child, whose greed is at least as large, swap the two cookies between the two children. Both children are still content, because the small cookie fits the first child and the larger cookie fits the second.

If the cookie is too small for this child, it is too small for every other waiting child as well, because all of them are at least as greedy. The cookie is thrown away and the next cookie is tried.

To find the child with the smallest greed and the cookie with the smallest size quickly, sort both lists and keep one pointer in each.

### The solution in C {#lc455-code}

The function sorts both arrays with `qsort` and keeps two positions, `child` and `cookie`. Both start at 0, and `child` also counts the children made content so far. In each round, the condition `s[cookie] >= g[child]` asks whether the smallest remaining cookie fits the smallest remaining child. If it does, `child` moves on. The statement `cookie++` runs in both cases, because a cookie that was used is gone, and a cookie that was too small is useless. The comparison uses `>=`, so a cookie of exactly the right size is accepted.

The function sorts the arrays it receives, so the caller sees them reordered afterwards.

```c id="lc455-core"
static int cmp_int(const void *p, const void *q)
{
    int a = *(const int *)p, b = *(const int *)q;
    return (a > b) - (a < b);
}

/* g[i]: greed of child i (the smallest cookie
   that makes it happy), s[j]: size of cookie j.
   Sorts both arrays. Returns how many children
   can be content at most. */
int content_children(int g[], int ng,
                     int s[], int ns)
{
    int child = 0, cookie = 0;
    qsort(g, ng, sizeof g[0], cmp_int);
    qsort(s, ns, sizeof s[0], cmp_int);
    while (child < ng && cookie < ns) {
        if (s[cookie] >= g[child])
            child++;    /* it fits this child */
        cookie++;       /* used, or useless */
    }
    return child;
}
```

<details><summary>Full program</summary>

```c title="cookies.c"
/* cookies.c: give each child at most one cookie; make as many children content as possible. */
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *p, const void *q)
{
    int a = *(const int *)p, b = *(const int *)q;
    return (a > b) - (a < b);
}

/* g[i]: greed of child i (the smallest cookie
   that makes it happy), s[j]: size of cookie j.
   Sorts both arrays. Returns how many children
   can be content at most. */
int content_children(int g[], int ng,
                     int s[], int ns)
{
    int child = 0, cookie = 0;
    qsort(g, ng, sizeof g[0], cmp_int);
    qsort(s, ns, sizeof s[0], cmp_int);
    while (child < ng && cookie < ns) {
        if (s[cookie] >= g[child])
            child++;    /* it fits this child */
        cookie++;       /* used, or useless */
    }
    return child;
}

int main(void)
{
    int g[] = {5, 2, 7, 3}, s[] = {3, 6, 2, 2};
    printf("content children: %d\n", content_children(g, 4, s, 4));
    return 0;
}
```

</details>

```text id="lc455-out" output-of="cookies.c"
content children: 3
```

<SeeLink src="verify/see/cookies.c" output="lc455-out" label="Step through this in See" />

### Trace on our example {#lc455-trace}

The trace first sorts the greed values to 2, 3, 5, 7 and the cookie sizes to 2, 2, 3, 6. Then the loop runs in four rounds.

1. The child with greed 2 meets the cookie of size 2. It fits, so `child` becomes 1 and `cookie` becomes 1.
2. The child with greed 3 meets the second cookie of size 2. It is too small, so only `cookie` moves, to 2.
3. The same child meets the cookie of size 3. It fits, so `child` becomes 2 and `cookie` becomes 3.
4. The child with greed 5 meets the cookie of size 6. It fits, so `child` becomes 3 and `cookie` becomes 4.

The cookies are now used up, and the loop stops with `child` equal to 3. The child with greed 7 was never served. The value of `child` at the end is the answer, and it agrees with the program's output.

<details><summary>Trace of the run</summary>

```text id="lc455-trace" output-of="cookies_trace.c"
before: g [5 2 7 3] s [3 6 2 2]
sorted: g [2 3 5 7] s [2 2 3 6]
step 1: child=0 (greed 2), cookie=0 (size 2) -> fits, child becomes 1, cookie becomes 1
step 2: child=1 (greed 3), cookie=1 (size 2) -> too small, cookie becomes 2
step 3: child=1 (greed 3), cookie=2 (size 3) -> fits, child becomes 2, cookie becomes 3
step 4: child=2 (greed 5), cookie=3 (size 6) -> fits, child becomes 3, cookie becomes 4
answer = child = 3
```

</details>

### Cost and edge cases {#lc455-cost}

The two sorts take $O(n \log n + m \log m)$ time. The loop adds 1 to `cookie` in every round, so it runs at most $m$ rounds and costs $O(m)$, which the sorts already cover. The extra space is $O(1)$, since `qsort` sorts in place. Compared with the $(m + 1)^n$ plans of the brute force, the sorted version is a small amount of work.

Edge cases:

- A greed value equal to a cookie size: the cookie fits, because the test is `>=`.
- No cookie is large enough for any child: the answer is 0.
- One large cookie and three children: only one child becomes content.
- No cookies, or no children: the loop never runs and the answer is 0.
- Equal greed values or equal sizes need no special care, since the sorted order handles them.

> [!NOTE] Interview corner
> **What to say aloud.** "I sort both lists and give each cookie, from the smallest, to the least greedy child it fits. A cookie that fits the easiest remaining child has no better use, and a cookie that is too small for that child is too small for everyone left. The time is $O(n \log n + m \log m)$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** If the lists arrive already sorted, the loop alone takes $O(n + m)$. If you must report which child got which cookie, record the pair whenever `child` moves on. If the input may not be changed, sort copies.
>
> **Classic mistakes.** Writing `>` where `>=` belongs; moving `child` when the cookie is too small, which skips a child who might fit the next cookie; and sorting only one of the two arrays.

<Quiz id="q1" />

## Most units in the truck {#lc1710}

Practise it on LeetCode: 1710. Maximum Units on a Truck.

A truck has room for a fixed number of boxes. The warehouse has several box types. For each type we know how many boxes of that type exist and how many units each of those boxes holds. All boxes take the same space, so the truck is full when it carries as many boxes as it has room for. The task is to load the truck with the largest total number of units.

Our example has four types, written as (boxes, units per box): (3, 5), (1, 9), (4, 2) and (2, 6). The truck holds 7 boxes. The best load has 38 units: the one box of 9 units, both boxes of 6 units, all three boxes of 5 units, and one box of 2 units.

### Brute force {#lc1710-brute}

The direct method tries, for every type, every number of boxes from 0 up to what exists and what still fits, and keeps the best total. The number of choices multiplies over the types: each type with $c$ boxes offers $c + 1$ options. Our four types give $4 \cdot 2 \cdot 5 \cdot 3 = 120$ combinations before the room is taken into account, and a warehouse with a thousand types would allow far more than any computer can try.

<details><summary>Brute force program</summary>

```c title="truck_brute.c"
/* truck_brute.c: try every number of boxes from every type. Cost: the product of (count + 1). */
#include <stdio.h>

static int load(int box[][2], int nb, int i, int room)
{
    int best = 0, t, v, top;
    if (i == nb)
        return 0;
    top = box[i][0] < room ? box[i][0] : room;
    for (t = 0; t <= top; t++) {
        v = t * box[i][1] + load(box, nb, i + 1, room - t);
        if (v > best)
            best = v;
    }
    return best;
}

int max_units_brute(int box[][2], int nb, int size)
{
    return load(box, nb, 0, size);
}

int main(void)
{
    int box[][2] = {{3, 5}, {1, 9}, {4, 2}, {2, 6}};
    printf("most units: %d\n", max_units_brute(box, 4, 7));
    return 0;
}
```

```text output-of="truck_brute.c"
most units: 38
```

</details>

### The key observation {#lc1710-idea}

Every box uses exactly one place on the truck, whichever type it is. So each place on the truck is worth the units of the box that sits in it, and the best load fills all places with the boxes of highest units.

The exchange argument is short. Suppose a best load carries a box with fewer units while a box with more units stays behind. Replace the first by the second. The truck still holds the same number of boxes, and the total has not decreased. Repeating the swap shows that some best load takes boxes in order of units from the largest down. So sort the types by units per box, largest first, and from each type take as many boxes as exist or still fit, which is the smaller of the two numbers.

This is the [fractional knapsack](/greedy-algorithms#fractional-knapsack) of the earlier chapter, where every item has weight 1.

### The solution in C {#lc1710-code}

The comparison function `by_units_desc` orders two types by their second field, the units per box, with the larger value first. It returns a negative number when the first type has more units, so that `qsort` places it earlier. After the sort, the loop visits the types from richest to poorest. In each step, `take` is the smaller of the box count and the room left, the total grows by `take` times the units per box, and the room shrinks by `take`. The loop condition `size > 0` ends the loop as soon as the truck is full.

```c id="lc1710-core"
static int by_units_desc(const void *p, const void *q)
{
    const int *a = (const int *)p, *b = (const int *)q;
    return (a[1] < b[1]) - (a[1] > b[1]);
}

/* Sorts box[]. Returns the most units the
   truck can carry. */
int max_units(int box[][2], int nb, int size)
{
    int total = 0, i, take;
    qsort(box, nb, sizeof box[0], by_units_desc);
    for (i = 0; i < nb && size > 0; i++) {
        take = box[i][0] < size ? box[i][0] : size;
        total += take * box[i][1];
        size -= take;
    }
    return total;
}
```

<details><summary>Full program</summary>

```c title="truck.c"
/* truck.c: load a truck that holds "size" boxes with the most units. box[i] = {how many boxes of
   this type, units in each box}. */
#include <stdio.h>
#include <stdlib.h>

static int by_units_desc(const void *p, const void *q)
{
    const int *a = (const int *)p, *b = (const int *)q;
    return (a[1] < b[1]) - (a[1] > b[1]);
}

/* Sorts box[]. Returns the most units the
   truck can carry. */
int max_units(int box[][2], int nb, int size)
{
    int total = 0, i, take;
    qsort(box, nb, sizeof box[0], by_units_desc);
    for (i = 0; i < nb && size > 0; i++) {
        take = box[i][0] < size ? box[i][0] : size;
        total += take * box[i][1];
        size -= take;
    }
    return total;
}

int main(void)
{
    int box[][2] = {{3, 5}, {1, 9}, {4, 2}, {2, 6}};
    printf("most units: %d\n", max_units(box, 4, 7));
    return 0;
}
```

</details>

```text id="lc1710-out" output-of="truck.c"
most units: 38
```

<SeeLink src="verify/see/truck.c" output="lc1710-out" label="Step through this in See" />

### Trace on our example {#lc1710-trace}

After sorting, the order of the types is 9, 6, 5 and 2 units per box.

1. The type with 9 units has 1 box. Take $\min(1, 7) = 1$ box, which adds 9 units. The total is 9 and 6 places are left.
2. The type with 6 units has 2 boxes. Take both, which adds 12 units. The total is 21 and 4 places are left.
3. The type with 5 units has 3 boxes. Take all three, which adds 15 units. The total is 36 and 1 place is left.
4. The type with 2 units has 4 boxes, but only 1 place is left. Take $\min(4, 1) = 1$ box, which adds 2 units. The total is 38 and no place is left.

The program prints 38, the same value.

<details><summary>Trace of the run</summary>

```text id="lc1710-trace" output-of="truck_trace.c"
before: (3 boxes x 5 units) (1 boxes x 9 units) (4 boxes x 2 units) (2 boxes x 6 units) 
sorted: (1 boxes x 9 units) (2 boxes x 6 units) (3 boxes x 5 units) (4 boxes x 2 units) 
i=0: take min(1, room) = 1 boxes x 9 = 9 units, total=9, room left=6
i=1: take min(2, room) = 2 boxes x 6 = 12 units, total=21, room left=4
i=2: take min(3, room) = 3 boxes x 5 = 15 units, total=36, room left=1
i=3: take min(4, room) = 1 boxes x 2 = 2 units, total=38, room left=0
answer = 38
```

</details>

### Cost and edge cases {#lc1710-cost}

The sort takes $O(t \log t)$ time for $t$ box types, the loop is a single pass of $O(t)$, and the extra space is $O(1)$. The brute force had a product of $t$ factors.

The total is a sum of products, so it is worth checking that it fits in an `int`. A truck with a million places and at most 1000 units per box carries at most a billion units, which is below the largest `int`, about 2.1 billion.

Edge cases:

- Room 0: the loop does not start and the answer is 0.
- Room 100 in our example: all 10 boxes fit, and the answer is 44.
- A single type with fewer boxes than the room: all of its boxes are taken and the rest of the room stays empty.
- Two types with equal units per box: either order gives the same total.

> [!NOTE] Interview corner
> **What to say aloud.** "Each box takes one place, so the value of a place is the units of its box. I sort the types by units per box, largest first, and from each type I take the smaller of its count and the room left. The time is $O(t \log t)$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** If boxes differ in size and may be split, sort by units per unit of size and the same loop works. If boxes differ in size and must be taken whole, a greedy rule can fail, in the way the [coin example](/greedy-algorithms#coin-change) shows for another problem. If you only need the answer and the types are already sorted, the sort can be skipped.
>
> **Classic mistakes.** Sorting by the number of boxes or by count times units; forgetting the `min` and taking a whole type when it does not fit; and continuing the loop after the room reaches 0.

<Quiz id="q2" />

## Plant more flowers {#lc605}

Practise it on LeetCode: 605. Can Place Flowers.

A flowerbed is a row of cells. A 0 is an empty cell and a 1 holds a flower. Two flowers may not stand in neighbouring cells, and the given bed already obeys this rule. The task is to decide whether $n$ more flowers can be planted without breaking the rule. The answer is yes or no, and the bed itself is not changed.

Our bed has 10 cells: 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, with flowers in cells 2 and 7. Planting 3 more is possible, in cells 0, 4 and 9. Planting 4 more is not possible.

### Brute force {#lc605-brute}

The direct method tries every set of empty cells to plant in, rejects the sets in which two flowers touch, and keeps the largest valid set. A bed of $\text{len}$ cells has up to $2^{\text{len}}$ sets. Our bed has $2^{10} = 1024$, and a bed of 20 cells already has about a million.

<details><summary>Brute force program</summary>

```c title="flowers_brute.c"
/* flowers_brute.c: try every set of empty cells to plant and keep the largest valid one.
   Cost: 2^len sets, each checked in O(1) with bit tricks. For len <= 20. */
#include <stdio.h>

int can_place_brute(const int bed[], int len, int n)
{
    unsigned have = 0, mask, all;
    int i, count, best = 0;
    for (i = 0; i < len; i++)
        if (bed[i])
            have |= 1u << i;
    for (mask = 0; mask < (1u << len); mask++) {
        if (mask & have)
            continue;                   /* a flower is already there */
        all = mask | have;
        if (all & (all >> 1))
            continue;                   /* two flowers next to each other */
        for (count = 0, i = 0; i < len; i++)
            count += (int)((mask >> i) & 1u);
        if (count > best)
            best = count;
    }
    return best >= n;
}

int main(void)
{
    int bed[] = {0, 0, 1, 0, 0, 0, 0, 1, 0, 0};
    printf("3 more: %s\n", can_place_brute(bed, 10, 3) ? "yes" : "no");
    return 0;
}
```

```text output-of="flowers_brute.c"
3 more: yes
```

</details>

### The key observation {#lc605-idea}

Walk through the bed from left to right. A flower can go into a cell when the cell is empty and both of its neighbours are empty. The cell before the first cell and the cell after the last cell count as empty, so the two ends of the bed are not special.

The leftmost cell that can take a flower should take one. The exchange argument says why. Take any best plan and look at its leftmost new flower. If that flower stands further right, move it to our cell. The cell has empty neighbours and no new flower stands to its left, so the plan stays valid and has the same number of flowers. Planting early therefore costs nothing. The one thing to remember is that a flower planted now blocks the next cell.

### The solution in C {#lc605-code}

The program is short enough to show whole. The variable `planted` counts the new flowers, and `left_full` says whether the cell to the left holds a flower, an old one or one planted a moment ago. Before the loop the left side is the outside of the bed, so `left_full` is 0. In each round, `right_full` looks at the cell to the right, with the outside after the last cell counting as empty. If the current cell is empty and both flags are 0, a flower is planted: `planted` grows and `left_full` becomes 1 for the next round. Otherwise `left_full` takes the value of the current cell. The loop also stops as soon as `planted` reaches `n`, because the answer is then known to be yes. The array is declared `const`, so the function cannot change the bed.

```c title="flowers.c"
/* flowers.c: a flowerbed with 0 = empty and 1 = flower. No two flowers may be next to each other.
   Can n more flowers be planted? The bed is not changed. */
#include <stdio.h>

int can_place(const int bed[], int len, int n)
{
    int i, planted = 0, left_full = 0, right_full;
    for (i = 0; i < len && planted < n; i++) {
        right_full = i + 1 < len && bed[i + 1] == 1;
        if (!bed[i] && !left_full && !right_full) {
            planted++;  /* both neighbours empty */
            left_full = 1;
        } else {
            left_full = bed[i];
        }
    }
    return planted >= n;
}

int main(void)
{
    int bed[] = {0, 0, 1, 0, 0, 0, 0, 1, 0, 0};
    printf("3 more: %s\n", can_place(bed, 10, 3) ? "yes" : "no");
    printf("4 more: %s\n", can_place(bed, 10, 4) ? "yes" : "no");
    return 0;
}
```

```text id="lc605-out" output-of="flowers.c"
3 more: yes
4 more: no
```

<SeeLink src="verify/see/flowers.c" output="lc605-out" label="Step through this in See" />

### Trace on our example {#lc605-trace}

The trace belongs to the question with $n = 4$, so that the whole bed is scanned. The cells are numbered from 0.

1. Cell 0 is empty, the outside on its left is empty and cell 1 is empty. A flower is planted and `planted` is 1.
2. Cell 1 has a flower to its left, so nothing is planted.
3. Cell 2 already holds a flower.
4. Cell 3 has the flower of cell 2 on its left.
5. Cell 4 is empty with both neighbours empty. A flower is planted and `planted` is 2.
6. Cell 5 has the new flower to its left.
7. Cell 6 has the flower of cell 7 on its right.
8. Cell 7 already holds a flower.
9. Cell 8 has the flower of cell 7 on its left.
10. Cell 9 is empty, its neighbour in cell 8 is empty and the outside after the bed is empty. A flower is planted and `planted` is 3.

At the end `planted` is 3, which is enough for the question with 3 and not enough for the question with 4. These two answers are the two lines of the program output.

<details><summary>Trace of the run</summary>

```text id="lc605-trace" output-of="flowers_trace.c"
i=0 bed[i]=0 left_full=0 right_full=0 -> plant, planted=1
i=1 bed[i]=0 left_full=1 right_full=1 -> no
i=2 bed[i]=1 left_full=0 right_full=0 -> no
i=3 bed[i]=0 left_full=1 right_full=0 -> no
i=4 bed[i]=0 left_full=0 right_full=0 -> plant, planted=2
i=5 bed[i]=0 left_full=1 right_full=0 -> no
i=6 bed[i]=0 left_full=0 right_full=1 -> no
i=7 bed[i]=1 left_full=0 right_full=0 -> no
i=8 bed[i]=0 left_full=1 right_full=0 -> no
i=9 bed[i]=0 left_full=0 right_full=0 -> plant, planted=3
planted=3, enough for n=4: no
```

</details>

### Cost and edge cases {#lc605-cost}

Each cell is looked at once, and the loop may stop early, so the time is $O(\text{len})$ and the extra space is $O(1)$. The brute force looked at $2^{\text{len}}$ sets.

Edge cases:

- One empty cell: a flower can be planted, since both sides are outside the bed.
- One cell with a flower: no room for more.
- Two empty cells: only one flower fits, because the two cells are neighbours.
- The bed 1, 0, 1, 0, 1: no place is free.
- Five empty cells: 3 flowers fit, in cells 0, 2 and 4.
- $n = 0$: the answer is yes for every bed.

> [!NOTE] Interview corner
> **What to say aloud.** "I scan once from the left and plant wherever the cell and both neighbours are empty, treating the outside of the bed as empty. The leftmost possible place is never worse than a later one. The time is $O(\text{len})$ and the extra space is $O(1)$, and the input stays unchanged."
>
> **Usual follow-ups.** To get the largest number of flowers, scan the whole bed and return `planted`. The count can also be found from the gaps: between two flowers, a run of $z$ empty cells holds $\lfloor (z - 1) / 2 \rfloor$ new flowers. If the bed is circular, the first and last cells are neighbours and the scan must account for that.
>
> **Classic mistakes.** Reading `bed[i + 1]` after the last cell or `bed[i - 1]` before the first one; forgetting that a new flower blocks the next cell; and testing `planted == n` where `planted >= n` is needed.

<Quiz id="q3" />

## Change at a lemonade stall {#lc860}

Practise it on LeetCode: 860. Lemonade Change.

A lemonade costs 5. Customers stand in a line and each buys one lemonade, paying with a bill of 5, 10 or 20. The stall starts with no money at all, and each customer must get the right change at once, using only the bills collected from earlier customers. The task is to decide whether everyone can be served.

Line a is 5, 5, 5, 5, 10, 20, 10, 5, and everyone is served. Line b is 5, 5, 10, 10, 20, and the last customer cannot be served: the stall holds two 10 bills and nothing else, and 15 cannot be made from them.

### Brute force {#lc860-brute}

A customer with a 5 needs no change and a customer with a 10 needs a 5. Only a customer with a 20 offers a choice, since 15 can be paid as 10 and 5, or as three bills of 5. The direct method tries both ways for every 20 bill, by recursion. With $k$ twenty bills that is up to $2^k$ paths. Line a has one 20, so it has 2 paths.

<details><summary>Brute force program</summary>

```c title="lemonade_brute.c"
/* lemonade_brute.c: for every 20 bill try both ways of giving change (10 + 5, or 5 + 5 + 5).
   Cost: up to 2^(number of 20 bills) ways. */
#include <stdio.h>

static int serve(const int bill[], int n, int i, int five, int ten)
{
    if (i == n)
        return 1;
    if (bill[i] == 5)
        return serve(bill, n, i + 1, five + 1, ten);
    if (bill[i] == 10)
        return five >= 1 && serve(bill, n, i + 1, five - 1, ten + 1);
    if (ten >= 1 && five >= 1 && serve(bill, n, i + 1, five - 1, ten - 1))
        return 1;
    return five >= 3 && serve(bill, n, i + 1, five - 3, ten);
}

int can_serve_brute(const int bill[], int n)
{
    return serve(bill, n, 0, 0, 0);
}

int main(void)
{
    int a[] = {5, 5, 5, 5, 10, 20, 10, 5};
    printf("a: %d\n", can_serve_brute(a, 8));
    return 0;
}
```

```text output-of="lemonade_brute.c"
a: 1
```

</details>

### The key observation {#lc860-idea}

The stall has to count its bills of each kind, because the total amount of money does not tell whether 15 can be paid. A 5 bill is useful for a 10 and for a 20, while a 10 bill is useful only for a 20. A 20 bill is never given back as change, so it needs no counter. When a 20 arrives, paying with 10 and 5 is the safer choice: it keeps two more bills of 5 and uses up one bill of 10, which is a bill with only one possible future use.

The exchange argument has the same shape. Suppose a plan pays a 20 with three 5 bills while a 10 and a 5 were available. Switch to the 10 and the 5. The stall now holds two more 5 bills and one 10 bill fewer. Any later use of that 10 bill was to help pay a 20 together with a 5, and the extra 5 bills can pay that 20 instead. So the switch cannot make the plan fail.

Two bills of 10 are worth 20 in total, but they cannot give 15 in change.

### The solution in C {#lc860-code}

The function keeps two counters, `five` and `ten`. A bill of 5 needs no change, so `five` grows by 1. A bill of 10 needs one bill of 5 back: if `five` is 0 the function returns 0 at once, and otherwise `five` shrinks and `ten` grows. A bill of 20 needs 15 back. The first branch pays with a 10 and a 5 when both exist. The second branch pays with three 5 bills when at least three exist. If neither works, the function returns 0. If the loop ends, everyone was served and the function returns 1.

```c id="lc860-core"
int can_serve(const int bill[], int n)
{
    int five = 0, ten = 0, i;
    for (i = 0; i < n; i++) {
        if (bill[i] == 5) {
            five++;
        } else if (bill[i] == 10) {
            if (five == 0)
                return 0;
            five--;
            ten++;
        } else {
            if (ten > 0 && five > 0) {  /* 10 + 5 */
                ten--;
                five--;
            } else if (five >= 3) {
                five -= 3;
            } else {
                return 0;
            }
        }
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="lemonade.c"
/* lemonade.c: a lemonade costs 5. Each customer pays with a 5, 10 or 20 bill, in order.
   Can everyone get the right change? The stall starts with no money. */
#include <stdio.h>

int can_serve(const int bill[], int n)
{
    int five = 0, ten = 0, i;
    for (i = 0; i < n; i++) {
        if (bill[i] == 5) {
            five++;
        } else if (bill[i] == 10) {
            if (five == 0)
                return 0;
            five--;
            ten++;
        } else {
            if (ten > 0 && five > 0) {  /* 10 + 5 */
                ten--;
                five--;
            } else if (five >= 3) {
                five -= 3;
            } else {
                return 0;
            }
        }
    }
    return 1;
}

int main(void)
{
    int a[] = {5, 5, 5, 5, 10, 20, 10, 5};
    int b[] = {5, 5, 10, 10, 20};
    printf("a: %s\n", can_serve(a, 8) ? "everyone served" : "someone is stuck");
    printf("b: %s\n", can_serve(b, 5) ? "everyone served" : "someone is stuck");
    return 0;
}
```

</details>

```text id="lc860-out" output-of="lemonade.c"
a: everyone served
b: someone is stuck
```

<SeeLink src="verify/see/lemonade.c" output="lc860-out" label="Step through this in See" />

### Trace on our example {#lc860-trace}

The trace covers both lines. Each step shows the counters `five` and `ten`.

For line a, the first four customers pay with 5, so `five` rises to 4. The customer with 10 receives one 5, which leaves 3 fives and 1 ten. The customer with 20 receives a 10 and a 5, which leaves 2 fives and 0 tens. The next customer pays 10 and receives a 5, which leaves 1 five and 1 ten. The last customer pays 5, and the stall ends with 2 fives and 1 ten. Everyone was served.

For line b, the first two customers pay 5, so `five` is 2. The next two pay 10 and each receives a 5, which leaves 0 fives and 2 tens. The customer with 20 needs 15. There are two tens but no five, and there are fewer than three fives, so the function returns 0 and this customer is stuck.

<details><summary>Trace of the run</summary>

```text id="lc860-trace" output-of="lemonade_trace.c"
-- example a
customer 0 pays 5: no change, fives=1 tens=0
customer 1 pays 5: no change, fives=2 tens=0
customer 2 pays 5: no change, fives=3 tens=0
customer 3 pays 5: no change, fives=4 tens=0
customer 4 pays 10: give a 5, fives=3 tens=1
customer 5 pays 20: give 10 + 5, fives=2 tens=0
customer 6 pays 10: give a 5, fives=1 tens=1
customer 7 pays 5: no change, fives=2 tens=1
everyone served
-- example b
customer 0 pays 5: no change, fives=1 tens=0
customer 1 pays 5: no change, fives=2 tens=0
customer 2 pays 10: give a 5, fives=1 tens=1
customer 3 pays 10: give a 5, fives=0 tens=2
customer 4 pays 20: cannot make 15: STUCK
```

</details>

### Cost and edge cases {#lc860-cost}

The loop visits each customer once with a constant amount of work, so the time is $O(n)$ and the extra space is $O(1)$. The brute force followed up to $2^k$ paths.

A rule that does the opposite shows why the order of the two branches matters. Suppose the function always paid a 20 with three 5 bills when possible. On line a the customer with 20 would take the three 5 bills in the till, which leaves no five. The next customer pays 10, needs a 5, and the line fails, although the correct answer is yes.

Edge cases:

- The first customer pays 10: there is no 5 for the change, so the answer is no.
- The line 5, 5, 5, 20: three 5 bills are enough.
- A single customer paying 5: the answer is yes.
- An empty line: the answer is yes.

> [!NOTE] Interview corner
> **What to say aloud.** "I count the 5 bills and the 10 bills. A 5 needs nothing, and a 10 needs one 5. For a 20 I give a 10 and a 5 when I can, and three 5 bills otherwise, because 5 bills are the more flexible kind. I return false as soon as someone cannot be served. The time is $O(n)$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** If the stall also takes bills of 50 and 100, the change becomes a coin problem and greedy can fail, as in the [coin example](/greedy-algorithms#coin-change). If you need to know how many customers were served before the first failure, return the index `i`. To explain why 10 and 5 is safe, say that it saves two 5 bills and uses a bill of 10 that has only one later use.
>
> **Classic mistakes.** Paying a 20 with three 5 bills first, which the line a above shows to be wrong; adding up money instead of counting bills; and treating the 20 as change for later customers.

<Quiz id="q4" />

## What the four problems have in common {#common}

All four problems follow one routine: choose an order or a scan direction, take the best available candidate at every step, and keep the reason in one sentence. The cookies are matched in sorted order and an unusable cookie is dropped. The truck is filled in order of units per box. The flowers are planted at the leftmost possible cell. The 20 bills are paid with a 10 and a 5, so that the more flexible 5 bills stay in the till. The costs are a sort and a pass, $O(n \log n)$, in the first two problems, and a single pass, $O(n)$ or $O(\text{len})$, in the last two. The extra space is constant in all four.

The [task scheduler](/greedy-algorithms#task-scheduler) of the earlier chapter uses the same counting idea as the lemonade stall. As a last exercise, run line a by hand with the wrong rule that pays every 20 with three 5 bills, and find the customer who gets stuck.

<Quiz id="q5" />
