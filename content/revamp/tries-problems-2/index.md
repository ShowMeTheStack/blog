---
title: "Tries 2: Wildcard Word Search and Longest Shared Prefix Across Numbers"
slug: "tries-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "A wildcard search over a trie of letters, and the longest shared prefix between two lists of numbers, both solved with the same walk down a trie."
tags: [data-structures, algorithms, interview-problems, tries, c]
series: "Data Structures and Algorithms"
series_order: 103
teaches: [lc211-design-add-and-search-words-data-structure, lc3043-find-the-length-of-the-longest-common-prefix]
mentions: [trie-insert-search, end-of-word-flag, prefix-search-autocomplete]
prerequisites: [tries, tries-problems-1]
merged_from: []
---

A [trie](/tries#shape) stores words as paths. Every node has one child slot for each possible letter, a word is a path from the root, and an end flag marks the nodes where a stored word stops ([insertion](/tries#insert) and [search](/tries#search) in the trie chapter). Following a word costs one step per letter, and the previous chapter, [Tries 1](/tries-problems-1), used that to find the longest common prefix of several words and to build a trie with add, has and starts.

Both problems below keep that walk and change what a step means. In the first, a dot in the search pattern stands for any letter, so one step may split into several paths. In the second, the letters are the decimal digits, and the question is about prefixes of numbers.

## Dictionary with wildcard dots {#lc211}

Practise it on LeetCode: 211. Design Add and Search Words Data Structure.

The task is to build a small dictionary with two operations. `add(w)` stores a word of lowercase letters. `search(p)` receives a pattern made of lowercase letters and dots and tells whether some stored word fits it. A dot matches any single letter, every other character must match itself, and a word fits only when it has the same length as the pattern.

Our dictionary holds the words tap, top, tip and sun, and we ask seven patterns. The pattern `t.p` fits tap, `.ip` fits tip and `s..` fits sun, so all three answers are yes. The pattern `t.x` has no fitting word. The pattern `..` has two letters while every stored word has three, so the answer is no. The pattern `to` is only the beginning of top, and `t.pe` is longer than any word, so both are no as well.

### Brute force {#lc211-brute}

Keep all the words in a list. To add a word, append it. To search, compare the pattern with each stored word: skip words of a different length, then check the letters one by one, accepting a position when the pattern has a dot or the same letter. A search compares the pattern with every word, so it costs about the number of words times the length of a word. On our four words of three letters that is at most 12 letter comparisons. For 100000 words of up to 20 letters it is up to 2000000 comparisons for a single search, and a dictionary is searched many times.

<details><summary>Brute force program</summary>

```c title="wild_dict_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXN 64     /* words kept */
#define MAXL 32     /* longest word, with the zero */

struct list {
    char word[MAXN][MAXL];
    int n;
};

/* add word w: just append it */
void list_add(struct list *b, const char *w)
{
    strcpy(b->word[b->n], w);
    b->n++;
}

/* 1 if word w fits the pattern letter by letter */
static int fits(const char *w, const char *pat)
{
    int j;

    if (strlen(w) != strlen(pat))
        return 0;
    for (j = 0; pat[j] != '\0'; j++)
        if (pat[j] != '.' && pat[j] != w[j])
            return 0;
    return 1;
}

/* 1 if some word fits pat; try them all */
int list_search(const struct list *b,
                const char *pat)
{
    int i;

    for (i = 0; i < b->n; i++)
        if (fits(b->word[i], pat))
            return 1;
    return 0;
}

int main(void)
{
    const char *words[] = { "tap", "top", "tip", "sun" };
    const char *pats[] = { "t.p", ".ip", "s..", "t.x", "..",
                           "to", "t.pe" };
    struct list b;
    int i;

    b.n = 0;
    for (i = 0; i < 4; i++)
        list_add(&b, words[i]);
    for (i = 0; i < 7; i++)
        printf("search %-4s %d\n", pats[i],
               list_search(&b, pats[i]));
    return 0;
}
```

```text output-of="wild_dict_brute.c"
search t.p  1
search .ip  1
search s..  1
search t.x  0
search ..   0
search to   0
search t.pe 0
```

</details>

### The key observation {#lc211-idea}

A pattern without dots describes one path. If the pattern starts with the letter `t`, the only place a fitting word can continue is the child for `t`, so the search follows that child and drops all the other words at once. This is the ordinary trie search.

A dot describes every path at once. The word may continue with any letter, so the search has to look at every child that exists and ask the same question of each one with the rest of the pattern. The answer is yes if at least one child says yes. Children that do not exist are skipped, so the work is spent only where words really are.

The search can be stated as a function of a node and the part of the pattern that is still unread. If the pattern is used up, the answer is the end flag of the node, which is why `to` fails on our words: the walk reaches the node for `o`, but no word ends there. If the node does not exist, the answer is no. If the next pattern character is a letter, continue in that child. If it is a dot, try all children. This is what an interviewer wants to hear: a letter is one branch, a dot is all branches, and the end flag is checked only when the pattern is finished.

### The solution in C {#lc211-code}

The function `wild_search` follows exactly those four cases. It first returns 0 for a missing node, then returns the end flag when the pattern has been consumed. For a letter it calls itself on the child `next[*pat - 'a']` with the pattern advanced by one character. For a dot it runs a loop over all 26 child slots and returns 1 as soon as one recursive call returns 1, so it stops at the first success. Falling out of the loop means that no child worked, and the answer is 0. The function `wild_add` is the insertion from the previous chapter: walk down, create the missing nodes, and set the end flag on the last one. It is in the box below with the rest of the program and its output.

```c id="lc211-core"

```

<details><summary>Full program</summary>

```c title="wild_dict.c"
#include <stdio.h>
#include <stdlib.h>

#define ALPHA 26    /* letters 'a' to 'z' */

struct node {
    struct node *next[ALPHA];  /* 'a' + c */
    int end;                   /* 1: a word ends */
};

struct node *node_new(void)
{
    struct node *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->next[c] = NULL;
    t->end = 0;
    return t;
}

/* add word w (lowercase, 1 or more letters) */
void wild_add(struct node *root, const char *w)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; w[i] != '\0'; i++) {
        c = w[i] - 'a';
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    cur->end = 1;
}

/* 1 if a word below t fits pat; '.' is any letter */
int wild_search(const struct node *t,
                const char *pat)
{
    int c;

    if (t == NULL)
        return 0;
    if (*pat == '\0')
        return t->end;
    if (*pat != '.')
        return wild_search(t->next[*pat - 'a'],
                           pat + 1);
    for (c = 0; c < ALPHA; c++)
        if (wild_search(t->next[c], pat + 1))
            return 1;
    return 0;
}

void wild_free(struct node *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        wild_free(t->next[c]);
    free(t);
}

int main(void)
{
    const char *words[] = { "tap", "top", "tip", "sun" };
    const char *pats[] = { "t.p", ".ip", "s..", "t.x", "..",
                           "to", "t.pe" };
    struct node *root = node_new();
    int i;

    for (i = 0; i < 4; i++)
        wild_add(root, words[i]);
    for (i = 0; i < 7; i++)
        printf("search %-4s %d\n", pats[i],
               wild_search(root, pats[i]));
    wild_free(root);
    return 0;
}
```

</details>

```text id="lc211-out" output-of="wild_dict.c"
search t.p  1
search .ip  1
search s..  1
search t.x  0
search ..   0
search to   0
search t.pe 0
```

<SeeLink src="verify/see/wild_dict_see.c" label="Step through this in See" />

See simulates a 32-bit machine, so its version of this program has a shorter `main` and prints only the line `search .ip 1`.

### Trace on our example {#lc211-trace}

The trace follows `wild_search` through its calls. Each line shows a node, the unread part of the pattern, and what the call did. The nodes are numbered in the order in which they were created, with the root as node `0`.

For `t.p` the root follows the letter `t` to node `1`. The dot at node `1` tries its children in alphabetical order, and the first one, `a` at node `2`, already works: the letter `p` leads to node `3`, the pattern is used up, and the end flag is set. The answer is yes after 4 calls, and the children `i` and `o` were never looked at.

For `.ip` the root has a dot, so the children `s` and `t` are tried. The `s` branch is node `8`, and its letter `i` finds no child, so that call returns no. The `t` branch reaches node `1`, then `i` leads to node `6` and `p` to node `7`, where the end flag is set. The answer is yes after 6 calls, and one of them was the failed branch under `s`.

For `s..` the letter `s` leads to node `8` and the two dots find only one child each, `u` and then `n`, so the answer is yes after 4 calls.

A failing search has to try everything. For `t.x` the dot tries `a`, `i` and `o`, and each of them is followed by the letter `x`, which none of them has. The three failed calls and the final "no child worked" make 8 calls and the answer is no. The pattern `..` tries both children of the root and all three children of node `1`, and every one of those nodes has its end flag clear, so it uses 7 calls and ends with no. The last line of the trace says that our four words needed 11 nodes, the root included.

<details><summary>Trace of the run</summary>

```text id="lc211-trace" output-of="wild_dict_trace.c"
search t.p
  call node 0 pat "t.p" -> letter t: follow next[19]
    call node 1 pat ".p" -> dot: try every child
      try a (node 2)
      call node 2 pat "p" -> letter p: follow next[15]
        call node 3 pat "" -> pattern used up, end=1: 1
result 1 after 4 calls
search .ip
  call node 0 pat ".ip" -> dot: try every child
    try s (node 8)
    call node 8 pat "ip" -> letter i: follow next[8]
      call node -1 pat "p" -> node is NULL: 0
    try t (node 1)
    call node 1 pat "ip" -> letter i: follow next[8]
      call node 6 pat "p" -> letter p: follow next[15]
        call node 7 pat "" -> pattern used up, end=1: 1
result 1 after 6 calls
search s..
  call node 0 pat "s.." -> letter s: follow next[18]
    call node 8 pat ".." -> dot: try every child
      try u (node 9)
      call node 9 pat "." -> dot: try every child
        try n (node 10)
        call node 10 pat "" -> pattern used up, end=1: 1
result 1 after 4 calls
search t.x
  call node 0 pat "t.x" -> letter t: follow next[19]
    call node 1 pat ".x" -> dot: try every child
      try a (node 2)
      call node 2 pat "x" -> letter x: follow next[23]
        call node -1 pat "" -> node is NULL: 0
      try i (node 6)
      call node 6 pat "x" -> letter x: follow next[23]
        call node -1 pat "" -> node is NULL: 0
      try o (node 4)
      call node 4 pat "x" -> letter x: follow next[23]
        call node -1 pat "" -> node is NULL: 0
      no child worked: 0
result 0 after 8 calls
search ..
  call node 0 pat ".." -> dot: try every child
    try s (node 8)
    call node 8 pat "." -> dot: try every child
      try u (node 9)
      call node 9 pat "" -> pattern used up, end=0: 0
      no child worked: 0
    try t (node 1)
    call node 1 pat "." -> dot: try every child
      try a (node 2)
      call node 2 pat "" -> pattern used up, end=0: 0
      try i (node 6)
      call node 6 pat "" -> pattern used up, end=0: 0
      try o (node 4)
      call node 4 pat "" -> pattern used up, end=0: 0
      no child worked: 0
    no child worked: 0
result 0 after 7 calls
nodes made 11
```

</details>

### Cost and edge cases {#lc211-cost}

A pattern with no dots follows one path, so a search costs at most the pattern length $L$ steps, whatever the number of words. A dot can multiply the number of branches, and the number of branches that really exist is limited by the trie. Each trie node lies at one depth, which fixes the pattern position it meets, and there is only one path from the root to it, so a search enters every node at most once. Each entry does at most 26 steps in the loop over the child slots. With $N$ nodes the search therefore takes at most about $26N$ steps, however many dots the pattern has. A pattern with $k$ dots can also branch into at most $26^k$ paths, so few dots keep the search short. In practice the children that exist are far fewer than 26.

Adding a word costs one step per letter. The trie has at most one node for each stored letter plus the root, so our 12 letters gave at most 13 nodes, and the three words that share `t` brought it down to 11. Each node holds 26 pointers and a flag, which is why a large dictionary of short words uses much memory for its size.

Edge cases. An empty dictionary answers no to every pattern, because the root has no children. A pattern with only dots, as long as some stored word, answers yes. The empty pattern asks for the end flag of the root, which is clear because words have at least one letter. A word that is a prefix of another word, such as `to` inside `top` if both were stored, is told apart by the end flag. Adding the same word twice changes nothing. The code assumes lowercase letters and dots, so other characters would index outside the child array and need a check first.

> [!NOTE] Interview corner
> **What to say aloud.** A list needs the number of words times the word length per search. I will use a trie. A letter follows one child. A dot tries every child that exists and succeeds if any of them does. When the pattern is used up I return the end flag, and not merely whether the node exists, so that a prefix of a word is not accepted.
>
> **Follow-ups.** Count the matching words instead of answering yes or no: add up the results of the children instead of stopping at the first success. A star that matches any number of letters: at a star, try the rest of the pattern at this node and also keep the star at every child. Put the words in a hash set by length for a quick check when the pattern has no dots.
>
> **Classic mistakes.** Returning yes when the pattern is used up at an existing node without testing the end flag. Forgetting that a missing child must return no before the pattern character is read. Looping over the children but returning the answer of the first child instead of stopping only on a success. Accepting a pattern shorter or longer than the word.

<Quiz id="q1" />

## Shared prefix of two number lists {#lc3043}

Practise it on LeetCode: 3043. Find the Length of the Longest Common Prefix.

The input is two lists of positive whole numbers, `a` and `b`, with at most 9 digits each. A prefix of a number consists of its first digits read from the left, at least one of them. The prefixes of 2460 are 2, 24, 246 and 2460. We look for the longest number that is a prefix of some number in `a` and also a prefix of some number in `b`, and we return its length in digits, or 0 if no pair shares even the first digit.

Our example has `a` = 245, 2460, 83 and `b` = 2461, 8, 24. The numbers 2460 and 2461 share the prefix 246, so the answer is 3 digits. A look at 245 and 24 alone suggests only 2 digits, but the pair of 2460 and 2461 does better. For `a` = 13, 27 and `b` = 4, 5 no number of `a` starts with the same digit as a number of `b`, so the answer is 0.

### Brute force {#lc3043-brute}

Take every pair of one number from `a` and one from `b`, write both as digit strings, count the equal leading digits, and keep the largest count. With $n$ numbers in `a` and $m$ in `b` that is $n \cdot m$ pairs, each with up to 9 digit comparisons. Our example has 9 pairs. With 50000 numbers in each list there are about 2.5 billion pairs and over 20 billion digit comparisons, which is far too slow.

<details><summary>Brute force program</summary>

```c title="num_prefix_brute.c"
#include <stdio.h>

/* leading digits that x and y have in common */
int pair_shared(int x, int y)
{
    char s[12], t[12];
    int i;

    sprintf(s, "%d", x);
    sprintf(t, "%d", y);
    for (i = 0; s[i] != '\0' && s[i] == t[i]; i++)
        ;
    return i;
}

/* try every pair: the longest shared prefix */
int longest_shared_brute(const int a[], int n,
                         const int b[], int m)
{
    int i, j, len, best = 0;

    for (i = 0; i < n; i++)
        for (j = 0; j < m; j++) {
            len = pair_shared(a[i], b[j]);
            if (len > best)
                best = len;
        }
    return best;
}

static void show(const char *name, const int a[], int n)
{
    int i;

    printf("%s =", name);
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
}

int main(void)
{
    int a[] = { 245, 2460, 83 }, b[] = { 2461, 8, 24 };
    int a2[] = { 13, 27 }, b2[] = { 4, 5 };

    show("a", a, 3);
    show(", b", b, 3);
    printf(": %d digits\n", longest_shared_brute(a, 3, b, 3));
    show("a", a2, 2);
    show(", b", b2, 2);
    printf(": %d digits\n", longest_shared_brute(a2, 2, b2, 2));
    return 0;
}
```

```text output-of="num_prefix_brute.c"
a = 245 2460 83, b = 2461 8 24: 3 digits
a = 13 27, b = 4 5: 0 digits
```

</details>

### The key observation {#lc3043-idea}

A prefix of a number is a prefix of its digit string, so this is the common-prefix question of the previous chapter with digits as the letters. Put every number of `a` into a trie of digits, with 10 child slots in each node. The node needs no end flag. Every prefix of a stored number is a valid answer, not only whole numbers, so the end of a number is of no interest.

Then take each number of `b` and walk down the trie digit by digit. The walk continues while the child exists. The depth at which it stops, or the number of digits if it never stops, is the longest prefix that this number shares with some number of `a`, and the trie compares it with all of `a` in one walk. The answer is the largest such depth over the numbers of `b`.

### The solution in C {#lc3043-code}

The function `digits_add` turns the number into its digit string with `sprintf("%d", x)` and creates a missing child for each digit. The character `s[i] - '0'` is the digit value that selects the slot. The function `digits_shared` makes the same walk for a number of `b`, but it creates nothing. It moves to the child for each digit and leaves the loop when that child is missing, so the value of `i` at the end is the number of digits followed. When the loop ends without a break, `i` equals all the digits of the number, as it should, because a number inside the trie such as 8 inside 83 is shared completely. The function `longest_shared` builds the trie from `a`, queries each number of `b`, keeps the largest result in `best`, and frees the trie.

The walk of `digits_shared` is the part that answers the question:

```c id="lc3043-walk-core"
/* how many leading digits of y the trie holds */
int digits_shared(const struct dnode *root, int y)
{
    char s[12];
    const struct dnode *cur = root;
    int i;

    sprintf(s, "%d", y);
    for (i = 0; s[i] != '\0'; i++) {
        cur = cur->next[s[i] - '0'];
        if (cur == NULL)
            break;
    }
    return i;
}
```

The driver `longest_shared` calls it for every number of `b`:

```c id="lc3043-core"
/* longest prefix shared by some a[i] and some b[j] */
int longest_shared(const int a[], int n,
                   const int b[], int m)
{
    struct dnode *root = dnode_new();
    int i, len, best = 0;

    for (i = 0; i < n; i++)
        digits_add(root, a[i]);
    for (i = 0; i < m; i++) {
        len = digits_shared(root, b[i]);
        if (len > best)
            best = len;
    }
    dnode_free(root);
    return best;
}
```

<details><summary>Full program</summary>

```c title="num_prefix.c"
#include <stdio.h>
#include <stdlib.h>

#define DIGITS 10   /* children: the digits 0 to 9 */

struct dnode {
    struct dnode *next[DIGITS];  /* '0' + d */
};

struct dnode *dnode_new(void)
{
    struct dnode *t = malloc(sizeof *t);
    int d;

    if (t == NULL)
        exit(1);
    for (d = 0; d < DIGITS; d++)
        t->next[d] = NULL;
    return t;
}

/* store the decimal digits of x as a path */
void digits_add(struct dnode *root, int x)
{
    char s[12];
    struct dnode *cur = root;
    int i, d;

    sprintf(s, "%d", x);
    for (i = 0; s[i] != '\0'; i++) {
        d = s[i] - '0';
        if (cur->next[d] == NULL)
            cur->next[d] = dnode_new();
        cur = cur->next[d];
    }
}

/* how many leading digits of y the trie holds */
int digits_shared(const struct dnode *root, int y)
{
    char s[12];
    const struct dnode *cur = root;
    int i;

    sprintf(s, "%d", y);
    for (i = 0; s[i] != '\0'; i++) {
        cur = cur->next[s[i] - '0'];
        if (cur == NULL)
            break;
    }
    return i;
}

void dnode_free(struct dnode *t)
{
    int d;

    if (t == NULL)
        return;
    for (d = 0; d < DIGITS; d++)
        dnode_free(t->next[d]);
    free(t);
}

/* longest prefix shared by some a[i] and some b[j] */
int longest_shared(const int a[], int n,
                   const int b[], int m)
{
    struct dnode *root = dnode_new();
    int i, len, best = 0;

    for (i = 0; i < n; i++)
        digits_add(root, a[i]);
    for (i = 0; i < m; i++) {
        len = digits_shared(root, b[i]);
        if (len > best)
            best = len;
    }
    dnode_free(root);
    return best;
}

static void show(const char *name, const int a[], int n)
{
    int i;

    printf("%s =", name);
    for (i = 0; i < n; i++)
        printf(" %d", a[i]);
}

int main(void)
{
    int a[] = { 245, 2460, 83 }, b[] = { 2461, 8, 24 };
    int a2[] = { 13, 27 }, b2[] = { 4, 5 };

    show("a", a, 3);
    show(", b", b, 3);
    printf(": %d digits\n", longest_shared(a, 3, b, 3));
    show("a", a2, 2);
    show(", b", b2, 2);
    printf(": %d digits\n", longest_shared(a2, 2, b2, 2));
    return 0;
}
```

</details>

```text id="lc3043-out" output-of="num_prefix.c"
a = 245 2460 83, b = 2461 8 24: 3 digits
a = 13 27, b = 4 5: 0 digits
```

<SeeLink src="verify/see/num_prefix_see.c" label="Step through this in See" />

See simulates a 32-bit machine, so its version of this program has a shorter `main` and prints only the line `longest shared prefix: 3 digits`.

### Trace on our example {#lc3043-trace}

The trace first builds the trie. The number 245 creates nodes `1`, `2` and `3` for the digits 2, 4 and 5. The number 2460 follows the existing nodes `1` and `2`, then creates node `4` for the digit 6 and node `5` for the digit 0. The number 83 creates nodes `6` and `7`. The trie has 8 nodes with the root, for 9 digits in total, because the first two digits of 2460 were shared.

Now the queries. The number 2461 follows nodes `1`, `2` and `4`, and then the digit 1 finds no child below node `4`, so it shares 3 digits and `best` becomes 3. The number 8 reaches node `6` and its digits are used up, so it shares 1 digit, the whole number, and `best` stays 3. The number 24 follows nodes `1` and `2` and shares 2 digits, so `best` stays 3. The answer is 3, the depth of node `4`, which is the prefix 246.

<details><summary>Trace of the run</summary>

```text id="lc3043-trace" output-of="num_prefix_trace.c"
add 245
  i=0 s[i]=2 d=2 cur=0 next[d] empty: new node 1
  i=1 s[i]=4 d=4 cur=1 next[d] empty: new node 2
  i=2 s[i]=5 d=5 cur=2 next[d] empty: new node 3
add 2460
  i=0 s[i]=2 d=2 cur=0 next[d] is node 1
  i=1 s[i]=4 d=4 cur=1 next[d] is node 2
  i=2 s[i]=6 d=6 cur=2 next[d] empty: new node 4
  i=3 s[i]=0 d=0 cur=4 next[d] empty: new node 5
add 83
  i=0 s[i]=8 d=8 cur=0 next[d] empty: new node 6
  i=1 s[i]=3 d=3 cur=6 next[d] empty: new node 7
nodes made 8
query 2461
  i=0 s[i]=2 cur=0 -> node 1
  i=1 s[i]=4 cur=1 -> node 2
  i=2 s[i]=6 cur=2 -> node 4
  i=3 s[i]=1 cur=4 -> NULL: path breaks
  shared 3
  best was smaller, best = 3
query 8
  i=0 s[i]=8 cur=0 -> node 6
  all 1 digits of 8 are in the trie
  shared 1
  best stays 3
query 24
  i=0 s[i]=2 cur=0 -> node 1
  i=1 s[i]=4 cur=1 -> node 2
  all 2 digits of 24 are in the trie
  shared 2
  best stays 3
answer 3
```

</details>

### Cost and edge cases {#lc3043-cost}

Building the trie costs at most one step per digit of each number of `a`, so at most $n \cdot D$ steps, where $D$ is at most 9 digits. Each query is also at most $D$ steps, so all the queries cost at most $m \cdot D$. The total is $O((n+m)D)$, against $O(n \cdot m \cdot D)$ for the brute force. With 50000 numbers in each list that is at most 900000 steps instead of more than 20 billion. The trie holds at most $n \cdot D + 1$ nodes, and each node has 10 pointers of 8 bytes on a 64-bit machine, which is 80 bytes. In the worst case of 50000 numbers with 9 digits that is about 36 megabytes. Shared prefixes make it smaller, and our example needed only 8 nodes for 9 digits.

Edge cases. A single number equal on both sides gives its own length, 1 digit for 1 and 9 digits for the largest allowed value 100000000. A number of `a` that is a whole prefix of one of `b`, such as 123 and 1234, gives 3, and the answer is the same when the lists are swapped, because the trie handles an ending inside it and a break inside it in the same way. Different first digits, such as 5 and 6, give 0. Repeated numbers add nothing new to the trie. If a list is empty the answer is 0, since the loop does no work or the trie has only its root. Zero and negative numbers are outside the statement as given, and a minus sign would need its own slot, so say that you would ask about them.

> [!NOTE] Interview corner
> **What to say aloud.** A prefix of a number is a prefix of its digits, so I will use a trie of digits with 10 children per node. There is no end flag, because any prefix of a stored number counts. For each number of the other list I walk down, and the depth where the walk stops is its longest shared prefix with the whole first list. The time is $O((n+m)D)$ instead of one comparison per pair.
>
> **Follow-ups.** Return the prefix itself: remember the number and the depth that gave the best value, then divide by a power of 10 or print the first digits. Numbers up to 10^18: keep them as strings and use 19 digits per walk, with the same trie. Many queries against a fixed `a`: each query costs $D$ steps. No trie allowed: a hash set of all prefixes of `a`, then for each number of `b` test its prefixes from the longest, which has the same time and uses more memory.
>
> **Classic mistakes.** Adding an end flag and requiring a whole number of `a`, which rejects 246 although it is the answer. Comparing the numbers by value or length instead of by their digits. Returning `i + 1` or stopping one digit early. Treating a walk that finishes all the digits as a failure, when it is a complete match.

<Quiz id="q2" />

## Letters, dots and digits in one walk {#walk}

In both problems the trie is the same structure and the walk is the same walk. The wildcard problem lets a pattern character stand for every child at once, so the walk becomes a recursion that tries each existing child and returns the end flag when the pattern is finished. The number problem uses digits as letters, drops the end flag because every prefix counts, and takes the depth where each query stops. The cost of either is measured in nodes and digits visited, and not in the number of stored words.

A last exercise: change `wild_search` so that it returns the number of stored words that fit the pattern. At a dot the loop should add up the results of the children and never stop early, and when the pattern is used up the node should return its end flag as a count.

<Quiz id="q3" />

<Quiz id="q4" />