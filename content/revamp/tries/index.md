---
title: "Tries: Trees of Letters"
slug: "tries"
date: "2026-12-14"
updated: "2026-12-14"
description: "A trie stores words as paths of letters from a root, so that words with the same beginning share nodes and a lookup costs one step per letter. This chapter builds insert, search, listing by prefix and delete in C, and weighs the trie's speed against its memory."
tags: [data-structures, trees, trie, prefix-tree, strings, c, algorithms, interview-preparation]
series: "Data Structures and Algorithms"
series_order: 36
teaches: [trie, trie-insert-search, end-of-word-flag, prefix-search-autocomplete, trie-delete, trie-space-tradeoffs, compressed-trie]
mentions: [tree-terminology, linked-representation, malloc, free, hash-set-hash-map-applications, load-factor, bst-cost-equals-height, preorder, postorder, radix-sort-lsd, unsigned-char-for-ctype, word-search-grid, two-level-paging, string-matching-problem, kmp-prefix-function]
prerequisites: [introduction-to-trees, hashing, binary-search-trees]
merged_from: []
---

A spell checker asks one question many times: is this string a word? The search box of a phone's contact list asks a second question while you type: which stored words begin with the letters typed so far? A [hash table](/hashing) answers the first question quickly, but it spreads the words over its buckets on purpose, so the words that begin with "car" lie scattered across the table and the second question means looking at every key. A [binary search tree](/binary-search-trees) of strings keeps the words in order, but each of its steps compares two whole strings.

A trie stores words letter by letter. The first letter of a word chooses a branch at the root, the second letter a branch below that, and so on, so a search uses each letter as an index and never compares two words. Words that begin the same way share the path for their common beginning, and all the words with a given beginning sit together in one subtree. This chapter builds the structure in C, with insert, search, listing by prefix and delete, and then looks at what it costs in memory and how a compressed trie reduces that cost.

