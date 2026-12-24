---
title: "Heaps, Round 2, 5: Longest String Without Three Repeats and Spending Bricks and Ladders"
slug: "heaps-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two heap problems: building the longest string in which no letter appears three times in a row, and spending a limited supply of bricks and ladders to walk as far as possible along a row of rooftops."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 272
teaches: [lc1405-longest-happy-string, lc1642-furthest-building-you-can-reach]
mentions: [binary-heap, shape-property, heap-order-property, array-index-math]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-4]
merged_from: []
---

A [heap](/heaps-priority-queues-and-heapsort#binary-heap) in an array has its root at index 0, the children of index `i` at `2i + 1` and `2i + 2`, and the parent at `(i - 1) / 2`. A new value is appended and moved up with [sift up](/heaps-priority-queues-and-heapsort#sift-up). The root is removed by moving the last value to the front and pushing it down with [sift down](/heaps-priority-queues-and-heapsort#sift-down). Both take $O(\log n)$ time, and the root is read in constant time. Earlier problems used this for the [k largest values](/heaps-priority-queues-and-heapsort#top-k), for [merging sorted streams](/heaps-priority-queues-and-heapsort#k-way-merge), and for placing the letter with the most copies left in [rearranging a string](/heaps-problems-4#lc767).

In this chapter the heap drives a greedy method. The greedy rule takes the best choice available now, changes something about it, and puts it back, or even takes an earlier decision back when a better use turns up.

## How to recognise this pattern {#recognise}

A heap is worth considering when the statement has these signs:

- The largest, smallest or most frequent item is needed again and again while the set of items keeps changing.
- A greedy rule says "always take the best remaining choice", and after each step the chosen item comes back with a smaller value.
- A decision made earlier may have to be undone later, and the thing to undo is always the smallest or the largest of a group.

The reasoning to say aloud is this: the maximum or minimum is needed over and over while items come and go. A sorted array costs $O(n)$ for each change, while a heap costs $O(\log n)$ for a push or a pop and constant time to look at the best item. If only one maximum of a fixed array is needed, a single scan is enough. If the whole array is known and the answer needs most of it, sorting once is simpler.

The first problem builds the longest string in which no letter appears three times in a row. The second spends a limited supply of bricks and ladders to walk as far as possible along a row of rooftops.

## The longest string with no 3 equal letters in a row {#lc1405}

Practise it on LeetCode: 1405. Longest Happy String.

You have three kinds of letters, a, b and c. For each kind you are told how many copies you may use: `na`, `nb` and `nc`. Build the longest string from these copies in which the same letter never appears three times in a row. Not every copy has to be used, and any one longest string is accepted.

Take one a, eight b and one c. The string `bbabbcbb` has 8 letters and obeys the rule. Two copies of b stay unused. The reason is easy to see. The letters a and c split the b copies into three groups, one before a, one between a and c and one after c, and a group may hold at most two b. So at most 6 b fit, and with a and c that makes 8 letters.

### Brute force {#lc1405-brute}

The direct method builds every string letter by letter. At each position it tries a, b and c in turn, as long as copies are left and the letter would not be the third equal one in a row. It keeps the longest string seen. The search tree has up to $3^n$ strings for $n$ letters in all. For 10 letters that is 59049 strings, and for 100 letters it is about $5 \times 10^{47}$, which no computer can finish.

The brute force box below prints `aabbc` for two a, two b and one c, while the heap solution prints `ababc`. Both have 5 letters, and both are accepted, because the problem asks for any longest string.

<details><summary>Brute force program</summary>

```c title="no_triple_brute.c"
#include <stdio.h>
#include <string.h>

/* Brute force: try every string that respects the
   counts and never has 3 equal letters in a row,
   letter by letter, and keep the longest one seen.
   Up to 3^n strings for n letters in all. */
static int cnt[3];
static char cur[64], best[64];
static int best_len;

static void extend(int pos)
{
    int c;

    if (pos > best_len) {
        best_len = pos;
        memcpy(best, cur, (size_t)pos);
        best[pos] = '\0';
    }
    for (c = 0; c < 3; c++) {
        if (cnt[c] == 0)
            continue;
        if (pos >= 2 && cur[pos - 1] == 'a' + c &&
            cur[pos - 2] == 'a' + c)
            continue;     /* would be the 3rd in a row */
        cnt[c]--;
        cur[pos] = (char)('a' + c);
        extend(pos + 1);
        cnt[c]++;
    }
}

int longest_brute(int na, int nb, int nc, char out[])
{
    cnt[0] = na;
    cnt[1] = nb;
    cnt[2] = nc;
    best_len = 0;
    best[0] = '\0';
    extend(0);
    strcpy(out, best);
    return best_len;
}

int main(void)
{
    char out[64];
    int n;

    n = longest_brute(1, 8, 1, out);
    printf("a 1, b 8, c 1: %s (%d letters)\n", out, n);
    n = longest_brute(7, 1, 0, out);
    printf("a 7, b 1, c 0: %s (%d letters)\n", out, n);
    n = longest_brute(2, 2, 1, out);
    printf("a 2, b 2, c 1: %s (%d letters)\n", out, n);
    return 0;
}
```

```text output-of="no_triple_brute.c"
a 1, b 8, c 1: bbabbcbb (8 letters)
a 7, b 1, c 0: aabaa (5 letters)
a 2, b 2, c 1: aabbc (5 letters)
```

</details>

### The key observation {#lc1405-idea}

The letter with the most copies left is the one in danger of being left over at the end, so it is placed first. There is only one exception. If the last two letters of the output already are that letter, placing it would make three in a row, so the second most frequent letter goes in instead. If there is no second letter, the string cannot grow and the loop stops.

A max-heap ordered by copies left gives both letters cheaply. The program pops the top. If it is allowed, it is placed and put back with one copy fewer. If it is blocked, the program pops the second letter, places that one, and pushes it back with one copy fewer, and the top goes back unchanged.

The length of the answer can also be stated directly. Let the counts in decreasing order be $x \ge y \ge z$. The other two letters, $y + z$ copies in all, make $y + z + 1$ gaps for the top letter, and each gap holds at most two copies. So the answer has $\min(x, 2(y + z + 1)) + y + z$ letters. For one a, eight b and one c this is $\min(8, 6) + 2 = 8$. The greedy method reaches this bound.

### The solution in C {#lc1405-code}

The heap stores a small structure with the letter and the number of copies still allowed. The function `before` says which of two letters comes out first: the one with more copies left, and on a tie the smaller letter. The tie rule only makes the output repeatable, and any rule is correct. The helper functions `push` and `pop` use the usual sifts, and they are in the Full program box.

In `longest`, the variable `run` counts how many copies of the last placed letter stand at the end of `out`. The first block copies the three counts into the heap, skipping a letter whose count is 0.

```c id="lc1405-core"
/* writes into out the longest string made of at
   most na a's, nb b's and nc c's that never has
   3 equal letters in a row; returns its length */
int longest(int na, int nb, int nc, char out[])
{
    struct letter h[3], cur, alt;
    int cnt[3], size = 0, pos = 0, run = 0, c;

    cnt[0] = na;
    cnt[1] = nb;
    cnt[2] = nc;
    for (c = 0; c < 3; c++)
        if (cnt[c] > 0) {
            cur.ch = (char)('a' + c);
            cur.left = cnt[c];
            push(h, &size, cur);
        }
```

The loop pops the top letter. When `run` is 2 and the top equals the last letter, the letter is blocked. The program then pops the second best, writes it, and sets `run` to 1. Otherwise the top letter is written, and `run` grows by one if the letter repeats the previous one, or restarts at 1. In both branches the common line at the end pushes the top letter back when it still has copies. In the blocked branch the top letter was not touched, so it goes back unchanged.

```c id="lc1405-core2"
    while (size > 0) {
        cur = pop(h, &size);  /* most copies left */
        if (run == 2 && out[pos - 1] == cur.ch) {
            if (size == 0)
                break;        /* no other letter */
            alt = pop(h, &size);   /* second best */
            out[pos++] = alt.ch;
            alt.left--;
            run = 1;
            if (alt.left > 0)
                push(h, &size, alt);
        } else {
            if (pos > 0 && out[pos - 1] == cur.ch)
                run++;
            else
                run = 1;
            out[pos++] = cur.ch;
            cur.left--;
        }
        if (cur.left > 0)
            push(h, &size, cur);
    }
    out[pos] = '\0';
    return pos;
}
```

<details><summary>Full program</summary>

```c title="no_triple.c"
#include <stdio.h>

struct letter {
    char ch;
    int left;      /* copies still allowed */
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

static void push(struct letter h[], int *n,
                 struct letter x)
{
    h[*n] = x;
    sift_up(h, *n);
    (*n)++;
}

static struct letter pop(struct letter h[], int *n)
{
    struct letter top = h[0];

    (*n)--;
    h[0] = h[*n];
    sift_down(h, *n, 0);
    return top;
}

/* writes into out the longest string made of at
   most na a's, nb b's and nc c's that never has
   3 equal letters in a row; returns its length */
int longest(int na, int nb, int nc, char out[])
{
    struct letter h[3], cur, alt;
    int cnt[3], size = 0, pos = 0, run = 0, c;

    cnt[0] = na;
    cnt[1] = nb;
    cnt[2] = nc;
    for (c = 0; c < 3; c++)
        if (cnt[c] > 0) {
            cur.ch = (char)('a' + c);
            cur.left = cnt[c];
            push(h, &size, cur);
        }
    while (size > 0) {
        cur = pop(h, &size);  /* most copies left */
        if (run == 2 && out[pos - 1] == cur.ch) {
            if (size == 0)
                break;        /* no other letter */
            alt = pop(h, &size);   /* second best */
            out[pos++] = alt.ch;
            alt.left--;
            run = 1;
            if (alt.left > 0)
                push(h, &size, alt);
        } else {
            if (pos > 0 && out[pos - 1] == cur.ch)
                run++;
            else
                run = 1;
            out[pos++] = cur.ch;
            cur.left--;
        }
        if (cur.left > 0)
            push(h, &size, cur);
    }
    out[pos] = '\0';
    return pos;
}

int main(void)
{
    char out[64];
    int n;

    n = longest(1, 8, 1, out);
    printf("a 1, b 8, c 1: %s (%d letters)\n", out, n);
    n = longest(7, 1, 0, out);
    printf("a 7, b 1, c 0: %s (%d letters)\n", out, n);
    n = longest(2, 2, 1, out);
    printf("a 2, b 2, c 1: %s (%d letters)\n", out, n);
    return 0;
}
```

</details>

```text id="lc1405-out" output-of="no_triple.c"
a 1, b 8, c 1: bbabbcbb (8 letters)
a 7, b 1, c 0: aabaa (5 letters)
a 2, b 2, c 1: ababc (5 letters)
```

### Trace on our example {#lc1405-trace}

Here is the run for one a, eight b and one c. The heap is printed in array order, as letter and copies left, and the root is the first entry. The three letters are pushed first, and b with 8 copies sits at the root.

Steps 1 and 2 write `bb`, and `run` rises to 2. In step 3 the top is b again with 6 copies left, and `run` is 2, so b is blocked. The second best letter is a with one copy, so the program writes a and the string is `bba`. The letter a is used up and is not pushed back, and b returns to the heap with 6 copies. Steps 4 and 5 write `bb` again. In step 6 b is blocked again, and the second best is c, which gives `bbabbc`. Steps 7 and 8 write two more b, so the string is `bbabbcbb`. In step 9 the top is b with 2 copies left, `run` is 2, and the heap is empty after the pop, so there is no other letter and the loop stops. The two unused b copies match the bound computed above.

The second run in the program output, with seven a, one b and no c, shows the case of a letter with count 0. The letter c is never pushed. The string is `aabaa`, and the bound agrees: $\min(7, 2 \cdot 2) + 1 = 5$.

<details><summary>Trace of the run</summary>

```text id="lc1405-trace" output-of="no_triple_trace.c"
longest a 1, b 8, c 1
  push a:1, heap [a:1]
  push b:8, heap [b:8 a:1]
  push c:1, heap [b:8 a:1 c:1]
  step 1: pop b:8, run 0 -> out b, run 1, heap [b:7 c:1 a:1]
  step 2: pop b:7, run 1 -> out bb, run 2, heap [b:6 c:1 a:1]
  step 3: pop b:6, run 2, b would be the 3rd in a row, second best a -> out bba, run 1, a used up, heap [b:6 c:1]
  step 4: pop b:6, run 1 -> out bbab, run 1, heap [b:5 c:1]
  step 5: pop b:5, run 1 -> out bbabb, run 2, heap [b:4 c:1]
  step 6: pop b:4, run 2, b would be the 3rd in a row, second best c -> out bbabbc, run 1, c used up, heap [b:4]
  step 7: pop b:4, run 1 -> out bbabbcb, run 1, heap [b:3]
  step 8: pop b:3, run 1 -> out bbabbcbb, run 2, heap [b:2]
  step 9: pop b:2, run 2, b would be the 3rd in a row, nothing else left: stop
  done: bbabbcbb (8 letters)
longest a 7, b 1, c 0
  push a:7, heap [a:7]
  push b:1, heap [a:7 b:1]
  c has 0 copies, not pushed
  step 1: pop a:7, run 0 -> out a, run 1, heap [a:6 b:1]
  step 2: pop a:6, run 1 -> out aa, run 2, heap [a:5 b:1]
  step 3: pop a:5, run 2, a would be the 3rd in a row, second best b -> out aab, run 1, b used up, heap [a:5]
  step 4: pop a:5, run 1 -> out aaba, run 1, heap [a:4]
  step 5: pop a:4, run 1 -> out aabaa, run 2, heap [a:3]
  step 6: pop a:3, run 2, a would be the 3rd in a row, nothing else left: stop
  done: aabaa (5 letters)
```

</details>

### Cost and edge cases {#lc1405-cost}

Let $L$ be the length of the answer, so $L \le n$ for $n = na + nb + nc$. Every step of the loop writes one letter, so there are at most $L + 1$ steps. A step does at most two pops and two pushes on a heap with at most 3 entries, which is a heap of at most 2 levels. Each operation takes constant time, so the running time is $O(L)$ and the extra space is constant besides `out`. With an alphabet of $A$ letters the same code costs $O(L \log A)$. For a string of 100000 letters the heap solution makes a few hundred thousand constant-time operations, while the brute force has $3^{100000}$ candidates.

With only three letters, a short chain of `if` tests on the counts would also work. The heap form is the one that scales to 26 letters, which is why it is shown here.

Edge cases:

- No copies at all: the heap is empty, the loop does not run, and the result is the empty string with length 0. The test `out[pos - 1]` is never reached because `run` is 0.
- One kind of letter only: with 3 copies of c the answer is `cc`, 2 letters, and the third copy stays unused.
- One copy of each: `abc`, 3 letters.
- Equal counts: four of each letter give `abcabcabcabc`, and all 12 copies are used.
- One huge count: 50 a, one b and one c give `aabaacaa` with 8 letters, because $\min(50, 6) + 2 = 8$.
- A count of 0 in the middle, such as 2 a, no b and 5 c: the answer `ccaccac` uses every copy, 7 letters.

> [!NOTE] Interview corner
> **What to say aloud.** "I use a greedy rule with a max-heap ordered by copies left. I place the letter with the most copies left, unless the last two letters are already that letter. Then I place the second most frequent letter, and if there is none I stop. The heap has at most three entries, so the whole algorithm is $O(L)$, and with 26 letters it would be $O(L \log 26)$. The length is $\min(x, 2(y + z + 1)) + y + z$ for sorted counts $x \ge y \ge z$."
>
> **Usual follow-ups.** Why does the bound hold? The top letter needs a different letter after every two copies, so only $y + z + 1$ groups of two fit. What if at most $k$ equal letters may stand in a row? Change `run == 2` to `run == k`. What if the alphabet has 26 letters and no two neighbours may be equal? That is the [rearranging problem](/heaps-problems-4#lc767), with the held letter taking the role of the blocked letter. Is the result the alphabetically smallest longest string? No, as `ababc` against `aabbc` shows, so that variant needs backtracking or a different tie rule.
>
> **Classic mistakes.** Checking only the last letter instead of the last two, which forbids `bb` or allows `bbb`; forgetting to push the blocked letter back, so its copies vanish; decrementing the blocked letter instead of the second one; resetting `run` to 0 instead of 1 after writing the second letter; stopping as soon as the top is blocked without trying the second letter; assuming every copy has to be used; and an `out` buffer without room for the terminating zero.

<Quiz id="q1" />
<Quiz id="q2" />

## Farthest rooftop with bricks and ladders {#lc1642}

Practise it on LeetCode: 1642. Furthest Building You Can Reach.

A row of $n$ rooftops has the heights `ht[0]` to `ht[n - 1]`. You start on rooftop 0 and move to the right, one rooftop at a time. A step to a rooftop of equal or lower height is free. A step up by $d$ needs either $d$ bricks or one ladder, and a ladder covers a climb of any height. You own `bricks` bricks and `ladders` ladders. The task is to find the index of the farthest rooftop you can reach.

Take the heights 4 7 5 11 12 9 16 20, so $n = 8$. The climbs are 3, 6, 1, 7 and 4, and the two steps down are free. With 7 bricks and 1 ladder the farthest rooftop is number 5, which has height 9. With 9 bricks and 2 ladders you can reach rooftop 7, the last one.

### Brute force {#lc1642-brute}

At every climb the direct method tries both ways, a ladder if one is left and bricks if there are enough, and keeps the farthest rooftop that any way reaches. There are 2 choices for each climb, so 5 climbs give up to $2^5 = 32$ ways, 30 climbs give more than a billion, and 100 climbs give about $10^{30}$.

<details><summary>Brute force program</summary>

```c title="rooftops_brute.c"
#include <stdio.h>

/* Brute force: at every climb try both ways, a
   ladder (if one is left) and bricks (if enough),
   and keep the farthest rooftop any way reaches.
   2 choices per climb: up to 2^(n-1) ways. */
static int go(const int ht[], int n, int i,
              int bricks, int ladders)
{
    int d, best, r;

    if (i + 1 >= n)
        return n - 1;          /* the last rooftop */
    d = ht[i + 1] - ht[i];
    if (d <= 0)
        return go(ht, n, i + 1, bricks, ladders);
    best = i;                  /* stuck here, maybe */
    if (ladders > 0) {
        r = go(ht, n, i + 1, bricks, ladders - 1);
        if (r > best)
            best = r;
    }
    if (bricks >= d) {
        r = go(ht, n, i + 1, bricks - d, ladders);
        if (r > best)
            best = r;
    }
    return best;
}

int farthest_brute(const int ht[], int n, int bricks,
                   int ladders)
{
    return go(ht, n, 0, bricks, ladders);
}

int main(void)
{
    int ht[] = {4, 7, 5, 11, 12, 9, 16, 20};
    int n = 8, i, r1, r2;

    r1 = farthest_brute(ht, n, 7, 1);
    r2 = farthest_brute(ht, n, 9, 2);
    printf("heights:");
    for (i = 0; i < n; i++)
        printf(" %d", ht[i]);
    printf("\n");
    printf("bricks 7, ladders 1: farthest rooftop %d\n", r1);
    printf("bricks 9, ladders 2: farthest rooftop %d\n", r2);
    return 0;
}
```

```text output-of="rooftops_brute.c"
heights: 4 7 5 11 12 9 16 20
bricks 7, ladders 1: farthest rooftop 5
bricks 9, ladders 2: farthest rooftop 7
```

</details>

### The key observation {#lc1642-idea}

Ladders belong on the biggest climbs and bricks on the rest. The difficulty is that the climbs ahead are not known when you stand on a rooftop, so the first climb cannot be decided right away. The way out is to postpone the decision. Every climb gets a ladder for now. As soon as more climbs hold ladders than there are ladders, one ladder is taken back from the smallest of the climbs that hold one, and that climb is paid with bricks. A min-heap of the ladder climbs gives that smallest one in $O(\log)$ time.

After each rooftop the heap holds the biggest climbs so far, as many as there are ladders, and bricks have paid for all the other climbs. This is the cheapest way to have come this far, because moving a ladder from a smaller climb to a bigger one never costs more bricks. The first time the bricks drop below 0, the walk ends on the current rooftop.

### The solution in C {#lc1642-code}

The solution walks over the rooftops once and keeps the ladder climbs in a min-heap stored in the array `h`. The sifts are the ones from the heap chapter with the comparison reversed, so that the root is the smallest value. They are in the Full program box, and `CAP` leaves room for the ladders plus one entry.

For each step, a climb of 0 or less is skipped, because it is free. A real climb goes into the heap at once. If the heap now holds more climbs than there are ladders, the smallest is removed and paid with bricks. If the bricks go below 0, the function returns the index `i` of the rooftop where the walk stands. If the loop ends, every climb was paid, and the answer is the last rooftop.

```c id="lc1642-core"
/* the farthest rooftop index reachable from 0 with
   the bricks and ladders; ht[] are the heights */
int farthest(const int ht[], int n, int bricks,
             int ladders)
{
    int h[CAP], size = 0, i, d;

    for (i = 0; i + 1 < n; i++) {
        d = ht[i + 1] - ht[i];
        if (d <= 0)
            continue;      /* down or level: free */
        h[size] = d;       /* a ladder, for now */
        sift_up(h, size);
        size++;
        if (size > ladders) {   /* one too many */
            bricks -= h[0];  /* smallest: bricks */
            size--;
            h[0] = h[size];
            sift_down(h, size, 0);
            if (bricks < 0)
                return i;  /* stuck on rooftop i */
        }
    }
    return n - 1;
}
```

<details><summary>Full program</summary>

```c title="rooftops.c"
#include <stdio.h>

#define CAP 100   /* room for ladders + 1 climbs */

/* min-heap of the climbs that use a ladder:
   the root is the smallest of them */
static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

static void sift_up(int h[], int i)
{
    int p;

    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] <= h[i])
            break;
        swap(&h[p], &h[i]);
        i = p;
    }
}

static void sift_down(int h[], int n, int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

/* the farthest rooftop index reachable from 0 with
   the bricks and ladders; ht[] are the heights */
int farthest(const int ht[], int n, int bricks,
             int ladders)
{
    int h[CAP], size = 0, i, d;

    for (i = 0; i + 1 < n; i++) {
        d = ht[i + 1] - ht[i];
        if (d <= 0)
            continue;      /* down or level: free */
        h[size] = d;       /* a ladder, for now */
        sift_up(h, size);
        size++;
        if (size > ladders) {   /* one too many */
            bricks -= h[0];  /* smallest: bricks */
            size--;
            h[0] = h[size];
            sift_down(h, size, 0);
            if (bricks < 0)
                return i;  /* stuck on rooftop i */
        }
    }
    return n - 1;
}

int main(void)
{
    int ht[] = {4, 7, 5, 11, 12, 9, 16, 20};
    int n = 8, i, r1, r2;

    r1 = farthest(ht, n, 7, 1);
    r2 = farthest(ht, n, 9, 2);
    printf("heights:");
    for (i = 0; i < n; i++)
        printf(" %d", ht[i]);
    printf("\n");
    printf("bricks 7, ladders 1: farthest rooftop %d\n", r1);
    printf("bricks 9, ladders 2: farthest rooftop %d\n", r2);
    return 0;
}
```

</details>

```text id="lc1642-out" output-of="rooftops.c"
heights: 4 7 5 11 12 9 16 20
bricks 7, ladders 1: farthest rooftop 5
bricks 9, ladders 2: farthest rooftop 7
```

### Trace on our example {#lc1642-trace}

Here is the run for 7 bricks and 1 ladder. At i = 0 the climb 3 enters the heap, and the size 1 is not above the single ladder. At i = 1 the step goes down and is free. At i = 2 the climb is 6, the heap is [3 6], and the smallest climb 3 is paid with bricks, leaving 7 - 3 = 4. At i = 3 the climb is 1, and it is the smallest, so it is paid at once and 3 bricks remain. At i = 4 the step is down. At i = 5 the climb is 7, and the heap [6 7] gives up its smallest, 6, which needs 6 bricks. Only 3 are left, so the bricks become -3 and the walk ends at rooftop 5. The ladder rides on the 7, the biggest climb so far.

The second run has 9 bricks and 2 ladders. The heap grows to hold 3 and 6, and the climb 1 at i = 3 is the first to be paid, leaving 8. At i = 5 the climb 7 enters, the smallest 3 is paid and 5 bricks remain. At i = 6 the climb 4 is paid and 1 brick remains. The ladders end up on 6 and 7, the two biggest climbs, and every climb is covered, so the answer is the last rooftop, number 7.

<details><summary>Trace of the run</summary>

```text id="lc1642-trace" output-of="rooftops_trace.c"
farthest with bricks 7, ladders 1
  i = 0: 4 -> 7, climb 3 goes into the heap, heap [3]
  i = 1: 7 -> 5, level or down, free
  i = 2: 5 -> 11, climb 6 goes into the heap, heap [3 6], size 2 > ladders 1: the smallest climb 3 uses bricks, 7 - 3 = 4, heap [6]
  i = 3: 11 -> 12, climb 1 goes into the heap, heap [1 6], size 2 > ladders 1: the smallest climb 1 uses bricks, 4 - 1 = 3, heap [6]
  i = 4: 12 -> 9, level or down, free
  i = 5: 9 -> 16, climb 7 goes into the heap, heap [6 7], size 2 > ladders 1: the smallest climb 6 uses bricks, 3 - 6 = -3, heap [7]
  bricks below 0: stuck on rooftop 5
farthest with bricks 9, ladders 2
  i = 0: 4 -> 7, climb 3 goes into the heap, heap [3]
  i = 1: 7 -> 5, level or down, free
  i = 2: 5 -> 11, climb 6 goes into the heap, heap [3 6]
  i = 3: 11 -> 12, climb 1 goes into the heap, heap [1 6 3], size 3 > ladders 2: the smallest climb 1 uses bricks, 9 - 1 = 8, heap [3 6]
  i = 4: 12 -> 9, level or down, free
  i = 5: 9 -> 16, climb 7 goes into the heap, heap [3 6 7], size 3 > ladders 2: the smallest climb 3 uses bricks, 8 - 3 = 5, heap [6 7]
  i = 6: 16 -> 20, climb 4 goes into the heap, heap [4 7 6], size 3 > ladders 2: the smallest climb 4 uses bricks, 5 - 4 = 1, heap [6 7]
  every climb paid: the last rooftop 7
```

</details>

### Cost and edge cases {#lc1642-cost}

There are $n - 1$ steps. Each climb is pushed once and popped at most once, on a heap that never has more than `ladders + 1` entries, so each operation takes $O(\log \text{ladders})$ time. The total is $O(n \log \text{ladders})$, which is at most $O(n \log n)$, and the memory is $O(\text{ladders})$. For 100000 rooftops and 1000 ladders the heap has at most 1001 entries, which is 10 levels, so the work is about a million level moves against $2^{99999}$ ways for the brute force.

Edge cases:

- One rooftop: there is no step, and the answer is 0.
- Only steps down or level, with 0 bricks and 0 ladders, as in 9 7 7 3: the answer is the last rooftop, 3.
- The first step is a climb and there is nothing to pay it with, as in 1 2 3 with no bricks and no ladders: the answer is 0.
- No bricks and 2 ladders on 1 5 2 9: both climbs get ladders, and the answer is 3.
- No ladders: every climb enters and leaves the heap at once, so the bricks pay for everything. For 1 3 6 with 5 bricks the climbs 2 and 3 cost 5, and the answer is 2. With 4 bricks the answer is 1.
- A huge climb early: for 1 100 2 3 with 1 brick and 1 ladder, the ladder stays on the climb 99, and the climb 1 is paid with the brick, so the answer is 3.
- The array `h` has `CAP` entries, so the number of ladders must stay below `CAP`. A larger limit needs a larger array.

> [!NOTE] Interview corner
> **What to say aloud.** "Ladders belong on the largest climbs. I walk from left to right and keep the largest climbs so far in a min-heap whose size is the number of ladders. Every climb goes in, and when the heap holds one too many, its smallest climb comes out and is paid with bricks. The first time the bricks go negative, I stop on that rooftop. The time is $O(n \log \text{ladders})$ and the space is $O(\text{ladders})$."
>
> **Usual follow-ups.** What happens with no ladders? Then the heap is not needed, and a running sum of the climbs is enough. What happens with no bricks? The $(\text{ladders} + 1)$-th climb stops the walk. Can a binary search on the answer be used? Yes, test whether rooftop $j$ is reachable by sorting the first $j$ climbs and paying all but the largest ones with bricks. That costs $O(n \log n)$ per test and $O(n \log^2 n)$ in all, so the heap is faster. Why a min-heap and not a max-heap? The element removed must be the smallest ladder climb. Why is the greedy correct? Moving a ladder from a smaller climb to a bigger one never costs more bricks.
>
> **Classic mistakes.** Using a max-heap, which pays the biggest climb with bricks and gives wrong answers; testing the bricks before the removal instead of after it; pushing the free steps into the heap; returning `i + 1` instead of `i` when stuck; popping before pushing, which keeps one ladder too many when `ladders` is 0; and a heap array too small for `ladders + 1` entries.

<Quiz id="q3" />
<Quiz id="q4" />
<Quiz id="q5" />

## What the heap decides in each problem {#decides}

In the first problem the heap picks the letter that is most in danger of being left over, and the run counter says when the pick is blocked. In the second problem the heap picks the smallest of the ladder climbs, which is the one to take the ladder back from. Both heaps are small. The first holds at most three letters, and the second holds at most the number of ladders plus one climb. The method is the same in both: take the best choice now, put it back changed, and keep the structure that tells which choice is the best next.

As exercises, change the first problem to allow at most $k$ equal letters in a row, and try it with 26 letters. For the second problem, write the binary search on the answer with a sort for every test, and compare its answer with the heap method on the example heights 4 7 5 11 12 9 16 20.
