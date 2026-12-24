---
title: "Tries, Round 2, 7: Pairs of Words Forming a Palindrome"
slug: "tries-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find every ordered pair of words in a list whose concatenation reads the same forwards and backwards. Storing the words reversed in a trie, with a short list of word numbers at some nodes, replaces the test of every pair."
tags: [data-structures, algorithms, interview-problems, tries, c]
series: "Data Structures and Algorithms"
series_order: 282
teaches: [lc336-palindrome-pairs]
mentions: [trie, trie-insert-search, end-of-word-flag, prefix-search-autocomplete]
prerequisites: [tries, tries-problems-6]
merged_from: []
---

A [trie](/tries#shape) stores a set of words as paths of letters from the root, one node for every prefix, and [inserting and searching](/tries#insert) are walks down from the root, one letter per step. A node can carry more than the [end-of-word flag](/tries#search). Earlier chapters of this series stored a count or a value there, and the previous chapter on [an autocomplete system](/tries-problems-6) kept a search count at every node. This chapter stores a word number at a node, and a small list of word numbers at some nodes.

The question is which words can be joined to form a palindrome. A trie answers questions about prefixes directly, because every word that starts with the same letters shares a path. When the words are stored backwards, the same structure also answers questions about suffixes of the original words. This chapter has one problem, a hard one, and it closes the trie problems of this series.

## Pairs forming a palindrome {#lc336}

Practise it on LeetCode: 336. Palindrome Pairs.

A list holds $n$ distinct words made of lowercase letters, and one of the words may be empty. Find every ordered pair of positions $(i, j)$ with $i \ne j$ such that the word at position $i$ followed by the word at position $j$ reads the same forwards and backwards. The pairs can be returned in any order.

The word "ordered" matters. The pair $(0, 1)$ and the pair $(1, 0)$ are different pairs, because "bat" followed by "tab" and "tab" followed by "bat" are different strings. Our example list has five words: "bat" at position 0, "tab" at position 1, "ab" at position 2, "a" at position 3 and "ba" at position 4. The answer has 8 pairs, among them "bat" + "ab" = "batab". That string is a palindrome although the two words have different lengths. The pair "a" + "ba" = "aba" works, and "ba" + "a" = "baa" does not, so the order of the two words decides the result.

### Brute force {#lc336-brute}

The direct method glues every ordered pair into one string and tests whether the string is a palindrome, with two indices that start at the two ends and move towards each other. For 5 words there are $5 \cdot 4 = 20$ ordered pairs, and 8 of them pass the test.

With $n$ words of at most $k$ letters, there are $n(n-1)$ ordered pairs, and each test reads up to $2k$ letters, so the time is $\Theta(n^2 k)$. For 1000 words of 20 letters that is almost a million pairs, each with up to 40 letters to compare. The program below does exactly this, and it prints the same 8 pairs as the solution, in the order of the position pairs.

<details><summary>Brute force program</summary>

```c title="palin_pairs_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXW 32     /* word length limit */
#define MAXP 4096   /* room for the pairs */

/* 1 if the whole string s is a palindrome */
static int pal_whole(const char *s)
{
    int lo = 0, hi = (int)strlen(s) - 1;

    while (lo < hi)
        if (s[lo++] != s[hi--])
            return 0;
    return 1;
}

/* try every ordered pair: glue the two words,
   test the glued string */
int palin_pairs_brute(const char *words[], int n,
                      int out[][2])
{
    char glued[2 * MAXW];
    int i, j, k = 0;

    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++) {
            if (i == j)
                continue;
            strcpy(glued, words[i]);
            strcat(glued, words[j]);
            if (pal_whole(glued) && k < MAXP) {
                out[k][0] = i;
                out[k][1] = j;
                k++;
            }
        }
    return k;
}

int main(void)
{
    const char *words[] = { "bat", "tab", "ab",
                            "a", "ba" };
    static int out[MAXP][2];
    int k, t;

    k = palin_pairs_brute(words, 5, out);
    for (t = 0; t < k; t++)
        printf("(%d, %d) %s + %s = %s%s\n",
               out[t][0], out[t][1],
               words[out[t][0]], words[out[t][1]],
               words[out[t][0]], words[out[t][1]]);
    printf("%d pairs\n", k);
    return 0;
}
```

```text output-of="palin_pairs_brute.c"
(0, 1) bat + tab = battab
(0, 2) bat + ab = batab
(1, 0) tab + bat = tabbat
(2, 3) ab + a = aba
(2, 4) ab + ba = abba
(3, 4) a + ba = aba
(4, 1) ba + tab = batab
(4, 2) ba + ab = baab
8 pairs
```

</details>

<Quiz id="q1" />

### The key observation {#lc336-idea}

Suppose word $a$ followed by word $b$ is a palindrome. Reading the glued string from both ends, the first letter of $a$ must equal the last letter of $b$, the second letter of $a$ must equal the second last letter of $b$, and so on. In other words, $a$ is compared with the reverse of $b$. Two cases remain, depending on which word is longer.

If $b$ is shorter than $a$, then $a$ splits into a front part $x$ and a rest $y$, where $x$ is the reverse of $b$ and $y$ is a palindrome. Take $a$ = "bat" and $b$ = "ab". The reverse of $b$ is "ba", so $x$ = "ba" and the rest $y$ = "t" is a palindrome of one letter. If $b$ is at least as long as $a$, then the reverse of $b$ starts with $a$ and continues with a rest $z$, and the glued string is a palindrome exactly when $z$ is a palindrome. Take $a$ = "a" and $b$ = "ba". The reverse of $b$ is "ab", which starts with "a" and continues with $z$ = "b". The two cases are disjoint, because they differ in the length of $b$ compared with the length of $a$. When $z$ is empty, $b$ is the reverse of $a$ exactly.

Both cases compare $a$ with reversed words, so the program stores every word reversed in a trie, with the word's position at its end node. It then walks each word $a$ forwards through that trie.

- **Shorter partner.** At every node on the way, check whether a reversed word ends there. If it does, that word is the reverse of the part of $a$ read so far, and the pair is valid when the rest of $a$ is a palindrome.
- **Partner of at least the same length.** When $a$ is used up at a node, every reversed word that passes through this node continues with a rest $z$. The pair is valid when $z$ is a palindrome. Testing this for each stored word at query time would be slow. Instead, while a reversed word is inserted, its position is added to a list at every node where the rest of the reversed word is a palindrome, and also at its end node, where the rest is empty. At the end of the walk the list at the final node holds exactly the valid partners.

<Quiz id="q2" />

### The solution in C {#lc336-code}

Each node has 26 child pointers, a field `word` that holds the position of a word whose reverse ends here (or -1), and a list `pals` of positions. Function `insert_rev` adds one reversed word $r$ of $m$ letters. Before it steps from a node to the next one, it tests whether the rest of $r$ from that letter onwards is a palindrome, and if it is, it adds the word's position to the list of the current node. After the loop, the end node gets the position in its list for the empty rest, and in its `word` field.

```c id="lc336-insert"
/* insert r, the reverse of word j (m letters);
   at every node on the way, if the rest of r is a
   palindrome, j joins that node's list */
static void insert_rev(struct node *root,
                       const char *r, int m, int j)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; i < m; i++) {
        if (is_pal(r, i, m))
            add_item(cur, j);
        c = r[i] - 'a';
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    add_item(cur, j);       /* the empty rest */
    cur->word = j;
}
```

The function `palin_pairs` has two loops. The first loop builds the trie. For each word it writes the reverse into the buffer `r` and calls `insert_rev`.

```c id="lc336-core"
/* every ordered pair (i, j), i != j, with
   words[i] + words[j] a palindrome; how many */
int palin_pairs(const char *words[], int n,
                int out[][2])
{
    struct node *root = node_new();
    const struct node *t;
    const struct item *it;
    char r[MAXW];
    int i, p, m, k = 0;

    for (i = 0; i < n; i++) {
        m = (int)strlen(words[i]);
        for (p = 0; p < m; p++)
            r[p] = words[i][m - 1 - p];
        insert_rev(root, r, m, i);
    }
```

The second loop walks every word forwards. The test `t->word >= 0` asks whether a reversed word ends at the current node, and `is_pal(w, p, m)` tests the rest of $w$ from index `p`. The tests `t->word != i` and `it->w != i` skip a word that would pair with itself, which happens for a palindromic word, because it is its own reverse. The walk stops early when the trie has no child for the next letter, so `t` becomes `NULL`: no stored word shares that many letters with $w$, so no partner can have the same length or be longer. After the loop, the list at the final node gives the partners of at least the same length, and `trie_free` releases the nodes and the list items.

```c id="lc336-core-2"
    for (i = 0; i < n; i++) {
        const char *w = words[i];
        m = (int)strlen(w);
        t = root;
        for (p = 0; p < m && t != NULL; p++) {
            if (t->word >= 0 && t->word != i
                && is_pal(w, p, m))
                add_pair(out, &k, i, t->word);
            t = t->next[w[p] - 'a'];
        }
        it = t != NULL ? t->pals : NULL;
        for (; it != NULL; it = it->next)
            if (it->w != i)
                add_pair(out, &k, i, it->w);
    }
    trie_free(root);
    return k;
}
```

The helpers `node_new`, `add_item`, `add_pair`, `is_pal` and `trie_free`, and the `main` function that runs our example, are in the Full program box. The output shows the 8 pairs found. They come in a different order from the brute force, because the solution reports them while walking each word, and the order of the pairs is free.

<details><summary>Full program</summary>

```c title="palin_pairs.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ALPHA 26    /* letters 'a' to 'z' */
#define MAXW 32     /* word length limit */
#define MAXP 4096   /* room for the pairs */

struct item {           /* a word index in a list */
    int w;
    struct item *next;
};

struct node {
    struct node *next[ALPHA];
    int word;           /* reverse ends here or -1 */
    struct item *pals;  /* passes here, rest is a
                           palindrome */
};

/* 1 if s[lo..hi-1] reads the same both ways */
static int is_pal(const char *s, int lo, int hi)
{
    hi--;
    while (lo < hi)
        if (s[lo++] != s[hi--])
            return 0;
    return 1;
}

static struct node *node_new(void)
{
    struct node *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->next[c] = NULL;
    t->word = -1;
    t->pals = NULL;
    return t;
}

static void add_item(struct node *t, int w)
{
    struct item *it = malloc(sizeof *it);

    if (it == NULL)
        exit(1);
    it->w = w;
    it->next = t->pals;
    t->pals = it;
}

static void trie_free(struct node *t)
{
    struct item *it, *nx;
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        trie_free(t->next[c]);
    for (it = t->pals; it != NULL; it = nx) {
        nx = it->next;
        free(it);
    }
    free(t);
}

/* insert r, the reverse of word j (m letters);
   at every node on the way, if the rest of r is a
   palindrome, j joins that node's list */
static void insert_rev(struct node *root,
                       const char *r, int m, int j)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; i < m; i++) {
        if (is_pal(r, i, m))
            add_item(cur, j);
        c = r[i] - 'a';
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    add_item(cur, j);       /* the empty rest */
    cur->word = j;
}

static void add_pair(int out[][2], int *k,
                     int i, int j)
{
    if (*k < MAXP) {
        out[*k][0] = i;
        out[*k][1] = j;
    }
    (*k)++;
}

/* every ordered pair (i, j), i != j, with
   words[i] + words[j] a palindrome; how many */
int palin_pairs(const char *words[], int n,
                int out[][2])
{
    struct node *root = node_new();
    const struct node *t;
    const struct item *it;
    char r[MAXW];
    int i, p, m, k = 0;

    for (i = 0; i < n; i++) {
        m = (int)strlen(words[i]);
        for (p = 0; p < m; p++)
            r[p] = words[i][m - 1 - p];
        insert_rev(root, r, m, i);
    }
    for (i = 0; i < n; i++) {
        const char *w = words[i];
        m = (int)strlen(w);
        t = root;
        for (p = 0; p < m && t != NULL; p++) {
            if (t->word >= 0 && t->word != i
                && is_pal(w, p, m))
                add_pair(out, &k, i, t->word);
            t = t->next[w[p] - 'a'];
        }
        it = t != NULL ? t->pals : NULL;
        for (; it != NULL; it = it->next)
            if (it->w != i)
                add_pair(out, &k, i, it->w);
    }
    trie_free(root);
    return k;
}

int main(void)
{
    const char *words[] = { "bat", "tab", "ab",
                            "a", "ba" };
    static int out[MAXP][2];
    int k, t;

    k = palin_pairs(words, 5, out);
    for (t = 0; t < k; t++)
        printf("(%d, %d) %s + %s = %s%s\n",
               out[t][0], out[t][1],
               words[out[t][0]], words[out[t][1]],
               words[out[t][0]], words[out[t][1]]);
    printf("%d pairs\n", k);
    return 0;
}
```

</details>

```text id="lc336-out" output-of="palin_pairs.c"
(0, 2) bat + ab = batab
(0, 1) bat + tab = battab
(1, 0) tab + bat = tabbat
(2, 3) ab + a = aba
(2, 4) ab + ba = abba
(3, 4) a + ba = aba
(4, 2) ba + ab = baab
(4, 1) ba + tab = batab
8 pairs
```

<SeeLink src="verify/see/palin_pairs.c" output="lc336-out" label="Step through this in See" />

### Trace on our example {#lc336-trace}

The build starts with an empty root, which stands for the empty path. Word 0, "bat", is inserted as its reverse "tab". The rest "tab" is not a palindrome, so nothing is added at the root. The letters create the nodes for the paths "t", "ta" and "tab". At the node "ta" the rest is "b", a palindrome, so position 0 joins the list of that node. At the end, the node "tab" gets `word` = 0 and the list [0]. Word 1, "tab", is inserted as "bat" in the same way, with nodes for "b", "ba" and "bat". Position 1 joins the list of the node "ba", because the rest there is "t", and then the node "bat" gets `word` = 1 and the list [1].

Word 2, "ab", is inserted as "ba". The path of "b" and "ba" exists already, so no new node is made. The rest at the node "b" is "a", so position 2 joins the list of that node. At the node "ba" the word ends: `word` becomes 2, and the list of that node grows to [2 1]. Word 3, "a", is its own reverse. The whole word is a palindrome, so position 3 joins the list of the root. A node for "a" is made, with `word` = 3. Word 4, "ba", is inserted as "ab". The node "a" exists, the rest "b" is a palindrome, so position 4 joins the list of the node "a", which becomes [4 3]. A node for "ab" gets `word` = 4 and the list [4]. The trie has 9 nodes. The list of the root holds position 3, and nothing reads it here, because the list is read only when the walk of a word ends at the root, which happens for an empty word, and our list has none.

The queries follow. Word 0, "bat", walks from the root to the node "b" and then to the node "ba". There `word` is 2 and the rest "t" is a palindrome, so the pair (0, 2) is reported: "bat" + "ab". The walk goes on to the node "bat", where the list is [1], so the pair (0, 1) is reported: "bat" + "tab". Word 1, "tab", walks to the node "tab", where the list is [0], and gives the pair (1, 0). Word 2, "ab", reaches the node "a" after one letter, where `word` is 3 and the rest "b" is a palindrome, so (2, 3) is reported. It ends at the node "ab" with the list [4], giving (2, 4). Word 3, "a", ends at the node "a" with the list [4 3]. Position 4 gives the pair (3, 4), and position 3 is the word itself, so it is skipped. Word 4, "ba", ends at the node "ba" with the list [2 1], which gives the pairs (4, 2) and (4, 1). The total is 8 pairs, and each of them can be checked by gluing the two words.

<details><summary>Trace of the run</summary>

```text id="lc336-trace" output-of="palin_pairs_trace.c"
insert word 0 "bat" reversed: "tab"
    rest "tab" is not a palindrome
    t: new node 1 ("t")
    rest "ab" is not a palindrome
    a: new node 2 ("ta")
    rest "b" is a palindrome: 0 joins the list of node 2 ("ta"), now [0]
    b: new node 3 ("tab")
    end: word of node 3 ("tab") = 0, the empty rest is a palindrome, list now [0]
insert word 1 "tab" reversed: "bat"
    rest "bat" is not a palindrome
    b: new node 4 ("b")
    rest "at" is not a palindrome
    a: new node 5 ("ba")
    rest "t" is a palindrome: 1 joins the list of node 5 ("ba"), now [1]
    t: new node 6 ("bat")
    end: word of node 6 ("bat") = 1, the empty rest is a palindrome, list now [1]
insert word 2 "ab" reversed: "ba"
    rest "ba" is not a palindrome
    b: node 4 ("b") exists
    rest "a" is a palindrome: 2 joins the list of node 4 ("b"), now [2]
    a: node 5 ("ba") exists
    end: word of node 5 ("ba") = 2, the empty rest is a palindrome, list now [2 1]
insert word 3 "a" reversed: "a"
    rest "a" is a palindrome: 3 joins the list of node 0 (""), now [3]
    a: new node 7 ("a")
    end: word of node 7 ("a") = 3, the empty rest is a palindrome, list now [3]
insert word 4 "ba" reversed: "ab"
    rest "ab" is not a palindrome
    a: node 7 ("a") exists
    rest "b" is a palindrome: 4 joins the list of node 7 ("a"), now [4 3]
    b: new node 8 ("ab")
    end: word of node 8 ("ab") = 4, the empty rest is a palindrome, list now [4]
nodes made 9
query word 0 "bat"
  p=0 at node 0 (""): word -1; b -> node 4
  p=1 at node 4 ("b"): word -1; a -> node 5
  p=2 at node 5 ("ba"): word 2, rest "t" is a palindrome: pair (0, 2); t -> node 6
  end at node 6 ("bat"), list [1]: pair (0, 1)
query word 1 "tab"
  p=0 at node 0 (""): word -1; t -> node 1
  p=1 at node 1 ("t"): word -1; a -> node 2
  p=2 at node 2 ("ta"): word -1; b -> node 3
  end at node 3 ("tab"), list [0]: pair (1, 0)
query word 2 "ab"
  p=0 at node 0 (""): word -1; a -> node 7
  p=1 at node 7 ("a"): word 3, rest "b" is a palindrome: pair (2, 3); b -> node 8
  end at node 8 ("ab"), list [4]: pair (2, 4)
query word 3 "a"
  p=0 at node 0 (""): word -1; a -> node 7
  end at node 7 ("a"), list [4 3]: pair (3, 4): 3 is itself, skipped
query word 4 "ba"
  p=0 at node 0 (""): word -1; b -> node 4
  p=1 at node 4 ("b"): word -1; a -> node 5
  end at node 5 ("ba"), list [2 1]: pair (4, 2): pair (4, 1)
(0, 2) bat + ab = batab
(0, 1) bat + tab = battab
(1, 0) tab + bat = tabbat
(2, 3) ab + a = aba
(2, 4) ab + ba = abba
(3, 4) a + ba = aba
(4, 2) ba + ab = baab
(4, 1) ba + tab = batab
8 pairs
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc336-cost}

Let $k$ be the longest word length. Building the trie inserts each word, and the palindrome test of the rest of a reversed word costs up to $k$ letters at each of up to $k$ positions, which is $1 + 2 + \dots + k$ letter comparisons in the worst case and $O(k^2)$ per word. Each query walk also makes one palindrome test per position, so it costs $O(k^2)$ per word as well. The list at the end node is read once per entry, and every entry except the word itself becomes an output pair. The total time is $O(n k^2 + P)$, where $P$ is the number of pairs reported. The brute force costs $\Theta(n^2 k)$. For 1000 words of 20 letters the new bound is $1000 \cdot 20^2 = 400000$ steps, against about 40 million letter comparisons for the brute force. The method wins when the words are short compared with their number.

The memory is the price. The trie has at most $nk$ nodes, each with 26 child pointers, and the lists hold at most $n(k + 1)$ entries in all, because each word adds at most one entry per node on its path and one for the empty rest. On our example, 5 words with 8 letters in total gave 9 nodes.

Edge cases that apply:

- No words, or one word. A word never pairs with itself, so the list ["a"] gives 0 pairs, and so does the list ["aba"], although "aba" is a palindrome on its own.
- The empty word. Its reverse is empty, so the root gets `word` equal to its position and the root's list collects every palindromic word. The empty word pairs with each palindromic word in both orders: the list ["", "a"] gives 2 pairs, and ["level", ""] also gives 2.
- Exact reverses. The list ["ab", "ba"] gives 2 pairs, one in each order.
- Many matches. The list ["aaa", "a", "aa"] gives 6 pairs, which is every ordered pair, because any glue of such words is a string of the letter a.
- Distinct words. The `word` field holds a single position, so two equal words would overwrite each other there. The problem promises distinct words. With duplicates the program would need a list in that field.

> [!NOTE] Interview corner
> **What to say aloud.** Testing every ordered pair costs $n^2 k$. A pair works when one word is the reverse of the other apart from a middle piece that is a palindrome. I store every word reversed in a trie, with its position at the end node, and I walk each word forwards. A stored position on the way plus a palindromic rest gives a shorter partner. The list at the end node gives the partners of at least the same length. The time is $O(n k^2)$ plus the number of pairs.
>
> **Usual follow-ups.**
> - Without a trie: put the words in a hash table. For every split of a word $w$ into a left and a right part, if the left part is a palindrome, look up the reverse of the right part, and if the right part is a palindrome, look up the reverse of the left part. The time is the same $O(n k^2)$ and the code is shorter, but an empty part is counted twice unless the code guards against it.
> - Why the two cases never overlap: the walk finds partners shorter than $w$, and the end list finds partners of length at least $|w|$.
> - Where the empty word goes: its reverse is empty, so it sits at the root, and it pairs with every palindromic word.
>
> **Classic mistakes.**
> - Pairing a word with itself. A palindromic word is its own reverse, so both tests need `!= i`.
> - Leaving out the lists on the way down. Only shorter and equal-length partners are found then, and longer partners such as "ba" for "a" are lost. On our example the answer drops from 8 pairs to 6.
> - Reporting a pair twice when both cases match, which the trie version avoids and the hash version does not.
> - Dropping the empty word from the input or from the trie.

<Quiz id="q4" />

## Reversing the words to ask about suffixes {#reverse}

A trie answers one kind of question directly, which is what the stored words start with. This chapter asked about the ends of words, since a palindrome is built from the end of the first word and the start of the second. Storing every word reversed turns the ends of the original words into the starts of the stored ones, and the same walk then answers the question. The extra idea was a list of positions at the nodes where the rest of a reversed word is a palindrome, which makes the partners of at least the same length available at the end of a walk without a further search. Together these bring the cost down from $n^2 k$ to $n k^2$ plus the pairs.

As a last exercise, run the method on ["abc", "cba", "cb", "c", ""] by hand. You should find 6 pairs, among them "cb" + "c" and "cb" + "abc". Which of them come from the walk, and which from the lists?

<Quiz id="q5" />
