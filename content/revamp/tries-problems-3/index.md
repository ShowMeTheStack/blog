---
title: "Tries 3: Prefix Suggestions and Dropping Nested Folder Paths"
slug: "tries-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two trie problems: suggest the three alphabetically smallest product names after every typed letter, and drop every folder that sits inside another folder of the list."
tags: [data-structures, algorithms, interview-problems, tries, c]
series: "Data Structures and Algorithms"
series_order: 104
teaches: [lc1268-search-suggestions-system, lc1233-remove-sub-folders-from-the-filesystem]
mentions: [trie-insert-search, prefix-search-autocomplete]
prerequisites: [tries, tries-problems-2]
merged_from: []
---

Chapter [Tries](/tries) built a tree with one node per prefix. A node holds one child slot for each letter and an end flag. Adding a word walks down from the root, creates the missing nodes, and sets the end flag on the last one. The end flag is what separates a stored word from a prefix of a stored word: the node for `mou` exists whenever `mouse` is stored, yet `mou` is not a word. The section [Listing the words with a prefix](/tries#prefix) showed the third fact used below. Every word that starts with a prefix lives in the subtree under the prefix node, so one walk to that node finds them all. The previous chapter, [Tries 2](/tries-problems-2), applied the same structure to wildcard search and to shared prefixes of numbers.

This chapter has two problems. The first walks to a prefix node and then collects words below it in alphabetical order, stopping early. The second walks along a path and watches for an end flag that appears just before a slash.

## Three suggestions per keystroke {#lc1268}

Practise it on LeetCode: 1268. Search Suggestions System.

A shop keeps a list of distinct product names written in lowercase letters. A customer types a search word one letter at a time. After every letter the shop shows at most three product names that start with everything typed so far, the alphabetically smallest three first. When no product starts with the typed text, the shop shows nothing, and it keeps showing nothing for every later letter.

Our example has the products `mouse`, `mousepad`, `monitor`, `mobile` and `mug`, and the customer types `m`, `o`, `u`, `x`. After `m` five names qualify, and the three smallest in dictionary order are `mobile`, `monitor` and `mouse`. The names `mousepad` and `mug` come later in the order, so they stay hidden. After `mou` only two names qualify. After `moux` none does. The program below prints exactly these four lines.

### Brute force {#lc1268-brute}

The direct method handles each keystroke on its own. For the typed prefix it scans all $n$ names, keeps the ones that start with it, sorts the matches, and shows the first three. Comparing a name with the prefix costs up to the prefix length, so the scan costs $O(nL)$ for names of length at most $L$, and the sort adds $O(n \log n)$ comparisons of names. A search word of $W$ letters repeats this $W$ times. With a thousand names of about ten letters and a ten-letter search word, the scan alone is around a hundred thousand letter comparisons. The cost grows with the number of products, although the answer never has more than three lines.

<details><summary>Brute force program</summary>

```c title="suggest_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 64     /* product names kept */
#define MAXL 32     /* longest name, with the zero */
#define TOP 3       /* suggestions per keystroke */

struct list {
    char word[MAXN][MAXL];
    int n;
};

/* add a product name: just append it */
void list_add(struct list *b, const char *w)
{
    strcpy(b->word[b->n], w);
    b->n++;
}

static int by_name(const void *x, const void *y)
{
    return strcmp((const char *)x, (const char *)y);
}

/* scan every name, keep the matches, sort, take TOP */
int list_suggest(const struct list *b, const char *prefix,
                 char out[][MAXL])
{
    static char hit[MAXN][MAXL];
    int i, k = 0, len = (int)strlen(prefix);

    for (i = 0; i < b->n; i++)
        if (strncmp(b->word[i], prefix, (size_t)len) == 0)
            strcpy(hit[k++], b->word[i]);
    qsort(hit, (size_t)k, sizeof hit[0], by_name);
    if (k > TOP)
        k = TOP;
    for (i = 0; i < k; i++)
        strcpy(out[i], hit[i]);
    return k;
}

int main(void)
{
    const char *products[] = { "mouse", "mousepad", "monitor",
                               "mobile", "mug" };
    const char *typed = "moux";
    struct list b;
    char prefix[MAXL], out[TOP][MAXL];
    int i, j, k;

    b.n = 0;
    for (i = 0; i < 5; i++)
        list_add(&b, products[i]);
    for (i = 0; typed[i] != '\0'; i++) {
        prefix[i] = typed[i];
        prefix[i + 1] = '\0';
        k = list_suggest(&b, prefix, out);
        printf("%-5s", prefix);
        for (j = 0; j < k; j++)
            printf(" %s", out[j]);
        printf("%s\n", k == 0 ? " (nothing)" : "");
    }
    return 0;
}
```

```text output-of="suggest_brute.c"
m     mobile monitor mouse
mo    mobile monitor mouse
mou   mouse mousepad
moux  (nothing)
```

</details>

### The key observation {#lc1268-idea}

All names that start with a prefix sit in the subtree under the prefix node. So the trie is built once. For each keystroke we walk down the typed letters to the prefix node and collect words from the subtree below it.

The order of the collection decides the order of the answer. If the code visits the children of every node from `a` to `z`, and reports a node's own word before descending (a word that is a prefix of a longer one is alphabetically smaller), then the words come out in dictionary order without any sorting. The first three words found are therefore the three smallest, and the collection can stop right there. Finally, when the walk falls off the trie because a typed letter has no child, no name starts with the typed text. Every longer prefix fails for the same reason, so the answer stays empty.

<Quiz id="q1" />

### The solution in C {#lc1268-code}

The code has three parts. `trie_add` is the insertion from the [Tries](/tries) chapter, applied to each product name, and `trie_free` releases the nodes after the last keystroke. The two functions below carry the idea of this problem. `collect` gathers words below a node, and `suggest` walks to the prefix node and calls `collect`. The complete program is in the box under them.

The function `collect(t, buf, depth, out, k)` works on the subtree of node `t`. The array `buf` holds the letters on the path from the root to `t`, and `depth` is how many of them are valid. When `t->end` is set, the path is a stored name, so `collect` closes `buf` with a zero byte and copies it into `out[*k]`. This test comes before the loop over the children, which is why a name equal to the prefix is reported first. The loop `for (c = 0; c < ALPHA && *k < TOP; c++)` tries the children in letter order, writes the child's letter into `buf[depth]`, and recurses. The second half of the loop condition is the early stop: as soon as three names are stored, no further child is tried, and every caller up the recursion finds the condition false as well.

```c id="lc1268-core"
/* words below t in a to z order into out, at most TOP */
static void collect(const struct node *t, char *buf,
                    int depth, char out[][MAXL], int *k)
{
    int c;

    if (t->end) {
        buf[depth] = '\0';
        strcpy(out[*k], buf);
        (*k)++;
    }
    for (c = 0; c < ALPHA && *k < TOP; c++)
        if (t->next[c] != NULL) {
            buf[depth] = (char)('a' + c);
            collect(t->next[c], buf, depth + 1, out, k);
        }
}
```

Next comes `suggest`.

```c id="lc1268-core2"
/* at most TOP names with this prefix, a to z, in out */
int suggest(const struct node *root, const char *prefix,
            char out[][MAXL])
{
    const struct node *cur = root;
    char buf[MAXL];
    int i, k = 0;

    for (i = 0; prefix[i] != '\0'; i++) {
        buf[i] = prefix[i];
        cur = cur->next[prefix[i] - 'a'];
        if (cur == NULL)
            return 0;
    }
    collect(cur, buf, i, out, &k);
    return k;
}
```

The function `suggest(root, prefix, out)` copies the prefix into `buf` while it follows the letters down. If a child is missing it returns 0 at once. Otherwise it calls `collect` from the prefix node and returns the count. The `main` function builds the trie of the five names, then for each length $i$ of the typed word builds the prefix `typed[0..i]` and prints what `suggest` returns. Its output on our example is below.

<details><summary>Full program</summary>

```c title="suggest.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ALPHA 26    /* letters 'a' to 'z' */
#define MAXL 32     /* longest product name, with the zero */
#define TOP 3       /* suggestions per keystroke */

struct node {
    struct node *next[ALPHA];  /* 'a' + c */
    int end;                   /* 1: a name ends */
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

/* add a product name (lowercase, 1 or more letters) */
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

/* words below t in a to z order into out, at most TOP */
static void collect(const struct node *t, char *buf,
                    int depth, char out[][MAXL], int *k)
{
    int c;

    if (t->end) {
        buf[depth] = '\0';
        strcpy(out[*k], buf);
        (*k)++;
    }
    for (c = 0; c < ALPHA && *k < TOP; c++)
        if (t->next[c] != NULL) {
            buf[depth] = (char)('a' + c);
            collect(t->next[c], buf, depth + 1, out, k);
        }
}

/* at most TOP names with this prefix, a to z, in out */
int suggest(const struct node *root, const char *prefix,
            char out[][MAXL])
{
    const struct node *cur = root;
    char buf[MAXL];
    int i, k = 0;

    for (i = 0; prefix[i] != '\0'; i++) {
        buf[i] = prefix[i];
        cur = cur->next[prefix[i] - 'a'];
        if (cur == NULL)
            return 0;
    }
    collect(cur, buf, i, out, &k);
    return k;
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

int main(void)
{
    const char *products[] = { "mouse", "mousepad", "monitor",
                               "mobile", "mug" };
    const char *typed = "moux";
    struct node *root = node_new();
    char prefix[MAXL], out[TOP][MAXL];
    int i, j, k;

    for (i = 0; i < 5; i++)
        trie_add(root, products[i]);
    for (i = 0; typed[i] != '\0'; i++) {
        prefix[i] = typed[i];
        prefix[i + 1] = '\0';
        k = suggest(root, prefix, out);
        printf("%-5s", prefix);
        for (j = 0; j < k; j++)
            printf(" %s", out[j]);
        printf("%s\n", k == 0 ? " (nothing)" : "");
    }
    trie_free(root);
    return 0;
}
```

</details>

```text id="lc1268-out" output-of="suggest.c"
m     mobile monitor mouse
mo    mobile monitor mouse
mou   mouse mousepad
moux  (nothing)
```

<SeeLink src="verify/see/suggest.c" output="lc1268-out" label="Step through this in See" />

### Trace on our example {#lc1268-trace}

The trace first shows the trie being built. Node #0 is the root and the other nodes are numbered in creation order. `mouse` creates nodes 1 to 5, one per letter, and sets the end flag on node #5. `mousepad` follows the same five nodes and creates 6, 7 and 8 for `p`, `a` and `d`. `monitor` shares nodes 1 and 2 (`m`, `o`) and creates 9 to 13. `mobile` shares the same two nodes and creates 14 to 17. `mug` shares node #1 only and creates 18 and 19. The trie ends with 20 nodes including the root.

For the prefix `m`, the walk takes one step to node #1, and `collect` starts there. It visits the nodes in depth-first order with children in letter order. Below `mo` the child `b` comes first, so the chain `mob`, `mobi`, `mobil`, `mobile` is visited, and node #17 has its end flag: the first word is `mobile`. Next comes the child `n`, whose chain ends at `monitor`, the second word. Then the child `u` leads through `mou`, `mous` and `mouse`, the third word. The count has reached three, so every call on the way back up finds `*k < TOP` false and stops. The nodes of `mousepad` and `mug` are never visited. This took 14 visits.

The prefix `mo` repeats the same collection from node #2 and takes 13 visits, one fewer because node #1 is not visited again. The prefix `mou` starts at node #3. The visits go to `mous`, `mouse` (first word), `mousep`, `mousepa` and `mousepad` (second word), and then the subtree is exhausted with only two words found, after 6 visits. The prefix `moux` follows `m`, `o`, `u` and then looks for a child `x` below node #3. That child is missing, so `suggest` returns zero names without calling `collect`.

<details><summary>Trace of the run</summary>

```text id="lc1268-trace" output-of="suggest_trace.c"
add mouse: m new node 1, o new node 2, u new node 3, s new node 4, e new node 5, end flag on node 5
add mousepad: m node 1, o node 2, u node 3, s node 4, e node 5, p new node 6, a new node 7, d new node 8, end flag on node 8
add monitor: m node 1, o node 2, n new node 9, i new node 10, t new node 11, o new node 12, r new node 13, end flag on node 13
add mobile: m node 1, o node 2, b new node 14, i new node 15, l new node 16, e new node 17, end flag on node 17
add mug: m node 1, u new node 18, g new node 19, end flag on node 19
nodes made 20
prefix m
  i=0 prefix[i]=m cur=0 -> node 1
  collect below node 1:
    visit node 1 (m) end=0
    visit node 2 (mo) end=0
    visit node 14 (mob) end=0
    visit node 15 (mobi) end=0
    visit node 16 (mobil) end=0
    visit node 17 (mobile) end=1: word 1 of 3 is mobile
    visit node 9 (mon) end=0
    visit node 10 (moni) end=0
    visit node 11 (monit) end=0
    visit node 12 (monito) end=0
    visit node 13 (monitor) end=1: word 2 of 3 is monitor
    visit node 3 (mou) end=0
    visit node 4 (mous) end=0
    visit node 5 (mouse) end=1: word 3 of 3 is mouse
    3 found below node 5: stop
    3 found below node 4: stop
    3 found below node 3: stop
    3 found below node 2: stop
    3 found below node 1: stop
  3 suggestions after 14 visits
m     mobile monitor mouse
prefix mo
  i=0 prefix[i]=m cur=0 -> node 1
  i=1 prefix[i]=o cur=1 -> node 2
  collect below node 2:
    visit node 2 (mo) end=0
    visit node 14 (mob) end=0
    visit node 15 (mobi) end=0
    visit node 16 (mobil) end=0
    visit node 17 (mobile) end=1: word 1 of 3 is mobile
    visit node 9 (mon) end=0
    visit node 10 (moni) end=0
    visit node 11 (monit) end=0
    visit node 12 (monito) end=0
    visit node 13 (monitor) end=1: word 2 of 3 is monitor
    visit node 3 (mou) end=0
    visit node 4 (mous) end=0
    visit node 5 (mouse) end=1: word 3 of 3 is mouse
    3 found below node 5: stop
    3 found below node 4: stop
    3 found below node 3: stop
    3 found below node 2: stop
  3 suggestions after 13 visits
mo    mobile monitor mouse
prefix mou
  i=0 prefix[i]=m cur=0 -> node 1
  i=1 prefix[i]=o cur=1 -> node 2
  i=2 prefix[i]=u cur=2 -> node 3
  collect below node 3:
    visit node 3 (mou) end=0
    visit node 4 (mous) end=0
    visit node 5 (mouse) end=1: word 1 of 3 is mouse
    visit node 6 (mousep) end=0
    visit node 7 (mousepa) end=0
    visit node 8 (mousepad) end=1: word 2 of 3 is mousepad
  2 suggestions after 6 visits
mou   mouse mousepad
prefix moux
  i=0 prefix[i]=m cur=0 -> node 1
  i=1 prefix[i]=o cur=1 -> node 2
  i=2 prefix[i]=u cur=2 -> node 3
  i=3 prefix[i]=x cur=3 -> NULL: no name starts with moux, 0 suggestions
moux  (nothing)
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc1268-cost}

Building the trie costs $O(S)$, where $S$ is the total number of letters in all names, because each letter of each name is one step of `trie_add`. Memory is at most $S + 1$ nodes. On a 64-bit machine a node with 26 pointers and an int flag takes 216 bytes after padding.

For one keystroke, the walk to the prefix node costs the prefix length, at most $L$. The collection needs a careful count. Every node in an insert-only trie lies on the way to at least one stored name. So when `collect` leaves a subtree completely, that subtree has contributed a name, and every node visited before the third name is found lies on the path to one of the first three names. That is at most three paths of at most $L$ nodes each, so the collection visits at most $3L$ nodes. One keystroke costs $O(L)$, and the whole typed word costs $O(WL)$, with no factor $n$. The direct method needs $O(WnL)$ and a sort on top.

A trie that repeats the walk from the root at every keystroke does $O(L)$ extra work per letter in the walk. Keeping the current node between keystrokes removes it, which is a common follow-up.

The edge cases follow from the code. With no products, the first letter has no child and the answer is empty. If the typed text is itself a product, say `pen`, the end flag on the prefix node puts `pen` first in the list. If the typed word is longer than every product, say `pens` with only `pen` stored, the walk falls off and nothing is shown. If more than three names share the prefix, such as `aa`, `ab`, `ac` and `ad` under `a`, only `aa ab ac` appear. Names that are prefixes of each other, such as `a`, `ab` and `abc`, come out as `a`, `ab`, `abc`, shortest first.

> [!NOTE] Interview corner
> **What to say aloud.** All names with a given prefix are in the subtree under the prefix node, so I build a trie once, walk to the prefix node for each keystroke and collect from there. I visit children from `a` to `z`, so words come out sorted, and I stop after three. Building costs the total number of letters, and each keystroke costs a walk plus at most three names, independent of how many products exist.
>
> **Usual follow-ups.** Without a trie, sort the names once, binary search the first name that is at least the prefix, and read the next three while they still start with the prefix. Keeping the current node across keystrokes makes each letter an $O(1)$ step plus the collection. For the three most popular names instead of the three smallest, store a count per name and the best three at each node, which costs memory and gives a constant-time answer. For a larger alphabet, replace the child array by a hash map per node. When the user deletes a letter, walk again from the root or keep a stack of the nodes passed.
>
> **Classic mistakes.** Leaving out the early stop makes `collect` walk the whole subtree, which is harmless for five names and slow for a large catalogue. Visiting children in the wrong order gives answers that are not alphabetical. Dereferencing the missing child at the next keystroke crashes, so `suggest` returns as soon as the child is `NULL`. Writing a fourth name into `out` overflows it, which the `*k < TOP` test prevents. Forgetting to keep the prefix letters in `buf` prints only the tail of each name.

<Quiz id="q3" />

## Dropping nested folders {#lc1233}

Practise it on LeetCode: 1233. Remove Sub-Folders from the Filesystem.

A list of distinct folder paths is given. Each path starts with a slash and has lowercase folder names separated by slashes, such as `/c/d`. A folder `q` is a parent of a folder `p` when `p` starts with `q` followed by a slash. So `/a` is a parent of `/a/b`, but `/a` is not a parent of `/ab`, because the character after `/a` in `/ab` is `b`. Remove every folder that has a parent in the list, and return the rest in the given order.

Our example is `/a`, `/a/b`, `/ab`, `/c/d`, `/c/d/e`, `/c/f`. The folder `/a/b` lies inside `/a`, and `/c/d/e` lies inside `/c/d`, so both go. The folder `/ab` stays although `/a` is a text prefix of it. Four folders remain: `/a`, `/ab`, `/c/d` and `/c/f`.

### Brute force {#lc1233-brute}

Try every other folder as a possible parent of each folder. For a pair `(q, p)` the test is that `p` is longer than `q`, that `p` starts with `q`, and that the character of `p` right after `q` is a slash. Each test costs up to the path length $L$, and there are $n^2$ pairs, so the total is $O(n^2 L)$. With forty thousand paths of up to a hundred characters, that is 1.6 billion pairs, each costing up to a hundred character comparisons.

<details><summary>Brute force program</summary>

```c title="subfolders_brute.c"
#include <stdio.h>
#include <string.h>

/* 1 if folder q is a parent of p: q, then a '/', then more */
int parent_of(const char *q, const char *p)
{
    size_t lq = strlen(q);

    return strlen(p) > lq && strncmp(p, q, lq) == 0
           && p[lq] == '/';
}

/* try every other folder as a parent of folder i */
int keep_folders_brute(const char *const f[], int n,
                       int keep[])
{
    int i, j, kept = 0;

    for (i = 0; i < n; i++) {
        keep[i] = 1;
        for (j = 0; j < n; j++)
            if (j != i && parent_of(f[j], f[i]))
                keep[i] = 0;
        kept += keep[i];
    }
    return kept;
}

int main(void)
{
    const char *const f[] = { "/a", "/a/b", "/ab", "/c/d",
                              "/c/d/e", "/c/f" };
    int keep[6], i, kept;

    kept = keep_folders_brute(f, 6, keep);
    printf("%d folders stay:", kept);
    for (i = 0; i < 6; i++)
        if (keep[i])
            printf(" %s", f[i]);
    printf("\n");
    return 0;
}
```

```text output-of="subfolders_brute.c"
4 folders stay: /a /ab /c/d /c/f
```

</details>

### The key observation {#lc1233-idea}

A parent is a prefix of the path that ends exactly before a slash. Put every path into a trie whose alphabet is the 26 letters plus the slash, and set the end flag at the end of every path. The slash is an ordinary character of this trie, which is why `/a` and `/ab` split into different branches after the letter `a`.

Then walk each path again from the root. While walking, whenever the next character is a slash and the current node has its end flag set, some folder in the list ends right here, so the path is nested and is dropped. A path that is walked to the end without meeting such a moment stays. One walk per path is enough, and the order of the input does not matter because all paths are added before any is checked.

### The solution in C {#lc1233-code}

The alphabet has 27 slots, with the slash in slot 26. The helper `slot` maps a character to its slot, and `path_add` is the ordinary insertion with `slot` in place of `ch - 'a'`. The function `nested(root, p)` is the walk described above. In its loop, `cur` is the node reached after the first `i` characters of `p`. The test `p[i] == '/' && cur->end` comes before `cur` moves along `p[i]`. At the slash of `/a/b`, which is `i = 2`, `cur` is the node for `/a`, and its end flag is set. The test would be wrong after the move, because the flag sits on the node before the slash. The guard `cur != NULL` only matters if `nested` is asked about a path that was never added. The root never has its end flag, since every path has at least a slash and a letter, so the very first slash never triggers the test.

The function `keep_folders`, shown below, builds the trie from all paths, then fills `keep[i]` with the negation of `nested`, counts the kept paths, and frees the trie. The full program with `slot`, `path_add`, `nested` and `main` is in the box under it.

```c id="lc1233-core"
/* keep[i] = 1 if folder i stays; returns how many stay */
int keep_folders(const char *const f[], int n, int keep[])
{
    struct node *root = node_new();
    int i, kept = 0;

    for (i = 0; i < n; i++)
        path_add(root, f[i]);
    for (i = 0; i < n; i++) {
        keep[i] = !nested(root, f[i]);
        kept += keep[i];
    }
    trie_free(root);
    return kept;
}
```

<details><summary>Full program</summary>

```c title="subfolders.c"
#include <stdio.h>
#include <stdlib.h>

#define ALPHA 27    /* 'a' to 'z', and '/' as slot 26 */
#define SLASH 26

struct node {
    struct node *next[ALPHA];
    int end;                   /* 1: a folder path ends */
};

/* the child slot of a path character */
static int slot(char ch)
{
    return ch == '/' ? SLASH : ch - 'a';
}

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

/* add a folder path such as /a/b */
void path_add(struct node *root, const char *p)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; p[i] != '\0'; i++) {
        c = slot(p[i]);
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    cur->end = 1;
}

