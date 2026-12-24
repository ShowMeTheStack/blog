---
title: "Tries 1: Common Prefix by Trie and Building a Trie"
slug: "tries-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two trie problems: find the longest beginning shared by a list of words by walking down a trie, and build a prefix dictionary with add, has and starts."
tags: [data-structures, algorithms, interview-problems, tries, c]
series: "Data Structures and Algorithms"
series_order: 102
teaches: [lc14-longest-common-prefix, lc208-implement-trie-prefix-tree]
mentions: [trie, trie-insert-search, prefix-search-autocomplete, trie-delete]
prerequisites: [tries]
merged_from: []
---

A [trie](/tries#shape) stores words as paths in a tree of letters. Every node has one child slot for each letter and a flag that says whether a word ends there. [Inserting a word](/tries#insert) follows its letters from the root and creates only the nodes that are missing, and [searching](/tries#search) follows the same letters and then reads the flag. Words that begin alike share their first nodes, so a trie stores each shared beginning once.

## How to recognise this pattern {#recognise}

A trie is worth considering when the statement has one of these signals.

- There is a dictionary of words and many questions are asked about it, so the cost of one question should depend on the length of the word asked about, and not on how many words are stored.
- The questions are about beginnings: which words start with this prefix, is this prefix present, autocomplete.
- The words share their beginnings, and the answer is something about that shared part, such as the longest beginning that all words have in common.
- The query is a pattern with a wildcard letter in some position. A trie can follow every possible letter at that position.

When only exact lookups are needed, a hash set is smaller and simpler. When one pattern is searched in one long text, string matching is the better tool. A trie pays off when prefixes are the point.

This chapter has two problems. The first finds the longest beginning shared by a list of words by walking down a trie. The second builds the dictionary itself, with operations to add a word, to ask whether a word was added and to ask whether some word starts with a given prefix.

## The longest shared beginning {#lc14}

Practise it on LeetCode: 14. Longest Common Prefix.

You are given a list of $n$ lowercase words, with $n \ge 1$ and at least one letter in each word. Find the longest string that every word begins with. The answer can be empty when the words do not even share their first letter.

Our example uses four words: intern, internet, interval and internal. All four begin with the five letters inter, and then they part: the sixth letter is n in intern, internet and internal, and v in interval. The answer is therefore inter, of length 5. Two more lists test the edges. For cart, carton and car the answer is car, because the word car is itself a beginning of the others and the answer cannot be longer than the shortest word. For dog and cat the answer is the empty string.

### Brute force {#lc14-brute}

The direct method tries every possible length. Let $m$ be the length of the shortest word, since no common prefix can be longer. Start at length $m$ and go down to 1. For each length, compare the first letters of every word with the first letters of the first word. The first length at which all words agree is the answer, and if no length works the answer is empty.

For our example, $m$ is 6, from intern. Length 6 fails when interval is compared with intern, and length 5 succeeds, so two rounds are enough. The bad cases are the lists that share little or nothing. Each of up to $m$ rounds compares $n$ words over up to $m$ letters, so the cost is $O(n\,m^2)$. With 200 words of 200 letters each, that is at most 8 million letter comparisons.

<details><summary>Brute force program</summary>

```c title="common_prefix_brute.c"
/* brute force: try every length, longest first, and check
   whether all the words agree on that many letters */
#include <stdio.h>
#include <string.h>

/* 1 if every word starts like words[0] for len */
static int all_agree(const char *words[], int n,
                     int len)
{
    int i;

    for (i = 1; i < n; i++)
        if (strncmp(words[i], words[0],
                    (size_t)len) != 0)
            return 0;
    return 1;
}

int common_prefix_brute(const char *words[], int n,
                        char out[])
{
    int len, i, shortest;

    if (n == 0) {
        out[0] = '\0';
        return 0;
    }
    shortest = (int)strlen(words[0]);
    for (i = 1; i < n; i++)
        if ((int)strlen(words[i]) < shortest)
            shortest = (int)strlen(words[i]);
    for (len = shortest; len > 0; len--)
        if (all_agree(words, n, len))
            break;
    strncpy(out, words[0], (size_t)len);
    out[len] = '\0';
    return len;
}

static void show(const char *words[], int n)
{
    char out[64];
    int i, len;

    for (i = 0; i < n; i++)
        printf("%s ", words[i]);
    len = common_prefix_brute(words, n, out);
    printf("-> \"%s\" (%d letters)\n", out, len);
}

int main(void)
{
    static const char *s1[] = {"intern", "internet", "interval",
                               "internal"};
    static const char *s2[] = {"cart", "carton", "car"};
    static const char *s3[] = {"dog", "cat"};

    show(s1, 4);
    show(s2, 3);
    show(s3, 2);
    return 0;
}
```

```text output-of="common_prefix_brute.c"
intern internet interval internal -> "inter" (5 letters)
cart carton car -> "car" (3 letters)
dog cat -> "" (0 letters)
```

</details>

### The key observation {#lc14-idea}

Imagine the four words stored in a trie. While the words agree, they all follow the same path, so every node on that path has exactly one child. At the first node with two or more children, the words part, and the letters collected so far are the common prefix. In our example this node comes after i, n, t, e, r, and it has two children, n and v.

A second stopping rule is needed. If a word ends at some node, the common prefix cannot go below that node, because the word has no more letters to share. In the list cart, carton and car, the node after c, a, r has just one child, but the flag shows that the word car ends there, so the walk must stop.

The key observation is the rule that follows from both cases: walk down from the root while the current node has no end flag and exactly one child, and collect the letter of that child. The collected letters are the longest common prefix.

<Quiz id="q1" />

### The solution in C {#lc14-code}

The solution builds a trie from all the words and then calls `common_prefix`. The structure `node`, the constructor `node_new`, the insertion `trie_add` and the destructor `trie_free` are the trie code from the [tries chapter](/tries#insert) under the names this program uses. The helper `show` in the full program is the driver: it adds each word to a fresh trie, prints the words, asks for the common prefix and frees the trie.

The new function is `common_prefix`, shown below. It keeps a pointer `cur` that starts at the root and a length `len`. Each round of the endless loop does the following.

1. If `cur->end` is set, a word finishes here, so the loop stops.
2. Otherwise it scans the 26 child slots, counting the children in `kids` and remembering the index of the last one found in `only`.
3. If `kids != 1`, the node has no child (a leaf, which a word must have ended at) or at least two children (the words part), so the loop stops.
4. Otherwise the letter `'a' + only` is appended to the answer and `cur` moves to that child.

After the loop the answer is terminated with a zero byte and its length is returned. The driver `show` and the other helpers are in the full program, which follows the function, and then comes its output.

```c id="lc14-core"
int common_prefix(const struct node *root,
                  char out[])
{
    const struct node *cur = root;
    int len = 0, c, kids, only;

    for (;;) {
        if (cur->end)   /* a word ends here */
            break;
        kids = 0;
        only = 0;
        for (c = 0; c < ALPHA; c++)
            if (cur->next[c] != NULL) {
                kids++;
                only = c;
            }
        if (kids != 1)  /* the words part */
            break;
        out[len++] = (char)('a' + only);
        cur = cur->next[only];
    }
    out[len] = '\0';
    return len;
}
```

<details><summary>Full program</summary>

```c title="common_prefix.c"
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
void trie_add(struct node *root, const char *w)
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

/* the longest beginning shared by every added word:
   walk down while a node has exactly 1 child and no
   word ends there. Returns the length */
int common_prefix(const struct node *root,
                  char out[])
{
    const struct node *cur = root;
    int len = 0, c, kids, only;

    for (;;) {
        if (cur->end)   /* a word ends here */
            break;
        kids = 0;
        only = 0;
        for (c = 0; c < ALPHA; c++)
            if (cur->next[c] != NULL) {
                kids++;
                only = c;
            }
        if (kids != 1)  /* the words part */
            break;
        out[len++] = (char)('a' + only);
        cur = cur->next[only];
    }
    out[len] = '\0';
    return len;
}

void trie_free(struct node *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        trie_free(t->next[c]);
    free(t);
}

static void show(const char *words[], int n)
{
    struct node *root = node_new();
    char out[64];
    int i, len;

    for (i = 0; i < n; i++) {
        trie_add(root, words[i]);
        printf("%s ", words[i]);
    }
    len = common_prefix(root, out);
    printf("-> \"%s\" (%d letters)\n", out, len);
    trie_free(root);
}

int main(void)
{
    static const char *s1[] = {"intern", "internet", "interval",
                               "internal"};
    static const char *s2[] = {"cart", "carton", "car"};
    static const char *s3[] = {"dog", "cat"};

    show(s1, 4);
    show(s2, 3);
    show(s3, 2);
    return 0;
}
```

</details>

```text id="lc14-out" output-of="common_prefix.c"
intern internet interval internal -> "inter" (5 letters)
cart carton car -> "car" (3 letters)
dog cat -> "" (0 letters)
```

<SeeLink src="verify/see/common_prefix.c" output="lc14-out" label="Step through this in See" />

### Trace on our example {#lc14-trace}

The trace below comes from a run that prints the node numbers. The root is node #0, and the other nodes are numbered in the order they are created.

Building the trie takes four insertions. Adding intern creates nodes 1 to 6, one for each letter, and the flag is set on node #6. Adding internet follows nodes 1 to 6 without creating anything, then creates nodes 7 and 8 for e and t, with the flag on node #8. Adding interval follows nodes 1 to 5 and then branches at node #5 with a new v node, node #9, followed by a and l as nodes 10 and 11. Adding internal follows nodes 1 to 6, because the first six letters match intern, and creates nodes 12 and 13. The trie has 13 nodes below the root, so 14 in all, and the four words have 30 letters between them.

The walk then starts at the root. Each of the nodes 0, 1, 2, 3 and 4 has its end flag at 0 and exactly one child, so the walk takes that child and adds its letter to the prefix: i, n, t, e and r, with prefixes growing from the empty string to inter. At node #5 the flag is still 0, but the node has two children, n and v. Because the count is not 1, the walk stops and the answer is inter, of length 5.

For cart, carton and car the trie has 6 nodes below the root, and the walk takes nodes 1, 2 and 3 for c, a and r. Node #3 has a child, t, but its end flag is 1 because the word car ends there. The first test of the loop therefore stops the walk with the prefix car.

<details><summary>Trace of the run</summary>

```text id="lc14-trace" output-of="common_prefix_trace.c"
words: intern internet interval internal (root is node 0)
add intern: i new node 1, n new node 2, t new node 3, e new node 4, r new node 5, n new node 6, end flag on node 6
add internet: i node 1, n node 2, t node 3, e node 4, r node 5, n node 6, e new node 7, t new node 8, end flag on node 8
add interval: i node 1, n node 2, t node 3, e node 4, r node 5, v new node 9, a new node 10, l new node 11, end flag on node 11
add internal: i node 1, n node 2, t node 3, e node 4, r node 5, n node 6, a new node 12, l new node 13, end flag on node 13
walk from the root:
  node 0, prefix so far "": end = 0, 1 child (i), take it, go to node 1
  node 1, prefix so far "i": end = 0, 1 child (n), take it, go to node 2
  node 2, prefix so far "in": end = 0, 1 child (t), take it, go to node 3
  node 3, prefix so far "int": end = 0, 1 child (e), take it, go to node 4
  node 4, prefix so far "inte": end = 0, 1 child (r), take it, go to node 5
  node 5, prefix so far "inter": end = 0, 2 children (nv), the words part here, stop
  answer "inter", length 5
words: cart carton car (root is node 0)
add cart: c new node 1, a new node 2, r new node 3, t new node 4, end flag on node 4
add carton: c node 1, a node 2, r node 3, t node 4, o new node 5, n new node 6, end flag on node 6
add car: c node 1, a node 2, r node 3, end flag on node 3
walk from the root:
  node 0, prefix so far "": end = 0, 1 child (c), take it, go to node 1
  node 1, prefix so far "c": end = 0, 1 child (a), take it, go to node 2
  node 2, prefix so far "ca": end = 0, 1 child (r), take it, go to node 3
  node 3, prefix so far "car": end = 1, a whole word ends here, stop
  answer "car", length 3
```

</details>

### Cost and edge cases {#lc14-cost}

**Time.** Building the trie takes one step for each letter of each word. If the words have $S$ letters in total, the cost is $O(S)$. For the example, $S = 30$. The walk visits at most $m + 1$ nodes, where $m$ is the length of the shortest word, and looks at 26 slots in each, which is $26(m + 1)$ steps and so $O(m)$. Since $m \le S$, the total is $O(S)$. No method can do better in general, because every letter of the shortest word may have to be read in every word. The brute force costs $O(n\,m^2)$. For 200 words of 200 letters, the trie needs 40000 letter steps to build, where the brute force may need 8 million comparisons.

**Space.** Each letter creates at most one node, so the trie has at most $S + 1$ nodes. The example has 14 nodes for 30 letters, because the words share their first five letters.

**Edge cases.**

- One word: every node on its path has one child until the end flag, so the answer is the word itself.
- All words equal: the trie is a single path, and the answer is the whole word.
- A word that is a beginning of the others, as car is in cart and carton: the end flag stops the walk.
- No shared first letter: the root has two or more children and the walk stops at once with the empty string.
- Single-letter words: a list such as a, a gives the answer a.
- An empty list: the root has no children, so the walk returns the empty string. The statement promises $n \ge 1$, but it is reasonable to ask about it aloud.

The code expects lowercase letters only. A capital letter or a digit would give an index outside the child array.

> [!NOTE] Interview corner
> **What to say aloud.** "In a trie the words share one path as long as they agree. I walk down from the root while the node has no end flag and exactly one child, and I collect the letters. The walk stops at the first split or at the end of the shortest word. Building the trie costs $O(S)$ and the walk costs $O(m)$."
>
> **Follow-up questions.**
> - Can it be done without a trie? Yes. Compare the words column by column: for each position $j$, check that every word has the same letter as the first word at position $j$, and stop at the first difference or at the end of a word. This is also $O(S)$ and shorter to write. The trie is the better choice when the words are stored anyway and prefix questions are asked repeatedly.
> - What is the common prefix of only the words that start with some prefix $p$? Walk to the node of $p$ as a search does, and then run the same loop from that node.
> - What if the alphabet is large? Keep the children in a map or a short list and count them with a counter in the node, in place of scanning 26 slots.
> - Is there a version with binary search? Yes: binary search on the length, with a check of all words for each length, costs $O(S \log m)$.
>
> **Classic mistakes.**
> - Forgetting the end-flag test, so that cart, carton and car gives cart.
> - Stopping only when there are no children. The loop must also stop when there are two or more, or it walks into one branch at the split.
> - Forgetting to terminate the answer string with a zero byte.
> - Reading past the end of the shortest word in the column-by-column version.

<Quiz id="q2" />

## Prefix dictionary {#lc208}

Practise it on LeetCode: 208. Implement Trie (Prefix Tree).

The second problem asks for the dictionary itself. Build a structure for lowercase words with three operations. The operation `add(w)` stores the word `w`. The operation `has(w)` tells whether exactly that word was added. The operation `starts(p)` tells whether some added word begins with `p`.

Our example is a sequence of calls on an empty dictionary: add rain, add rainy, add ran, then has rain, has rai, starts rai, starts rao, has ran, then add rai, and has rai again. The expected answers are 1, 0, 1, 0, 1 and finally 1. The interesting pair is has rai: it answers 0 the first time and 1 the second time, although the letters r, a, i were present in the dictionary all along because of rain. The explanation is in the end flag, which comes up in the key observation.

### Brute force {#lc208-brute}

The direct approach keeps every added word in a list. The operation `add` appends the word. The operation `has` compares each stored word with the query using `strcmp`, and `starts` compares the first letters of each stored word with the query using `strncmp`. For a list of $n$ words of up to $L$ letters, one query can read $n \cdot L$ letters. With 1000 words of 20 letters, that is 20000 letter comparisons for a single question, and the cost grows with every word added, though the questions are the part that is asked many times.

<details><summary>Brute force program</summary>

```c title="prefix_dict_brute.c"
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

/* 1 if w is one of the words */
int list_has(const struct list *b, const char *w)
{
    int i;

    for (i = 0; i < b->n; i++)
        if (strcmp(b->word[i], w) == 0)
            return 1;
    return 0;
}

/* 1 if some word starts with p */
int list_starts(const struct list *b, const char *p)
{
    int i;

    for (i = 0; i < b->n; i++)
        if (strncmp(b->word[i], p, strlen(p)) == 0)
            return 1;
    return 0;
}

int main(void)
{
    struct list b;

    b.n = 0;
    list_add(&b, "rain");
    list_add(&b, "rainy");
    list_add(&b, "ran");
    printf("has rain %d\n", list_has(&b, "rain"));
    printf("has rai %d\n", list_has(&b, "rai"));
    printf("starts rai %d\n", list_starts(&b, "rai"));
    printf("starts rao %d\n", list_starts(&b, "rao"));
    printf("has ran %d\n", list_has(&b, "ran"));
    list_add(&b, "rai");
    printf("has rai %d\n", list_has(&b, "rai"));
    return 0;
}
```

```text output-of="prefix_dict_brute.c"
has rain 1
has rai 0
starts rai 1
starts rao 0
has ran 1
has rai 1
```

</details>

### The key observation {#lc208-idea}

Words that begin in the same way take the same first steps, so the steps can be stored once as a tree of letters. Each node has 26 child slots and an end flag.

- `add` walks down along the letters of the word and creates the nodes that are missing. At the last letter it sets the end flag.
- `has` and `starts` follow the same walk, so they can share one helper, `walk`, which returns the node the string leads to or a null pointer if the path breaks. The two operations differ only in the last check. For `has`, the node must exist and its end flag must be set. For `starts`, the node only has to exist.

This explains the pair of answers in our example. After rain, rainy and ran, the path r, a, i exists, so `starts` answers 1 for rai. No word ended at the node of i, so its flag is still 0, and `has` answers 0. After add rai, the flag is set, and `has` answers 1.

<Quiz id="q3" />

### The solution in C {#lc208-code}

The function `dict_add` uses the constructor `node_new` and walks the word one letter at a time. For each letter it computes the slot `c = w[i] - 'a'`, creates the child if the slot is empty, and moves down. When the letters are used up, it sets `cur->end = 1`. Adding a word twice, or adding a word that already exists as a path, changes nothing except possibly the flag.


```c id="lc208-core"
/* add word w (lowercase, 1 or more letters) */
void dict_add(struct node *root, const char *w)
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
```

The function `walk` follows the letters while the pointer is not null, so it stops as soon as a slot is empty and returns the null pointer. The two operations on top of it are one line each: `dict_has` returns `n != NULL && n->end` and `dict_starts` returns `walk(root, p) != NULL`. The check against null comes first, so the flag is never read through a null pointer.

```c id="lc208-core2"
/* the node w leads to, or NULL if the path breaks */
static const struct node *walk(const struct node *r,
                               const char *w)
{
    const struct node *cur = r;
    int i;

    for (i = 0; w[i] != '\0' && cur != NULL; i++)
        cur = cur->next[w[i] - 'a'];
    return cur;
}

/* 1 if w was added as a whole word */
int dict_has(const struct node *root, const char *w)
{
    const struct node *n = walk(root, w);

    return n != NULL && n->end;
}

/* 1 if some added word starts with p */
int dict_starts(const struct node *root,
                const char *p)
{
    return walk(root, p) != NULL;
}
```

<details><summary>Full program</summary>

```c title="prefix_dict.c"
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
void dict_add(struct node *root, const char *w)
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

/* the node w leads to, or NULL if the path breaks */
static const struct node *walk(const struct node *r,
                               const char *w)
{
    const struct node *cur = r;
    int i;

    for (i = 0; w[i] != '\0' && cur != NULL; i++)
        cur = cur->next[w[i] - 'a'];
    return cur;
}

/* 1 if w was added as a whole word */
int dict_has(const struct node *root, const char *w)
{
    const struct node *n = walk(root, w);

    return n != NULL && n->end;
}

/* 1 if some added word starts with p */
int dict_starts(const struct node *root,
                const char *p)
{
    return walk(root, p) != NULL;
}

void dict_free(struct node *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        dict_free(t->next[c]);
    free(t);
}

int main(void)
{
    struct node *root = node_new();

    dict_add(root, "rain");
    dict_add(root, "rainy");
    dict_add(root, "ran");
    printf("has rain %d\n", dict_has(root, "rain"));
    printf("has rai %d\n", dict_has(root, "rai"));
    printf("starts rai %d\n", dict_starts(root, "rai"));
    printf("starts rao %d\n", dict_starts(root, "rao"));
    printf("has ran %d\n", dict_has(root, "ran"));
    dict_add(root, "rai");
    printf("has rai %d\n", dict_has(root, "rai"));
    dict_free(root);
    return 0;
}
```

</details>

```text id="lc208-out" output-of="prefix_dict.c"
has rain 1
has rai 0
starts rai 1
starts rao 0
has ran 1
has rai 1
```

### Trace on our example {#lc208-trace}

The trace below was produced by an instrumented run. The variable `c` is the slot index, `w[i] - 'a'`, so r gives 17, a gives 0, i gives 8, n gives 13 and y gives 24. The node numbers are the order of creation, and the root is node #0.

Adding rain creates nodes 1 to 4, one for each letter, and sets the flag on node #4. Adding rainy follows nodes 1 to 4 and creates node #5 for y, with its flag set. Adding ran follows r and a, that is nodes 1 and 2, and creates node #6 for n. The dictionary then has seven nodes including the root.

The queries show the difference between the two operations. For has rain, the walk ends on node #4, whose flag is 1, so the answer is 1. For has rai, the walk ends on node #3 with flag 0, so the answer is 0. For starts rai, the same walk ends on the same node #3, and the answer is 1 because the node exists. For starts rao, the third letter o has an empty slot, `walk` returns the null pointer and the answer is 0. For has ran, the walk ends on node #6 with flag 1, so the answer is 1. Finally add rai finds all three nodes already there and only changes the flag of node #3 from 0 to 1, and the second has rai ends on that node and answers 1.

<details><summary>Trace of the run</summary>

```text id="lc208-trace" output-of="prefix_dict_trace.c"
add rain
  i=0 w[i]=r c=17 cur=0 next[c] empty: new node 1
  i=1 w[i]=a c=0 cur=1 next[c] empty: new node 2
  i=2 w[i]=i c=8 cur=2 next[c] empty: new node 3
  i=3 w[i]=n c=13 cur=3 next[c] empty: new node 4
  end of word: node 4 end was 0, now 1
add rainy
  i=0 w[i]=r c=17 cur=0 next[c] is node 1
  i=1 w[i]=a c=0 cur=1 next[c] is node 2
  i=2 w[i]=i c=8 cur=2 next[c] is node 3
  i=3 w[i]=n c=13 cur=3 next[c] is node 4
  i=4 w[i]=y c=24 cur=4 next[c] empty: new node 5
  end of word: node 5 end was 0, now 1
add ran
  i=0 w[i]=r c=17 cur=0 next[c] is node 1
  i=1 w[i]=a c=0 cur=1 next[c] is node 2
  i=2 w[i]=n c=13 cur=2 next[c] empty: new node 6
  end of word: node 6 end was 0, now 1
has rain
  i=0 w[i]=r cur=0 -> node 1
  i=1 w[i]=a cur=1 -> node 2
  i=2 w[i]=i cur=2 -> node 3
  i=3 w[i]=n cur=3 -> node 4
  walk returned node 4 with end=1
has rain 1
has rai
  i=0 w[i]=r cur=0 -> node 1
  i=1 w[i]=a cur=1 -> node 2
  i=2 w[i]=i cur=2 -> node 3
  walk returned node 3 with end=0
has rai 0
starts rai
  i=0 w[i]=r cur=0 -> node 1
  i=1 w[i]=a cur=1 -> node 2
  i=2 w[i]=i cur=2 -> node 3
  walk returned node 3 (end=0)
starts rai 1
starts rao
  i=0 w[i]=r cur=0 -> node 1
  i=1 w[i]=a cur=1 -> node 2
  i=2 w[i]=o cur=2 next[c] is NULL: path breaks
  walk returned NULL
starts rao 0
has ran
  i=0 w[i]=r cur=0 -> node 1
  i=1 w[i]=a cur=1 -> node 2
  i=2 w[i]=n cur=2 -> node 6
  walk returned node 6 with end=1
has ran 1
add rai
  i=0 w[i]=r c=17 cur=0 next[c] is node 1
  i=1 w[i]=a c=0 cur=1 next[c] is node 2
  i=2 w[i]=i c=8 cur=2 next[c] is node 3
  end of word: node 3 end was 0, now 1
has rai
  i=0 w[i]=r cur=0 -> node 1
  i=1 w[i]=a cur=1 -> node 2
  i=2 w[i]=i cur=2 -> node 3
  walk returned node 3 with end=1
has rai 1
nodes made 7
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc208-cost}

**Time.** Each operation moves along at most $L$ nodes, where $L$ is the length of the word given, and does a constant amount of work at each one: an array index and a test. The cost is $O(L)$ and does not depend on how many words are stored. The list needs $n \cdot L$ for a query.

**Space.** Each letter of each added word creates at most one node, so $S$ letters give at most $S + 1$ nodes, each with 26 pointers. Words that share their beginnings cost much less. This is the price of speed: for words with little in common, the trie uses far more memory than the text itself.

**Edge cases.**

- A one-letter word: `has` and `starts` both answer 1 once it is added.
- The same word added twice: the second `add` changes nothing.
- A word that is a prefix of another, as rai inside rain: the path exists, so `starts` answers 1, and `has` depends on the flag.
- A query longer than any stored word: the walk falls off the end of the path, so both operations answer 0.
- A letter that was never stored, such as z: the slot is empty, so both answer 0.
- An empty dictionary: both answer 0 for any nonempty query.

The statement allows only lowercase letters and nonempty words. A capital letter or a digit would index outside the child array, so a real implementation rejects them.

> [!NOTE] Interview corner
> **What to say aloud.** "I will use a trie. Each node has 26 children and a flag for the end of a word. `add` creates only the missing nodes. `has` and `starts` share one walk and differ only in the last check, the flag for `has` and the existence of the node for `starts`. Each operation costs $O(L)$, whatever the number of stored words, and the price is memory."
>
> **Follow-up questions.**
> - How do you delete a word? Clear its flag, then free the nodes on the way back up that have no children and end no word.
> - How do you count the words that start with a prefix? Keep a counter in every node and add 1 along the path of each new word.
> - How do you list the words under a prefix in order? Walk to the prefix node and visit the children in letter order, with a buffer for the letters so far.
> - What about a larger alphabet? Store the children in a hash map or a sorted list in each node instead of an array.
> - What if memory is too high? A compressed trie merges chains of single-child nodes, and a hash set is enough when only `has` is needed.
>
> **Classic mistakes.**
> - Answering 1 for `has` on a prefix because the end flag is forgotten.
> - Reading the flag after `walk` returned a null pointer.
> - Leaving the child slots uninitialised, since `malloc` does not clear memory.
> - Computing `c - 'a'` for a capital letter or a digit.
> - Freeing the parent before its children, or not freeing the trie at all.

<Quiz id="q5" />

## One path, one flag {#closing}

Both problems come down to a single walk from the root. In the first, the walk collects letters for as long as the words agree, and it stops at a node with two or more children or at a node where a word ends. The shortest word limits the answer, and the end flag is the check that enforces this. In the second, the walk follows a query word, and the two operations differ in whether the final node must carry the end flag. In both, the time is proportional to the length of one word and does not depend on the size of the dictionary.

A last exercise for practice: extend the dictionary so that `starts` returns how many added words begin with the prefix. Decide what each node must store, and what `add` must update on its way down.
