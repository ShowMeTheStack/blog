---
title: "Tries, Round 2, 4: Many Words in a Grid with a Trie"
slug: "tries-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find every word of a list that can be spelled in a grid of letters by walking to side neighbours. One trie of all the words guides a single depth-first walk from every cell."
tags: [data-structures, algorithms, interview-problems, tries, c]
series: "Data Structures and Algorithms"
series_order: 279
teaches: [lc212-word-search-ii]
mentions: [trie, trie-insert-search, end-of-word-flag, prefix-search-autocomplete]
prerequisites: [tries, tries-problems-3]
merged_from: []
---

A trie, as built in [Tries](/tries), is a tree with one node per prefix. Each node has one child slot per letter, and a node can also record that a stored word ends there. [Inserting a word](/tries#insert) walks down from the root and creates the missing nodes, and [searching](/tries#search) follows one pointer per letter, so both cost time proportional to the word length. The most useful property for this chapter is that a walk that reaches a node with no child for the next letter can stop at once, because no stored word continues that way. Earlier chapters used this to share prefixes, to answer wildcard queries and to list suggestions. This chapter uses it to cut off a search through a grid.

## How to recognise this pattern {#recognise}

A trie is a good fit when the problem has many strings and many questions about their prefixes. The questions sound like "does any word start with these letters?", "list everything below this prefix" or "what is the longest stored prefix of this string?". One shared structure answers all of them with a cost proportional to the length of the string asked about. A second signal is a search that builds a string letter by letter and must be abandoned as soon as the next letter is impossible for every stored word.

Three situations look similar and need something else. If only exact membership is asked, a hash set is simpler and uses less memory. If the task is to find a pattern inside one long text, string matching is the right tool. If there is a single word to find in a grid, plain backtracking is enough, as in [Backtracking](/backtracking), and a trie adds nothing.

This chapter has one problem. A list of words and a grid of letters are given, and we must report which words can be spelled in the grid.

## Many words in a letter grid {#lc212}

Practise it on LeetCode: 212. Word Search II.

A grid has $R$ rows and $C$ columns with one lowercase letter in every cell. A word is in the grid when we can spell it by starting at some cell and moving to a side neighbour (up, down, left or right, never diagonally) for every further letter, without stepping on the same cell twice inside that one word. A list of distinct words is given, and we must report which of them are in the grid.

Our example is a grid with three rows and three columns.

```text
c a t
o r e
d g s
```

The words are `cat`, `car`, `core`, `cod`, `dog`, `rat`, `ace`, `cats` and `rest`. Five of them are in the grid. `cat` runs along the top row. `car` starts at the top-left c, moves right to a and then down to r. `core` goes from c down to o, right to r and right to e. `cod` goes from c down to o and down to d. `rat` starts at r, goes up to a and right to t.

Four words are not in the grid. `dog` has all three letters in the grid, but the o is in the second row, first column, and the g is in the third row, second column, which touch only at a corner. `ace` fails because the c has no e beside it. `cats` fails because the s is not beside the t. `rest` is the interesting case: r, e and s can be walked in that order, but the s has only g and e beside it, and the t is nowhere near. The program prints exactly the five words that are in the grid.

### Brute force {#lc212-brute}

The direct method treats the words one at a time. For a word, it tries every cell as the start and runs a depth-first walk that matches the word letter by letter. The walk writes a `#` into each cell it uses, so that the cell cannot be used again, and it restores the letter on the way back. The walk fails at once when the cell is outside the grid, already on the path, or holds a different letter than the word asks for.

A walk has up to four choices for its first step and at most three afterwards, because one neighbour is the cell it came from. A word of $L$ letters therefore costs at most about $3^L$ steps from one start cell. For $W$ words and $R \cdot C$ start cells the total is $O(W \cdot R \cdot C \cdot 3^L)$. With the usual limits of 30000 words of 10 letters on a grid of 12 by 12 cells, that is around 250 billion steps in the worst case. The waste is plain: the whole grid is searched again from scratch for every word, although many words start with the same letters. `car`, `cat`, `core` and `cod` all begin with c, and the brute force finds the c four separate times.

<details><summary>Brute force program</summary>

```c title="grid_words_brute.c"
#include <stdio.h>

#define MAXC_B 8

/* Brute force: one word at a time. 1 if w[k..] can
   be traced starting at cell (r, c). */
static int trace_b(char g[][MAXC_B], int R, int C,
                   int r, int c, const char *w,
                   int k)
{
    char ch;
    int ok;

    if (w[k] == '\0')
        return 1;
    if (r < 0 || r >= R || c < 0 || c >= C)
        return 0;
    if (g[r][c] != w[k])
        return 0;
    ch = g[r][c];
    g[r][c] = '#';
    ok = trace_b(g, R, C, r - 1, c, w, k + 1)
      || trace_b(g, R, C, r + 1, c, w, k + 1)
      || trace_b(g, R, C, r, c - 1, w, k + 1)
      || trace_b(g, R, C, r, c + 1, w, k + 1);
    g[r][c] = ch;
    return ok;
}

/* every word from every cell: nw * R * C searches */
int find_words_brute(char g[][MAXC_B], int R, int C,
                     const char *words[], int nw,
                     int found[])
{
    int i, r, c, k = 0;

    for (i = 0; i < nw; i++) {
        found[i] = 0;
        for (r = 0; r < R && !found[i]; r++)
            for (c = 0; c < C && !found[i]; c++)
                found[i] = trace_b(g, R, C, r, c,
                                   words[i], 0);
        k += found[i];
    }
    return k;
}

int main(void)
{
    char g[3][MAXC_B] = {"cat", "ore", "dgs"};
    const char *words[] = {"cat", "car", "core", "cod", "dog",
                           "rat", "ace", "cats", "rest"};
    int found[9], i, k;

    k = find_words_brute(g, 3, 3, words, 9, found);
    printf("%d words found:", k);
    for (i = 0; i < 9; i++)
        if (found[i])
            printf(" %s", words[i]);
    printf("\n");
    return 0;
}
```

```text output-of="grid_words_brute.c"
5 words found: cat car core cod rat
```

</details>

### The key observation {#lc212-idea}

Put all the words into one trie, then walk the grid once. From every cell we start a depth-first walk that carries a pointer to a trie node. The node stands for the letters on the current path. Stepping onto a cell means following that cell's letter from the current node. If the node has no child for that letter, no word of the whole list continues this way, so the walk returns at once. This is where the time is saved: the trie prunes every dead path for all the words together. A search of the grid for each of $W$ words turns into one search of the grid, guided by the $W$ words.

Two more details complete the idea. When the walk reaches a node that marks the end of a word, that word is in the grid. We record it and clear the mark, so that the same word is reported only once, even if the grid contains it in several places. And the cells on the current path hold `#`, as in the brute force, and are restored when the walk steps back.

For the interviewer, the sentence to say is: one trie of all the words, one depth-first walk from every cell carrying the trie node, and stop as soon as the trie has no child for the letter.

<Quiz id="q1" />

### The solution in C {#lc212-code}

The trie differs from the one in [Tries](/tries) in one small way. A node stores `wid`, the position of the word in the list that ends there, or $-1$ when no word ends there. An index serves the same purpose as the end flag and also tells us which word to report. `insert` is the usual insert with `cur->wid = id` as its last step, and the full program below contains it together with `new_node` and `free_trie`.

The function `walk` carries the idea. Its parameter `t` is the trie node of the letters on the path so far, and `(r, c)` is the cell to step onto.

```c id="lc212-core"
static void walk(char g[][MAXC], int R, int C,
                 int r, int c, struct trie *t,
                 int found[])
{
    struct trie *nx;
    char ch;

    if (r < 0 || r >= R || c < 0 || c >= C)
        return;
    ch = g[r][c];
    if (ch == '#')          /* already on the path */
        return;
    nx = t->child[ch - 'a'];
    if (nx == NULL)             /* no word goes on */
        return;
    if (nx->wid >= 0) {
        found[nx->wid] = 1;
        nx->wid = -1;       /* report it once */
    }
    g[r][c] = '#';              /* on the path now */
    walk(g, R, C, r - 1, c, nx, found);
    walk(g, R, C, r + 1, c, nx, found);
    walk(g, R, C, r, c - 1, nx, found);
    walk(g, R, C, r, c + 1, nx, found);
    g[r][c] = ch;               /* step back */
}
```

The first lines are the guards. A cell outside the grid or marked `#` ends the walk. Next comes the step in the trie: `t->child[ch - 'a']` is the node for the path extended by this cell's letter, and a null pointer ends the walk because no word continues. The bounds test comes before `g[r][c]` is read, since reading a cell outside the grid is undefined. If the new node ends a word, the walk sets `found` for that word and writes $-1$ into `wid`, so the word is reported once. Then the cell is marked, the four neighbours are tried in the order up, down, left, right, and the original letter is put back. The restoring line matters: without it, a cell used by one path would stay blocked for every later path and start.

The driver builds the trie from the list and starts a walk at every cell. It also frees the trie and counts the words found.

```c id="lc212-core2"
/* found[i] = 1 if words[i] can be traced in the grid
   along side neighbours, each cell once per word.
   Returns how many words were found. */
int find_words(char g[][MAXC], int R, int C,
               const char *words[], int nw,
               int found[])
{
    struct trie *root = new_node();
    int i, r, c, k = 0;

    for (i = 0; i < nw; i++) {
        insert(root, words[i], i);
        found[i] = 0;
    }
    for (r = 0; r < R; r++)
        for (c = 0; c < C; c++)
            walk(g, R, C, r, c, root, found);
    free_trie(root);
    for (i = 0; i < nw; i++)
        k += found[i];
    return k;
}
```

The two blocks above are the solution logic. The trie helpers and `main` are in the Full program box.

<details><summary>Full program</summary>

```c title="grid_words.c"
#include <stdio.h>
#include <stdlib.h>

#define ALPHA 26
#define MAXC 8     /* grid columns at most */

struct trie {
    struct trie *child[ALPHA];
    int wid;   /* word ending here, or -1 */
};

static struct trie *new_node(void)
{
    struct trie *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->child[c] = NULL;
    t->wid = -1;
    return t;
}

/* add word number id to the trie */
static void insert(struct trie *root, const char *w,
                   int id)
{
    struct trie *cur = root;
    int i, c;

    for (i = 0; w[i] != '\0'; i++) {
        c = w[i] - 'a';
        if (cur->child[c] == NULL)
            cur->child[c] = new_node();
        cur = cur->child[c];
    }
    cur->wid = id;
}

static void free_trie(struct trie *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        free_trie(t->child[c]);
    free(t);
}

/* t = the trie node of the letters on the path so
   far. Step onto cell (r, c): follow its letter in
   the trie; stop as soon as no word continues. */
static void walk(char g[][MAXC], int R, int C,
                 int r, int c, struct trie *t,
                 int found[])
{
    struct trie *nx;
    char ch;

    if (r < 0 || r >= R || c < 0 || c >= C)
        return;
    ch = g[r][c];
    if (ch == '#')          /* already on the path */
        return;
    nx = t->child[ch - 'a'];
    if (nx == NULL)             /* no word goes on */
        return;
    if (nx->wid >= 0) {
        found[nx->wid] = 1;
        nx->wid = -1;       /* report it once */
    }
    g[r][c] = '#';              /* on the path now */
    walk(g, R, C, r - 1, c, nx, found);
    walk(g, R, C, r + 1, c, nx, found);
    walk(g, R, C, r, c - 1, nx, found);
    walk(g, R, C, r, c + 1, nx, found);
    g[r][c] = ch;               /* step back */
}

/* found[i] = 1 if words[i] can be traced in the grid
   along side neighbours, each cell once per word.
   Returns how many words were found. */
int find_words(char g[][MAXC], int R, int C,
               const char *words[], int nw,
               int found[])
{
    struct trie *root = new_node();
    int i, r, c, k = 0;

    for (i = 0; i < nw; i++) {
        insert(root, words[i], i);
        found[i] = 0;
    }
    for (r = 0; r < R; r++)
        for (c = 0; c < C; c++)
            walk(g, R, C, r, c, root, found);
    free_trie(root);
    for (i = 0; i < nw; i++)
        k += found[i];
    return k;
}

int main(void)
{
    char g[3][MAXC] = {"cat", "ore", "dgs"};
    const char *words[] = {"cat", "car", "core", "cod", "dog",
                           "rat", "ace", "cats", "rest"};
    int found[9], i, k;

    k = find_words(g, 3, 3, words, 9, found);
    printf("%d words found:", k);
    for (i = 0; i < 9; i++)
        if (found[i])
            printf(" %s", words[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc212-out" output-of="grid_words.c"
5 words found: cat car core cod rat
```

<SeeLink src="verify/see/grid_words.c" output="lc212-out" label="Step through this in See" />

### Trace on our example {#lc212-trace}

The trace is long, so it is shown in a box below, and the text follows its main points. It prints one line for each decision, indented by the depth of the walk.

The trie is built first from the nine words. Then the walk starts at the cell in row 0, column 0, the letter c, and the path is `c`. Its first neighbour, above the grid, is outside. The next, below, is the o in row 1, and the path `co` is in the trie. From there the walk tries the neighbour above, which is the starting c, and it is already on the path. Below is the d, the path becomes `cod`, and the trace prints `FOUND word 3: cod`. The word list is numbered from 0, so `cod` is word 3. From that d, the only unused neighbour is g, and the path `codg` is not a prefix of any word, so the walk stops there. This is the pruning at work: the walk never looks at what could follow `codg`.

After `cod` the walk steps back to `co`, and the move to the right reaches the r, giving `cor`. Its neighbours a and g give `cora` and `corg`, which stop at once. The neighbour on the right is e, and the path `core` is in the trie, so `core` is found. Then the walk steps back out to `c`, and the c's right neighbour is the a, giving `ca`. From the a the walk goes down to r and finds `car`, then right to t and finds `cat`. Each found word clears its `wid`, so a second visit to the same node would report nothing.

The start at the c is finished and has found four words. The starts at a, t, o, e, g and s add nothing, mostly because the trie has no word beginning with that letter. The start at the a reaches `ac`, which is the beginning of `ace`, but the o below the c gives `aco`, and `ace` is never completed because no e is beside the c. The start at the r reaches `ra` and then `rat`, which is the fifth word found. The same start reaches `re` and then `res`, the beginning of `rest`, but no t is beside the s, so `rest` is never completed. The start at the d reaches `do`, and then neither `doc` nor `dor` is a prefix, and the g is not beside the o, so `dog` is not found either. The run ends with five words found, the same five as the brute force.

<details><summary>Trace of the run</summary>

```text id="lc212-trace" output-of="grid_words_trace.c"
trie built from 9 words
start at (0,0) c
(0,0) c: path "c" is in the trie
  (-1,0) outside the grid
  (1,0) o: path "co" is in the trie
    (0,0) already on the path
    (2,0) d: path "cod" is in the trie
      FOUND word 3: cod
      (1,0) already on the path
      (3,0) outside the grid
      (2,-1) outside the grid
      (2,1) g: no word starts with "codg", stop
    back from (2,0), path "co"
    (1,-1) outside the grid
    (1,1) r: path "cor" is in the trie
      (0,1) a: no word starts with "cora", stop
      (2,1) g: no word starts with "corg", stop
      (1,0) already on the path
      (1,2) e: path "core" is in the trie
        FOUND word 2: core
        (0,2) t: no word starts with "coret", stop
        (2,2) s: no word starts with "cores", stop
        (1,1) already on the path
        (1,3) outside the grid
      back from (1,2), path "cor"
    back from (1,1), path "co"
  back from (1,0), path "c"
  (0,-1) outside the grid
  (0,1) a: path "ca" is in the trie
    (-1,1) outside the grid
    (1,1) r: path "car" is in the trie
      FOUND word 1: car
      (0,1) already on the path
      (2,1) g: no word starts with "carg", stop
      (1,0) o: no word starts with "caro", stop
      (1,2) e: no word starts with "care", stop
    back from (1,1), path "ca"
    (0,0) already on the path
    (0,2) t: path "cat" is in the trie
      FOUND word 0: cat
      (-1,2) outside the grid
      (1,2) e: no word starts with "cate", stop
      (0,1) already on the path
      (0,3) outside the grid
    back from (0,2), path "ca"
  back from (0,1), path "c"
back from (0,0), path ""
start at (0,1) a
(0,1) a: path "a" is in the trie
  (-1,1) outside the grid
  (1,1) r: no word starts with "ar", stop
  (0,0) c: path "ac" is in the trie
    (-1,0) outside the grid
    (1,0) o: no word starts with "aco", stop
    (0,-1) outside the grid
    (0,1) already on the path
  back from (0,0), path "a"
  (0,2) t: no word starts with "at", stop
back from (0,1), path ""
start at (0,2) t
(0,2) t: no word starts with "t", stop
start at (1,0) o
(1,0) o: no word starts with "o", stop
start at (1,1) r
(1,1) r: path "r" is in the trie
  (0,1) a: path "ra" is in the trie
    (-1,1) outside the grid
    (1,1) already on the path
    (0,0) c: no word starts with "rac", stop
    (0,2) t: path "rat" is in the trie
      FOUND word 5: rat
      (-1,2) outside the grid
      (1,2) e: no word starts with "rate", stop
      (0,1) already on the path
      (0,3) outside the grid
    back from (0,2), path "ra"
  back from (0,1), path "r"
  (2,1) g: no word starts with "rg", stop
  (1,0) o: no word starts with "ro", stop
  (1,2) e: path "re" is in the trie
    (0,2) t: no word starts with "ret", stop
    (2,2) s: path "res" is in the trie
      (1,2) already on the path
      (3,2) outside the grid
      (2,1) g: no word starts with "resg", stop
      (2,3) outside the grid
    back from (2,2), path "re"
    (1,1) already on the path
    (1,3) outside the grid
  back from (1,2), path "r"
back from (1,1), path ""
start at (1,2) e
(1,2) e: no word starts with "e", stop
start at (2,0) d
(2,0) d: path "d" is in the trie
  (1,0) o: path "do" is in the trie
    (0,0) c: no word starts with "doc", stop
    (2,0) already on the path
    (1,-1) outside the grid
    (1,1) r: no word starts with "dor", stop
  back from (1,0), path "d"
  (3,0) outside the grid
  (2,-1) outside the grid
  (2,1) g: no word starts with "dg", stop
back from (2,0), path ""
start at (2,1) g
(2,1) g: no word starts with "g", stop
start at (2,2) s
(2,2) s: no word starts with "s", stop
5 words found
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc212-cost}

Let $S$ be the total number of letters in all words. Building the trie costs $O(S)$, because every letter of every word is one step of `insert`. The trie has at most $S + 1$ nodes. On a 64-bit machine a node with 26 pointers and an int takes 216 bytes after padding, so 30000 words of 10 letters can reach 300000 nodes and about 65 million bytes. Two follow-ups reduce this: delete a node when every word below it has been found, or keep the children of a node in a short list instead of an array of 26.

The walk is bounded by counting paths. A path that survives the trie spells a prefix of some word, so it has at most $L$ letters. It starts at one of $R \cdot C$ cells, has at most 4 choices for its first move and at most 3 for each later move. The worst case is therefore $O(R \cdot C \cdot 3^L)$ for the whole list, with no factor $W$. For a 12 by 12 grid and $L = 10$ this is $144 \cdot 3^{10}$, about 8.5 million steps, which the brute force multiplies by the number of words. In practice the trie cuts nearly every path after two or three letters: in the trace above, every dead end appears at the first cell that no word can use, so no path is followed further than the stored words allow. The walk needs one stack frame per letter, so its extra space is $O(L)$ besides the trie.

The edge cases follow from the code. With an empty word list, the trie is just the root and every walk stops at the first letter, so nothing is found. A word whose first letter is not in the grid is never reached. With a one-cell grid holding a, the word `a` is found and `aa` is not, because the cell cannot be used twice. With a grid of two cells holding a and b, the words `ab`, `ba` and `b` are found, and `aba` is not, since it would use the a again. When all cells are the same letter, as in a grid of two rows and three columns full of a, a word of 6 letters is found by a snake through all cells and a word of 7 letters is not. A word that is a prefix of another, such as `cat` and `cats`, is found correctly because the end test happens as soon as the node is reached, before the walk continues. If the list could contain the same word twice, deduplicate it first, because the second copy would never be reported once the first one has cleared the mark.

> [!NOTE] Interview corner
> **What to say aloud.** I put all the words into one trie and walk the grid once, starting a depth-first walk from every cell and carrying the trie node. If the node has no child for the cell's letter, no word continues that way, so I stop. A word index at a node reports the word, and I clear it so that the word is reported once. Cells on the path are marked and restored on the way back. The worst case is $O(R \cdot C \cdot 3^L)$ for the whole list, and the trie prunes nearly everything.
>
> **Usual follow-ups.** The memory for 30000 words is 26 pointers per node, which can be reduced by pruning nodes whose words are all found, or by storing children in a list. Duplicate words are removed first, or a count is kept at the node. A hash set of all prefixes also works, but it stores every prefix of every word and has to hash each step, while the trie gives the next node in one array lookup. If diagonal moves are allowed, there are 8 neighbours and the same code applies. To return the path of each word, keep the cells on a stack and copy it when a word is found.
>
> **Classic mistakes.** Searching the grid once per word is the brute force. Forgetting to restore a cell after the walk corrupts later searches, and the caller's grid is left changed. Reporting a word every time its node is reached prints `cat` more than once, so the mark is cleared. Checking for the end of a word only when the walk cannot continue misses words that are prefixes of other words, such as `cat` and `cats`. Testing the bounds after reading `g[r][c]` reads outside the array.

<Quiz id="q3" />

## One trie, one walk {#one-trie}

The grid problem has a shape that returns in other places. When many words are tested against one search space, the words are put into a shared structure, and the search runs once with a pointer into that structure. The trie supplies the pruning, since a missing child ends a branch for all words at once, and the usual backtracking supplies the marks that keep a path from reusing a cell.

As an exercise, change the program to allow diagonal moves, so that `dog` is found in our example. Only the list of neighbours changes, from 4 to 8 calls, and the cost bound becomes $O(R \cdot C \cdot 7^L)$. Then try the second follow-up from the interview box and prune a trie node when every word below it has been found.

<Quiz id="q4" />
