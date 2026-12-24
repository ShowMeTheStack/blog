---
title: "Design, Round 2, 15: Stack That Pops the Most Frequent"
slug: "design-problems-15"
date: "2026-12-24"
updated: "2026-12-24"
description: "A stack whose pop removes the value that occurs most often, and among equals the one nearest the top, built from a count map and one stack per count level so that push and pop take constant time on average."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 254
teaches: [lc895-maximum-frequency-stack]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-14]
merged_from: []
---

Design problems ask for a small data type whose operations must all be fast, and no single structure is fast at all of them. The usual answer is to combine two structures, give each the job it does in constant time, and keep them in step with one invariant. This chapter uses two tools from earlier chapters: a [hash map with chaining](/hashing#chaining), which finds the count of a value in constant time on average, and a [linked stack](/introduction-to-stacks#linked-stack), which pushes and pops at its top in constant time. The [previous chapter](/design-problems-14) kept counters in groups by count. Here the groups come back as stacks, one for every count level.

The chapter has one problem: a stack whose `pop` returns the most frequent value instead of the top one.

## A stack that pops the most frequent value {#lc895}

Practise it on LeetCode: 895. Maximum Frequency Stack.

Build a stack of integers with two operations. `push(v)` puts `v` on top. `pop()` removes and returns the value that occurs most often in the stack at that moment. If several values share the highest count, the one with a copy nearest the top is removed, and the copy removed is that topmost one. `pop` is called only on a non-empty stack, and both operations should take constant time on average.

Take the calls push 3, push 8, push 3, push 6, push 8, push 3, push 6. Seen from the top, the plain stack is now 6, 3, 8, 6, 3, 8, 3, and the counts are 3 three times, 8 twice and 6 twice. The first `pop` returns 3, because 3 is alone at the highest count. Now 3, 8 and 6 each occur twice, and the topmost copy among them belongs to 6, so the second `pop` returns 6. Then 3 and 8 tie at two copies; the latest copy of 8 lies above the latest copy of 3, so the third `pop` returns 8. The fourth returns 3 (two copies, now alone at the top count) and the fifth returns 6, the topmost of the three values with one copy each. After a further push 8, the value 8 occurs twice and is popped, and then 8 wins the tie at count one against 3. The eight lines printed by the program below are exactly these answers.

### Brute force {#lc895-brute}

Keep every pushed value in one array in push order. A `pop` counts how often each stored value occurs by scanning the whole array once per element, remembers the element with the largest count, and lets a later element win a tie so that the topmost copy is chosen. It then shifts the elements above it down by one place. Counting costs $n$ scans of $n$ elements, so one `pop` costs $\Theta(n^2)$. For a stack of 1000 values that is about a million steps for a single `pop`. A cleverer scan that keeps a count map would still need $\Theta(n)$ per `pop` to find the maximum, which is too slow when there are many operations. The program is useful as a reference answer.

<details><summary>Brute force program</summary>

```c title="freq_stack_brute.c"
/* Brute force for the frequency stack: every pushed value in push order in one array.
   pop counts every value (O(n^2)), picks the largest count and, among those, the copy
   nearest the top (largest index), then shifts the rest down (O(n)). */
#include <stdio.h>

#define CAP 100

typedef struct {
    int a[CAP];
    int n;
} BStack;

void bs_init(BStack *s) { s->n = 0; }

void bs_push(BStack *s, int v) { s->a[s->n++] = v; }

static int count_of(const BStack *s, int v)
{
    int i, c = 0;
    for (i = 0; i < s->n; i++)
        c += s->a[i] == v;
    return c;
}

/* the stack must not be empty */
int bs_pop(BStack *s)
{
    int i, best = -1, bestc = 0, v;
    for (i = 0; i < s->n; i++) {
        int c = count_of(s, s->a[i]);
        if (c >= bestc) {  /* later copy wins */
            bestc = c;
            best = i;
        }
    }
    v = s->a[best];
    for (i = best + 1; i < s->n; i++)
        s->a[i - 1] = s->a[i];
    s->n--;
    return v;
}

int main(void)
{
    BStack s;
    int i;
    static const int in[] = {3, 8, 3, 6, 8, 3, 6};
    bs_init(&s);
    for (i = 0; i < 7; i++)
        bs_push(&s, in[i]);
    for (i = 0; i < 5; i++)
        printf("pop -> %d\n", bs_pop(&s));
    bs_push(&s, 8);
    printf("push 8\n");
    printf("pop -> %d\n", bs_pop(&s));
    printf("pop -> %d\n", bs_pop(&s));
    return 0;
}
```

```text output-of="freq_stack_brute.c"
pop -> 3
pop -> 6
pop -> 8
pop -> 3
pop -> 6
push 8
pop -> 8
pop -> 8
```

</details>

### The key observation {#lc895-idea}

A `pop` must find the highest count and, among the values with that count, the one whose latest copy is highest in the stack. The idea is to stop thinking of one stack and to keep one stack for every count level.

Whenever a value is pushed, its count goes up by one, say to $c$. Put a copy of the value on the stack of level $c$. A value that has been pushed three times in total therefore has one copy on level 1, one on level 2 and one on level 3, put there at the moments its count reached 1, 2 and 3. Level $c$ then holds exactly the values whose count is at least $c$, in the order in which they reached $c$.

Let `maxf` be the highest non-empty level. It equals the largest count, because a value with count $c$ appears on level $c$ and no value reaches higher. The top of level `maxf` is the value that reached that count most recently. Among values tied at the largest count, the one that reached it last was pushed last after the others did, so its latest copy is the highest in the plain stack. This is the tie-break the problem asks for, and no comparison is needed to get it.

A `pop` takes the top of level `maxf`, lowers the count of that value by one, and checks whether the level became empty. If it did, `maxf` drops by exactly one. It cannot drop further, because every value on level $c$ also has a copy on level $c-1$, so level `maxf - 1` is non-empty whenever level `maxf` was. The invariant is that a value with count $c$ has one copy on each of the levels 1 to $c$, and the levels 1 to `maxf` are non-empty while the levels above are empty.

Finding the level of a value needs its count, and that is the job of the hash map from value to count.

<Quiz id="q1" />

### The solution in C {#lc895-code}

The structure has three parts. An `Item` is a map entry holding a value and its count, linked into one of 13 chains. A `Node` is one pushed copy, holding its value and a pointer to the node below it in its level. The `FStack` holds the 13 chains, an array `top` in which `top[f]` is the head of level `f`, the number `maxf`, and the capacity `cap` that bounds the number of pushes. The array `top` is allocated with `cap + 1` cells, all null, so choosing the level of a value is one array access.

The helper `entry` finds the map entry of a value and creates it with count 0 if it is missing, so `push` needs no special case for a new value. The hash is `(unsigned)v % M`, which also gives a valid bucket for negative values.

```c id="lc895-core"
/* the map entry of v, made with count 0 if new */
static Item *entry(FStack *s, int v)
{
    unsigned h = (unsigned)v % M;
    Item *x = s->chain[h];
    while (x != NULL && x->val != v)
        x = x->next;
    if (x == NULL) {
        x = (Item *)malloc(sizeof(Item));
        if (x == NULL) exit(1);
        x->val = v;
        x->cnt = 0;
        x->next = s->chain[h];
        s->chain[h] = x;
    }
    return x;
}
```

The two operations that carry the idea are `fs_push` and `fs_pop`. The setup function `fs_init` and the cleanup function `fs_free` are in the Full program box below.

```c id="lc895-core2"
void fs_push(FStack *s, int v)
{
    Item *x = entry(s, v);
    Node *nd = (Node *)malloc(sizeof(Node));
    if (nd == NULL || x->cnt == s->cap) exit(1);
    x->cnt++;                /* v is now at level cnt */
    nd->val = v;
    nd->down = s->top[x->cnt];
    s->top[x->cnt] = nd;
    if (x->cnt > s->maxf)
        s->maxf = x->cnt;
}

/* the stack must not be empty */
int fs_pop(FStack *s)
{
    Node *nd = s->top[s->maxf];
    int v = nd->val;
    s->top[s->maxf] = nd->down;
    free(nd);
    entry(s, v)->cnt--;
    if (s->top[s->maxf] == NULL)
        s->maxf--;           /* the top level emptied */
    return v;
}
```

In `fs_push`, `entry` gives the map entry, the count is raised, and the new node is placed on the head of level `cnt`. If the count is a new record, `maxf` follows it. The test `x->cnt == s->cap` stops the program when more than `cap` copies of one value would need a level that does not exist.

In `fs_pop`, the node at the top of level `maxf` is unlinked and freed, and the count of its value is lowered by one. The value stays in the map with count 0; it is found again at the next push of the same value. If the level has become empty, `maxf` is lowered by one.

<details><summary>Full program</summary>

```c title="freq_stack.c"
/* A stack whose pop removes the most frequent value; among equally frequent
   values the one nearest the top goes. push and pop in O(1) on average:
   a hash map value -> count, and one plain stack per count level, where
   level f holds every value at the moment it reached count f. */
#include <stdio.h>
#include <stdlib.h>

#define M 13                 /* hash buckets */

typedef struct Item {        /* map entry: value -> count */
    int val, cnt;
    struct Item *next;
} Item;

typedef struct Node {        /* one pushed copy, in its level */
    int val;
    struct Node *down;
} Node;

typedef struct {
    Item *chain[M];
    Node **top;              /* top[f]: level f, f = 1..cap */
    int maxf, cap;
} FStack;

void fs_init(FStack *s, int cap)
{
    int i;
    for (i = 0; i < M; i++)
        s->chain[i] = NULL;
    s->top = (Node **)calloc((size_t)cap + 1,
                             sizeof(Node *));
    if (s->top == NULL) exit(1);
    s->maxf = 0;
    s->cap = cap;
}

/* the map entry of v, made with count 0 if new */
static Item *entry(FStack *s, int v)
{
    unsigned h = (unsigned)v % M;
    Item *x = s->chain[h];
    while (x != NULL && x->val != v)
        x = x->next;
    if (x == NULL) {
        x = (Item *)malloc(sizeof(Item));
        if (x == NULL) exit(1);
        x->val = v;
        x->cnt = 0;
        x->next = s->chain[h];
        s->chain[h] = x;
    }
    return x;
}

void fs_push(FStack *s, int v)
{
    Item *x = entry(s, v);
    Node *nd = (Node *)malloc(sizeof(Node));
    if (nd == NULL || x->cnt == s->cap) exit(1);
    x->cnt++;                /* v is now at level cnt */
    nd->val = v;
    nd->down = s->top[x->cnt];
    s->top[x->cnt] = nd;
    if (x->cnt > s->maxf)
        s->maxf = x->cnt;
}

/* the stack must not be empty */
int fs_pop(FStack *s)
{
    Node *nd = s->top[s->maxf];
    int v = nd->val;
    s->top[s->maxf] = nd->down;
    free(nd);
    entry(s, v)->cnt--;
    if (s->top[s->maxf] == NULL)
        s->maxf--;           /* the top level emptied */
    return v;
}

void fs_free(FStack *s)
{
    int i;
    for (i = 0; i < M; i++) {
        Item *x = s->chain[i], *xn;
        while (x != NULL) {
            xn = x->next;
            free(x);
            x = xn;
        }
        s->chain[i] = NULL;
    }
    for (i = 1; i <= s->maxf; i++) {
        Node *nd = s->top[i], *dn;
        while (nd != NULL) {
            dn = nd->down;
            free(nd);
            nd = dn;
        }
    }
    free(s->top);
    s->top = NULL;
    s->maxf = 0;
}

int main(void)
{
    FStack s;
    int i;
    static const int in[] = {3, 8, 3, 6, 8, 3, 6};
    fs_init(&s, 16);
    for (i = 0; i < 7; i++)
        fs_push(&s, in[i]);
    for (i = 0; i < 5; i++)
        printf("pop -> %d\n", fs_pop(&s));
    fs_push(&s, 8);
    printf("push 8\n");
    printf("pop -> %d\n", fs_pop(&s));
    printf("pop -> %d\n", fs_pop(&s));
    fs_free(&s);
    return 0;
}
```

</details>

```text id="lc895-out" output-of="freq_stack.c"
pop -> 3
pop -> 6
pop -> 8
pop -> 3
pop -> 6
push 8
pop -> 8
pop -> 8
```

<SeeLink src="verify/see/freq_stack.c" output="lc895-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc895-trace}

The trace lists, after every call, the counts, `maxf` and each level from bottom to top. The map is printed chain by chain, so 6 appears between 3 and 8.

The first push of 3 raises its count from 0 to 1 and puts it on level 1. The push of 8 does the same, and level 1 reads 3, 8. The second push of 3 raises its count to 2, so the copy goes on level 2, which is new, and `maxf` becomes 2. Pushing 6 lands on level 1. Pushing 8 again takes its count to 2 and puts it on level 2 above the copy of 3, so 8 reached count 2 after 3 did. The third push of 3 starts level 3 and `maxf` becomes 3. The final push of 6 raises its count to 2 and puts it on top of level 2, so level 2 reads 3, 8, 6. The counts are now 3 for the value 3 and 2 for each of 6 and 8.

Now the pops. With `maxf` equal to 3, level 3 holds only the value 3, so the first `pop` returns 3, its count falls to 2 and the level empties, so `maxf` drops to 2. Level 2 reads 3, 8, 6 and its top is 6, so the second `pop` returns 6 and the count of 6 falls to 1. The top of level 2 is now 8, so the third `pop` returns 8. Level 2 holds only 3, so the fourth `pop` returns 3, the level empties and `maxf` drops to 1. The fifth `pop` takes the top of level 1, which is 6, and its count falls to 0.

The push of 8 raises its count to 2 and starts a new level 2, so `maxf` is 2 again. The next `pop` returns that 8 and drops `maxf` back to 1. The last `pop` takes the top of level 1, which is 8. The value 3 is left with count 1. The outputs agree with the brute force, as the earlier hand count did.

<details><summary>Trace of the run</summary>

```text id="lc895-trace" output-of="freq_stack_trace.c"
init cap=16
  counts:   maxf = 0
push(3): count 0 -> 1, goes on level 1, a new top level
  counts: 3:1   maxf = 1
  level 1 (bottom to top): 3
push(8): count 0 -> 1, goes on level 1
  counts: 3:1 8:1   maxf = 1
  level 1 (bottom to top): 3 8
push(3): count 1 -> 2, goes on level 2, a new top level
  counts: 3:2 8:1   maxf = 2
  level 1 (bottom to top): 3 8
  level 2 (bottom to top): 3
push(6): count 0 -> 1, goes on level 1
  counts: 3:2 6:1 8:1   maxf = 2
  level 1 (bottom to top): 3 8 6
  level 2 (bottom to top): 3
push(8): count 1 -> 2, goes on level 2
  counts: 3:2 6:1 8:2   maxf = 2
  level 1 (bottom to top): 3 8 6
  level 2 (bottom to top): 3 8
push(3): count 2 -> 3, goes on level 3, a new top level
  counts: 3:3 6:1 8:2   maxf = 3
  level 1 (bottom to top): 3 8 6
  level 2 (bottom to top): 3 8
  level 3 (bottom to top): 3
push(6): count 1 -> 2, goes on level 2
  counts: 3:3 6:2 8:2   maxf = 3
  level 1 (bottom to top): 3 8 6
  level 2 (bottom to top): 3 8 6
  level 3 (bottom to top): 3
pop(): level maxf = 3, its top is 3, count 3 -> 2, level empties so maxf drops
pop() -> 3
  counts: 3:2 6:2 8:2   maxf = 2
  level 1 (bottom to top): 3 8 6
  level 2 (bottom to top): 3 8 6
pop(): level maxf = 2, its top is 6, count 2 -> 1
pop() -> 6
  counts: 3:2 6:1 8:2   maxf = 2
  level 1 (bottom to top): 3 8 6
  level 2 (bottom to top): 3 8
pop(): level maxf = 2, its top is 8, count 2 -> 1
pop() -> 8
  counts: 3:2 6:1 8:1   maxf = 2
  level 1 (bottom to top): 3 8 6
  level 2 (bottom to top): 3
pop(): level maxf = 2, its top is 3, count 2 -> 1, level empties so maxf drops
pop() -> 3
  counts: 3:1 6:1 8:1   maxf = 1
  level 1 (bottom to top): 3 8 6
pop(): level maxf = 1, its top is 6, count 1 -> 0
pop() -> 6
  counts: 3:1 6:0 8:1   maxf = 1
  level 1 (bottom to top): 3 8
push(8): count 1 -> 2, goes on level 2, a new top level
  counts: 3:1 6:0 8:2   maxf = 2
  level 1 (bottom to top): 3 8
  level 2 (bottom to top): 8
pop(): level maxf = 2, its top is 8, count 2 -> 1, level empties so maxf drops
pop() -> 8
  counts: 3:1 6:0 8:1   maxf = 1
  level 1 (bottom to top): 3 8
pop(): level maxf = 1, its top is 8, count 1 -> 0
pop() -> 8
  counts: 3:1 6:0 8:0   maxf = 1
  level 1 (bottom to top): 3
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc895-cost}

A push does one chain walk in the map, one allocation, a few pointer writes and one comparison. A pop does two array reads, one `free`, one chain walk and one comparison. The chain walk takes constant time on average when the number of buckets grows with the number of distinct values; the toy table here has a fixed 13 buckets so that the example stays small, and a long-lived stack would [rehash](/hashing#rehashing) as it grows. In the worst case all values fall into one bucket and a walk takes $\Theta(n)$. Both operations therefore take $\Theta(1)$ on average, against $\Theta(n^2)$ for a brute-force `pop`.

The space is one node for every copy still in the stack, one map entry for every distinct value ever pushed, and the `cap + 1` level heads, so $\Theta(n + \text{cap})$ in all.

Edge cases follow from the invariant. A single value pushed again and again occupies levels 1, 2, 3 and so on with one copy each, and the pops come straight down the levels. If every value is different, only level 1 is used and the structure is an ordinary stack. When the stack becomes empty, `maxf` is 0 and later pushes start again from level 1. Negative values are fine because of the unsigned hash. Extreme values such as 2000000000 and -2000000000 are only compared and stored, so nothing overflows. Pushing more than `cap` copies of one value is outside the contract and stops the program.

> [!NOTE] Interview corner
> **What to say aloud.** Counting everything on every `pop` is quadratic. Instead I keep a map from value to count and one stack per count level. A push puts the value on the level of its new count. The highest non-empty level is the largest count and its top is the tie-break winner. A `pop` takes that top, lowers the count, and lowers `maxf` by one if the level emptied. The invariant is that a value with count $c$ has a copy on every level from 1 to $c$.
>
> **Follow-ups.** Why can `maxf` drop by only one, which is the invariant again. What to do on an empty stack: state the precondition or return a flag. Whether to delete a map entry when its count reaches 0; it is also constant time to delete it. Whether the levels can be dynamic arrays; they can, with amortized constant time. How to return the most frequent value without removing it: read the top of level `maxf`. The same question for the least frequent value breaks this design, because level 1 stays non-empty as long as anything is stored, and needs counts kept in groups, as in the [previous chapter](/design-problems-14).
>
> **Classic mistakes.** Using one stack and scanning for the maximum on every `pop`. Placing the new copy under the top of its level, which gives the wrong value on ties. Pushing a copy only on level 1 and the latest copy on level `cnt`, so that a lower level can be empty and the drop of `maxf` is wrong. Forgetting to lower the count in `pop`, so the next push lands on the wrong level. Answering with the plain stack's top when counts tie, which is correct only when that value has the largest count.

<Quiz id="q4" />

## Counts as levels, in short {#levels-short}

A frequency stack is a hash map from value to count plus one linked stack per count level. A push puts the value on the level of its new count and raises `maxf` if needed. A pop takes the top of level `maxf`, lowers the count, and lowers `maxf` by one when the level empties. The order inside a level supplies the tie-break, the invariant that a value with count $c$ sits on levels 1 to $c$ keeps `maxf` correct, and each operation takes constant time on average. Practise by adding a function that reads the most frequent value without removing it, and by deleting a map entry when its count reaches 0.


<Quiz id="q5" />
