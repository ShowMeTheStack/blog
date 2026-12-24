---
title: "Shortest Steps by BFS, Round 2, 6: Shortest Word Transformation and All Shortest Word Transformations"
slug: "shortest-steps-by-bfs-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Breadth-first search on words, where two words are neighbours when they differ in one letter: the length of the shortest chain from one word to another, and then a list of every shortest chain. The second problem runs the search from the target and then walks forward along the distances."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 296
teaches: [lc127-word-ladder, lc126-word-ladder-ii]
mentions: [bfs-unweighted-shortest-paths]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-5]
merged_from: []
---

Breadth-first search takes vertices out of a queue in rings: the start, then everything one step away, then everything two steps away. When every step costs the same, the ring in which a vertex comes out is its fewest-steps distance. The [breadth-first search section](/graph-traversal#bfs) of the graph traversal chapter explains [why this gives shortest paths](/graph-traversal#bfs-shortest). The earlier chapters of this pattern used the idea on grids and boards, and on the squares of a chessboard and the codes of a combination lock, as in [the fourth](/shortest-steps-by-bfs-problems-4) and [the fifth](/shortest-steps-by-bfs-problems-5) chapters.

Here the vertices are words. Breadth-first search needs only two answers: what is a vertex, and who are its neighbours? A vertex is a word of a given list, and two words are neighbours when they differ in exactly one letter. The first problem asks for the length of the shortest chain from one word to another. The second asks for every shortest chain, and it reuses the first search in a clever direction, from the target back towards the start.

## Fewest one-letter changes from one word to another {#lc127}

Practise it on LeetCode: 127. Word Ladder.

You are given a list of distinct words that all have the same length, a start word and a target word. In one move you change exactly one letter of the current word, and the new word must be in the list. Report the number of words in the shortest chain from the start to the target, counting both ends, or 0 when no chain exists. If the target is not in the list at all, the answer is 0 without any search.

Our list has 8 words of 4 letters, numbered by their position: 0 cold, 1 cord, 2 card, 3 word, 4 ward, 5 worm, 6 wart and 7 warm. We go from cold (position 0) to warm (position 7). Ten pairs of words differ in exactly one letter: cold and cord, cord and card, cord and word, card and ward, word and ward, word and worm, ward and wart, ward and warm, worm and warm, and wart and warm. One chain is cold, cord, card, ward, warm, which has 5 words. Can a chain with 4 words exist? Cold and warm differ in all 4 letters, so at least 4 moves are needed, and 4 moves make 5 words. The answer is therefore 5. In a second query we replace cord by cork. Cork differs from cold in two letters, so cold has no neighbour at all and the answer is 0.

The problem counts words, not moves, so the answer is the number of moves plus 1. Keep that in mind, because it decides where the distance starts.

### Brute force {#lc127-brute}

The direct approach follows the definition. Walk every chain that starts at the start word and never repeats a word, mark the words on the current chain in an array `used`, and remember the shortest chain that reaches the target. This is a depth-first search that tries all simple paths, so it is correct, but the number of simple paths grows explosively. If many words are one letter apart, as in the 9 words of length 2 over the letters a, b and c where every word has 4 neighbours, the search already tries thousands of chains. In the worst case it tries about $n!$ chains for $n$ words. With 5000 words that is out of the question.

The brute force program below prints the same answers as the real solution on our two queries.

<details><summary>Brute force program</summary>

```c title="ladder_len_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXW 64   /* words in the list */
#define MAXL 8    /* letters in a word, plus the final 0 */

/* 1 if the two words differ in exactly one letter. */
static int one_apart(const char *a, const char *b)
{
    int diff = 0;
    while (*a) {
        if (*a != *b)
            diff++;
        a++;
        b++;
    }
    return diff == 1;
}

static int best;              /* shortest chain found so far, 0 = none */

/* Brute force: walk EVERY chain from w[u] that never repeats
   a word (used[] marks the words on the current chain), and
   remember the shortest one that reaches w[t]. */
static void walk(char w[][MAXL], int n, int u, int t,
                 int used[], int len)
{
    int i;
    if (u == t) {
        if (best == 0 || len < best)
            best = len;
        return;
    }
    for (i = 0; i < n; i++)
        if (!used[i] && one_apart(w[u], w[i])) {
            used[i] = 1;
            walk(w, n, i, t, used, len + 1);
            used[i] = 0;
        }
}

int ladder_len_brute(char w[][MAXL], int n,
                     int s, int t)
{
    int used[MAXW], i;
    for (i = 0; i < n; i++)
        used[i] = 0;
    used[s] = 1;
    best = 0;
    walk(w, n, s, t, used, 1);
    return best;
}

/* position of word x in w[0..n-1], or -1 */
static int find(char w[][MAXL], int n, const char *x)
{
    int i;
    for (i = 0; i < n; i++)
        if (strcmp(w[i], x) == 0)
            return i;
    return -1;
}

int main(void)
{
    char w[MAXW][MAXL] = {"cold", "cord", "card", "word",
                          "ward", "worm", "wart", "warm"};
    int n = 8, t = find(w, n, "warm");
    printf("brute force, cold to warm: %d words\n",
           ladder_len_brute(w, n, 0, t));
    strcpy(w[1], "cork");
    printf("brute force, without cord: %d words\n",
           ladder_len_brute(w, n, 0, t));
    return 0;
}
```

```text output-of="ladder_len_brute.c"
brute force, cold to warm: 5 words
brute force, without cord: 0 words
```

</details>

### The key observation {#lc127-idea}

The list is a graph: every word is a vertex, and two words are joined when they differ in exactly one letter. Every move costs one, so the fewest moves from the start to the target is the breadth-first distance between them, and the number of words is that distance plus 1.

So I count words from the start. The start has distance 1, because it counts itself, and every word that is pushed gets the distance of the word that reached it plus 1. The search stops the moment the target comes out of the queue. If the queue runs dry first, there is no chain and the answer is 0.

The first time the target comes out is the shortest chain for the usual reason. The queue holds words of distance $d$ followed by words of distance $d+1$ and never a smaller distance after a larger one, so the target comes out with the smallest distance it can have. A word is marked with its distance when it is pushed, not when it is popped, so every word enters the queue at most once.

### The solution in C {#lc127-code}

The words are stored in an array `w` of strings, each with room for 7 letters and the final 0, and a move is allowed between two words when `one_apart` says they differ in exactly one position. The helper walks both strings together and counts the positions where the letters differ.

```c id="lc127-helper"
/* 1 if the two words differ in exactly one letter. */
static int one_apart(const char *a, const char *b)
{
    int diff = 0;
    while (*a) {
        if (*a != *b)
            diff++;
        a++;
        b++;
    }
    return diff == 1;
}
```

It does not compare words with `strcmp`, because a word is a neighbour only when exactly one letter differs, and a word equal to itself has none. The search itself is the standard queue loop. The array `dist` holds -1 for a word not yet reached and the number of words on the best chain so far otherwise, so it is also the visited mark. The queue `q` holds word positions, with `head` as the next to take and `tail` as the next free slot.

```c id="lc127-core"
/* w[0..n-1]: distinct words of one length. A move changes
   one letter and must land on a word of the list. Returns
   the number of words in the shortest chain from w[s] to
   w[t], both ends counted, or 0 if there is no chain. */
int ladder_len(char w[][MAXL], int n, int s, int t)
{
    int dist[MAXW], q[MAXW];
    int head = 0, tail = 0, i, u;
    for (i = 0; i < n; i++)
        dist[i] = -1;
    dist[s] = 1;
    q[tail++] = s;
    while (head < tail) {
        u = q[head++];
        if (u == t)
            return dist[u];
        for (i = 0; i < n; i++)
            if (dist[i] < 0
                && one_apart(w[u], w[i])) {
                dist[i] = dist[u] + 1;
                q[tail++] = i;
            }
    }
    return 0;
}
```

The start gets `dist[s] = 1`. Each pop scans all `n` words and pushes those that are one letter apart and still have `dist` -1. The test `u == t` sits right after the pop, so the function returns the distance of the first time the target is taken out. When the loop ends because the queue is empty, the function returns 0. The full program with `main` and the search for the target position is in the box below; it prints the two answers.

<details><summary>Full program</summary>

```c title="ladder_len.c"
#include <stdio.h>
#include <string.h>

#define MAXW 64   /* words in the list */
#define MAXL 8    /* letters in a word, plus the final 0 */

/* 1 if the two words differ in exactly one letter. */
static int one_apart(const char *a, const char *b)
{
    int diff = 0;
    while (*a) {
        if (*a != *b)
            diff++;
        a++;
        b++;
    }
    return diff == 1;
}

/* w[0..n-1]: distinct words of one length. A move changes
   one letter and must land on a word of the list. Returns
   the number of words in the shortest chain from w[s] to
   w[t], both ends counted, or 0 if there is no chain. */
int ladder_len(char w[][MAXL], int n, int s, int t)
{
    int dist[MAXW], q[MAXW];
    int head = 0, tail = 0, i, u;
    for (i = 0; i < n; i++)
        dist[i] = -1;
    dist[s] = 1;
    q[tail++] = s;
    while (head < tail) {
        u = q[head++];
        if (u == t)
            return dist[u];
        for (i = 0; i < n; i++)
            if (dist[i] < 0
                && one_apart(w[u], w[i])) {
                dist[i] = dist[u] + 1;
                q[tail++] = i;
            }
    }
    return 0;
}

/* position of word x in w[0..n-1], or -1 */
static int find(char w[][MAXL], int n, const char *x)
{
    int i;
    for (i = 0; i < n; i++)
        if (strcmp(w[i], x) == 0)
            return i;
    return -1;
}

int main(void)
{
    char w[MAXW][MAXL] = {"cold", "cord", "card", "word",
                          "ward", "worm", "wart", "warm"};
    int n = 8, t = find(w, n, "warm");
    printf("cold to warm: %d words\n", ladder_len(w, n, 0, t));
    strcpy(w[1], "cork");          /* cord is gone from the list */
    printf("without cord: %d words\n", ladder_len(w, n, 0, t));
    return 0;
}
```

</details>

```text id="lc127-out" output-of="ladder_len.c"
cold to warm: 5 words
without cord: 0 words
```

<SeeLink src="verify/see/ladder_len.c" output="lc127-out" label="Step through this in See" />

### Trace on our example {#lc127-trace}

Here is the first query, step by step; the trace is in the box at the end of this section. The start cold gets distance 1. Pop 1 takes cold out and finds one neighbour, cord, which gets distance 2. Pop 2 takes out cord. Its neighbour cold already has a distance, so it is ignored, and card and word get distance 3. Pop 3 takes out card, whose only new neighbour is ward with distance 4. Pop 4 takes out word. Ward already has distance 4, and worm is new with distance 4. Pop 5 takes out ward at distance 4 and pushes wart and warm, both with distance 5. Warm, the target, is now in the queue, but the search does not stop yet. Pops 6 and 7 take out worm and wart and find nothing new. Pop 8 takes out warm at distance 5, which is the target, and the function returns 5.

The words come out in rings: cold at distance 1, cord at 2, card and word at 3, ward and worm at 4, and wart and warm at 5. Wart is next to the target but lies on no shortest chain, because reaching it takes as many moves as reaching the target.

In the second query cord is replaced by cork. Pop 1 takes out cold and finds no neighbour, so the queue is empty after one pop and the function returns 0.

<details><summary>Trace of the run</summary>

```text id="lc127-trace" output-of="ladder_len_trace.c"
== list: 0=cold 1=cord 2=card 3=word 4=ward 5=worm 6=wart 7=warm
start: dist[cold] = 1, queue [cold]
pop 1: cold, dist 1
  cord: new, dist 2, queue [cord]
pop 2: cord, dist 2
  cold: already has dist 1
  card: new, dist 3, queue [card]
  word: new, dist 3, queue [card word]
pop 3: card, dist 3
  cord: already has dist 2
  ward: new, dist 4, queue [word ward]
pop 4: word, dist 3
  cord: already has dist 2
  ward: already has dist 4
  worm: new, dist 4, queue [ward worm]
pop 5: ward, dist 4
  card: already has dist 3
  word: already has dist 3
  wart: new, dist 5, queue [worm wart]
  warm: new, dist 5, queue [worm wart warm]
pop 6: worm, dist 4
  word: already has dist 3
  warm: already has dist 5
pop 7: wart, dist 5
  ward: already has dist 4
  warm: already has dist 5
pop 8: warm, dist 5: the target, return 5
cold to warm: 5 words
== cord replaced by cork
start: dist[cold] = 1, queue [cold]
pop 1: cold, dist 1
queue empty after 1 pops, return 0
without cord: 0 words
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc127-cost}

**Time.** Every word is pushed at most once, because its distance is set when it is pushed, and it is popped at most once. Each pop compares the popped word with all $n$ words, and each comparison looks at up to $L$ letters. The time is therefore $n$ pops times $n$ words times $L$ letters, which is $\Theta(n^2 L)$. For our list that is at most 8 pops times 8 words times 4 letters, which is 256 letter comparisons. For 5000 words of length 10 it is 5000 times 5000 times 10, about $2.5 \times 10^{8}$ comparisons, which C does in well under a second. **Space.** The arrays `dist` and `q` hold $n$ entries each, so the extra space is $\Theta(n)$.

Edge cases that the tests covered:

- Our list: 5 words. With cord replaced by cork the answer is 0.
- The target is not in the list, as in a list of hot and dot with the target cog: the caller answers 0 before any search.
- Words of one letter, such as a, b and c from a to c: one move, so 2 words.
- Two words that differ in both letters, such as ab and cd, with nothing between them: 0.
- A straight chain aa, ab, bb, bc, cc from aa to cc: 5 words, one word per step.
- A square ab, aa, ba, bb from ab to the opposite corner ba: 3 words, and there are two ways to do it.
- The start is the target: the answer is 1, because the start counts itself.
- A dead end: from cat to dog in the list cat, cot, cog, dog, dot, dat the answer is 4, and dat is a word the search visits but never needs.

> [!NOTE] Interview corner
> **What to say aloud.** "Words are the vertices and two words one letter apart are joined by an edge. Every edge costs one move, so BFS from the start gives the fewest moves. The problem counts words, so the start has distance 1. I mark a word when I push it and I stop when the target is taken out. Finding neighbours by comparing all pairs costs $n^2$ times the word length."
>
> **Usual follow-ups.**
> - The list has 5000 words. Instead of comparing with every word, generate the 26 variants of each letter position of the popped word and look each up in a hash set or a sorted copy of the list. That costs about $n \cdot L \cdot 26$ lookups and wins when $n$ is much larger than $26 L$.
> - Can you do better than BFS from one end? Search from both ends at once, always expanding the smaller side, and stop when they meet.
> - The target is not in the list: answer 0 at once.
> - The start is not in the list: put it in as position 0. It is never its own neighbour.
> - Why not DFS? A DFS finds some chain, not the shortest one; the brute force needed to try them all.
>
> **Classic mistakes.** Counting moves and forgetting the plus 1, which gives 4 instead of 5. Marking a word when it is popped, so that it is queued many times. Comparing words with `strcmp` when the test is the number of different letters. Returning -1 when the statement wants 0. Scanning for neighbours without the `dist` test, so that words are pushed twice.

<Quiz id="q2" />

## Every shortest chain of one-letter changes {#lc126}

Practise it on LeetCode: 126. Word Ladder II.

Now report every shortest chain from the start word to the target word, each as its list of words, and none when no chain exists. We use the same list, start and target as before. Every shortest chain has 5 words, and there are 3 of them:

```text
cold cord card ward warm
cold cord word ward warm
cold cord word worm warm
```

The word wart does not appear in any of them. It is next to warm, but the chain cold, cord, card, ward, wart, warm has 6 words, one more than the shortest.

### Brute force {#lc126-brute}

The brute force runs the depth-first search of the first problem twice. The first pass walks every chain that never repeats a word and remembers the shortest length that reaches the target. The second pass walks them all again and stores every chain of exactly that length. The cost is exponential, like the brute force of the first problem, because it tries every simple path and throws away nearly all of them. On our list it finds the same 3 chains.

<details><summary>Brute force program</summary>

```c title="ladder_all_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXW 64    /* words in the list */
#define MAXL 8     /* letters in a word, plus the final 0 */
#define MAXCH 200  /* chains we can store */

/* 1 if the two words differ in exactly one letter. */
static int one_apart(const char *a, const char *b)
{
    int diff = 0;
    while (*a) {
        if (*a != *b)
            diff++;
        a++;
        b++;
    }
    return diff == 1;
}

static int best, count, want;
static int path[MAXW], used[MAXW];

/* Brute force: walk EVERY chain that never repeats a word.
   Pass 1 (want = 0) only remembers the shortest length that
   reaches w[t]; pass 2 (want = that length) stores every
   chain of exactly that length. */
static void walk(char w[][MAXL], int n, int u, int t,
                 int len, int out[][MAXW])
{
    int i;
    path[len - 1] = u;
    if (u == t) {
        if (want == 0) {
            if (best == 0 || len < best)
                best = len;
        } else if (len == want) {
            if (count < MAXCH)
                memcpy(out[count], path,
                       sizeof(int) * (size_t)len);
            count++;
        }
        return;
    }
    for (i = 0; i < n; i++)
        if (!used[i] && one_apart(w[u], w[i])) {
            used[i] = 1;
            walk(w, n, i, t, len + 1, out);
            used[i] = 0;
        }
}

int ladder_all_brute(char w[][MAXL], int n,
                     int s, int t, int out[][MAXW],
                     int *len)
{
    int i;
    for (i = 0; i < n; i++)
        used[i] = 0;
    used[s] = 1;
    best = 0;
    count = 0;
    want = 0;
    walk(w, n, s, t, 1, out);
    *len = best;
    if (best == 0)
        return 0;
    want = best;
    walk(w, n, s, t, 1, out);
    return count;
}

/* position of word x in w[0..n-1], or -1 */
static int find(char w[][MAXL], int n, const char *x)
{
    int i;
    for (i = 0; i < n; i++)
        if (strcmp(w[i], x) == 0)
            return i;
    return -1;
}

int main(void)
{
    char w[MAXW][MAXL] = {"cold", "cord", "card", "word",
                          "ward", "worm", "wart", "warm"};
    static int out[MAXCH][MAXW];
    int n = 8, t = find(w, n, "warm"), len, k, i, j;
    k = ladder_all_brute(w, n, 0, t, out, &len);
    for (i = 0; i < k; i++) {
        for (j = 0; j < len; j++)
            printf(j ? " %s" : "%s", w[out[i][j]]);
        printf("\n");
    }
    printf("brute force: %d chains of %d words\n", k, len);
    return 0;
}
```

```text output-of="ladder_all_brute.c"
cold cord card ward warm
cold cord word ward warm
cold cord word worm warm
brute force: 3 chains of 5 words
```

</details>

### The key observation {#lc126-idea}

A breadth-first search from the start gives every word its distance from the start, but it does not tell us which words lie on a shortest chain. A depth-first search that follows those distances could still walk into a dead end, such as wart, which has distance 5 and so does not reach the target in time.

The fix is to run the breadth-first search from the target instead. Let `far[i]` be the fewest moves from word $i$ to the target, and -1 when the target cannot be reached from it. Now start at the start word and walk forward, allowing a step only to a neighbour whose `far` is exactly one smaller than the current word's `far`. Two facts make this correct.

First, every such walk is a shortest chain. It starts at `far[s]`, drops by exactly 1 at each step and ends at a word with `far` 0, which is the target, so it has `far[s]` moves. Second, no walk gets stuck. Any word with `far` greater than 0 has a neighbour whose `far` is one smaller, namely the word from which the search reached it, so the walk can always continue. Conversely, a shortest chain has to lose exactly 1 of `far` at each step, since `far` of the neighbour can fall by at most 1 per move and the chain has no spare moves. So the walks are exactly the shortest chains and nothing else.

Wart has `far` 1, the same as ward, so the step from ward to wart does not lower `far` by 1 and is skipped.

### The solution in C {#lc126-code}

The program uses the same `one_apart` helper as before, shown above. Three global variables hold the state: `far` is the distance table, `path` is the chain being built, and `count` is the number of chains found. The first function is the breadth-first search from the target. It is the loop of the first problem, with the target as the start and `far` in the role of `dist`. Here `far` of the target is 0, because we count moves and not words.

```c id="lc126-core"
static int far[MAXW];     /* moves from w[i] to the target */
static int path[MAXW];    /* the chain being built */
static int count;         /* chains found */

/* BFS from the TARGET w[t]: far[i] = fewest moves from
   w[i] to w[t], -1 if w[i] cannot reach it. */
static void bfs_from_target(char w[][MAXL], int n,
                            int t)
{
    int q[MAXW], head = 0, tail = 0, i, u;
    for (i = 0; i < n; i++)
        far[i] = -1;
    far[t] = 0;
    q[tail++] = t;
    while (head < tail) {
        u = q[head++];
        for (i = 0; i < n; i++)
            if (far[i] < 0
                && one_apart(w[u], w[i])) {
                far[i] = far[u] + 1;
                q[tail++] = i;
            }
    }
}
```

This search has no early return, because we want the distance of every word. Neighbours are symmetric, so the distance from the target to a word equals the distance from the word to the target. The second function is the walk forward. It writes the current word into `path` at position `depth`. When `far[u]` is 0 the word is the target, so the path is a complete chain: it is copied into the answer array and counted. Otherwise it tries every neighbour whose `far` is exactly `far[u] - 1`.

```c id="lc126-dfs"
/* DFS from w[u], stepping only to a word that is exactly
   1 move nearer to the target: every walk ends at the
   target and is a shortest chain. */
static void collect(char w[][MAXL], int n, int u,
                    int depth, int out[][MAXW])
{
    int i;
    path[depth] = u;
    if (far[u] == 0) {
        if (count < MAXCH)
            memcpy(out[count], path,
                   (depth + 1) * sizeof(int));
        count++;
        return;
    }
    for (i = 0; i < n; i++)
        if (far[i] == far[u] - 1
            && one_apart(w[u], w[i]))
            collect(w, n, i, depth + 1, out);
}
```

The `memcpy` is needed because `path` is reused by the next walk; storing a pointer to it would make every stored chain change later. Chains beyond `MAXCH` are counted but not stored. The last function joins the two parts.

```c id="lc126-main"
/* Every shortest chain from w[s] to w[t]: chain k is
   out[k][0..*len-1], as positions in w. Returns how many
   chains there are (0 when w[t] cannot be reached). */
int ladder_all(char w[][MAXL], int n, int s, int t,
               int out[][MAXW], int *len)
{
    bfs_from_target(w, n, t);
    count = 0;
    *len = 0;
    if (far[s] < 0)
        return 0;
    *len = far[s] + 1;
    collect(w, n, s, 0, out);
    return count;
}
```

If the start cannot reach the target, `far[s]` is -1 and the function returns 0 before any walk. Otherwise every chain has `far[s] + 1` words, and `count` is reset first so that repeated calls do not add up. The full program with `main` is in the box below, and it prints the 3 chains.

<details><summary>Full program</summary>

```c title="ladder_all.c"
#include <stdio.h>
#include <string.h>

#define MAXW 64    /* words in the list */
#define MAXL 8     /* letters in a word, plus the final 0 */
#define MAXCH 200  /* chains we can store */

/* 1 if the two words differ in exactly one letter. */
static int one_apart(const char *a, const char *b)
{
    int diff = 0;
    while (*a) {
        if (*a != *b)
            diff++;
        a++;
        b++;
    }
    return diff == 1;
}

static int far[MAXW];     /* moves from w[i] to the target */
static int path[MAXW];    /* the chain being built */
static int count;         /* chains found */

/* BFS from the TARGET w[t]: far[i] = fewest moves from
   w[i] to w[t], -1 if w[i] cannot reach it. */
static void bfs_from_target(char w[][MAXL], int n,
                            int t)
{
    int q[MAXW], head = 0, tail = 0, i, u;
    for (i = 0; i < n; i++)
        far[i] = -1;
    far[t] = 0;
    q[tail++] = t;
    while (head < tail) {
        u = q[head++];
        for (i = 0; i < n; i++)
            if (far[i] < 0
                && one_apart(w[u], w[i])) {
                far[i] = far[u] + 1;
                q[tail++] = i;
            }
    }
}

/* DFS from w[u], stepping only to a word that is exactly
   1 move nearer to the target: every walk ends at the
   target and is a shortest chain. */
static void collect(char w[][MAXL], int n, int u,
                    int depth, int out[][MAXW])
{
    int i;
    path[depth] = u;
    if (far[u] == 0) {
        if (count < MAXCH)
            memcpy(out[count], path,
                   (depth + 1) * sizeof(int));
        count++;
        return;
    }
    for (i = 0; i < n; i++)
        if (far[i] == far[u] - 1
            && one_apart(w[u], w[i]))
            collect(w, n, i, depth + 1, out);
}

/* Every shortest chain from w[s] to w[t]: chain k is
   out[k][0..*len-1], as positions in w. Returns how many
   chains there are (0 when w[t] cannot be reached). */
int ladder_all(char w[][MAXL], int n, int s, int t,
               int out[][MAXW], int *len)
{
    bfs_from_target(w, n, t);
    count = 0;
    *len = 0;
    if (far[s] < 0)
        return 0;
    *len = far[s] + 1;
    collect(w, n, s, 0, out);
    return count;
}

/* position of word x in w[0..n-1], or -1 */
static int find(char w[][MAXL], int n, const char *x)
{
    int i;
    for (i = 0; i < n; i++)
        if (strcmp(w[i], x) == 0)
            return i;
    return -1;
}

int main(void)
{
    char w[MAXW][MAXL] = {"cold", "cord", "card", "word",
                          "ward", "worm", "wart", "warm"};
    static int out[MAXCH][MAXW];
    int n = 8, t = find(w, n, "warm"), len, k, i, j;
    k = ladder_all(w, n, 0, t, out, &len);
    for (i = 0; i < k; i++) {
        for (j = 0; j < len; j++)
            printf(j ? " %s" : "%s", w[out[i][j]]);
        printf("\n");
    }
    printf("%d chains of %d words\n", k, len);
    return 0;
}
```

</details>

```text id="lc126-out" output-of="ladder_all.c"
cold cord card ward warm
cold cord word ward warm
cold cord word worm warm
3 chains of 5 words
```

<SeeLink src="verify/see/ladder_all.c" output="lc126-out" label="Step through this in See" />

### Trace on our example {#lc126-trace}

The trace has two parts. In the first part the search starts at warm with `far` 0. Pop 1 takes out warm and gives its three neighbours ward, worm and wart `far` 1. Pop 2 takes out ward and gives card and word `far` 2; wart and warm already have a value. Pops 3 and 4 take out worm and wart and find nothing new. Pop 5 takes out card and gives cord `far` 3. Pop 6 takes out word, with nothing new, and pop 7 takes out cord and gives cold `far` 4. Pop 8 takes out cold. The queue is empty after 8 pops, and the table reads cold 4, cord 3, card 2, word 2, ward 1, worm 1, wart 1 and warm 0. Since `far[cold]` is 4, every chain has 5 words.

The second part is the walk from cold. Cold has `far` 4 and its only neighbour is cord with `far` 3, so the walk goes there. At cord the neighbour cold is skipped, because its `far` is 4 and not 2, and the walk goes to card (`far` 2) and later to word (`far` 2). From card the only way down is ward (`far` 1). At ward the neighbours card, word and wart are skipped because none has `far` 0, and warm (`far` 0) completes chain 1: cold, cord, card, ward, warm. The walk then backs up to cord and tries word, which also has `far` 2. From word it goes to ward and finds chain 2, then to worm and finds chain 3. In all, the walk makes 10 calls and finds 3 chains.

<details><summary>Trace of the run</summary>

```text id="lc126-trace"

<details><summary>Trace of the run</summary>

```text id="lc126-trace" output-of="ladder_all_trace.c"
BFS from the target: far[warm] = 0, queue [warm]
pop 1: warm, far 0
  ward: new, far 1, queue [ward]
  worm: new, far 1, queue [ward worm]
  wart: new, far 1, queue [ward worm wart]
pop 2: ward, far 1
  card: new, far 2, queue [worm wart card]
  word: new, far 2, queue [worm wart card word]
  wart: already has far 1
  warm: already has far 0
pop 3: worm, far 1
  word: already has far 2
  warm: already has far 0
pop 4: wart, far 1
  ward: already has far 1
  warm: already has far 0
pop 5: card, far 2
  cord: new, far 3, queue [word cord]
  ward: already has far 1
pop 6: word, far 2
  cord: already has far 3
  ward: already has far 1
  worm: already has far 1
pop 7: cord, far 3
  cold: new, far 4, queue [cold]
  card: already has far 2
  word: already has far 2
pop 8: cold, far 4
  cord: already has far 3
queue empty after 8 pops. far: cold=4 cord=3 card=2 word=2 ward=1 worm=1 wart=1 warm=0
far[cold] = 4, so every chain has 5 words
dfs cold (far 4), path: cold
  dfs cord (far 3), path: cold cord
    skip cold (far 4, not 2)
    dfs card (far 2), path: cold cord card
      skip cord (far 3, not 1)
      dfs ward (far 1), path: cold cord card ward
        skip card (far 2, not 0)
        skip word (far 2, not 0)
        skip wart (far 1, not 0)
        dfs warm (far 0), path: cold cord card ward warm
        chain 1 found
    dfs word (far 2), path: cold cord word
      skip cord (far 3, not 1)
      dfs ward (far 1), path: cold cord word ward
        skip card (far 2, not 0)
        skip word (far 2, not 0)
        skip wart (far 1, not 0)
        dfs warm (far 0), path: cold cord word ward warm
        chain 2 found
      dfs worm (far 1), path: cold cord word worm
        skip word (far 2, not 0)
        dfs warm (far 0), path: cold cord word worm warm
        chain 3 found
cold cord card ward warm
cold cord word ward warm
cold cord word worm warm
3 chains of 5 words
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc126-cost}

**Time.** The search from the target costs $\Theta(n^2 L)$, exactly as in the first problem. The walk visits only words that lie on a shortest chain, and each visit scans the $n$ words with up to $L$ letters per comparison, so its cost is the number of visits times $nL$. The number of visits is at most the number of chains times the number of words per chain. On our list the walk makes 10 visits. The number of shortest chains can itself be exponential in $n$, and no program can print an answer faster than it can write it, so the cost of the walk is proportional to the size of the output, up to the factor $nL$ per word. **Space.** The tables `far` and the queue hold $n$ entries, `path` holds one chain, and the answer array holds the stored chains.

Edge cases that the tests covered:

- Our list: 3 chains of 5 words. With cord replaced by cork, cold has no neighbour, so there are 0 chains.
- A square ab, aa, ba, bb from ab to ba: 2 chains of 3 words, ab aa ba and ab bb ba.
- Words of one letter, a, b and c from a to b: 1 chain of 2 words.
- A straight chain aa, ab, bb, bc, cc from aa to cc: 1 chain of 5 words.
- The start is the target: 1 chain of 1 word, since `far[s]` is 0 and the walk stops at once.
- From cat to dog in the list cat, cot, cog, dog, dot, dat: 3 chains of 4 words, cat cot cog dog, cat cot dot dog and cat dat dot dog. Here dat lies on a shortest chain, which shows that a word with a large distance from the start is not always off the path.
- A list aa, ab, ac, bb, bc, cb, cc from aa to cc has 1 shortest chain, aa ac cc, of 3 words, although longer chains such as aa ab bb bc cc exist.

> [!NOTE] Interview corner
> **What to say aloud.** "A BFS from the target gives every word its distance to the target. A walk from the start that only steps to a word exactly one nearer lists the shortest chains and never meets a dead end. The number of chains can be exponential, so the cost of the walk is proportional to the output."
>
> **Usual follow-ups.**
> - Why search from the target and not from the start? Then every allowed step is guaranteed to lead to the target, so the walk needs no pruning.
> - Memory with 5000 words? Run a layered search from the start, store for each word the list of words in the previous layer that reached it, and rebuild the chains backwards from the target. The idea is the same.
> - Only the number of shortest chains? Fill a table `ways` in order of `far`, where `ways` of a word is the sum of `ways` over its neighbours that are one nearer, and `ways` of the target is 1. No walk is needed.
> - One shortest chain only? Use the first problem with an array that records which word reached each word.
> - The start cannot reach the target? `far[s]` is -1, so return 0 before the walk.
>
> **Classic mistakes.** Walking all chains and filtering by length, which is exponential and times out. Searching from the start and then walking into dead ends. Stepping onto a word with the same `far`, as from ward to wart. Forgetting to reset `count` between calls. Keeping a pointer to the reused `path` array instead of copying the chain.

<Quiz id="q4" />

## One search, two uses {#takeaways}

Both problems treat a list of words as a graph whose edges join words that are one letter apart, and both rely on the fact that a breadth-first search takes words out in rings of equal distance. The first problem counted words, so the start had distance 1 and the search stopped when the target came out. The second problem searched from the target so that each word knew its distance to the end, and then a forward walk that lowered this distance by exactly 1 at each step produced all shortest chains and nothing else.

As a last exercise, count the shortest chains without listing them. Keep the table `far` from the search at the target, give the target a count of 1, and process the words in order of increasing `far`. The count of a word is the sum of the counts of its neighbours with `far` one smaller. Then check that the count of cold in our list is 3, the number of chains that the program printed.
