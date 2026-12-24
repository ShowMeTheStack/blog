---
title: "Design, Round 2, 7: Leaderboard with Reset and Tic-Tac-Toe Win Check"
slug: "design-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two design problems solved with a struct and one function per operation: a leaderboard that combines a hash table with a min heap, and a tic-tac-toe game whose win check takes constant time."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 246
teaches: [lc1244-design-a-leaderboard, lc348-design-tic-tac-toe]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-6]
merged_from: []
---

Design problems ask for a small data structure: a struct that holds the state and one function for each operation. The state lives between calls, so the real work is to choose, for every operation, a structure that makes it cheap. This chapter uses two ideas from earlier chapters. A hash table with [linear probing](/open-addressing#linear-probing) keeps every key in the array itself and, on a collision, steps to the next slot. A [min heap of size K](/heaps-priority-queues-and-heapsort#top-k) keeps the K largest values seen so far. The first problem combines the two, and the second needs no table at all, only a handful of counters.

## How to recognise this pattern {#recognise}

Four signals point to a design problem.

1. The statement says "design a class with these operations". In C that becomes a struct plus one function per operation, and the struct keeps what must be remembered from one call to the next.
2. A cost is asked for every operation. The structure is chosen from the operations: finding a record by its key suggests a hash map, "the K largest" suggests a heap, and "is this line full" suggests a counter for each line.
3. One operation may be made slower on purpose so that the operation called most often runs in constant time.
4. When no single structure serves every operation, two structures are combined and kept in step.

A function over an array that remembers nothing between calls is a different kind of problem. In an interview the first thing to say is the list of operations, how many calls are allowed, and what has to be remembered between calls.

The two problems below are a leaderboard with reset and a tic-tac-toe game whose win check takes constant time.

## A leaderboard with add, top K and reset {#lc1244}

Practise it on LeetCode: 1244. Design A Leaderboard.

A game leaderboard supports three operations.

- `add(id, points)` gives player `id` that many more points. A player who is added for the first time starts at 0.
- `top(K)` returns the sum of the K highest scores on the board.
- `reset(id)` takes the player off the board. A later `add` for the same id starts that player again from 0.

Ids are whole numbers from 1 to 10,000, points are from 1 to 100, K never exceeds the number of players on the board, and there are at most 1000 calls.

Our example uses a table of 11 slots so that the picture fits on a line; the real board uses 20011 slots, a prime above twice the number of players. The calls are `add(7, 40)`, `add(3, 25)`, `add(12, 60)`, `add(14, 25)`, then `top(2)`, which is 60 + 40 = 100. Then `add(3, 30)` makes player 3 score 55, and `top(2)` is 115. After `reset(12)` the board holds the scores 55, 40 and 25, so `top(2)` is 95. Then `add(12, 10)` brings player 12 back with a score of 10, `top(3)` is 55 + 40 + 25 = 120, and `top(1)` is 55.

### Brute force {#lc1244-brute}

The plain solution keeps two arrays, `id[]` and `score[]`, and a count `n` of players. `add` and `reset` scan all `n` players to find the id, which costs $O(n)$. `top(K)` picks the largest unused score K times, and each pick scans all `n` scores, so one call costs about $n \times K$ comparisons. With 10,000 players and K equal to 10,000 that is $10\,000 \times 10\,000 = 10^8$ comparisons for a single call. With only 1000 calls this program would still pass, but an interviewer asks which structure makes each operation fast.

<details><summary>Brute force program</summary>

```c title="leaderboard_brute.c"
#include <stdio.h>

#define MAXP 10000

/* Brute force: two plain arrays and a count. add and
   reset scan all players, O(n); top(K) picks the
   biggest unused score K times, O(n K). */
typedef struct {
    int id[MAXP], score[MAXP];
    int n;
} BBoard;

void bboard_init(BBoard *b)
{
    b->n = 0;
}

static int bscan(const BBoard *b, int id)
{
    int i;
    for (i = 0; i < b->n; i++)
        if (b->id[i] == id)
            return i;
    return -1;
}

void bboard_add(BBoard *b, int id, int points)
{
    int i = bscan(b, id);
    if (i < 0) {
        i = b->n++;
        b->id[i] = id;
        b->score[i] = 0;
    }
    b->score[i] += points;
}

void bboard_reset(BBoard *b, int id)
{
    int i = bscan(b, id);
    if (i >= 0) {               /* last player fills the hole */
        b->n--;
        b->id[i] = b->id[b->n];
        b->score[i] = b->score[b->n];
    }
}

int bboard_top(const BBoard *b, int K)
{
    int used[MAXP], i, k, sum = 0;
    for (i = 0; i < b->n; i++)
        used[i] = 0;
    for (k = 0; k < K && k < b->n; k++) {
        int best = -1;
        for (i = 0; i < b->n; i++)
            if (!used[i] && (best < 0 ||
                b->score[i] > b->score[best]))
                best = i;
        used[best] = 1;
        sum += b->score[best];
    }
    return sum;
}

int main(void)
{
    static BBoard b;
    bboard_init(&b);
    bboard_add(&b, 7, 40);
    bboard_add(&b, 3, 25);
    bboard_add(&b, 12, 60);
    bboard_add(&b, 14, 25);
    printf("top 2 -> %d\n", bboard_top(&b, 2));
    bboard_add(&b, 3, 30);
    printf("top 2 -> %d\n", bboard_top(&b, 2));
    bboard_reset(&b, 12);
    printf("top 2 -> %d\n", bboard_top(&b, 2));
    bboard_add(&b, 12, 10);
    printf("top 3 -> %d\n", bboard_top(&b, 3));
    printf("top 1 -> %d\n", bboard_top(&b, 1));
    return 0;
}
```

```text output-of="leaderboard_brute.c"
top 2 -> 100
top 2 -> 115
top 2 -> 95
top 3 -> 120
top 1 -> 55
```

</details>

### The key observation {#lc1244-idea}

Look at what each operation needs. `add` and `reset` both start with "find this player", which is a lookup by key, so a hash map from id to score gives expected constant time. Open addressing with linear probing fits well here. Ids start at 1, so the id 0 can mark an empty slot.

Points are at least 1, so a score of 0 can mean "not on the board". `reset` then only writes a score of 0 and leaves the id in its slot. The [chapter on open addressing](/open-addressing#deletion) shows why removing a key by writing EMPTY is wrong: it cuts a probe run, and later keys that probed past that slot become unreachable. Here the id never leaves its slot, so no run is ever cut and no tombstone is needed. A later `add` finds the id and starts adding from 0.

For `top(K)`, sorting all the scores on every call costs $O(n \log n)$. A min heap of size K does better. The walk over the table pushes scores while the heap has fewer than K entries. After that, a score that is larger than the root, the smallest of the K best so far, replaces the root and sinks to its place. At the end the heap holds exactly the K largest scores, and their sum is the answer.

### The solution in C {#lc1244-code}

The solution is a struct `Board` with the slot count `M` and two arrays, `id` and `score`. The listing is split into three pieces: the table operations, the heap repair, and the walk that builds the heap.

```c id="lc1244-core"
/* the slot of id, or the empty slot for it */
static int slot_of(const Board *b, int id)
{
    int s = id % b->M;
    while (b->id[s] != 0 && b->id[s] != id)
        s = (s + 1) % b->M;
    return s;
}

void board_add(Board *b, int id, int points)
{
    int s = slot_of(b, id);
    if (b->id[s] == 0) {        /* a new player */
        b->id[s] = id;
        b->score[s] = 0;
    }
    b->score[s] += points;
}

void board_reset(Board *b, int id)
{
    int s = slot_of(b, id);
    if (b->id[s] == id)
        b->score[s] = 0;        /* off the board */
}
```

`slot_of` starts at the home slot `id % b->M` and steps right, wrapping around with `% b->M`, for as long as the slot holds some other id. It stops at the slot that holds `id` or at the first empty slot, and that second case is where a new player will be placed. `board_add` therefore needs one call to `slot_of`: when the slot is empty it claims it for the new id with a score of 0, and in every case it adds the points. `board_reset` finds the player and writes a score of 0. The id stays where it is.

The sum of the K best scores comes from a min heap kept in an array, so that the smallest of the scores held so far sits at `h[0]`. When a better score arrives, it replaces the root and `sift_down` moves it to its place. The children of `h[i]` are `h[2i+1]` and `h[2i+2]`; the function swaps the entry with its smaller child until neither child is smaller.

```c id="lc1244-core2"
/* min heap of the K best scores seen so far */
static void sift_down(int h[], int k, int i)
{
    for (;;) {
        int l = 2 * i + 1, r = l + 1, m = i, t;
        if (l < k && h[l] < h[m]) m = l;
        if (r < k && h[r] < h[m]) m = r;
        if (m == i) return;
        t = h[i]; h[i] = h[m]; h[m] = t;
        i = m;
    }
}
```

`board_top` walks the whole table once. The loop below is its body, and the lines before it only declare the heap `h`, the heap size `k` and the running `sum`. Empty slots and reset players are skipped. A score goes into the heap by sifting up while the heap holds fewer than K entries, and afterwards it is compared with the root `h[0]`, which is the K-th best score seen so far.

```c id="lc1244-core3"
    for (s = 0; s < b->M; s++) {
        int sc;
        if (b->id[s] == 0)
            continue;           /* empty slot */
        sc = b->score[s];
        if (sc == 0)
            continue;       /* reset, off board */
        if (k < K) {        /* heap not full yet */
            int i = k++;
            h[i] = sc;
            while (i > 0 && h[(i - 1) / 2] > h[i]) {
                int t = h[i];
                h[i] = h[(i - 1) / 2];
                h[(i - 1) / 2] = t;
                i = (i - 1) / 2;
            }
        } else if (sc > h[0]) { /* beats the K-th */
            h[0] = sc;
            sift_down(h, K, 0);
        }
    }
    for (s = 0; s < k; s++)
        sum += h[s];
```

The remaining operations (`board_init`, the rest of `board_top` and `board_free`) are in the Full program box below.

<details><summary>Full program</summary>

```c title="leaderboard.c"
#include <stdio.h>
#include <stdlib.h>

/* A leaderboard: add(id, points) adds points to a
   player (a new player starts at 0), top(K) is the
   sum of the K highest scores, reset(id) takes the
   player off the board. Player ids are 1 or more
   and points are 1 or more, so score 0 means "not
   on the board". Hash map id -> score with linear
   probing (id 0 marks an empty slot), and a min
   heap of size K for top(K). */
typedef struct {
    int M;          /* slots, prime > 2 * players */
    int *id, *score;
} Board;

void board_init(Board *b, int M)
{
    int i;
    b->M = M;
    b->id = (int *)malloc(M * sizeof(int));
    b->score = (int *)malloc(M * sizeof(int));
    if (b->id == NULL || b->score == NULL)
        exit(1);
    for (i = 0; i < M; i++)
        b->id[i] = b->score[i] = 0;
}

/* the slot of id, or the empty slot for it */
static int slot_of(const Board *b, int id)
{
    int s = id % b->M;
    while (b->id[s] != 0 && b->id[s] != id)
        s = (s + 1) % b->M;
    return s;
}

void board_add(Board *b, int id, int points)
{
    int s = slot_of(b, id);
    if (b->id[s] == 0) {        /* a new player */
        b->id[s] = id;
        b->score[s] = 0;
    }
    b->score[s] += points;
}

void board_reset(Board *b, int id)
{
    int s = slot_of(b, id);
    if (b->id[s] == id)
        b->score[s] = 0;        /* off the board */
}

/* min heap of the K best scores seen so far */
static void sift_down(int h[], int k, int i)
{
    for (;;) {
        int l = 2 * i + 1, r = l + 1, m = i, t;
        if (l < k && h[l] < h[m]) m = l;
        if (r < k && h[r] < h[m]) m = r;
        if (m == i) return;
        t = h[i]; h[i] = h[m]; h[m] = t;
        i = m;
    }
}

int board_top(const Board *b, int K)
{
    int *h = (int *)malloc(K * sizeof(int));
    int s, k = 0, sum = 0;
    if (h == NULL)
        exit(1);
    for (s = 0; s < b->M; s++) {
        int sc;
        if (b->id[s] == 0)
            continue;           /* empty slot */
        sc = b->score[s];
        if (sc == 0)
            continue;       /* reset, off board */
        if (k < K) {        /* heap not full yet */
            int i = k++;
            h[i] = sc;
            while (i > 0 && h[(i - 1) / 2] > h[i]) {
                int t = h[i];
                h[i] = h[(i - 1) / 2];
                h[(i - 1) / 2] = t;
                i = (i - 1) / 2;
            }
        } else if (sc > h[0]) { /* beats the K-th */
            h[0] = sc;
            sift_down(h, K, 0);
        }
    }
    for (s = 0; s < k; s++)
        sum += h[s];
    free(h);
    return sum;
}

void board_free(Board *b)
{
    free(b->id);
    free(b->score);
}

int main(void)
{
    Board b;
    board_init(&b, 11);
    board_add(&b, 7, 40);
    board_add(&b, 3, 25);
    board_add(&b, 12, 60);
    board_add(&b, 14, 25);
    printf("top 2 -> %d\n", board_top(&b, 2));
    board_add(&b, 3, 30);
    printf("top 2 -> %d\n", board_top(&b, 2));
    board_reset(&b, 12);
    printf("top 2 -> %d\n", board_top(&b, 2));
    board_add(&b, 12, 10);
    printf("top 3 -> %d\n", board_top(&b, 3));
    printf("top 1 -> %d\n", board_top(&b, 1));
    board_free(&b);
    return 0;
}
```

</details>

```text id="lc1244-out" output-of="leaderboard.c"
top 2 -> 100
top 2 -> 115
top 2 -> 95
top 3 -> 120
top 1 -> 55
```

<SeeLink src="verify/see/leaderboard.c" output="lc1244-out" label="Step through this in See" />

### Trace on our example {#lc1244-trace}

Here is the run on our example, one call at a time. The homes are the remainders of the ids modulo 11: $7 \bmod 11 = 7$, $3 \bmod 11 = 3$, $12 \bmod 11 = 1$ and $14 \bmod 11 = 3$.

1. `add(7, 40)` lands in slot 7, `add(3, 25)` in slot 3 and `add(12, 60)` in slot 1, each at its home slot.
2. `add(14, 25)` has home slot 3, which holds player 3. The probe moves to slot 4, which is empty, and player 14 settles there. This is the only collision in the example.
3. `top(2)` walks the slots in order 1, 3, 4 and 7. Slot 1 pushes 60 and slot 3 pushes 25, so the heap is full with the root 25. Slot 4 holds 25, which does not beat the root, so it is skipped. Slot 7 holds 40, which beats 25, so the root is replaced and the heap becomes 40 and 60. The sum is 100.
4. `add(3, 30)` finds player 3 in its home slot and the score becomes 55. The next `top(2)` pushes 60 and 55, and both 25 and 40 fail to beat the root 55, so the sum is 115.
5. `reset(12)` finds slot 1 and sets the score 60 to 0. The id 12 stays in the slot. `top(2)` now skips slot 1, pushes 55 and 25 from slots 3 and 4, and replaces 25 by 40 at slot 7. The sum is 55 + 40 = 95.
6. `add(12, 10)` finds the id 12 in slot 1 with the score 0 and adds 10, so the player is back with 10.
7. `top(3)` pushes 10, 55 and 25. Slot 7 holds 40, which beats the root 10, so the heap becomes 25, 55 and 40, with the sum 120. Finally `top(1)` keeps only the best score, 55.

The trace below shows the table and the heap after every step.

<Quiz id="q1" />

<details><summary>Trace of the run</summary>

```text id="lc1244-trace" output-of="leaderboard_trace.c"
init M=11
  slots: 0:. 1:. 2:. 3:. 4:. 5:. 6:. 7:. 8:. 9:. 10:.
add(7, 40): home 7, slot 7, new player
  score of 7 is now 40
  slots: 0:. 1:. 2:. 3:. 4:. 5:. 6:. 7:7=40 8:. 9:. 10:.
add(3, 25): home 3, slot 3, new player
  score of 3 is now 25
  slots: 0:. 1:. 2:. 3:3=25 4:. 5:. 6:. 7:7=40 8:. 9:. 10:.
add(12, 60): home 1, slot 1, new player
  score of 12 is now 60
  slots: 0:. 1:12=60 2:. 3:3=25 4:. 5:. 6:. 7:7=40 8:. 9:. 10:.
add(14, 25): home 3, slot 4, new player
  score of 14 is now 25
  slots: 0:. 1:12=60 2:. 3:3=25 4:14=25 5:. 6:. 7:7=40 8:. 9:. 10:.
top(2): walk the slots, min heap of size 2
  slot 1: 12=60, heap not full, push 60  heap [60]
  slot 3: 3=25, heap not full, push 25  heap [25 60]
  slot 4: 14=25 <= root 25, skip  heap [25 60]
  slot 7: 7=40 > root 25, replace root and sift down  heap [40 60]
  sum of the heap = 100
top 2 -> 100
add(3, 30): home 3, slot 3, known player
  score of 3 is now 55
  slots: 0:. 1:12=60 2:. 3:3=55 4:14=25 5:. 6:. 7:7=40 8:. 9:. 10:.
top(2): walk the slots, min heap of size 2
  slot 1: 12=60, heap not full, push 60  heap [60]
  slot 3: 3=55, heap not full, push 55  heap [55 60]
  slot 4: 14=25 <= root 55, skip  heap [55 60]
  slot 7: 7=40 <= root 55, skip  heap [55 60]
  sum of the heap = 115
top 2 -> 115
reset(12): slot 1, score 60 -> 0 (the id stays in its slot)
  slots: 0:. 1:12=0 2:. 3:3=55 4:14=25 5:. 6:. 7:7=40 8:. 9:. 10:.
top(2): walk the slots, min heap of size 2
  slot 3: 3=55, heap not full, push 55  heap [55]
  slot 4: 14=25, heap not full, push 25  heap [25 55]
  slot 7: 7=40 > root 25, replace root and sift down  heap [40 55]
  sum of the heap = 95
top 2 -> 95
add(12, 10): home 1, slot 1, was reset, back on the board
  score of 12 is now 10
  slots: 0:. 1:12=10 2:. 3:3=55 4:14=25 5:. 6:. 7:7=40 8:. 9:. 10:.
top(3): walk the slots, min heap of size 3
  slot 1: 12=10, heap not full, push 10  heap [10]
  slot 3: 3=55, heap not full, push 55  heap [10 55]
  slot 4: 14=25, heap not full, push 25  heap [10 55 25]
  slot 7: 7=40 > root 10, replace root and sift down  heap [25 55 40]
  sum of the heap = 120
top 3 -> 120
top(1): walk the slots, min heap of size 1
  slot 1: 12=10, heap not full, push 10  heap [10]
  slot 3: 3=55 > root 10, replace root and sift down  heap [55]
  slot 4: 14=25 <= root 55, skip  heap [55]
  slot 7: 7=40 <= root 55, skip  heap [55]
  sum of the heap = 55
top 1 -> 55
```

</details>

### Cost and edge cases {#lc1244-cost}

**Time.** `add` and `reset` follow one probe sequence. With at most 1000 calls, at most 1000 players are ever stored in 20011 slots, so the table is never more than about 5 percent full. As in the [analysis of probes](/open-addressing#expected-probes), the expected number of probes is about $1 / (1 - 0.05) \approx 1.05$, which is a constant. Because `reset` leaves the id in place, there is no tombstone and an empty slot always ends a search.

`top(K)` walks all 20011 slots, which is a constant for this problem, and does at most one heap operation for each player on the board. A heap operation costs $O(\log K)$, so one call costs $O(n \log K)$ for $n$ players. The brute force needs $O(n)$ per `add` and $O(nK)$ per `top`.

**Space.** The table holds two arrays of 20011 integers, about 160 kilobytes, and each `top` call allocates a heap of K integers.

**Edge cases.**

- A player who is reset twice in a row and then added again starts from 0 and forgets the old score.
- Resetting a player in the middle of a probe run leaves the run intact. In a table of 11 slots the ids 1, 12 and 23 all have home slot 1 and sit in slots 1, 2 and 3. After resetting 12, the id 23 is still found.
- The same player added three times with 5 points has a score of 15, because `add` accumulates.
- When K equals the number of players, the heap holds every score, and the answer is the total.
- Ties need no care, since any K highest scores have the same sum.
- A reset keeps its slot, so the table must have room for every distinct id ever added, including the players who have been reset. With the table size above twice the number of players there is always an empty slot, so `slot_of` ends.

> [!NOTE] Interview corner
> **Say aloud.** "A hash map from id to score with linear probing gives add and reset in constant expected time. Points are positive, so a score of 0 means the player is off the board, and reset needs no tombstone. For top K I walk the table with a min heap of size K, which costs $O(n \log K)$ and beats sorting everything."
>
> **Follow-ups.** If top is called often and add rarely, keep the scores in a balanced tree or a skip list so that top costs $O(K)$. If K is close to $n$, the heap holds nearly everything and the cost matches a full sort. If ids were strings, hash the string first. If K may exceed the number of players, the loop simply sums what exists.
>
> **Classic mistakes.** Writing id 0 on reset, which cuts a probe run. Sorting or building a max heap of all scores on every call. Replacing the root when the new score is smaller than it, which leaves the smaller scores in the heap. Forgetting that a player added after a reset restarts from 0. Skipping the sift down after the root is replaced, so the heap order breaks. Testing the score of a slot before testing its id.

<Quiz id="q2" />

<Quiz id="q3" />

## Tic-tac-toe with an O(1) win check {#lc348}

Practise it on LeetCode: 348. Design Tic-Tac-Toe.

Now a different kind of design problem. Tic-tac-toe is played on an $n \times n$ board by players 1 and 2. `move(row, col, player)` puts the player's mark on a free cell and returns the player's number if that move completes a full row, a full column or one of the two diagonals. Otherwise it returns 0. The moves are valid: the cells are free and no move comes after a win. The goal is to make `move` as fast as possible.

Rows and columns count from 0. In our example $n = 3$ and the moves are (1, 1, 1), (0, 0, 2), (0, 2, 1), (2, 2, 2) and (2, 0, 1), with the results 0, 0, 0, 0 and 1. Player 1 ends up on (0, 2), (1, 1) and (2, 0), which is the anti-diagonal, where row plus column equals 2. Player 2 holds the two corners (0, 0) and (2, 2), two of the three cells of the main diagonal.

### Brute force {#lc348-brute}

The direct solution stores the whole board. After a move it examines every cell in the row of the move, in its column, and on both diagonals, four lines of $n$ cells each, so a move costs $O(n)$. Checking the whole board would cost $O(n^2)$ per move. The board itself needs $n^2$ cells of memory.

<details><summary>Brute force program</summary>

```c title="ttt_brute.c"
#include <stdio.h>

#define MAXB 10

/* Brute force: keep the whole board and, after a
   move, look at every cell of its row, its column
   and both diagonals: O(n) per move, O(n^2) cells. */
typedef struct {
    int n;
    int cell[MAXB][MAXB];
} BGame;

void bgame_init(BGame *g, int n)
{
    int r, c;
    g->n = n;
    for (r = 0; r < n; r++)
        for (c = 0; c < n; c++)
            g->cell[r][c] = 0;
}

int bgame_move(BGame *g, int r, int c, int p)
{
    int i, n = g->n, row = 1, col = 1, dg = 1, ad = 1;
    g->cell[r][c] = p;
    for (i = 0; i < n; i++) {
        row = row && g->cell[r][i] == p;
        col = col && g->cell[i][c] == p;
        dg = dg && g->cell[i][i] == p;
        ad = ad && g->cell[i][n - 1 - i] == p;
    }
    return row || col || dg || ad ? p : 0;
}

int main(void)
{
    static BGame g;
    bgame_init(&g, 3);
    printf("move(1,1,1) -> %d\n", bgame_move(&g, 1, 1, 1));
    printf("move(0,0,2) -> %d\n", bgame_move(&g, 0, 0, 2));
    printf("move(0,2,1) -> %d\n", bgame_move(&g, 0, 2, 1));
    printf("move(2,2,2) -> %d\n", bgame_move(&g, 2, 2, 2));
    printf("move(2,0,1) -> %d\n", bgame_move(&g, 2, 0, 1));
    return 0;
}
```

```text output-of="ttt_brute.c"
move(1,1,1) -> 0
move(0,0,2) -> 0
move(0,2,1) -> 0
move(2,2,2) -> 0
move(2,0,1) -> 1
```

</details>

### The key observation {#lc348-idea}

A line is complete when it holds $n$ marks of the same player. For that question the cells are not needed, only how many marks of each player are on every line. So keep one counter for each row, one for each column, one for the main diagonal and one for the anti-diagonal. Player 1 adds 1 to a counter and player 2 subtracts 1.

A line that holds marks of both players has a counter of absolute value at most $n - 2$, because the marks of one player cancel some of the marks of the other and the line has only $n$ cells. A counter can reach $+n$ or $-n$ only when all $n$ cells carry the same player's mark. A move therefore wins exactly when the counter of its row, its column or its diagonal has absolute value $n$. That is a few additions and comparisons per move, with $2n + 2$ integers of memory and no board.

### The solution in C {#lc348-code}

The struct `Game` holds the board size, the arrays `rows` and `cols`, and the two diagonal counters.

```c id="lc348-core"
void game_init(Game *g, int n)
{
    int i;
    g->n = n;
    g->rows = (int *)malloc(n * sizeof(int));
    g->cols = (int *)malloc(n * sizeof(int));
    if (g->rows == NULL || g->cols == NULL)
        exit(1);
    for (i = 0; i < n; i++)
        g->rows[i] = g->cols[i] = 0;
    g->diag = g->anti = 0;
}
```

`game_init` allocates the two arrays and sets every counter to 0. `game_move` is the whole idea:

```c id="lc348-core2"
int game_move(Game *g, int r, int c, int p)
{
    int d = p == 1 ? 1 : -1, n = g->n;
    g->rows[r] += d;
    g->cols[c] += d;
    if (r == c)
        g->diag += d;
    if (r + c == n - 1)
        g->anti += d;
    if (abs(g->rows[r]) == n ||
        abs(g->cols[c]) == n ||
        abs(g->diag) == n || abs(g->anti) == n)
        return p;
    return 0;
}
```

`game_move` turns the player into a step `d` of +1 or -1 and adds it to the counter of the row and the counter of the column. The cell is on the main diagonal when `r == c`, and on the anti-diagonal when `r + c == n - 1`; the centre of an odd board satisfies both tests, so both counters change. The final test compares the absolute value of each counter with `n`, using `abs` from `stdlib.h`, and returns the player's number when one of them has reached it. `game_free` and `main` are in the Full program box.

<details><summary>Full program</summary>

```c title="ttt.c"
#include <stdio.h>
#include <stdlib.h>

/* Tic-tac-toe on an n by n board. move(r, c, p)
   places player p (1 or 2) at row r, column c and
   returns p if that move completes a full row,
   column or diagonal, else 0. No cell is kept:
   one counter per row, per column and for the two
   diagonals; player 1 adds 1, player 2 subtracts
   1, so a counter at +n or -n is a win. */
typedef struct {
    int n;
    int *rows, *cols;
    int diag, anti;
} Game;

void game_init(Game *g, int n)
{
    int i;
    g->n = n;
    g->rows = (int *)malloc(n * sizeof(int));
    g->cols = (int *)malloc(n * sizeof(int));
    if (g->rows == NULL || g->cols == NULL)
        exit(1);
    for (i = 0; i < n; i++)
        g->rows[i] = g->cols[i] = 0;
    g->diag = g->anti = 0;
}

int game_move(Game *g, int r, int c, int p)
{
    int d = p == 1 ? 1 : -1, n = g->n;
    g->rows[r] += d;
    g->cols[c] += d;
    if (r == c)
        g->diag += d;
    if (r + c == n - 1)
        g->anti += d;
    if (abs(g->rows[r]) == n ||
        abs(g->cols[c]) == n ||
        abs(g->diag) == n || abs(g->anti) == n)
        return p;
    return 0;
}

void game_free(Game *g)
{
    free(g->rows);
    free(g->cols);
}

int main(void)
{
    Game g;
    game_init(&g, 3);
    printf("move(1,1,1) -> %d\n", game_move(&g, 1, 1, 1));
    printf("move(0,0,2) -> %d\n", game_move(&g, 0, 0, 2));
    printf("move(0,2,1) -> %d\n", game_move(&g, 0, 2, 1));
    printf("move(2,2,2) -> %d\n", game_move(&g, 2, 2, 2));
    printf("move(2,0,1) -> %d\n", game_move(&g, 2, 0, 1));
    game_free(&g);
    return 0;
}
```

</details>

```text id="lc348-out" output-of="ttt.c"
move(1,1,1) -> 0
move(0,0,2) -> 0
move(0,2,1) -> 0
move(2,2,2) -> 0
move(2,0,1) -> 1
```

<SeeLink src="verify/see/ttt.c" output="lc348-out" label="Step through this in See" />

### Trace on our example {#lc348-trace}

The trace follows the counters through the example. All counters start at 0.

1. Move (1, 1, 1): player 1 adds 1. The centre cell is in row 1 and column 1, on the main diagonal and on the anti-diagonal, so four counters become 1. No counter is 3.
2. Move (0, 0, 2): player 2 subtracts 1 from `rows[0]` and `cols[0]`. The cell is on the main diagonal, which goes from 1 back to 0, because one mark of each player cancels. The two marks on that diagonal give a counter of 0 and not 2.
3. Move (0, 2, 1): player 1 adds 1. `rows[0]` goes from -1 to 0, `cols[2]` becomes 1, and since 0 + 2 equals $n - 1$, the anti-diagonal goes from 1 to 2. The cell is not on the main diagonal.
4. Move (2, 2, 2): player 2 subtracts 1. `rows[2]` becomes -1, `cols[2]` goes from 1 to 0, and the main diagonal goes from 0 to -1.
5. Move (2, 0, 1): player 1 adds 1. `rows[2]` goes from -1 to 0, `cols[0]` goes from -1 to 0, and the anti-diagonal goes from 2 to 3. That counter equals $n$, so the move returns 1.

The trace below prints the counters after each move.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc348-trace" output-of="ttt_trace.c"
move(1,1,1): d = +1, rows[1] 0 -> 1, cols[1] 0 -> 1, on the diagonal: diag 0 -> 1, r + c = n - 1: anti 0 -> 1
  rows [0 1 0] cols [0 1 0] diag 1 anti 1 -> no counter at n, return 0
move(1,1,1) -> 0
move(0,0,2): d = -1, rows[0] 0 -> -1, cols[0] 0 -> -1, on the diagonal: diag 1 -> 0
  rows [-1 1 0] cols [-1 1 0] diag 0 anti 1 -> no counter at n, return 0
move(0,0,2) -> 0
move(0,2,1): d = +1, rows[0] -1 -> 0, cols[2] 0 -> 1, r + c = n - 1: anti 1 -> 2
  rows [0 1 0] cols [-1 1 1] diag 0 anti 2 -> no counter at n, return 0
move(0,2,1) -> 0
move(2,2,2): d = -1, rows[2] 0 -> -1, cols[2] 1 -> 0, on the diagonal: diag 0 -> -1
  rows [0 1 -1] cols [-1 1 0] diag -1 anti 2 -> no counter at n, return 0
move(2,2,2) -> 0
move(2,0,1): d = +1, rows[2] -1 -> 0, cols[0] -1 -> 0, r + c = n - 1: anti 2 -> 3
  rows [0 1 0] cols [0 1 0] diag -1 anti 3 -> anti diagonal full, win
move(2,0,1) -> 1
```

</details>

### Cost and edge cases {#lc348-cost}

**Time.** A move makes two additions, at most two more for the diagonals, and four comparisons of absolute values. That is a constant number of steps, $O(1)$, however large the board is. The brute force reads $4n$ cells per move.

**Space.** The counters take $2n + 2$ integers, which is $O(n)$, against $n^2$ cells for a stored board. For $n = 100$ that is 202 integers against 10,000 cells.

**Edge cases.**

- On a board with $n = 1$ the first move wins at once. The single cell is a row, a column and both diagonals, and its counters reach 1 or -1.
- On a board with $n = 2$ any two marks of the same player on one line win.
- The centre of an odd board lies on both diagonals, so both counters must change. The code tests the two diagonals with separate `if` statements for this reason.
- A full board is not automatically a draw. If the last cell completes a line, that move wins. A draw is $n^2$ moves without a win, and the program does not report it.
- The program trusts the statement that the moves are valid. Detecting a move on a taken cell would need a stored board or a set of used cells.

> [!NOTE] Interview corner
> **Say aloud.** "A line is won when it holds $n$ marks of one player. I keep one counter per row, per column and for each diagonal, add 1 for player 1 and subtract 1 for player 2, and a win is a counter at plus or minus $n$. Each move costs constant time and the memory is $O(n)$."
>
> **Follow-ups.** Why does the sign trick work? A line with marks of both players has a counter of absolute value at most $n - 2$. What if the winning length is $k$ on a larger board? The counters no longer suffice. Look along the four lines through the new cell for $k$ marks, which costs $O(k)$ per move. What about three players? Keep a counter for each player on each line and look for $n$. How is a draw detected? Count the moves.
>
> **Classic mistakes.** Storing the board and scanning it. Adding 1 for both players, so that a row with marks 1, 2, 1 counts 3 and appears to win. Forgetting the anti-diagonal, or testing it with `r + c == n` instead of `n - 1`. Skipping the anti-diagonal test when `r == c`, which is wrong for the centre. Returning 1 instead of the player's number. Using the row counter for the column test.

<Quiz id="q5" />

## Choosing the structure from the operations {#choose}

Each problem started from the list of operations. The leaderboard has two lookups by id and one query for the largest scores, which gave a hash table and a min heap, joined by the rule that a score of 0 means "off the board". The game board has to answer only "is a line full", which a counter per line answers without storing a single cell. The same question helps with other design problems: write down the operations, ask what the cheapest state is that can answer them, and only then choose arrays, tables or heaps.

As a last exercise, extend the leaderboard so that `top(K)` also returns the id of the best player, and decide which of the two structures has to store it.