**Prerequisites:** [Trees](/introduction-to-trees#terminology) for roots, children, depth and subtrees, and the C series for [strings](/strings-in-c-are-special), [dynamic memory](/dynamic-memory-in-c) and [recursion](/recursion-in-c): every loop here stops at the terminating `'\0'`, every node is a `malloc` block, and two of the operations are recursive.

## A tree of letters {#shape}

> [!DEFINITION] Trie
> A trie for a set of strings is a rooted tree in which every edge carries one letter and the edges that leave a node carry different letters. Each node stands for the string spelled by the letters on the path from the root to it, so the root stands for the empty string. A node is marked as a word end when the string it stands for belongs to the set.

The name comes from the middle of the word "retrieval". Edward Fredkin, who gave the structure its name in 1960, pronounced it like "tree"; most people now say "try" to keep the two apart. A trie is also called a prefix tree, because its nodes stand for exactly the prefixes of its words.

The running example stores six words: car, card, care, cart, cat and dog. Figure 1 shows the trie. Each node is drawn with the letter on the edge that leads into it, and the filled nodes are word ends.

![A trie with a root that holds no letter. The root has children c and d. Below c comes a, and a has two children, r and t. The r node is filled because car ends there, and it has three filled children d, e and t, for card, care and cart. The t below a is filled for cat. Below d come o and then a filled g for dog. A legend says that a filled node is one where a word ends.](figures/trie.svg)

*Figure 1. The trie of car, card, care, cart, cat and dog. The four words that begin with "car" share the path c, a, r, and car itself ends at a node that has children.*

Several properties can be read off the figure.

- The depth of a node is the length of its string. The node for car is at depth 3, and the trie is as deep as its longest word, 4 letters here.
- Words that share a prefix share the path for it. The six words have $3 + 4 + 4 + 4 + 3 + 3 = 21$ letters, and the trie has only 11 nodes, the root included. With no sharing at all, a trie needs one node per letter plus the root, so words with $S$ letters in total give at most $S + 1$ nodes.
- A word can end at a node that has children: car ends at the r node, which leads on to card, care and cart. A node with children can still end a word, so being a leaf is not the test for a word end, and every node needs a flag.
- The words that begin with a given prefix are exactly the word ends in the subtree of the prefix's node. Everything under the node for car begins with car, and nothing outside it does.

**The node in C.** For words of lowercase letters, the usual node holds an array of 26 child pointers, one per letter, and the flag. The letters themselves are never stored. A letter is the index of the pointer that leads on, so `child[2]` of a node leads to the strings that continue with c.

```c id="node"
#define ALPHA 26    // the letters 'a' to 'z'
#define MAXLEN 32   // a word has at most MAXLEN - 1 letters

struct trie {
    struct trie *child[ALPHA];   // child[c] leads on with the letter 'a' + c
    bool end;                    // true if a stored word ends here
};

// a node with no children that ends no word, or NULL if memory ran out
struct trie *new_node(void)
{
    struct trie *t = malloc(sizeof *t);
    if (t == NULL)
        return NULL;
    for (int c = 0; c < ALPHA; c++)
        t->child[c] = NULL;
    t->end = false;
    return t;
}
```

![The root node drawn as a row of 26 cells labelled a to z. The cells for c and d are shaded and hold dots with arrows down to two nodes labelled c and d. Beside the row a note says end is false, and a second note says that only c and d hold pointers and the other 24 are NULL.](figures/node.svg)

*Figure 2. The root of the running trie as the C program stores it. A letter is the index of a pointer, and only the pointers for c and d are in use.*

The index of a letter is `word[i] - 'a'`. This relies on the codes of 'a' to 'z' being consecutive, which holds in ASCII and in every encoding built on it, although the C standard promises consecutive codes only for the digits '0' to '9'. A program that reads arbitrary text must check each character before using it as an index: for 'C' the expression gives $67 - 97 = -30$, and reading `child[-30]` is undefined behaviour. The programs in this chapter accept only words of lowercase letters and refuse everything else. A trie over arbitrary bytes gives every node an array of 256 children and indexes them with the byte read as an `unsigned char`, the same care that [the C chapter on string functions](/string-functions-and-text-processing#unsigned-char) takes with the `<ctype.h>` functions.

## Inserting a word {#insert}

To insert a word, walk down from the root one letter at a time. Where the child for the next letter exists, follow it: that part of the path is shared with words already stored. Where it is missing, make a new node and store it in that slot. After the last letter, set the end flag of the node reached.

```c id="insert"
// add word; false if it has other characters or memory ran out
bool insert(struct trie *root, const char *word)
{
    if (!valid(word))
        return false;
    struct trie *cur = root;
    for (int i = 0; word[i] != '\0'; i++) {
        int c = word[i] - 'a';
        if (cur->child[c] == NULL)
            cur->child[c] = new_node();
        if (cur->child[c] == NULL)
            return false;
        cur = cur->child[c];
    }
    cur->end = true;
    return true;
}
```

The helper `valid()`, in the full program below, accepts a word of 1 to 31 letters from 'a' to 'z'. The second test of `cur->child[c]` catches a failed `malloc`. Nodes made before such a failure stay in the trie without an end flag. They hold no word, and deleting the word that failed, with the function of the [section on deletion](#delete), frees them again.

The running trie is built by inserting car, cart, cat, dog, care and card, in that order. The first word makes 3 nodes below the root. cart shares c, a and r and adds one node for t, and cat shares c and a and adds a t of its own. dog shares nothing and adds 3 nodes. care and card each add one node below r. That is $3 + 1 + 1 + 3 + 1 + 1 = 10$ new nodes, which with the root make the 11 nodes of Figure 1.

Take the moment when care is inserted, with car, cart, cat and dog already stored. The walk follows c, a and r, which exist, finds no child for e below r, makes one node for it and sets its flag. That is 4 steps for 4 letters and 1 new node, and the other words were never looked at.

<StruxReplay input="verify/strux/trie-insert-care.json" label="Watch care inserted in Strux" />

Two special cases need no code of their own. Inserting a word that is already stored follows an existing path and sets a flag that is already set, so the trie, like any set, holds each word once. Inserting a word that is a prefix of stored words, such as car into a trie that holds only cart, makes no node and only sets the flag of the r node.

**Cost.** Each letter costs one array index, one test and at most one new node, so inserting a word of length $L$ takes $\Theta(L)$ time, however many words the trie holds. Strictly, a new node costs $\Theta(\sigma)$ to clear, where $\sigma$ is the size of the alphabet, 26 here; with the alphabet fixed that is a constant. Building a trie from words with $S$ letters in total takes $\Theta(S)$ time.

<Quiz id="q1" />

## Searching and the end flag {#search}

A search follows the same path and changes nothing. It can fail in two ways: it can fall off the trie when the child for the next letter is missing, or it can reach the node of the last letter and find its end flag cleared.

```c id="search"
// true if word was inserted as a whole word
bool search(const struct trie *root, const char *word)
{
    if (!valid(word))
        return false;
    const struct trie *cur = root;
    for (int i = 0; word[i] != '\0'; i++) {
        cur = cur->child[word[i] - 'a'];
        if (cur == NULL)
            return false;       // fell off: no stored word starts so
    }
    return cur->end;            // the path exists; is it a word?
}
```

In the running trie, the search for car follows 3 pointers and returns the flag of the r node, which is set. The search for cap follows c and a, finds no child for p and fails at the third letter. The search for carts fails in the same way at the fifth letter, because the node for cart has no children. The search for ca is the case the flag exists for. The path c, a is there, because car, card, care, cart and cat all pass through it, but ca itself was never inserted, so the flag of the a node is cleared and the search returns false after 2 steps.

<StruxReplay input="verify/strux/trie-prefix-only.json" label="Watch the search for ca in Strux" />

Without the flag, a trie could not tell a stored word from the beginning of a longer one: after inserting only cart, the path for car would exist and car would seem to be stored. Some books end every word with a terminator symbol instead, such as '$' as a 27th child, and a search then checks for the terminator's child after the last letter. That stores the same information as a pointer instead of a `bool`. A node can also hold a value in place of the flag, such as a count or an index into a table, and the trie then maps strings to values in the way a hash map does.

**Cost and comparison.** A search for a word of length $L$ follows at most $L$ pointers, so it takes $O(L)$ time in the worst case whatever the number $n$ of stored words, and an unsuccessful search often stops sooner. The structures from the introduction do more work. A hash table hashes all $L$ letters and then compares the word with the keys of one bucket, letter by letter; with a good hash function and a bounded load factor that is expected $\Theta(L)$, with no worst-case guarantee. A balanced BST of strings compares the word with one stored string at each of its $O(\log n)$ levels, and each comparison may read up to $L$ letters, so a search costs $O(L \log n)$.

The full program builds the running trie, prints the number of new nodes and the total after each insertion, and runs six searches. The last one, for Car with a capital letter, is refused by `valid()`.

<details><summary>Full program</summary>

```c title="trie_basic.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define ALPHA 26    // the letters 'a' to 'z'
#define MAXLEN 32   // a word has at most MAXLEN - 1 letters

struct trie {
    struct trie *child[ALPHA];   // child[c] leads on with the letter 'a' + c
    bool end;                    // true if a stored word ends here
};

// a node with no children that ends no word, or NULL if memory ran out
struct trie *new_node(void)
{
    struct trie *t = malloc(sizeof *t);
    if (t == NULL)
        return NULL;
    for (int c = 0; c < ALPHA; c++)
        t->child[c] = NULL;
    t->end = false;
    return t;
}

// true if word has 1 to MAXLEN - 1 letters, all from 'a' to 'z'
static bool valid(const char *word)
{
    int i = 0;
    for (; word[i] != '\0'; i++)
        if (word[i] < 'a' || word[i] > 'z' || i == MAXLEN - 1)
            return false;
    return i > 0;
}

// add word; false if it has other characters or memory ran out
bool insert(struct trie *root, const char *word)
{
    if (!valid(word))
        return false;
    struct trie *cur = root;
    for (int i = 0; word[i] != '\0'; i++) {
        int c = word[i] - 'a';
        if (cur->child[c] == NULL)
            cur->child[c] = new_node();
        if (cur->child[c] == NULL)
            return false;
        cur = cur->child[c];
    }
    cur->end = true;
    return true;
}

// true if word was inserted as a whole word
bool search(const struct trie *root, const char *word)
{
    if (!valid(word))
        return false;
    const struct trie *cur = root;
    for (int i = 0; word[i] != '\0'; i++) {
        cur = cur->child[word[i] - 'a'];
        if (cur == NULL)
            return false;       // fell off: no stored word starts so
    }
    return cur->end;            // the path exists; is it a word?
}

// number of nodes in the trie under t, t included
int count_nodes(const struct trie *t)
{
    if (t == NULL)
        return 0;
    int n = 1;
    for (int c = 0; c < ALPHA; c++)
        n += count_nodes(t->child[c]);
    return n;
}

// number of child pointers in use under t, that is, not NULL
int count_links(const struct trie *t)
{
    int n = 0;
    for (int c = 0; c < ALPHA; c++)
        if (t->child[c] != NULL)
            n += 1 + count_links(t->child[c]);
    return n;
}

// give back every node under t, children before their parent
void free_trie(struct trie *t)
{
    if (t == NULL)
        return;
    for (int c = 0; c < ALPHA; c++)
        free_trie(t->child[c]);
    free(t);
}

int main(void)
{
    const char *words[] = { "car", "cart", "cat", "dog", "care", "card" };
    const char *queries[] = { "car", "ca", "cap", "carts", "dog", "Car" };
    struct trie *root = new_node();
    if (root == NULL)
        return 1;
    for (int i = 0; i < 6; i++) {
        int before = count_nodes(root);
        if (!insert(root, words[i]))
            return 1;
        int after = count_nodes(root);
        printf("insert %-5s new %d  total %d\n", words[i], after - before, after);
    }
    for (int i = 0; i < 6; i++)
        printf("search %-5s %d\n", queries[i], search(root, queries[i]));
    int n = count_nodes(root);
    printf("%d nodes of %zu bytes, %d of %d child pointers in use\n",
           n, sizeof(struct trie), count_links(root), n * ALPHA);
    free_trie(root);
    return 0;
}
```

</details>

```text output-of="trie_basic.c"
insert car   new 3  total 4
insert cart  new 1  total 5
insert cat   new 1  total 6
insert dog   new 3  total 9
insert care  new 1  total 10
insert card  new 1  total 11
search car   1
search ca    0
search cap   0
search carts 0
search dog   1
search Car   0
11 nodes of 216 bytes, 10 of 286 child pointers in use
```

The last line of the output belongs to the [section on memory](#space).

<Quiz id="q2" />

## Listing the words with a prefix {#prefix}

Autocomplete needs every stored word that begins with a prefix. The walk down the prefix is a search without the flag test: if it falls off, no word has the prefix. Otherwise it ends at the prefix's node, and the words with the prefix are exactly the word ends in that node's subtree. A depth-first walk of the subtree finds them, keeping the letters of the current path in a buffer. On the way down to child `c` it writes the letter `'a' + c` at position `depth`, and at each word end it prints the buffer.

```c id="prefix"
// print every word under t; buf[0..depth-1] spells the path to t
int collect(const struct trie *t, char buf[], int depth)
{
    int count = 0;
    if (t->end) {
        buf[depth] = '\0';
        printf(" %s", buf);
        count = 1;
    }
    for (int c = 0; c < ALPHA; c++)
        if (t->child[c] != NULL) {
            buf[depth] = 'a' + c;
            count += collect(t->child[c], buf, depth + 1);
        }
    return count;
}
```

The function `with_prefix()` in the full program walks down the prefix, copying its letters into the buffer, and then calls `collect()` on the prefix's node. The walk visits a node before its children and the children in the order a to z, a [preorder](/binary-tree-traversals#depth-first) traversal. A word is printed before every longer word that it begins, and two words that first differ at some position come in the order of the letters there, so the words come out in alphabetical order. With the prefix car the walk goes down 3 letters, prints car, card, care and cart, and returns 4. It never visits the nodes of cat or dog.

<StruxReplay input="verify/strux/trie-prefix-car.json" label="Watch the words with prefix car listed in Strux" />

The full program lists five prefixes. The prefix ca gives car, card, care, cart and cat; d gives only dog; cow gives nothing, because the walk falls off at o; and the empty prefix lists all six words in alphabetical order. Inserting words into a trie and listing them with the empty prefix is therefore a way of sorting strings. The trie groups the words by their first letter, then each group by the second letter, and so on, which is the most-significant-digit relative of the [radix sort](/sorting-lower-bound-and-linear-sorts#radix-correctness) that sorts numbers from the last digit up.

<details><summary>Full program</summary>

```c title="trie_prefix.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define ALPHA 26    // the letters 'a' to 'z'
#define MAXLEN 32   // a word has at most MAXLEN - 1 letters

struct trie {
    struct trie *child[ALPHA];   // child[c] leads on with the letter 'a' + c
    bool end;                    // true if a stored word ends here
};

// a node with no children that ends no word, or NULL if memory ran out
struct trie *new_node(void)
{
    struct trie *t = malloc(sizeof *t);
    if (t == NULL)
        return NULL;
    for (int c = 0; c < ALPHA; c++)
        t->child[c] = NULL;
    t->end = false;
    return t;
}

// true if word has 1 to MAXLEN - 1 letters, all from 'a' to 'z'
static bool valid(const char *word)
{
    int i = 0;
    for (; word[i] != '\0'; i++)
        if (word[i] < 'a' || word[i] > 'z' || i == MAXLEN - 1)
            return false;
    return i > 0;
}

// add word; false if it has other characters or memory ran out
bool insert(struct trie *root, const char *word)
{
    if (!valid(word))
        return false;
    struct trie *cur = root;
    for (int i = 0; word[i] != '\0'; i++) {
        int c = word[i] - 'a';
        if (cur->child[c] == NULL)
            cur->child[c] = new_node();
        if (cur->child[c] == NULL)
            return false;
        cur = cur->child[c];
    }
    cur->end = true;
    return true;
}

// print every word under t; buf[0..depth-1] spells the path to t
int collect(const struct trie *t, char buf[], int depth)
{
    int count = 0;
    if (t->end) {
        buf[depth] = '\0';
        printf(" %s", buf);
        count = 1;
    }
    for (int c = 0; c < ALPHA; c++)
        if (t->child[c] != NULL) {
            buf[depth] = 'a' + c;
            count += collect(t->child[c], buf, depth + 1);
        }
    return count;
}

// print the stored words that start with prefix; return how many
int with_prefix(const struct trie *root, const char *prefix)
{
    char buf[MAXLEN];
    const struct trie *cur = root;
    int i;
    for (i = 0; prefix[i] != '\0'; i++) {
        if (prefix[i] < 'a' || prefix[i] > 'z' || i == MAXLEN - 1)
            return 0;
        buf[i] = prefix[i];
        cur = cur->child[prefix[i] - 'a'];
        if (cur == NULL)
            return 0;
    }
    return collect(cur, buf, i);
}

// give back every node under t, children before their parent
void free_trie(struct trie *t)
{
    if (t == NULL)
        return;
    for (int c = 0; c < ALPHA; c++)
        free_trie(t->child[c]);
    free(t);
}

int main(void)
{
    const char *words[] = { "car", "cart", "cat", "dog", "care", "card" };
    const char *prefixes[] = { "car", "ca", "d", "cow", "" };
    struct trie *root = new_node();
    if (root == NULL)
        return 1;
    for (int i = 0; i < 6; i++)
        if (!insert(root, words[i]))
            return 1;
    for (int i = 0; i < 5; i++) {
        printf("\"%s\":", prefixes[i]);
        int n = with_prefix(root, prefixes[i]);
        printf(" (%d)\n", n);
    }
    free_trie(root);
    return 0;
}
```

```text output-of="trie_prefix.c"
"car": car card care cart (4)
"ca": car card care cart cat (5)
"d": dog (1)
"cow": (0)
"": car card care cart cat dog (6)
```

</details>

**Cost.** Walking down a prefix of length $P$ takes $O(P)$ time. The walk of the subtree visits each of its $K$ nodes once and looks at 26 child slots in each, so a listing takes $O(P + \sigma K)$ time. When the trie has no dead ends, each node of the subtree lies on the path to some word end in it, so $K$ is at most one more than the number of letters the listed words have beyond the prefix. The cost therefore depends on the size of the answer and not on the rest of the trie.

When only the number of words with a prefix is needed, the subtree walk can be avoided. Give every node a counter of the stored words whose path passes through it. Inserting a word that was not already stored adds one along its path, and deleting a word that was stored subtracts one. An insert of a word already present, or a delete of a word that is absent, leaves the counters alone, so the two functions must first find out whether the word is stored. The number of words with a prefix is then the counter of the prefix's node, found in $O(P)$ time.

<Quiz id="q3" />

## Deleting a word {#delete}

Deleting a word starts like a search: walk to the node of its last letter and clear the end flag. That alone removes the word from every search and listing, and some programs stop there. The nodes that existed only for this word are then useless, though. A node can be removed when it ends no word and has no children, and removing it may leave its parent in the same state. The recursive function below walks down to the end of the word and decides on the way back up, so that a child is freed before its parent is examined.

```c id="delete"
// remove word from the subtree under t, where t spells word[0..depth-1];
// returns t, or NULL if t was freed because it leads to no word any more
struct trie *delete_word(struct trie *t, const char *word, int depth)
{
    if (t == NULL)
        return NULL;                      // the word is not stored
    if (word[depth] == '\0')
        t->end = false;                   // the word ends here: unmark it
    else {
        int c = word[depth] - 'a';
        t->child[c] = delete_word(t->child[c], word, depth + 1);
    }
    if (depth > 0 && !t->end && no_children(t)) {
        free(t);                          // no word uses this node now
        return NULL;
    }
    return t;
}
```

Each call handles the node for the first `depth` letters of the word and returns what its parent should store in the child slot: the same node, or `NULL` once the node has been freed. The test `depth > 0` keeps the root, which stands for the empty string and must survive even when the trie holds no words. The helper `no_children()` scans the 26 slots, and the caller checks the word with `valid()` first.

Figure 3 deletes cattle from the running trie after cattle has been inserted, which added 3 nodes below the t of cat and brought the trie to 14 nodes. The calls go down 6 letters, and the deepest one clears the flag of e. On the way back up, e ends no word and has no children, so it is freed and the slot in l is set to `NULL`. That leaves l with no children, so l goes too, and then the second t. The first t ends cat, so it stays, and every node above it stays as well, since each still has a child. Three nodes are freed, and cat is still stored.

![Two vertical paths side by side. Left, before: root, c, a, t, t, l, e, where the first t is filled for cat and e is filled for cattle; a also has a filled child r. Right, after deleting cattle: root, c, a and the filled t for cat, marked kept, followed by dashed grey nodes t, l and e marked freed third, freed second and freed first.](figures/delete.svg)

*Figure 3. Deleting cattle. The flag of e is cleared at the bottom of the recursion; e, l and t are freed on the way back up, and the deletion stops at the node that ends cat.*

<StruxReplay input="verify/strux/trie-delete-cattle.json" label="Watch cattle deleted in Strux" />

Three more deletions complete the picture. Deleting car clears the flag of the r node and frees nothing, because r still leads to card, care and cart. Deleting dog frees its whole branch, d, o and g, because no other word begins with d. Deleting cow changes nothing: the walk falls off at o, the call for the missing child returns `NULL`, which was already in the slot, and the c node keeps its other child. The full program performs the four deletions in turn and then repeats four searches.

<details><summary>Full program</summary>

```c title="trie_delete.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define ALPHA 26    // the letters 'a' to 'z'
#define MAXLEN 32   // a word has at most MAXLEN - 1 letters

struct trie {
    struct trie *child[ALPHA];   // child[c] leads on with the letter 'a' + c
    bool end;                    // true if a stored word ends here
};

// a node with no children that ends no word, or NULL if memory ran out
struct trie *new_node(void)
{
    struct trie *t = malloc(sizeof *t);
    if (t == NULL)
        return NULL;
    for (int c = 0; c < ALPHA; c++)
        t->child[c] = NULL;
    t->end = false;
    return t;
}

// true if word has 1 to MAXLEN - 1 letters, all from 'a' to 'z'
static bool valid(const char *word)
{
    int i = 0;
    for (; word[i] != '\0'; i++)
        if (word[i] < 'a' || word[i] > 'z' || i == MAXLEN - 1)
            return false;
    return i > 0;
}

// add word; false if it has other characters or memory ran out
bool insert(struct trie *root, const char *word)
{
    if (!valid(word))
        return false;
    struct trie *cur = root;
    for (int i = 0; word[i] != '\0'; i++) {
        int c = word[i] - 'a';
        if (cur->child[c] == NULL)
            cur->child[c] = new_node();
        if (cur->child[c] == NULL)
            return false;
        cur = cur->child[c];
    }
    cur->end = true;
    return true;
}

// true if word was inserted as a whole word
bool search(const struct trie *root, const char *word)
{
    if (!valid(word))
        return false;
    const struct trie *cur = root;
    for (int i = 0; word[i] != '\0'; i++) {
        cur = cur->child[word[i] - 'a'];
        if (cur == NULL)
            return false;
    }
    return cur->end;
}

// true if t has no children
static bool no_children(const struct trie *t)
{
    for (int c = 0; c < ALPHA; c++)
        if (t->child[c] != NULL)
            return false;
    return true;
}

// remove word from the subtree under t, where t spells word[0..depth-1];
// returns t, or NULL if t was freed because it leads to no word any more
struct trie *delete_word(struct trie *t, const char *word, int depth)
{
    if (t == NULL)
        return NULL;                      // the word is not stored
    if (word[depth] == '\0')
        t->end = false;                   // the word ends here: unmark it
    else {
        int c = word[depth] - 'a';
        t->child[c] = delete_word(t->child[c], word, depth + 1);
    }
    if (depth > 0 && !t->end && no_children(t)) {
        free(t);                          // no word uses this node now
        return NULL;
    }
    return t;
}

// number of nodes in the trie under t, t included
int count_nodes(const struct trie *t)
{
    if (t == NULL)
        return 0;
    int n = 1;
    for (int c = 0; c < ALPHA; c++)
        n += count_nodes(t->child[c]);
    return n;
}

// give back every node under t, children before their parent
void free_trie(struct trie *t)
{
    if (t == NULL)
        return;
    for (int c = 0; c < ALPHA; c++)
        free_trie(t->child[c]);
    free(t);
}

int main(void)
{
    const char *words[] = { "car", "cart", "cat", "dog", "care", "card", "cattle" };
    const char *gone[] = { "cattle", "car", "dog", "cow" };
    const char *checks[] = { "cat", "car", "card", "dog" };
    struct trie *root = new_node();
    if (root == NULL)
        return 1;
    for (int i = 0; i < 7; i++)
        if (!insert(root, words[i]))
            return 1;
    printf("start: %d nodes\n", count_nodes(root));
    for (int i = 0; i < 4; i++) {
        int before = count_nodes(root);
        if (valid(gone[i]))
            delete_word(root, gone[i], 0);
        int after = count_nodes(root);
        printf("delete %-6s freed %d, %d nodes\n", gone[i], before - after, after);
    }
    for (int i = 0; i < 4; i++)
        printf("search %s %d\n", checks[i], search(root, checks[i]));
    free_trie(root);
    return 0;
}
```

</details>

```text output-of="trie_delete.c"
start: 14 nodes
delete cattle freed 3, 11 nodes
delete car    freed 0, 11 nodes
delete dog    freed 3, 8 nodes
delete cow    freed 0, 8 nodes
search cat 1
search car 0
search card 1
search dog 0
```

A deletion goes down $L$ levels and scans 26 slots at each node on the way back, so it takes $O(\sigma L)$ time, which is $\Theta(L)$ for a fixed alphabet. The recursion is $L + 1$ calls deep, which is harmless for words. Freeing a whole trie follows the same rule at every node: `free_trie()` in the full programs frees the children of a node before the node itself, a postorder walk, because the child pointers of a freed node can no longer be read.

<Quiz id="q4" />

> [!STRUX] Practice in Strux
> - [Search for a word](strux:topic/trie-search) has presets for a word that is found, one that falls off, a prefix that is not a word and one longer than every word; predict each result before playing it.
> - [Delete a word](strux:topic/trie-delete) has presets where only the flag changes and where a whole branch goes; predict the number of nodes freed first.
> - [Heaps and tries](strux:course/heaps-tries) goes through the trie operations in order, with a note on what to watch at each step.

## Memory: the price of direct indexing {#space}

The trie's speed comes from using each letter as an array index, and it is paid for in memory. On a typical 64-bit machine a pointer takes 8 bytes, so the 26 child pointers of a node take $26 \times 8 = 208$ bytes. The flag and the padding that rounds the structure up to a multiple of 8 bytes bring a node to 216 bytes, as the last line of the first program's output shows. The running trie uses $11 \times 216 = 2376$ bytes for 21 letters.

Most of those bytes hold `NULL`. Every node except the root has exactly one pointer leading to it, so a trie of $N$ nodes has exactly $N - 1$ pointers in use out of $26N$. The running trie uses 10 of its 286 pointers, and no trie uses more than one pointer in 26, about 3.8%. Deep nodes are the emptiest: in a large dictionary, most nodes beyond the first few letters have a single child.

The child array is one choice among several, and each trades the time of a step against the memory of a node. In the table, $\sigma$ is the size of the alphabet and $d$ the number of children a node actually has; a sorted array is searched by binary search, and a node with first-child and next-sibling links keeps its children in a linked list.

| Children as | Find a child | Memory per node |
|---|---|---|
| Array of $\sigma$ pointers | $\Theta(1)$ | $\sigma$ pointers |
| Sorted (letter, pointer) pairs | $O(\log d)$ | $d$ pairs |
| First child, next sibling | $O(d)$ | a letter, two pointers |
| Hash map per node | expected $\Theta(1)$ | about $d$ entries and overhead |

Arrays suit small alphabets and dense nodes, such as the top levels of a dictionary. Sorted arrays and sibling lists suit sparse nodes, and a hash map per node suits large alphabets such as Unicode, where an array with a slot for every possible character in every node is out of the question. Practical tries often mix them, with arrays near the root and compact nodes further down.

**A trie or a hash table?** For exact lookups alone, a hash set of strings is usually the better choice. It stores each word once, in consecutive bytes, while a search in a trie follows one pointer per letter, each to a node somewhere else in memory that may miss the cache. The trie earns its memory when the questions involve prefixes: listing or counting the words that begin with a prefix, finding the longest stored word that is a prefix of a given string, or visiting the words in sorted order. A hash table can answer a prefix question only by examining every key, or by storing every prefix of every word as an extra key.

<Quiz id="q5" />

## Compressed tries {#compressed}

In Figure 1 the nodes for c and a each have a single child and end no word, so a search passes them without any choice to make. A compressed trie, also called a radix tree, removes such nodes: every chain of nodes that have one child and no flag becomes a single edge labelled with a string. Figure 4 shows the running trie compressed. The root has two edges, ca and dog, and the node at the end of ca branches to r and t.

![A compressed trie. The root has an edge labelled ca to an unfilled node and an edge labelled dog to a filled leaf for dog. The unfilled node has an edge r to a filled node for car and an edge t to a filled leaf for cat. The car node has edges d, e and t to filled leaves for card, care and cart. A legend says that a filled node is one where a word ends and that edge labels are bold.](figures/compressed.svg)

*Figure 4. The running trie compressed, with 8 nodes instead of 11. Edges carry strings, and every node except the root ends a word or has at least two children.*

A search compares the word with the edge labels letter by letter, so it still takes $O(L)$ time once the right edge at each node has been found. An insertion sometimes splits an edge: inserting do into the trie of Figure 4 cuts the edge dog into do and g and puts a new node with its end flag set between them. A deletion does the opposite and merges two edges when it leaves a node with one child and no flag.

The gain is in the number of nodes. Because every node except the root ends a word or branches, a compressed trie of $n$ words has at most $2n$ nodes, however long the words are. The running trie has 8 nodes for 6 words, within the bound of 12.

> [!DEEPER] Going deeper: the 2n bound and radix trees in practice
> **The bound.** Every leaf of a compressed trie ends a word, because a leaf that ended none would lead to no word and would have been removed. So at most $n$ nodes end words, and there are at most $n$ leaves. In any rooted tree, the leaves outnumber the nodes that have two or more children: a tree that is a single path has one leaf and no such node, and every additional child of a node brings one more leaf. So at most $n - 1$ nodes branch without ending a word, and with the root the total is at most $n + (n - 1) + 1 = 2n$.
>
> **Labels without copies.** If each edge label is stored as a word number, a start position and a length into the original strings, the compressed trie needs $O(n)$ memory beyond the strings themselves. The suffix tree, a compressed trie of all the suffixes of a text, rests on this.
>
> **Bits as letters.** PATRICIA, described by Donald Morrison in 1968, is a compressed trie over the bits of the keys, so every node has two children. Internet routers use tries over the bits of addresses to find the longest stored prefix of a destination address, the routing rule that decides where a packet goes next. A [multi-level page table](/page-table-structures-and-sharing#two-level-paging) is a trie of the same kind: each level uses the next group of bits of the page number as an index into an array of children, exactly as a trie node uses a letter.
>
> **Ternary search trees.** A node of a ternary search tree holds one letter and three pointers: to smaller letters, to the next letter of the word, and to larger letters. Each level of the trie becomes a small BST of letters, so a node costs three pointers instead of 26.

<Quiz id="q6" />

## More uses of a trie {#interview}

A test for "does any word begin with this prefix" is the walk down the prefix without the listing. A trie can also store a value at each word end and sums the values below a prefix's node, or keep a running sum in every node. Because inserting a key that is already present replaces its old value, the update adds the difference between the new and the old value along the path, so the old value is looked up first. A trie over the bits of integers, with 2 children per node, finds the pair with the largest XOR and belongs with the [XOR problems of bit manipulation](/bit-manipulation#xor-tricks). Three more examples each add one idea to this chapter's code.

**Example 1 (wildcard search).** Store words and answer searches in which a '.' stands for any one letter. In the running trie, does c.t match a word, and does ..g? What does such a search cost?

> [!SOLUTION] Show solution
>
> 1. A letter in the pattern is followed as in `search()`. A '.' could be any letter, so the search tries every child that exists and succeeds if any of the branches succeeds:
>
>    ```c id="match"
>    // true if some stored word matches pat, where '.' stands for any letter
>    bool match(const struct trie *t, const char *pat)
>    {
>        if (t == NULL)
>            return false;
>        if (*pat == '\0')
>            return t->end;
>        if (*pat == '.') {
>            for (int c = 0; c < ALPHA; c++)
>                if (match(t->child[c], pat + 1))
>                    return true;
>            return false;
>        }
>        if (*pat < 'a' || *pat > 'z')
>            return false;
>        return match(t->child[*pat - 'a'], pat + 1);
>    }
>    ```
>
> 2. For c.t the search follows c, then tries the children of the c node for the '.', which is only a, and then follows t to the node of cat, whose flag is set: a match.
> 3. For ..g the first '.' tries c and d in that order. Below c, the second '.' leads to a, which has no child g, so that branch fails. Below d, it leads to o and then to g, which ends dog: a match.
> 4. A pattern without dots costs $O(L)$, like a search. Each dot can multiply the number of paths followed by up to 26, so a pattern with $k$ dots follows at most $26^k$ paths of length at most $L$, which is $O(26^k L)$, and never more than all the nodes in the top $L$ levels of the trie. Implementations stop at the first match, as this one does.

**Example 2 (shortest root).** Given a dictionary of roots and a sentence, replace every word of the sentence by the shortest root that is a prefix of it, and leave words with no such root unchanged. With the roots car, ca and do, what does "cards cater dogma" become?

> [!SOLUTION] Show solution
>
> 1. Insert the roots into a trie. For each word of the sentence, walk down its letters and stop at the first node whose flag is set; the letters walked so far are the shortest root. If the walk falls off or the word ends first, no root is a prefix, and the word stays.
> 2. For cards, the walk reaches c (no flag) and then a, whose flag is set because ca is a root, so cards becomes ca. The root car is longer and is never reached.
> 3. For cater, the walk stops at the same node, so cater also becomes ca. For dogma it stops at o, the end of do.
> 4. The sentence becomes "ca ca do". Building the trie costs the total length of the roots and the replacements cost the total length of the sentence. Asked for the longest root instead, the walk would remember the last flagged node and continue until it falls off, which is the longest-prefix rule of routers in the section on [compressed tries](#compressed).

**Example 3 (suggestions while typing).** Given a list of products and a search word, return after each typed letter up to three products that begin with the letters typed so far, in alphabetical order. With the six words of the running trie as products and the search word cat, what are the three lists?

> [!SOLUTION] Show solution
>
> 1. Insert the products into a trie. After each typed letter, move one node down; if the move falls off, every later list is empty.
> 2. From the current node, run `collect()` and stop as soon as three words have been found. Because the walk goes in alphabetical order, the first three words it finds are the answer.
> 3. After c the list is car, card and care, the first three of the five words below c. After ca it is the same three words. After cat only cat remains.
> 4. Each list costs the steps to the first three word ends. A common alternative sorts the products once and, for each prefix, finds the first product not smaller than it by [binary search](/binary-search); the next three products are the answer if they begin with the prefix.

Finding every word of a list in a grid of letters combines a trie of the words with a depth-first search over the grid that moves the trie cursor one letter with every step and abandons a path as soon as the trie has no child for the next letter. The search itself belongs to [backtracking](/backtracking#word-search).

<Quiz id="q7" />

A trie answers questions about many short strings at once, each query costing the length of one word. The next chapter, [string matching](/string-matching), turns to a single pattern and a long text, in which the pattern must be found at every position where it occurs. Its [Knuth-Morris-Pratt algorithm](/string-matching#prefix-function) precomputes, for each prefix of the pattern, how far a partial match can fall back, and the Aho-Corasick algorithm combines that idea with a trie of many patterns to find all of them in one pass over the text.

## Practice {#practice}

> [!NOTE] Practice
> - [The longest shared beginning](/tries-problems-1#lc14); [Prefix dictionary](/tries-problems-1#lc208)
> - [Dictionary with wildcard dots](/tries-problems-2#lc211); [Shared prefix of two number lists](/tries-problems-2#lc3043)
> - [Three suggestions per keystroke](/tries-problems-3#lc1268); [Dropping nested folders](/tries-problems-3#lc1233)
> - Harder: [Many words in a letter grid](/tries-problems-4#lc212), and all [4 Round 2 chapters](/tries-problems-4) of this pattern.
