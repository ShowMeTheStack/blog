---
title: "Topological Sort 3: Deriving Alphabet Order"
slug: "topological-sort-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Recovers a letter order from a word list sorted in an unknown alphabet, by turning neighbouring words into rules and running Kahn's algorithm on the letters."
tags: [data-structures, algorithms, interview-problems, topological-sort, c]
series: "Data Structures and Algorithms"
series_order: 128
teaches: [lc269-alien-dictionary]
mentions: [dag, topological-sort-dfs, kahn-algorithm, cycle-detection-directed]
prerequisites: [topological-sort-and-scc, topological-sort-problems-2]
merged_from: []
---

A topological sort puts the vertices of a directed graph in a line so that every arrow points forward. [Kahn's algorithm](/topological-sort-and-scc#kahn) does this with a queue that holds the vertices whose in-degree is zero, and it detects a [cycle](/topological-sort-and-scc#cycle) when fewer vertices than the graph has are ever placed. The [previous chapter](/topological-sort-problems-2) started that queue from a chosen set of supplies. In this chapter the vertices are letters, and the arrows are not given at all: they are hidden in the order of a sorted word list. The single problem asks us to dig them out and then sort the letters.

## The alphabet behind a sorted list {#lc269}

Practise it on LeetCode: 269. Alien Dictionary.

A dictionary lists some words in sorted order, but the writers do not use the order a, b, c, and so on. They use the same 26 small letters in a secret order. From the sorted list alone, find a letter order that would sort it. Only the letters that occur in the words are part of the answer. If no order of the letters can sort the list, report that it is impossible. Any order that fits is accepted.

Our example is the list `bat`, `bag`, `gap`, `gas`, `sat`. These are ordinary English words, but the list is not sorted in the usual alphabet, because `bat` stands before `bag` although `t` comes after `g` in a to z. One order that sorts it is a, b, p, t, g, s, which we write as `abptgs`. We can check it pair by pair. `bat` and `bag` first differ in the last letter, so `t` must come before `g`. `bag` and `gap` differ in the first letter, so `b` comes before `g`. `gap` and `gas` give `p` before `s`, and `gas` and `sat` give `g` before `s`. In `abptgs` all four statements hold. Other orders fit as well, since `a` and `p` have no rule that ties them down. The program prints the one that Kahn's algorithm produces first.

Two lists show how a sorted list can be impossible. In `abc`, `ab` the longer word stands before its own prefix. In every alphabet a prefix comes first, so no order can sort this list. In `ab`, `ba`, `ab` the first pair says `a` before `b`, and the second pair says `b` before `a`. The two rules contradict each other.

### Brute force {#lc269-brute}

The definition of the problem suggests a search. List the $k$ letters that occur, try every order of them, and for each order check whether the word list is sorted. The first order that passes is the answer. Checking one order compares each neighbouring pair of words, which takes time proportional to the total length of the words. The number of orders is $k!$. For the six letters of our example that is $6! = 720$ orders, which a computer handles at once. For ten letters it is about 3.6 million orders, and for all 26 letters it is about $4 \times 10^{26}$, which no computer can finish. The program below is this search. It is slow, but it follows the definition word for word, so it is a trustworthy reference to compare a faster solution against.

<details><summary>Brute force program</summary>

```c title="alien_brute.c"
/* alien_brute.c: try every order of the letters that occur, and accept the first one under
   which the word list is sorted. Cost: k! orders for k letters, each checked in O(total length). */
#include <stdio.h>
#include <string.h>

static int rank_of[26];     /* position of each letter in the order being tried */
static char present[27];    /* the letters that occur */
static int np;
static int used[26];
static char order[27];

/* 1 if word x may stand before word y in the order
   being tried (rank_of[c] = position of letter c) */
static int before(const char *x, const char *y)
{
    int j;
    for (j = 0; x[j] && y[j]; j++)
        if (x[j] != y[j])
            return rank_of[x[j] - 'a'] <
                   rank_of[y[j] - 'a'];
    return x[j] == '\0'; /* x is a prefix of y */
}

static int sorted(const char *w[], int n)
{
    int i;
    for (i = 0; i + 1 < n; i++)
        if (!before(w[i], w[i + 1]))
            return 0;
    return 1;
}

static int try_perm(int k, const char *w[], int n, char out[])
{
    int i;
    if (k == np) {
        order[k] = '\0';
        for (i = 0; i < np; i++)
            rank_of[order[i] - 'a'] = i;
        if (sorted(w, n)) {
            strcpy(out, order);
            return 1;
        }
        return 0;
    }
    for (i = 0; i < np; i++)
        if (!used[i]) {
            used[i] = 1;
            order[k] = present[i];
            if (try_perm(k + 1, w, n, out))
                return 1;
            used[i] = 0;
        }
    return 0;
}

int alien_order_brute(const char *w[], int n, char out[])
{
    int occurs[26] = {0};
    int i, j;
    np = 0;
    for (i = 0; i < n; i++)
        for (j = 0; w[i][j]; j++)
            occurs[w[i][j] - 'a'] = 1;
    for (i = 0; i < 26; i++) {
        used[i] = 0;
        if (occurs[i])
            present[np++] = (char)('a' + i);
    }
    out[0] = '\0';
    return try_perm(0, w, n, out);
}

int main(void)
{
    const char *w1[] = {"bat", "bag", "gap", "gas", "sat"};
    const char *w2[] = {"abc", "ab"};
    const char *w3[] = {"ab", "ba", "ab"};
    char order[27];
    printf("bat bag gap gas sat: %s\n", alien_order_brute(w1, 5, order) ? order : "impossible");
    printf("abc ab: %s\n", alien_order_brute(w2, 2, order) ? order : "impossible");
    printf("ab ba ab: %s\n", alien_order_brute(w3, 3, order) ? order : "impossible");
    return 0;
}
```

```text output-of="alien_brute.c"
bat bag gap gas sat: abptgs
abc ab: impossible
ab ba ab: impossible
```

</details>

<Quiz id="q1" />

### The key observation {#lc269-idea}

A list is sorted exactly when each pair of neighbouring words is in order, so only neighbouring pairs matter. Take one pair and walk along both words while the letters agree. Three things can happen.

1. The words differ at some position. The letter of the upper word must come before the letter of the lower word. This is one rule. Everything after that position carries no information, because the first difference already decides which word is smaller.
2. The words never differ and the upper word is the shorter one, or both are equal. The pair is in order in every alphabet and gives no rule.
3. The words never differ and the upper word is longer. A word stands before its own prefix, and no alphabet allows that, so the answer is impossible.

Each rule is an arrow between two letters, so the rules form a directed graph on at most 26 vertices. A letter order that respects every rule is a topological order of this graph, which is what Kahn's algorithm computes. If some letter never reaches in-degree zero, the rules contain a cycle and the list is impossible. A letter that occurs in the words but appears in no rule still belongs in the answer, so the queue must start from every occurring letter with in-degree zero, including the letters that appear in no rule.

This reasoning also explains why taking a rule from every differing position would be wrong. For `ab`, `ba` it would produce `a` before `b` from the first position and `b` before `a` from the second, which is a false cycle.

<Quiz id="q2" />

### The solution in C {#lc269-code}

The function keeps three tables of size 26 (declared above it in the full program). The entry `adj[a][b]` is 1 when letter `a` must come before letter `b`, `indeg[b]` counts the rules that end in `b`, and `seen[a]` is 1 when `a` occurs in some word. A letter `c` is stored at index `c - 'a'`. The first part clears the tables and marks the letters that occur.

```c id="lc269-core"
/* w[0..n-1] is sorted in an unknown alphabet (small
   letters only). Writes that alphabet, only the letters
   that occur, into out[] and returns 1; returns 0 and an
   empty out[] when no alphabet fits the list. */
int alien_order(const char *w[], int n,
                char out[])
{
    int queue[26];
    int i, j, a, b, k = 0, letters = 0;
    int front = 0, rear = 0;
    for (a = 0; a < 26; a++) {
        seen[a] = 0;
        indeg[a] = 0;
        for (b = 0; b < 26; b++)
            adj[a][b] = 0;
    }
    for (i = 0; i < n; i++)
        for (j = 0; w[i][j]; j++)
            seen[w[i][j] - 'a'] = 1;
```

The second part reads the rules. For each neighbouring pair, the inner `for` loop advances `j` while both words have a letter at `j` and the two letters agree. When it stops, `w[i][j]` is either the end of the upper word or a letter that differs. If the upper word has ended, it is a prefix of the lower one (or equal to it), and `continue` skips the pair. If the lower word has ended while the upper one has not, a longer word stands before its prefix and the function returns 0 at once. Otherwise the two letters at `j` give a rule. The test `!adj[a][b]` records a rule only the first time it appears, so a pair of letters that is repeated in several word pairs raises `indeg[b]` once.

```c id="lc269-core-b"
    /* each pair of neighbours: at most 1 rule */
    for (i = 0; i + 1 < n; i++) {
        for (j = 0; w[i][j] &&
                    w[i][j] == w[i + 1][j]; j++)
            ;
        if (w[i][j] == '\0')
            continue;      /* w[i] is a prefix */
        if (w[i + 1][j] == '\0') {
            out[0] = '\0'; /* longer word first */
            return 0;
        }
        a = w[i][j] - 'a';
        b = w[i + 1][j] - 'a';
        if (!adj[a][b]) {  /* a new rule */
            adj[a][b] = 1;
            indeg[b]++;
        }
    }
```

The third part is Kahn's algorithm on the letters. Every letter that occurs and has in-degree zero goes into the queue, in the order a to z, and `letters` counts the letters that occur. Each pop appends a letter to `out`, and the inner loop lowers the in-degree of every letter that follows it. A letter whose in-degree reaches zero joins the queue. When the queue is empty, `k` letters have been placed. If `k` is smaller than `letters`, some letters were never freed, the rules contain a cycle, and the function returns 0 with an empty `out`.

```c id="lc269-core-c"
    for (a = 0; a < 26; a++) {
        letters += seen[a];
        if (seen[a] && indeg[a] == 0)
            queue[rear++] = a;
    }
    while (front < rear) {
        a = queue[front++];
        out[k++] = (char)('a' + a);
        for (b = 0; b < 26; b++)
            if (adj[a][b] && --indeg[b] == 0)
                queue[rear++] = b;
    }
    out[k] = '\0';
    if (k < letters) {
        out[0] = '\0';     /* a loop of rules */
        return 0;
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="alien.c"
/* alien.c: the letter order hidden in a sorted word list, with Kahn's algorithm. */
#include <stdio.h>

/* adj[a][b] = 1: a comes before b */
static int adj[26][26];
static int indeg[26];   /* rules into it */
static int seen[26];    /* 1 if it occurs */

/* w[0..n-1] is sorted in an unknown alphabet (small
   letters only). Writes that alphabet, only the letters
   that occur, into out[] and returns 1; returns 0 and an
   empty out[] when no alphabet fits the list. */
int alien_order(const char *w[], int n,
                char out[])
{
    int queue[26];
    int i, j, a, b, k = 0, letters = 0;
    int front = 0, rear = 0;
    for (a = 0; a < 26; a++) {
        seen[a] = 0;
        indeg[a] = 0;
        for (b = 0; b < 26; b++)
            adj[a][b] = 0;
    }
    for (i = 0; i < n; i++)
        for (j = 0; w[i][j]; j++)
            seen[w[i][j] - 'a'] = 1;
    /* each pair of neighbours: at most 1 rule */
    for (i = 0; i + 1 < n; i++) {
        for (j = 0; w[i][j] &&
                    w[i][j] == w[i + 1][j]; j++)
            ;
        if (w[i][j] == '\0')
            continue;      /* w[i] is a prefix */
        if (w[i + 1][j] == '\0') {
            out[0] = '\0'; /* longer word first */
            return 0;
        }
        a = w[i][j] - 'a';
        b = w[i + 1][j] - 'a';
        if (!adj[a][b]) {  /* a new rule */
            adj[a][b] = 1;
            indeg[b]++;
        }
    }
    for (a = 0; a < 26; a++) {
        letters += seen[a];
        if (seen[a] && indeg[a] == 0)
            queue[rear++] = a;
    }
    while (front < rear) {
        a = queue[front++];
        out[k++] = (char)('a' + a);
        for (b = 0; b < 26; b++)
            if (adj[a][b] && --indeg[b] == 0)
                queue[rear++] = b;
    }
    out[k] = '\0';
    if (k < letters) {
        out[0] = '\0';     /* a loop of rules */
        return 0;
    }
    return 1;
}

int main(void)
{
    const char *w1[] = {"bat", "bag", "gap", "gas", "sat"};
    const char *w2[] = {"abc", "ab"};
    const char *w3[] = {"ab", "ba", "ab"};
    char order[27];
    printf("bat bag gap gas sat: %s\n",
           alien_order(w1, 5, order) ? order : "impossible");
    printf("abc ab: %s\n",
           alien_order(w2, 2, order) ? order : "impossible");
    printf("ab ba ab: %s\n",
           alien_order(w3, 3, order) ? order : "impossible");
    return 0;
}
```

</details>

```text id="lc269-out" output-of="alien.c"
bat bag gap gas sat: abptgs
abc ab: impossible
ab ba ab: impossible
```

<SeeLink src="verify/see/alien.c" output="lc269-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc269-trace}

The run below prints the three lists of the program. The first line is the answer for our example, and the other two lists are the impossible ones from the statement.

The trace shows the work on `bat`, `bag`, `gap`, `gas`, `sat`. First come the four rules. Pair 0, `bat` and `bag`, agrees on `b` and `a` and differs at index 2, so the rule is `t` before `g` and `indeg[g]` becomes 1. Pair 1, `bag` and `gap`, differs at index 0: `b` before `g`, and `indeg[g]` becomes 2. Pair 2, `gap` and `gas`, differs at index 2: `p` before `s`, so `indeg[s]` is 1. Pair 3, `gas` and `sat`, differs at index 0: `g` before `s`, so `indeg[s]` is 2.

The six letters are a, b, g, p, s and t. Their in-degrees are 0, 0, 2, 0, 2 and 0, so the start queue holds `a`, `b`, `p` and `t`. Letter `a` appears in no rule and floats to the front. Then the pops go as follows.

- Pop `a`: nothing follows it, and `out` is `a`.
- Pop `b`: it lowers `g` from 2 to 1, and `out` is `ab`.
- Pop `p`: it lowers `s` from 2 to 1, and `out` is `abp`.
- Pop `t`: it lowers `g` from 1 to 0, so `g` joins the queue, and `out` is `abpt`.
- Pop `g`: it lowers `s` from 1 to 0, so `s` joins the queue, and `out` is `abptg`.
- Pop `s`: the queue is now empty, and `out` is `abptgs`.

All six letters are placed, so the list is possible and the answer is `abptgs`. The list `ab`, `ba`, `ab` ends differently. Its rules are `a` before `b` and `b` before `a`, both letters keep in-degree 1, the queue starts empty, no letter is placed, and the count of placed letters stays below the count of occurring letters.

<details><summary>Trace of the run</summary>

```text id="lc269-trace" output-of="alien_trace.c"
letters present: a b g p s t
pair 0: bat | bag, first difference at 2: rule t before g, indeg[g] = 1
pair 1: bag | gap, first difference at 0: rule b before g, indeg[g] = 2
pair 2: gap | gas, first difference at 2: rule p before s, indeg[s] = 1
pair 3: gas | sat, first difference at 0: rule g before s, indeg[s] = 2
indeg: a 0 b 0 g 2 p 0 s 2 t 0
start queue: a b p t
pop a: out "a"
   queue: b p t
pop b: out "ab", g 2 -> 1
   queue: p t
pop p: out "abp", s 2 -> 1
   queue: t
pop t: out "abpt", g 1 -> 0 push g
   queue: g
pop g: out "abptg", s 1 -> 0 push s
   queue: s
pop s: out "abptgs"
   queue:
placed 6 of 6 letters: abptgs
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc269-cost}

Let $L$ be the total length of all the words. Reading the letters that occur takes $O(L)$ steps. The rules loop visits $n - 1$ neighbouring pairs, and each pair is walked only up to its first difference, which is at most the length of the shorter word. Over all pairs this is at most $L$ steps. Clearing the tables touches $26 \times 26 = 676$ cells for `adj` and 26 cells each for `indeg` and `seen`, a fixed amount. Kahn's algorithm pops each letter at most once, and each pop scans 26 table cells, so it takes at most $26 \times 26 = 676$ steps. The total time is $O(L + 26^2)$, which is linear in the size of the input, since the second term is a constant. The extra space is the 26 by 26 table plus a few arrays of size 26, again a constant. The brute force needs $O(k! \cdot L)$ time, which is $720 L$ for six letters.

The edge cases of the problem are these.

- **No words, or one word.** There are no rules. Every letter that occurs floats, and the output lists them in the order a to z. The single word `zebra` gives `aberz`, and an empty list gives the empty alphabet, which counts as possible.
- **Equal neighbours.** The list `go`, `go` gives no rule and the answer is `go`.
- **A prefix.** `ab`, `abc` is fine and gives `abc`. `abc`, `ab` is impossible.
- **Letters with no rule.** The list `tea`, `tan`, `tin`, `pin` gives the rules `e` before `a`, `a` before `i` and `t` before `p`. The letter `n` occurs in no rule, yet it still appears in the answer `entapi`.
- **A loop of rules.** `x`, `y`, `x` gives `x` before `y` and then `y` before `x`, so the answer is impossible. The count of placed letters is 0 and smaller than the 2 letters that occur.

> [!NOTE] Interview corner
> **What to say aloud.** "The list is sorted, so each pair of neighbouring words is in order. At the first position where the two words differ, the letter of the upper word comes before the letter of the lower word. That gives at most one rule per pair, so a directed graph on at most 26 letters. I need any order that respects every arrow, so I run Kahn's algorithm. If a letter never reaches in-degree zero, the rules contain a cycle and the answer is impossible. If a longer word stands before its own prefix, the answer is impossible as well. The time is linear in the total length of the words, and the tables have constant size."
>
> **Usual follow-ups.** Is the order unique? It is unique exactly when the queue never holds two letters at once. In our example it holds four at the start, so several orders fit. How would you write it with depth-first search? Run the [DFS version of the topological sort](/topological-sort-and-scc#dfs-order) with the three colours of the [cycle test](/topological-sort-and-scc#cycle) and reverse the finishing order. What if the letters are not a to z? Map each character to an index with a hash map, or define the alphabet first. How would you report which rules contradict each other? Find the cycle with depth-first search and print its letters.
>
> **Classic mistakes.** Taking a rule from every differing position instead of only the first. Forgetting the prefix case, so that `abc`, `ab` is wrongly accepted. Dropping letters that occur in no rule. Counting a repeated rule twice in `indeg`, which makes valid lists look impossible. Returning a partial order after Kahn's algorithm stopped early, instead of comparing the placed count with the number of letters. Comparing all pairs of words instead of neighbours, which is correct but does far more work. Using a letter as an index without subtracting `'a'`.

<Quiz id="q5" />

## From a word list to an alphabet {#alphabet-closing}

The chapter turned a sorted list into a graph and the graph into an order. Neighbouring words give the rules, only the first differing position of a pair counts, and a longer word before its prefix ends the search. Kahn's algorithm then places the letters, and a count smaller than the number of occurring letters reveals a loop of rules. The hard part of the problem is reading the arrows correctly, and the sorting itself is the routine from the earlier chapters.

As an exercise, change `alien_order` so that it also reports whether the answer is unique. The queue holds at most one letter at every moment exactly when only one alphabet fits. Then write the DFS version, and make it print the letters of the loop when the rules contradict each other.