/* 1 if an added folder ends just before a '/' of p */
int nested(const struct node *root, const char *p)
{
    const struct node *cur = root;
    int i;

    for (i = 0; p[i] != '\0' && cur != NULL; i++) {
        if (p[i] == '/' && cur->end)
            return 1;
        cur = cur->next[slot(p[i])];
    }
    return 0;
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

/* keep[i] = 1 if folder i stays; returns how many stay */
int keep_folders(const char *const f[], int n, int keep[])
{
    struct node *root = node_new();
    int i, kept = 0;

    for (i = 0; i < n; i++)
        path_add(root, f[i]);
    for (i = 0; i < n; i++) {
        keep[i] = !nested(root, f[i]);
        kept += keep[i];
    }
    trie_free(root);
    return kept;
}

int main(void)
{
    const char *const f[] = { "/a", "/a/b", "/ab", "/c/d",
                              "/c/d/e", "/c/f" };
    int keep[6], i, kept;

    kept = keep_folders(f, 6, keep);
    printf("%d folders stay:", kept);
    for (i = 0; i < 6; i++)
        if (keep[i])
            printf(" %s", f[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc1233-out" output-of="subfolders.c"
4 folders stay: /a /ab /c/d /c/f
```

<SeeLink src="verify/see/subfolders.c" output="lc1233-out" label="Step through this in See" />

<Quiz id="q4" />

### Trace on our example {#lc1233-trace}

The build adds every path. `/a` creates nodes 1 (`/`) and 2 (`a`) and sets the flag on node #2. `/a/b` shares nodes 1 and 2 and creates node #3 (`/`) and node #4 (`b`) with the flag. `/ab` shares nodes 1 and 2 and creates node #5 (`b`) with the flag. `/c/d` shares node #1 and creates 6 (`c`), 7 (`/`) and 8 (`d`) with the flag. `/c/d/e` shares up to node #8 and creates 9 (`/`) and 10 (`e`) with the flag. `/c/f` shares up to node #7 and creates node #11 (`f`) with the flag. The trie has 12 nodes, counting the root.

Now each path is checked. For `/a` the first slash is met at the root, which has no end flag, then `a` leads to node #2. The path ends with no parent found, so it stays. For `/a/b` the walk reaches the second slash at `i = 2` with `cur` at node #2, whose flag is set, so `/a/b` is nested and is dropped. For `/ab` the walk also reaches node #2 with the flag set, but the next character is `b` and not a slash, so the test does not fire and the path stays. This is the case that a plain prefix test gets wrong. For `/c/d` the slash after `c` is met at node #6, which has no flag, and the path ends at node #8, so it stays. For `/c/d/e` the slash at `i = 4` is met at node #8 with its flag set, so it is nested. The path `/c/f` meets its slash at node #6 without a flag and ends at node #11, so it stays. The result is four folders.

<details><summary>Trace of the run</summary>

```text id="lc1233-trace" output-of="subfolders_trace.c"
add /a: / new node 1, a new node 2, end flag on node 2
add /a/b: / node 1, a node 2, / new node 3, b new node 4, end flag on node 4
add /ab: / node 1, a node 2, b new node 5, end flag on node 5
add /c/d: / node 1, c new node 6, / new node 7, d new node 8, end flag on node 8
add /c/d/e: / node 1, c node 6, / node 7, d node 8, / new node 9, e new node 10, end flag on node 10
add /c/f: / node 1, c node 6, / node 7, f new node 11, end flag on node 11
nodes made 12
check /a
  i=0 p[i]=/ cur=0 end=0: a '/' but no folder ends here -> node 1
  i=1 p[i]=a cur=1 end=0 -> node 2
  path used up, no parent found: keep
check /a/b
  i=0 p[i]=/ cur=0 end=0: a '/' but no folder ends here -> node 1
  i=1 p[i]=a cur=1 end=0 -> node 2
  i=2 p[i]=/ cur=2 end=1: a '/' after a folder end, nested
check /ab
  i=0 p[i]=/ cur=0 end=0: a '/' but no folder ends here -> node 1
  i=1 p[i]=a cur=1 end=0 -> node 2
  i=2 p[i]=b cur=2 end=1 -> node 5
  path used up, no parent found: keep
check /c/d
  i=0 p[i]=/ cur=0 end=0: a '/' but no folder ends here -> node 1
  i=1 p[i]=c cur=1 end=0 -> node 6
  i=2 p[i]=/ cur=6 end=0: a '/' but no folder ends here -> node 7
  i=3 p[i]=d cur=7 end=0 -> node 8
  path used up, no parent found: keep
check /c/d/e
  i=0 p[i]=/ cur=0 end=0: a '/' but no folder ends here -> node 1
  i=1 p[i]=c cur=1 end=0 -> node 6
  i=2 p[i]=/ cur=6 end=0: a '/' but no folder ends here -> node 7
  i=3 p[i]=d cur=7 end=0 -> node 8
  i=4 p[i]=/ cur=8 end=1: a '/' after a folder end, nested
check /c/f
  i=0 p[i]=/ cur=0 end=0: a '/' but no folder ends here -> node 1
  i=1 p[i]=c cur=1 end=0 -> node 6
  i=2 p[i]=/ cur=6 end=0: a '/' but no folder ends here -> node 7
  i=3 p[i]=f cur=7 end=0 -> node 11
  path used up, no parent found: keep
4 folders stay: /a /ab /c/d /c/f
```

</details>

### Cost and edge cases {#lc1233-cost}

Building touches every character of every path once, and the checking pass touches every character once more, so both are $O(S)$ with $S$ the total number of characters. That replaces the $O(n^2 L)$ of the pairwise method. With forty thousand paths of a hundred characters, $S$ is four million characters, so the trie method does a few million steps where the pairs need about 1.6 billion. In our example the trie has 12 nodes for 23 characters, because the shared prefixes are stored once. Memory is at most $S + 1$ nodes of 27 pointers and a flag each.

Edge cases follow from the same reasoning. A single folder stays. In the chain `/a`, `/a/b`, `/a/b/c` only `/a` stays, because the grandchild meets the end flag of `/a` before it can reach the flag of `/a/b`. The pair `/a` and `/ab` both stay. A deep folder without its parent in the list stays, such as `/a/b` alone. A child listed before its parent, as in `/x/y` then `/x`, is still dropped, since all paths are added first. The parent may itself be deep, as in `/p/q/r` and `/p/q/r/s`.

> [!NOTE] Interview corner
> **What to say aloud.** A parent is a prefix that ends exactly at a slash, so the slash has to be a character of my trie, which makes 27 slots. I add every path with an end flag, then walk every path and drop it when I stand on a slash right after an end flag. Two passes over the total characters give $O(S)$, against $n^2$ pairs.
>
> **Usual follow-ups.** The sorting method needs no trie: sort the paths, keep a path unless it starts with the last kept path followed by a slash. It costs $O(n \log n)$ comparisons of strings, and the output comes out sorted. Know both methods, because this is the most common interview answer. For folder names with digits, capitals or dots, use a hash map per node, or a trie keyed on whole names between slashes, which makes fewer and larger nodes. To count how many folders each kept folder contains, add a counter while walking.
>
> **Classic mistakes.** Testing the text prefix without the slash drops `/ab` because of `/a`. Comparing a path only with the previous one in input order fails when the input is not sorted, as in `/x/y` then `/x`. Checking the end flag after following the slash looks at the wrong node. Setting the end flag on the root treats an empty path as a folder. Checking while adding makes the answer depend on the input order, so add everything first.

<Quiz id="q5" />

## Walk down, then look {#walk-then-look}

Both problems walk down a trie and then look at what the walk found. In the suggestion problem the walk ends at the prefix node and the collection runs below it in letter order, stopping after three names. In the folder problem the walk follows a whole path and looks at each end flag just before a slash. The alphabet of a trie can be anything the problem needs, as the slash showed.
