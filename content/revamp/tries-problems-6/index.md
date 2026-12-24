---
title: "Tries, Round 2, 6: Autocomplete System"
slug: "tries-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "A search box that suggests the three most searched completions after every typed character and learns from each finished sentence, built on a trie with a counter at the end of each sentence and a cursor that moves one step per keystroke."
tags: [data-structures, algorithms, interview-problems, tries, c]
series: "Data Structures and Algorithms"
series_order: 281
teaches: [lc642-design-search-autocomplete-system]
mentions: [trie-insert-search, prefix-search-autocomplete]
prerequisites: [tries, tries-problems-5]
merged_from: []
---

A trie stores each word as a path of letters, so every word that starts with a given prefix lives in the subtree below the node that the prefix reaches (see [listing the words with a prefix](/tries#prefix)). Reading the children of a node in alphabetical order lists that subtree in alphabetical order, and [inserting a word](/tries#insert) only walks down the path and creates the missing nodes. The [previous chapter](/tries-problems-5) used this shape for a tree of folders. This chapter uses it for a search box that offers completions while the user types and learns from every sentence that is finished.

There is one problem, a design problem: a box that keeps a history of searched sentences with their counts, shows the best three completions after each typed character, and adds each finished sentence to the history.

## Completions by search count {#lc642}

Practise it on LeetCode: 642. Design Search Autocomplete System.

A search box keeps a history: sentences that people searched before, each with a count of how many times it was searched. A sentence consists of lowercase letters and spaces. The user types one character at a time. After each character the box shows at most three sentences from the history that start with everything typed so far in the current sentence. We call these sentences the completions. The completion with the largest count comes first, and when two completions have the same count the one that comes first in alphabetical order comes first, where a space counts as smaller than every letter. The character `#` ends the sentence. The typed sentence then goes into the history, with its count raised by 1 if it is already there and set to 1 if it is new, the typed text is cleared, and nothing is shown.

In C the box is a `struct box` with an initialising function that takes the history and a function `box_input` that takes one character and returns the completions with their counts.

Our example history is "coffee" with count 5, "chai latte" with count 4, "chai" with count 3, "chana masala" with count 2 and "cheese toast" with count 2. The user types `c`, `h`, `a`, `i`, `#`, then `c`, `h`, `#`. After the first `c`, all five sentences match and the three best are "coffee" 5, "chai latte" 4 and "chai" 3. After `ch`, "coffee" drops out, and "chana masala" and "cheese toast" both have count 2. The tie goes to "chana masala" because `a` comes before `e`, so "cheese toast" is left out. After the first `#` the sentence "chai" is searched once more, its count becomes 4 and it ties with "chai latte". Which of the two comes first when the user types `c` again? The output in the solution section shows the answer, and the trace explains it.

### Brute force {#lc642-brute}

Keep the history as a plain list of sentence and count pairs. On every keystroke, append the character to the typed text, scan the whole list and copy the sentences that start with the typed text, sort the copies by count (largest first) and then alphabetically, and keep the first three. On `#`, search the list for the typed sentence and add 1 to its count, or append it with count 1.

Let $n$ be the number of sentences in the history and $L$ the length of the longest one. The scan compares up to $L$ characters for each of the $n$ sentences, so it costs $\Theta(nL)$. Sorting the $m$ matches costs $m \log m$ comparisons of up to $L$ characters each. Every keystroke repeats all of this from the beginning: the whole history is read again and the whole typed prefix is compared again, although the previous keystroke only added one letter. The list also grows as the box learns, so each keystroke becomes slower over time. The program is in the box below.

<details><summary>Brute force program</summary>

```c title="autocomplete_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXS 64     /* sentence length limit */
#define TOP 3       /* completions per keystroke */
#define MAXH 4096   /* room for the history */

struct entry {
    char s[MAXS];
    int count;
};

/* the search box kept as a plain list */
struct list_box {
    struct entry *hist;
    int n;
    char typed[MAXS];
    int len;
};

/* more searches first, then a to z */
static int rank_cmp(const void *x, const void *y)
{
    const struct entry *u = (const struct entry *)x;
    const struct entry *v = (const struct entry *)y;

    if (u->count != v->count)
        return v->count - u->count;
    return strcmp(u->s, v->s);
}

/* find s in the list, or -1 */
static int find(const struct list_box *b,
                const char *s)
{
    int i;

    for (i = 0; i < b->n; i++)
        if (strcmp(b->hist[i].s, s) == 0)
            return i;
    return -1;
}

static void list_add(struct list_box *b,
                     const char *s, int times)
{
    int i = find(b, s);

    if (i < 0) {
        if (b->n == MAXH)
            exit(1);
        i = b->n++;
        strcpy(b->hist[i].s, s);
        b->hist[i].count = 0;
    }
    b->hist[i].count += times;
}

void list_init(struct list_box *b,
               const char *sent[], const int times[],
               int n)
{
    int i;

    b->hist = malloc(sizeof(struct entry) * MAXH);
    if (b->hist == NULL)
        exit(1);
    b->n = 0;
    b->len = 0;
    for (i = 0; i < n; i++)
        list_add(b, sent[i], times[i]);
}

void list_free(struct list_box *b)
{
    free(b->hist);
    b->hist = NULL;
}

/* scan every sentence, keep the ones that start
   with the typed text, sort them, take TOP */
int list_input(struct list_box *b, char ch,
               char out[][MAXS], int cnt[])
{
    static struct entry found[MAXH];
    int i, m = 0;

    if (ch == '#') {
        if (b->len > 0) {
            b->typed[b->len] = '\0';
            list_add(b, b->typed, 1);
        }
        b->len = 0;
        return 0;
    }
    if (b->len < MAXS - 1)
        b->typed[b->len++] = ch;
    for (i = 0; i < b->n; i++)
        if (strncmp(b->hist[i].s, b->typed,
                    (size_t)b->len) == 0)
            found[m++] = b->hist[i];
    qsort(found, (size_t)m, sizeof found[0],
          rank_cmp);
    if (m > TOP)
        m = TOP;
    for (i = 0; i < m; i++) {
        strcpy(out[i], found[i].s);
        cnt[i] = found[i].count;
    }
    return m;
}

int main(void)
{
    const char *hist[] = { "coffee", "chai latte",
                           "chai", "chana masala",
                           "cheese toast" };
    const int times[] = { 5, 4, 3, 2, 2 };
    const char *stream = "chai#ch#";
    struct list_box b;
    char out[TOP][MAXS];
    int cnt[TOP], i, j, k;

    list_init(&b, hist, times, 5);
    for (i = 0; stream[i] != '\0'; i++) {
        k = list_input(&b, stream[i], out, cnt);
        printf("%c:", stream[i]);
        if (stream[i] == '#')
            printf(" (sentence saved)");
        else if (k == 0)
            printf(" (nothing)");
        for (j = 0; j < k; j++)
            printf("%s \"%s\" %d", j ? "," : "",
                   out[j], cnt[j]);
        printf("\n");
    }
    list_free(&b);
    return 0;
}
```

```text output-of="autocomplete_brute.c"
c: "coffee" 5, "chai latte" 4, "chai" 3
h: "chai latte" 4, "chai" 3, "chana masala" 2
a: "chai latte" 4, "chai" 3, "chana masala" 2
i: "chai latte" 4, "chai" 3
#: (sentence saved)
c: "coffee" 5, "chai" 4, "chai latte" 4
h: "chai" 4, "chai latte" 4, "chana masala" 2
#: (sentence saved)
```

</details>

<Quiz id="q1" />

### The key observation {#lc642-idea}

Every sentence that starts with the typed text lives in the subtree below the node of the typed text. So the history becomes a trie in which each node has a count: the count at a node is the number of searches of the sentence that ends there, and a count of 0 means that no sentence ends at that node. A node has 27 child slots, one for each letter and one for the space.

The second part of the idea is a cursor. The box keeps a pointer `cur` to the node of the typed text. A new character moves the cursor one step down, from the node of "c" to the node of "ch", and the prefix is never walked again from the root. The completions are the sentences in the subtree below the cursor, and the box keeps the best three of them while visiting that subtree.

Two details make the design complete. When the cursor falls off the trie, because no sentence in the history continues with the typed letter, every later keystroke of the same sentence has no completion. The letters must still be appended to the typed text, because `#` has to save exactly what was typed. On `#`, the typed sentence is walked from the root, missing nodes are created and the count at its end grows by 1. The cursor returns to the root. In this way the trie learns from every search, including sentences it has never seen.

<Quiz id="q2" />

### The solution in C {#lc642-code}

The full program holds the node, the box, the helper that adds a sentence, the ranking function `before`, the function `offer` that keeps the best three sorted, and the recursive function `collect` that visits a subtree. The part that carries the idea is `box_input`, which is shown here in two pieces. Its first piece handles the end of a sentence.

```c id="lc642-core"
/* one typed character; the completions go to out
   with their counts in cnt; returns how many */
int box_input(struct box *b, char ch,
              char out[][MAXS], int cnt[])
{
    char buf[MAXS];
    int k = 0;

    if (ch == '#') {
        if (b->len > 0) {
            b->typed[b->len] = '\0';
            history_add(b->root, b->typed, 1);
        }
        b->len = 0;
        b->cur = b->root;
        return 0;
    }
```

The second piece appends the character to the typed text, moves the cursor one step, stops when the cursor is null, and otherwise collects the best three sentences below the cursor. The `slot` function maps a letter to 0 to 25 and the space to 26, `collect` visits the subtree in alphabetical order, and `buf` holds the letters of the path so that each sentence can be rebuilt as the visit goes down.

```c id="lc642-core2"
    if (b->len < MAXS - 1)
        b->typed[b->len++] = ch;
    if (b->cur != NULL)
        b->cur = b->cur->next[slot(ch)];
    if (b->cur == NULL)
        return 0;
    memcpy(buf, b->typed, (size_t)b->len);
    collect(b->cur, buf, b->len, out, cnt, &k);
    return k;
}
```

<details><summary>Full program</summary>

```c title="autocomplete.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ALPHA 27    /* 'a' to 'z', then the space */
#define MAXS 64     /* sentence length limit */
#define TOP 3       /* completions per keystroke */

struct node {
    struct node *next[ALPHA];
    int count;      /* 0: no sentence ends here */
};

/* the search box: the history and what is typed */
struct box {
    struct node *root;
    struct node *cur;   /* node of the typed text */
    char typed[MAXS];
    int len;
};

static int slot(char ch)
{
    return ch == ' ' ? 26 : ch - 'a';
}

static char letter(int c)
{
    return c == 26 ? ' ' : (char)('a' + c);
}

static struct node *node_new(void)
{
    struct node *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->next[c] = NULL;
    t->count = 0;
    return t;
}

static void trie_free(struct node *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        trie_free(t->next[c]);
    free(t);
}

/* the sentence s was searched times more */
static void history_add(struct node *root,
                        const char *s, int times)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; s[i] != '\0'; i++) {
        c = slot(s[i]);
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    cur->count += times;
}

/* 1 if (cnt, s) ranks before (cnt2, s2):
   more searches first, then a to z */
static int before(int cnt, const char *s,
                  int cnt2, const char *s2)
{
    if (cnt != cnt2)
        return cnt > cnt2;
    return strcmp(s, s2) < 0;
}

/* offer one sentence to the sorted list of TOP */
static void offer(const char *s, int cnt,
                  char top[][MAXS], int tc[], int *k)
{
    int p = *k;

    if (p == TOP) {
        p--;
        if (!before(cnt, s, tc[p], top[p]))
            return;
    } else
        (*k)++;
    while (p > 0
        && before(cnt, s, tc[p - 1], top[p - 1])) {
        strcpy(top[p], top[p - 1]);
        tc[p] = tc[p - 1];
        p--;
    }
    strcpy(top[p], s);
    tc[p] = cnt;
}

/* offer every sentence below t; buf[0..depth-1]
   holds the letters of the path */
static void collect(const struct node *t, char *buf,
                    int depth, char top[][MAXS],
                    int tc[], int *k)
{
    int c;

    if (t->count > 0) {
        buf[depth] = '\0';
        offer(buf, t->count, top, tc, k);
    }
    for (c = 0; c < ALPHA; c++)
        if (t->next[c] != NULL) {
            buf[depth] = letter(c);
            collect(t->next[c], buf, depth + 1,
                    top, tc, k);
        }
}

/* the history: n sentences with their counts */
void box_init(struct box *b, const char *sent[],
              const int times[], int n)
{
    int i;

    b->root = node_new();
    for (i = 0; i < n; i++)
        history_add(b->root, sent[i], times[i]);
    b->cur = b->root;
    b->len = 0;
}

void box_free(struct box *b)
{
    trie_free(b->root);
    b->root = b->cur = NULL;
}

/* one typed character; the completions go to out
   with their counts in cnt; returns how many */
int box_input(struct box *b, char ch,
              char out[][MAXS], int cnt[])
{
    char buf[MAXS];
    int k = 0;

    if (ch == '#') {
        if (b->len > 0) {
            b->typed[b->len] = '\0';
            history_add(b->root, b->typed, 1);
        }
        b->len = 0;
        b->cur = b->root;
        return 0;
    }
    if (b->len < MAXS - 1)
        b->typed[b->len++] = ch;
    if (b->cur != NULL)
        b->cur = b->cur->next[slot(ch)];
    if (b->cur == NULL)
        return 0;
    memcpy(buf, b->typed, (size_t)b->len);
    collect(b->cur, buf, b->len, out, cnt, &k);
    return k;
}

int main(void)
{
    const char *hist[] = { "coffee", "chai latte",
                           "chai", "chana masala",
                           "cheese toast" };
    const int times[] = { 5, 4, 3, 2, 2 };
    const char *stream = "chai#ch#";
    struct box b;
    char out[TOP][MAXS];
    int cnt[TOP], i, j, k;

    box_init(&b, hist, times, 5);
    for (i = 0; stream[i] != '\0'; i++) {
        k = box_input(&b, stream[i], out, cnt);
        printf("%c:", stream[i]);
        if (stream[i] == '#')
            printf(" (sentence saved)");
        else if (k == 0)
            printf(" (nothing)");
        for (j = 0; j < k; j++)
            printf("%s \"%s\" %d", j ? "," : "",
                   out[j], cnt[j]);
        printf("\n");
    }
    box_free(&b);
    return 0;
}
```

</details>

```text id="lc642-out" output-of="autocomplete.c"
c: "coffee" 5, "chai latte" 4, "chai" 3
h: "chai latte" 4, "chai" 3, "chana masala" 2
a: "chai latte" 4, "chai" 3, "chana masala" 2
i: "chai latte" 4, "chai" 3
#: (sentence saved)
c: "coffee" 5, "chai" 4, "chai latte" 4
h: "chai" 4, "chai latte" 4, "chana masala" 2
#: (sentence saved)
```

<SeeLink src="verify/see/autocomplete.c" output="lc642-out" label="Step through this in See" />

### Trace on our example {#lc642-trace}

The trace first inserts the five history sentences. Each insertion walks down from the root and creates a node for every letter that is missing. "coffee" creates 6 nodes, numbered 1 to 6. "chai latte" shares the node of `c` (node number 1) and creates 9 new nodes, 7 to 15, starting with the node of `h`. "chai" shares all its four nodes with "chai latte", so it creates nothing and only sets the count at node number 9 to 3. "chana masala" shares `cha` and creates 9 nodes, 16 to 24, and "cheese toast" shares `ch` and creates 10 nodes, 25 to 34. With the root, node number 0, the trie has 35 nodes for sentences with 44 letters altogether, because common prefixes are stored once.

Typing `c` moves the cursor from the root to node number 1. The collection visits all 34 nodes below it in alphabetical order of the letters, so the branch `ch...` comes before `co...`. Only nodes with a nonzero count offer a sentence. The first offers are "chai" 3, then "chai latte" 4, which goes in front of it, then "chana masala" 2 at the end. The offer "cheese toast" 2 loses the tie against "chana masala" and is dropped. The last offer, "coffee" 5, goes to the front and pushes "chana masala" out of the three places. The result is "coffee" 5, "chai latte" 4, "chai" 3.

Typing `h` moves the cursor from node number 1 to node number 7 in one step. The branch `co...` is now outside the subtree, so 28 nodes are visited and the result is "chai latte" 4, "chai" 3, "chana masala" 2. Typing `a` leaves out the branch of "cheese toast" and visits 17 nodes, with the same three completions. Typing `i` moves to node number 9, visits 7 nodes and finds only two sentences, so only two completions are shown.

The `#` adds "chai" with 1 to the count at node number 9, which becomes 4, and moves the cursor to the root. When `c` is typed again, "chai" offers 4 first, and then "chai latte" offers 4. The two counts are equal, so `before` compares the strings. The string "chai" is a prefix of "chai latte", and the end of a string compares smaller than any character, so "chai" comes first. After `ch` the box shows "chai" 4, "chai latte" 4 and "chana masala" 2. The final `#` saves "ch" as a new sentence: the walk finds the existing nodes 1 and 7, and the count at node number 7 goes from 0 to 1. The sentence "ch" is now a completion of every later "c" and "ch".

<details><summary>Trace of the run</summary>

```text id="lc642-trace" output-of="autocomplete_trace.c"
add "coffee" 5: c new node 1, o new node 2, f new node 3, f new node 4, e new node 5, e new node 6, count of node 6: 0 -> 5
add "chai latte" 4: c node 1, h new node 7, a new node 8, i new node 9, _ new node 10, l new node 11, a new node 12, t new node 13, t new node 14, e new node 15, count of node 15: 0 -> 4
add "chai" 3: c node 1, h node 7, a node 8, i node 9, count of node 9: 0 -> 3
add "chana masala" 2: c node 1, h node 7, a node 8, n new node 16, a new node 17, _ new node 18, m new node 19, a new node 20, s new node 21, a new node 22, l new node 23, a new node 24, count of node 24: 0 -> 2
add "cheese toast" 2: c node 1, h node 7, e new node 25, e new node 26, s new node 27, e new node 28, _ new node 29, t new node 30, o new node 31, a new node 32, s new node 33, t new node 34, count of node 34: 0 -> 2
nodes made 35
typed 'c': typed so far "c", cur node 0 -> node 1
  collect below node 1:
    visit node 1 ("c") count 0
    visit node 7 ("ch") count 0
    visit node 8 ("cha") count 0
    visit node 9 ("chai") count 3
    offer "chai" 3 -> top ["chai" 3]
    visit node 10 ("chai ") count 0
    visit node 11 ("chai l") count 0
    visit node 12 ("chai la") count 0
    visit node 13 ("chai lat") count 0
    visit node 14 ("chai latt") count 0
    visit node 15 ("chai latte") count 4
    offer "chai latte" 4 -> top ["chai latte" 4, "chai" 3]
    visit node 16 ("chan") count 0
    visit node 17 ("chana") count 0
    visit node 18 ("chana ") count 0
    visit node 19 ("chana m") count 0
    visit node 20 ("chana ma") count 0
    visit node 21 ("chana mas") count 0
    visit node 22 ("chana masa") count 0
    visit node 23 ("chana masal") count 0
    visit node 24 ("chana masala") count 2
    offer "chana masala" 2 -> top ["chai latte" 4, "chai" 3, "chana masala" 2]
    visit node 25 ("che") count 0
    visit node 26 ("chee") count 0
    visit node 27 ("chees") count 0
    visit node 28 ("cheese") count 0
    visit node 29 ("cheese ") count 0
    visit node 30 ("cheese t") count 0
    visit node 31 ("cheese to") count 0
    visit node 32 ("cheese toa") count 0
    visit node 33 ("cheese toas") count 0
    visit node 34 ("cheese toast") count 2
    offer "cheese toast" 2 -> not better than "chana masala" 2, dropped
    visit node 2 ("co") count 0
    visit node 3 ("cof") count 0
    visit node 4 ("coff") count 0
    visit node 5 ("coffe") count 0
    visit node 6 ("coffee") count 5
    offer "coffee" 5 -> top ["coffee" 5, "chai latte" 4, "chai" 3]
  3 completions
c: "coffee" 5, "chai latte" 4, "chai" 3
typed 'h': typed so far "ch", cur node 1 -> node 7
  collect below node 7:
    visit node 7 ("ch") count 0
    visit node 8 ("cha") count 0
    visit node 9 ("chai") count 3
    offer "chai" 3 -> top ["chai" 3]
    visit node 10 ("chai ") count 0
    visit node 11 ("chai l") count 0
    visit node 12 ("chai la") count 0
    visit node 13 ("chai lat") count 0
    visit node 14 ("chai latt") count 0
    visit node 15 ("chai latte") count 4
    offer "chai latte" 4 -> top ["chai latte" 4, "chai" 3]
    visit node 16 ("chan") count 0
    visit node 17 ("chana") count 0
    visit node 18 ("chana ") count 0
    visit node 19 ("chana m") count 0
    visit node 20 ("chana ma") count 0
    visit node 21 ("chana mas") count 0
    visit node 22 ("chana masa") count 0
    visit node 23 ("chana masal") count 0
    visit node 24 ("chana masala") count 2
    offer "chana masala" 2 -> top ["chai latte" 4, "chai" 3, "chana masala" 2]
    visit node 25 ("che") count 0
    visit node 26 ("chee") count 0
    visit node 27 ("chees") count 0
    visit node 28 ("cheese") count 0
    visit node 29 ("cheese ") count 0
    visit node 30 ("cheese t") count 0
    visit node 31 ("cheese to") count 0
    visit node 32 ("cheese toa") count 0
    visit node 33 ("cheese toas") count 0
    visit node 34 ("cheese toast") count 2
    offer "cheese toast" 2 -> not better than "chana masala" 2, dropped
  3 completions
h: "chai latte" 4, "chai" 3, "chana masala" 2
typed 'a': typed so far "cha", cur node 7 -> node 8
  collect below node 8:
    visit node 8 ("cha") count 0
    visit node 9 ("chai") count 3
    offer "chai" 3 -> top ["chai" 3]
    visit node 10 ("chai ") count 0
    visit node 11 ("chai l") count 0
    visit node 12 ("chai la") count 0
    visit node 13 ("chai lat") count 0
    visit node 14 ("chai latt") count 0
    visit node 15 ("chai latte") count 4
    offer "chai latte" 4 -> top ["chai latte" 4, "chai" 3]
    visit node 16 ("chan") count 0
    visit node 17 ("chana") count 0
    visit node 18 ("chana ") count 0
    visit node 19 ("chana m") count 0
    visit node 20 ("chana ma") count 0
    visit node 21 ("chana mas") count 0
    visit node 22 ("chana masa") count 0
    visit node 23 ("chana masal") count 0
    visit node 24 ("chana masala") count 2
    offer "chana masala" 2 -> top ["chai latte" 4, "chai" 3, "chana masala" 2]
  3 completions
a: "chai latte" 4, "chai" 3, "chana masala" 2
typed 'i': typed so far "chai", cur node 8 -> node 9
  collect below node 9:
    visit node 9 ("chai") count 3
    offer "chai" 3 -> top ["chai" 3]
    visit node 10 ("chai ") count 0
    visit node 11 ("chai l") count 0
    visit node 12 ("chai la") count 0
    visit node 13 ("chai lat") count 0
    visit node 14 ("chai latt") count 0
    visit node 15 ("chai latte") count 4
    offer "chai latte" 4 -> top ["chai latte" 4, "chai" 3]
  2 completions
i: "chai latte" 4, "chai" 3
typed '#': save the typed sentence
  add "chai" 1: c node 1, h node 7, a node 8, i node 9, count of node 9: 3 -> 4
  typed cleared, cur back to the root
#: (sentence saved)
typed 'c': typed so far "c", cur node 0 -> node 1
  collect below node 1:
    visit node 1 ("c") count 0
    visit node 7 ("ch") count 0
    visit node 8 ("cha") count 0
    visit node 9 ("chai") count 4
    offer "chai" 4 -> top ["chai" 4]
    visit node 10 ("chai ") count 0
    visit node 11 ("chai l") count 0
    visit node 12 ("chai la") count 0
    visit node 13 ("chai lat") count 0
    visit node 14 ("chai latt") count 0
    visit node 15 ("chai latte") count 4
    offer "chai latte" 4 -> top ["chai" 4, "chai latte" 4]
    visit node 16 ("chan") count 0
    visit node 17 ("chana") count 0
    visit node 18 ("chana ") count 0
    visit node 19 ("chana m") count 0
    visit node 20 ("chana ma") count 0
    visit node 21 ("chana mas") count 0
    visit node 22 ("chana masa") count 0
    visit node 23 ("chana masal") count 0
    visit node 24 ("chana masala") count 2
    offer "chana masala" 2 -> top ["chai" 4, "chai latte" 4, "chana masala" 2]
    visit node 25 ("che") count 0
    visit node 26 ("chee") count 0
    visit node 27 ("chees") count 0
    visit node 28 ("cheese") count 0
    visit node 29 ("cheese ") count 0
    visit node 30 ("cheese t") count 0
    visit node 31 ("cheese to") count 0
    visit node 32 ("cheese toa") count 0
    visit node 33 ("cheese toas") count 0
    visit node 34 ("cheese toast") count 2
    offer "cheese toast" 2 -> not better than "chana masala" 2, dropped
    visit node 2 ("co") count 0
    visit node 3 ("cof") count 0
    visit node 4 ("coff") count 0
    visit node 5 ("coffe") count 0
    visit node 6 ("coffee") count 5
    offer "coffee" 5 -> top ["coffee" 5, "chai" 4, "chai latte" 4]
  3 completions
c: "coffee" 5, "chai" 4, "chai latte" 4
typed 'h': typed so far "ch", cur node 1 -> node 7
  collect below node 7:
    visit node 7 ("ch") count 0
    visit node 8 ("cha") count 0
    visit node 9 ("chai") count 4
    offer "chai" 4 -> top ["chai" 4]
    visit node 10 ("chai ") count 0
    visit node 11 ("chai l") count 0
    visit node 12 ("chai la") count 0
    visit node 13 ("chai lat") count 0
    visit node 14 ("chai latt") count 0
    visit node 15 ("chai latte") count 4
    offer "chai latte" 4 -> top ["chai" 4, "chai latte" 4]
    visit node 16 ("chan") count 0
    visit node 17 ("chana") count 0
    visit node 18 ("chana ") count 0
    visit node 19 ("chana m") count 0
    visit node 20 ("chana ma") count 0
    visit node 21 ("chana mas") count 0
    visit node 22 ("chana masa") count 0
    visit node 23 ("chana masal") count 0
    visit node 24 ("chana masala") count 2
    offer "chana masala" 2 -> top ["chai" 4, "chai latte" 4, "chana masala" 2]
    visit node 25 ("che") count 0
    visit node 26 ("chee") count 0
    visit node 27 ("chees") count 0
    visit node 28 ("cheese") count 0
    visit node 29 ("cheese ") count 0
    visit node 30 ("cheese t") count 0
    visit node 31 ("cheese to") count 0
    visit node 32 ("cheese toa") count 0
    visit node 33 ("cheese toas") count 0
    visit node 34 ("cheese toast") count 2
    offer "cheese toast" 2 -> not better than "chana masala" 2, dropped
  3 completions
h: "chai" 4, "chai latte" 4, "chana masala" 2
typed '#': save the typed sentence
  add "ch" 1: c node 1, h node 7, count of node 7: 0 -> 1
  typed cleared, cur back to the root
#: (sentence saved)
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc642-cost}

Let $L$ be the longest sentence length. One keystroke does the following. Moving the cursor is one pointer step, and copying the typed text into the buffer costs $O(L)$. The collection then visits every node below the cursor, say $S$ nodes, and for each node that ends a sentence it calls `offer`. An offer compares the sentence with at most three others and shifts at most three entries, each step costing $O(L)$ for the string comparison or copy. If $m$ sentences end below the cursor, a keystroke costs $O(S + mL)$. Nothing is sorted, because `offer` inserts into a list that never holds more than three entries. Saving a sentence with `#` walks $L$ nodes, so it costs $O(L)$, while the brute force scans the whole list.

The cost of a keystroke depends on the subtree and not on the whole history, and the subtree shrinks as the user types. In the example the visits are 34, 28, 17 and 7 nodes for `c`, `h`, `a` and `i`. The first keystroke is the expensive one, because the subtree below a single letter can be most of the trie. For a tiny history like ours the list scan is as cheap as the trie, and the benefit shows when many sentences share prefixes and the prefix is long. The space is one node per distinct prefix, at most one node per letter of the history plus the root, and each node holds 27 pointers and a counter. The brute force stores each sentence separately but uses fewer bytes per letter. Choosing between them is a trade of memory for speed.

Edge cases. An empty history gives no completion for any keystroke, and the sentences typed with `#` fill it. A `#` typed with nothing in front of it saves nothing, which is why `box_input` tests `b->len > 0`. If the typed text matches no sentence, the cursor becomes null and stays null until the next `#`, but the letters keep being stored so that the saved sentence is complete. Typing a sentence that equals a history sentence returns that sentence among the completions, and a sentence that is a prefix of other sentences, like "chai" and "chai latte", appears together with them. Spaces inside a sentence take slot 26, so "a b" is a sentence like any other. Fewer than three completions are possible and are reported through the returned count. Sentences longer than the buffer are cut at its limit of 63 letters. Equal counts are decided by `strcmp`, which makes the order total, so a result never depends on the order of insertion.

> [!NOTE] Interview corner
> **What to say aloud.** "The list version rescans every sentence and sorts the matches on each keystroke. Every sentence that starts with the typed text lies below one trie node, so I keep a count at the end of each sentence and a cursor that moves one step per keystroke. I visit the subtree below the cursor and insert each sentence into a sorted list of three, using count first and alphabetical order second. On `#` I walk the sentence from the root and add 1. If the cursor falls off the trie I keep recording the letters but return nothing."
>
> **Usual follow-ups.** Make a keystroke constant in the size of the history by storing the current best three sentences in every node and refreshing the lists along the path when a sentence is saved. Ask what changes for uppercase letters or other characters: only `slot` and the number of child slots. Ask how to cap the memory: store children in a sorted list or a hash table per node instead of 27 pointers. Ask what happens with deletions: lower the count and prune nodes that become empty.
>
> **Classic mistakes.** Walking from the root on every keystroke instead of moving the cursor. Forgetting to keep recording letters after the cursor is null, so that the saved sentence is shortened. Breaking ties by insertion order instead of alphabetically. Saving the sentence with count 1 and overwriting an existing count instead of adding. Not resetting the cursor on `#`. Letting `offer` shift entries beyond the third place.

<Quiz id="q4" />

## How the box learns {#learns}

The search box combines two uses of one trie. The shape of the trie places all completions of a prefix in one subtree, and a cursor that moves one node per keystroke reaches that subtree without repeating work. The counts at the ends of sentences carry the ranking, and a short sorted list of three keeps the best sentences during the visit. Saving a sentence on `#` is the same insertion that built the history, so there is no separate learning step.

As a last exercise, change `TOP` to 5 and predict the output for the example before running it. Then store the best three sentences in every node and decide which nodes need to be refreshed when "chai" goes from count 3 to count 4.

<Quiz id="q5" />
