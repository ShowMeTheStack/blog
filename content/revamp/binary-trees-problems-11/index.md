---
title: "Binary Trees, Round 2, 11: Saving and Rebuilding a Tree as Text"
slug: "binary-trees-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "A binary tree is written as one line of text and rebuilt exactly. The chapter uses a preorder walk with a marker for every empty place, a comma between tokens and one reading position shared by all recursive calls."
tags: [data-structures, algorithms, interview-problems, binary-trees, c]
series: "Data Structures and Algorithms"
series_order: 267
teaches: [lc297-serialize-and-deserialize-binary-tree]
mentions: [tree-recursion-pattern, tree-diameter, mirror-tree, symmetric-tree]
prerequisites: [binary-tree-problems, binary-trees-problems-10]
merged_from: []
---

Most binary tree problems are solved by one recursive pattern: handle the node, ask the same question of the left and right subtrees, and combine the answers (see [the recursion pattern](/binary-tree-problems)). This chapter has one problem, and it is a hard one on LeetCode, although the central idea is already known. In [serializing with null markers](/binary-tree-problems#serialize) a tree was written into an array of integers by a preorder walk that records a marker for every empty subtree, and read back by the same walk. Here the output must be a string, and a string brings its own difficulties: keys can be negative, keys have several digits, and the reader has to keep track of how far into the text it has got.

## Tree to text and back {#lc297}

Practise it on LeetCode: 297. Serialize and Deserialize Binary Tree.

Write two functions. `to_text` takes a binary tree whose keys are `int` values, possibly negative and possibly long, and produces one string. `from_text` takes that string and builds a tree identical to the original, with the same shape and the same keys. Any format is acceptable as long as the pair round-trips every tree, including the empty tree. The text should stay small, a few characters per node, and the program should not lose track of any memory it allocates.

Our example has root 12. Its left child is -5, which has only a left child 1. Its right child is 20, which has only a right child 25. That is 5 nodes on 3 levels. The text we will produce is

```text
12,-5,1,#,#,#,20,#,25,#,#
```

which has 11 tokens: the 5 keys and 6 markers `#`, one for each empty place. Reading this text must give the same tree back, and writing the rebuilt tree must give the same text again. The empty tree is written as `#`.

The program builds the example by hand with `new_node`. A level-order list with -1 for "no node" cannot describe this tree, because -5 is a legitimate key and -1 could be one as well. The same worry returns below when we choose the marker.

### Brute force {#lc297-brute}

The array picture of a tree puts the root at position 0 and the children of position $i$ at $2i+1$ and $2i+2$. Written as text, every position of the full tree of the same height gets a token, with `#` where no node sits. Our tree has height 3, so it takes $2^3 - 1 = 7$ positions and the text is `12,-5,20,1,#,#,25`. The reader knows each token's parent from its position, so no further markers are needed, and the round trip works.

The cost is the problem. A tree of height $h$ needs $2^h - 1$ tokens however few nodes it has. A left chain of 4 nodes already needs $2^4 - 1 = 15$ tokens for 4 keys, and a chain of 30 nodes would need over a billion. The text is exponential in the height, so this format is useful only as a check on small trees. The program below caps the height at 16 and is what the tests compare against.

<details><summary>Brute force program</summary>

```c title="tree_text_brute.c"
/* Brute force for "tree to text and back": the array picture of a tree (d30): position 0 is the root, the children
   of position i sit at 2i + 1 and 2i + 2, and EVERY position of the full tree of the same height gets a token, # when
   there is no node there. Round trips, but a tree of height h needs 2 to the power h minus 1 tokens: a chain of 30
   nodes already needs a billion. No prelude and no main: compiled inside the tester after tree_text.c (height
   capped at TB_MAXH there). */
#define TB_MAXH 16

static int tb_height(const struct node *t)
{
    int l, r;
    if (t == NULL)
        return 0;
    l = tb_height(t->left);
    r = tb_height(t->right);
    return 1 + (l > r ? l : r);
}

static void tb_fill(const struct node *t, int i,
                    int keys[], int there[])
{
    if (t == NULL)
        return;
    keys[i] = t->key;
    there[i] = 1;
    tb_fill(t->left, 2 * i + 1, keys, there);
    tb_fill(t->right, 2 * i + 2, keys, there);
}

/* slots = 2^h - 1 tokens; out[] must hold 12 slots + 8 characters; returns the number of slots, -1 if too tall */
int to_text_brute(const struct node *t, char *out, int keys[], int there[])
{
    int h = tb_height(t), slots, i, n = 0;
    if (h > TB_MAXH)
        return -1;
    slots = (1 << h) - 1;
    for (i = 0; i < slots; i++)
        there[i] = 0;
    tb_fill(t, 0, keys, there);
    for (i = 0; i < slots; i++)
        n += there[i] ? sprintf(out + n, "%d,", keys[i]) : sprintf(out + n, "#,");
    if (slots == 0)
        n = sprintf(out, "#,");
    out[n - 1] = '\0';
    return slots;
}

static struct node *tb_build(const int keys[], const int there[], int slots, int i)
{
    struct node *t;
    if (i >= slots || !there[i])
        return NULL;
    t = new_node(keys[i]);
    t->left = tb_build(keys, there, slots, 2 * i + 1);
    t->right = tb_build(keys, there, slots, 2 * i + 2);
    return t;
}

struct node *from_text_brute(const char *s, int keys[], int there[])
{
    int slots = 0;
    char *end;
    while (*s != '\0') {
        if (*s == '#') {
            there[slots++] = 0;
            s++;
        } else {
            keys[slots] = (int)strtol(s, &end, 10);
            there[slots++] = 1;
            s = end;
        }
        if (*s == ',')
            s++;
    }
    return tb_build(keys, there, slots, 0);
}
```

</details>

<Quiz id="q1" />

### The key observation {#lc297-idea}

Three decisions turn the integer array of the earlier chapter into text.

1. Preorder with a marker for every empty subtree fixes the tree uniquely. Every node has two child places. A tree with $n$ nodes has $2n$ places, and exactly $n - 1$ of them hold a child (every node except the root is somebody's child). The other $n + 1$ places are empty, so the text has $n$ keys and $n + 1$ markers, which is $2n + 1$ tokens. For our tree, $2 \cdot 5 + 1 = 11$. The marker must be something no key can be. The character `#` qualifies, while -1 does not, because keys may be negative.
2. Keys have several characters, so tokens need a separator. We write a comma after every token. Writing a key is `sprintf` with `"%d,"`. Reading one is `strtol`, which parses an optional minus sign and the digits and reports where it stopped, which is the comma.
3. Reading is the same preorder recursion, and every call has to continue where the previous call stopped. The position in the text is therefore a single variable shared by all the calls. Each call receives its address, moves it past the tokens it consumes, and returns. When the call for the left subtree returns, the position is just after that subtree's last token, which is exactly where the right subtree begins.

<Quiz id="q2" />

### The solution in C {#lc297-code}

The writer first. `write_tree` appends the text of one subtree at `out` and returns how many characters it wrote. A node writes its key and a comma, and then the left and right subtrees are written after it. `sprintf` returns the number of characters it produced, so adding that to `out` makes each piece start where the previous one ended, and the sum is the length of the whole text. An empty subtree writes `#,`. `to_text` calls `write_tree` and then overwrites the final comma with the end-of-string character.

```c id="lc297-core"
/* write t as text after out[]: preorder, one
   token per node, # for every empty subtree,
   a comma after each token; returns the
   number of characters written */
int write_tree(const struct node *t,
               char *out)
{
    int n;
    if (t == NULL)
        return sprintf(out, "#,");
    n = sprintf(out, "%d,", t->key);
    n += write_tree(t->left, out + n);
    n += write_tree(t->right, out + n);
    return n;
}

/* the whole tree as one text (no comma at
   the end); out[] needs 14 n + 2 characters
   for n nodes */
void to_text(const struct node *t,
             char *out)
{
    int n = write_tree(t, out);
    out[n - 1] = '\0';
}
```

The reader has the same shape. `read_tree` receives the address of the cursor, `const char **p`, so `*p` is the current position and `**p` is the character there. If that character is `#`, the subtree is empty: the cursor moves past the marker and its comma, and the call returns `NULL`. Otherwise `strtol(*p, &end, 10)` parses the key, including a minus sign if there is one, and sets `end` to the first character it did not use. That is the comma, and the cursor moves past it. The node is then created, and the next two calls fill its left and right children in that order.

```c id="lc297-read"
/* read one tree from the text at *p and move
   *p past it (and past the comma after it) */
struct node *read_tree(const char **p)
{
    struct node *t;
    char *end;
    if (**p == '#') {
        *p += 1;
        if (**p == ',')
            *p += 1;
        return NULL;
    }
    t = new_node((int)strtol(*p, &end, 10));
    *p = end;
    if (**p == ',')
        *p += 1;
    t->left = read_tree(p);
    t->right = read_tree(p);
    return t;
}

struct node *from_text(const char *s)
{
    return read_tree(&s);
}
```

`from_text` takes the string by value and passes the address of its own copy of the pointer, so the caller's pointer is never moved. The main function of the full program builds the example, writes it, rebuilds a copy from the text and writes the copy again.

<details><summary>Full program</summary>

```c title="tree_text.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct node {
    int key;
    struct node *left;
    struct node *right;
};

struct node *new_node(int key)
{
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    n->key = key;
    n->left = NULL;
    n->right = NULL;
    return n;
}

/* build a tree from its keys in level order;
   -1 marks an empty place, and an empty place
   has no children listed */
struct node *from_level(const int a[], int n)
{
    struct node **queue;
    struct node *root;
    struct node *p;
    int head = 0, tail = 0;
    int i;
    if (n == 0 || a[0] == -1)
        return NULL;
    queue = malloc(n * sizeof *queue);
    if (queue == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    root = new_node(a[0]);
    queue[tail++] = root;
    for (i = 1; i < n && head < tail; i += 2) {
        p = queue[head++];
        if (a[i] != -1)
            queue[tail++] = p->left = new_node(a[i]);
        if (i + 1 < n && a[i + 1] != -1)
            queue[tail++] = p->right
                = new_node(a[i + 1]);
    }
    free(queue);
    return root;
}

void free_tree(struct node *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* write t as text after out[]: preorder, one
   token per node, # for every empty subtree,
   a comma after each token; returns the
   number of characters written */
int write_tree(const struct node *t,
               char *out)
{
    int n;
    if (t == NULL)
        return sprintf(out, "#,");
    n = sprintf(out, "%d,", t->key);
    n += write_tree(t->left, out + n);
    n += write_tree(t->right, out + n);
    return n;
}

/* the whole tree as one text (no comma at
   the end); out[] needs 14 n + 2 characters
   for n nodes */
void to_text(const struct node *t,
             char *out)
{
    int n = write_tree(t, out);
    out[n - 1] = '\0';
}

/* read one tree from the text at *p and move
   *p past it (and past the comma after it) */
struct node *read_tree(const char **p)
{
    struct node *t;
    char *end;
    if (**p == '#') {
        *p += 1;
        if (**p == ',')
            *p += 1;
        return NULL;
    }
    t = new_node((int)strtol(*p, &end, 10));
    *p = end;
    if (**p == ',')
        *p += 1;
    t->left = read_tree(p);
    t->right = read_tree(p);
    return t;
}

struct node *from_text(const char *s)
{
    return read_tree(&s);
}

int main(void)
{
    struct node *t = new_node(12);
    struct node *copy;
    char text[80], again[80];

    t->left = new_node(-5);
    t->left->left = new_node(1);
    t->right = new_node(20);
    t->right->right = new_node(25);
    to_text(t, text);
    printf("text: %s\n", text);
    copy = from_text(text);
    to_text(copy, again);
    printf("rebuilt and written again: %s\n",
           strcmp(text, again) == 0 ? "the same text"
                                    : "different");
    to_text(NULL, text);
    printf("the empty tree: %s\n", text);
    free_tree(t);
    free_tree(copy);
    return 0;
}
```

</details>

```text id="lc297-out" output-of="tree_text.c"
text: 12,-5,1,#,#,#,20,#,25,#,#
rebuilt and written again: the same text
the empty tree: #
```

<SeeLink src="verify/see/tree_text.c" output="lc297-out" label="Step through this in See" />

<Quiz id="q3" />

### Trace on our example {#lc297-trace}

The program prints the text of our tree, then confirms that the copy writes the same text, and that the empty tree is the single character `#`. The trace below shows the two recursions on the same tree. Indentation is the recursion depth.

The writer visits 12, then -5, then 1. The node with key 1 has no children, so its two calls write markers, and the text is `12,-5,1,#,#,`. Back in the call for -5, the right place is empty and writes one more marker. The call for 20 comes next. Its left place is empty and writes `#`, and its right child 25 writes the key followed by two markers. The last line of the writer part shows the final text of 25 characters. Counting them: the keys 12, -5, 1, 20 and 25 take 2, 2, 1, 2 and 2 characters, the 6 markers take 6, and the 11 tokens are followed by commas except the last one, which gives 10 commas, so $9 + 6 + 10 = 25$.

The reader starts at the whole string. The first call finds the number 12, makes the root, moves past the comma and asks for the left subtree. The next call sees `-5`, and `strtol` takes both characters. The call after that reads 1. Then comes `#,#,#,`: the first marker is the left child of 1, the second is its right child, and the third is the right child of -5. Each of these calls leaves the cursor one token further, so the call for the right subtree of -5 started exactly where the left subtree ended. The calls for 20 and 25 follow in the same way. When the last marker is consumed, the cursor stands at the end of the text and the tree is complete.

<details><summary>Trace of the run</summary>

```text id="lc297-trace" output-of="tree_text_trace.c"
serialize:
write(12): add 12, text so far "12,"
  write(-5): add -5, text so far "12,-5,"
    write(1): add 1, text so far "12,-5,1,"
      write(NULL): add #, text so far "12,-5,1,#,"
      write(NULL): add #, text so far "12,-5,1,#,#,"
    write(NULL): add #, text so far "12,-5,1,#,#,#,"
  write(20): add 20, text so far "12,-5,1,#,#,#,20,"
    write(NULL): add #, text so far "12,-5,1,#,#,#,20,#,"
    write(25): add 25, text so far "12,-5,1,#,#,#,20,#,25,"
      write(NULL): add #, text so far "12,-5,1,#,#,#,20,#,25,#,"
      write(NULL): add #, text so far "12,-5,1,#,#,#,20,#,25,#,#,"
text: "12,-5,1,#,#,#,20,#,25,#,#" (25 characters)
deserialize:
read at "12,-5,1,#,#,#,20,#,25,#,#": the number 12, new node, the root
  read at "-5,1,#,#,#,20,#,25,#,#": the number -5, new node, left child
    read at "1,#,#,#,20,#,25,#,#": the number 1, new node, left child
      read at "#,#,#,20,#,25,#,#": # means empty, left child
      read at "#,#,20,#,25,#,#": # means empty, right child
    read at "#,20,#,25,#,#": # means empty, right child
  read at "20,#,25,#,#": the number 20, new node, right child
    read at "#,25,#,#": # means empty, left child
    read at "25,#,#": the number 25, new node, right child
      read at "#,#": # means empty, left child
      read at "#": # means empty, right child
cursor at the end: "" (empty), tree rebuilt
```

</details>

### Cost and edge cases {#lc297-cost}

**Time.** Both recursions make one call per node and one per empty place, which is $2n + 1$ calls. Each call handles one token of at most 12 characters, so writing and reading take $O(n)$ time. The brute force took $2^h - 1$ tokens instead.

**Space.** The text has at most 12 characters per key, since the longest `int`, $-2147483648$, has 11 characters plus a comma, and 2 characters per marker. With $n$ keys and $n + 1$ markers that is at most $12n + 2(n+1) = 14n + 2$ characters, which is the size `to_text` documents for its buffer. Reading allocates the $n$ nodes and uses stack space proportional to the height of the tree.

**Edge cases.**
- The empty tree writes `#`, and `read_tree` returns `NULL` on it.
- A single node writes `7,#,#`, with two markers.
- A negative key is part of its token, as in `-7,#,#`. A key equal to -1 is harmless because the marker is `#`.
- Equal keys cause no trouble, because the markers carry the shape and the keys are never used to decide it.
- A very long chain gives a recursion as deep as the tree, both ways. That is fine for moderate heights, and the follow-up questions below deal with the extreme case.

> [!NOTE] Interview corner
> **Say aloud.** "Preorder with a marker for every empty subtree rebuilds the tree: $n$ keys and $n + 1$ markers. I use `#` as the marker because keys can be negative, and a comma between tokens because keys have several digits. Writing is one recursion with `sprintf`. Reading is the same recursion with `strtol`, and the position in the text is one variable shared by all calls through its address. Both directions are $O(n)$, and the text has at most $14n + 2$ characters."
>
> **Follow-ups.**
> - Level order instead of preorder? Use a queue in both directions and write `#` for every missing child of a real node. For our tree the text is `12,-5,20,1,#,#,25,#,#,#,#`, again with 11 tokens, and this is the format many online judges print. Both formats work because they tell the reader, for every node, whether each child exists, in a fixed order.
> - Postorder? It works if the reader goes from the end of the text backwards. Inorder alone does not work even with markers, because the root sits in the middle and nothing says where.
> - A binary search tree? Preorder of the keys alone is enough, since each key's side follows from the ordering, and the text has only $n$ tokens.
> - Keys that are strings, or that may contain the separator? Write a length before each token, such as `5:hello`.
> - A tree so deep that recursion overflows the stack? Use level order, or write the reader with an explicit stack.
>
> **Classic mistakes.**
> - Using -1 as the marker when keys may be negative.
> - Writing no separator: `12-51` cannot be split into 12, -5 and 1.
> - Passing the cursor by value. The right subtree then reads the same tokens as the left one, and the tree comes back wrong.
> - Forgetting to skip the comma after a token or a marker. `strtol` then sees the comma, returns 0, and a node with key 0 appears.
> - Allocating a buffer too small for negative, long keys.
> - Presenting the exponential array format as the answer.

<Quiz id="q4" />

## A marker, a comma and a cursor {#close}

A tree leaves memory as text when three things are decided: a marker that no key can equal, a separator between tokens, and one reading position shared by every recursive call. With those, the preorder walk writes $2n + 1$ tokens and reads them back in $O(n)$ time.

As a last exercise, write the text of the tree whose root is 4, with a left child 2 and nothing else, and then read your own text back with the trace above as a guide. The answer is `4,2,#,#,#`: the keys 4 and 2, the two markers of the node with key 2, and the marker for the empty right place of the root.
