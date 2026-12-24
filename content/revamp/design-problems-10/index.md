---
title: "Design, Round 2, 10: Packing Strings into One Text and Iterator over Nested Lists"
slug: "design-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two design problems on one theme: write a list of strings into a single text that decodes back exactly by putting a length before each string, and build an iterator over a nested list with an explicit stack of positions."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 249
teaches: [lc271-encode-and-decode-strings, lc341-flatten-nested-list-iterator]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-9]
merged_from: []
---

Every design problem so far followed one recipe: list the operations, find the one that is called most often, choose the structure whose cheap operations match it, and state the cost of each operation. [Open addressing](/open-addressing) supplied the hash tables behind several of those designs, and the [previous chapter](/design-problems-9) keyed a file system by its paths. The two designs in this chapter are of a different kind. The first designs a text format, so that a list of strings can be written as one string and recovered exactly. The second designs a walk, an iterator that hands out the integers of a nested list one at a time and uses a [stack](/introduction-to-stacks#more-uses) in place of recursion.

Both designs rest on the same decision. The format is arranged so that the decoder never searches for a boundary, and the walk is arranged so that the iterator never looks ahead further than it must.

## Packing strings into one text {#lc271}

Practise it on LeetCode: 271. Encode and Decode Strings.

A client has a list of strings and must send it to a server as one single string. The server must rebuild exactly the same list, with the same strings in the same order. The strings may be empty and may contain any character, so no character can be reserved as a separator. Our example list has five strings: `dsa`, the empty string, `in#c`, `42` and a five-letter word as the last string. The empty string and the `#` inside `in#c` are there on purpose, because they break the obvious ideas.

### Brute force {#lc271-brute}

The first idea is to join the strings with a comma. It fails as soon as a string contains a comma: the list `a,b` and `c` becomes the text `a,b,c`, and a decoder that splits at commas returns 3 strings instead of 2.

The usual repair is escaping. Every comma or backslash inside a string gets a backslash in front of it, and every string is followed by a comma. The program below does this. On our example the text starts `dsa,,in#c,42,`, continues with the five-letter word and ends with a comma, 19 characters in all: 14 characters of content and one comma for each of the 5 strings. The decoder must look at every character to tell a real comma from an escaped one, and it needs a scratch buffer to assemble each string. Both directions take time proportional to the total number of characters, so the scheme is correct and cheap in the big-O sense. Its weakness is that the encoder can double the text (a string made only of commas becomes twice as long) and that the decoder inspects and branches on every character of the content.

<details><summary>Brute force program</summary>

```c title="pack_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Brute force: the separator idea, repaired.
   Every string ends with a ',' and any ','
   or '\' inside it is escaped with a '\'.
   The decoder must look at EVERY character
   to tell a real ',' from an escaped one. */

char *packb_encode(char *const strs[], int n)
{
    int i, total = 1;
    const char *s;
    char *text, *p;
    for (i = 0; i < n; i++)
        for (s = strs[i]; *s != '\0'; s++)
            total += (*s == ',' || *s == '\\')
                     ? 2 : 1;
    total += n;              /* the commas */
    text = (char *)malloc((size_t)total);
    if (text == NULL)
        exit(1);
    p = text;
    for (i = 0; i < n; i++) {
        for (s = strs[i]; *s != '\0'; s++) {
            if (*s == ',' || *s == '\\')
                *p++ = '\\';
            *p++ = *s;
        }
        *p++ = ',';
    }
    *p = '\0';
    return text;
}

int packb_decode(const char *text, char ***out)
{
    const char *p = text;
    char **strs = NULL, *buf, *q;
    int n = 0, cap = 0;
    buf = (char *)malloc(strlen(text) + 1);
    if (buf == NULL)
        exit(1);
    while (*p != '\0') {
        q = buf;
        while (*p != ',') {  /* one string */
            if (*p == '\\')
                p++;
            *q++ = *p++;
        }
        *q = '\0';
        p++;                 /* the comma */
        if (n == cap) {
            cap = cap ? 2 * cap : 4;
            strs = (char **)realloc(strs,
                (size_t)cap * sizeof(char *));
            if (strs == NULL)
                exit(1);
        }
        strs[n] = (char *)malloc(strlen(buf) + 1);
        if (strs[n] == NULL)
            exit(1);
        strcpy(strs[n], buf);
        n++;
    }
    free(buf);
    *out = strs;
    return n;
}

void packb_free(char **strs, int n)
{
    int i;
    for (i = 0; i < n; i++)
        free(strs[i]);
    free(strs);
}

int main(void)
{
    char *in[] = { "dsa", "", "in#c", "42", "hindi" };
    char *text, **back;
    int n, i;
    text = packb_encode(in, 5);
    printf("encode -> \"%s\" (%lu chars)\n", text,
           (unsigned long)strlen(text));
    n = packb_decode(text, &back);
    printf("decode -> %d strings:", n);
    for (i = 0; i < n; i++)
        printf(" \"%s\"", back[i]);
    printf("\n");
    packb_free(back, n);
    free(text);
    return 0;
}
```

```text output-of="pack_brute.c"
encode -> "dsa,,in#c,42,hindi," (19 chars)
decode -> 5 strings: "dsa" "" "in#c" "42" "hindi"
```

</details>

### The key observation {#lc271-idea}

The decoder needs to know where a string ends before it reads the string. A number written in front of the string provides that. Each string is written as its length in decimal, then a `#`, then its characters, so `dsa` becomes `3#dsa`. To decode, read digits up to the `#`, which gives the length. Copy exactly that many characters, and the decoder stands on the first character of the next piece.

The characters inside a string are never examined, so they may be anything, including `#` and digits. In the piece `4#in#c` the decoder reads the 4, steps over the `#`, copies the four characters `in#c` and moves on, and the `#` inside the content is never treated as a marker. The `#` that follows the length only tells the digits where to stop; any non-digit would do the same job. This is how real network protocols frame a message: a length header, then the payload.

The cost in size is small. Our text has 24 characters: the same 14 characters of content, 5 digits and 5 marks. Each string pays for the digits of its length plus one.

<Quiz id="q1" />

### The solution in C {#lc271-code}


Encoding makes two passes over the list. The first pass adds up the size of the output so that one `malloc` of exactly the right size is enough. A string of length $len$ occupies the digits of $len$, one `#` and $len$ characters, and the total starts at 1 for the terminating zero byte. A small helper, `digits`, counts the decimal digits of a number; it is in the Full program box together with the rest of the program, and so are the function that frees the result and the `main` that runs our example. The second pass writes the pieces. `sprintf` writes the length and the `#` and returns how many characters it wrote, so `p` moves past them, and `memcpy` copies the content by count and `p` moves again. Copying by count matters: the content of a string is never searched for its end.

```c id="lc271-core"
/* one text for the n strings (malloc'd) */
char *pack_encode(char *const strs[], int n)
{
    int i, len, total = 1;
    char *text, *p;
    for (i = 0; i < n; i++) {
        len = (int)strlen(strs[i]);
        total += digits(len) + 1 + len;
    }
    text = (char *)malloc((size_t)total);
    if (text == NULL)
        exit(1);
    p = text;
    for (i = 0; i < n; i++) {
        len = (int)strlen(strs[i]);
        p += sprintf(p, "%d#", len);
        memcpy(p, strs[i], (size_t)len);
        p += len;
    }
    *p = '\0';
    return text;
}
```

The remaining code is the loop of `pack_decode`. Before the loop, the function sets `p` to the start of the text and declares the array of results, the number of strings found so far and the capacity of the array. After the loop it stores the array through `out` and returns the count.

```c id="lc271-core2"
    while (*p != '\0') {
        len = 0;
        while (*p != '#') {
            len = len * 10 + (*p - '0');
            p++;
        }
        p++;                 /* skip the # */
        if (n == cap) {
            cap = cap ? 2 * cap : 4;
            strs = (char **)realloc(strs,
                (size_t)cap * sizeof(char *));
            if (strs == NULL)
                exit(1);
        }
        strs[n] = (char *)malloc((size_t)len + 1);
        if (strs[n] == NULL)
            exit(1);
        memcpy(strs[n], p, (size_t)len);
        strs[n][len] = '\0';
        n++;
        p += len;            /* the jump */
    }
```

Inside the loop, the inner `while` reads the digits and builds the length with `len * 10 + digit`, which stops on the `#`. The line `p++` steps over the `#`. The `if (n == cap)` block doubles the array of results when it is full. Then the string is copied out with `memcpy` into a buffer of `len + 1` bytes, closed with a zero byte, and `p += len` is the jump over the content to the next length. The loop ends when `p` reaches the end of the text, so an empty text gives 0 strings. The program in the box encodes our example and decodes it again, and its output follows.

<details><summary>Full program</summary>

```c title="pack.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Every string is written as its length,
   a '#', then its characters. The decoder
   reads the number, skips the '#', and
   JUMPS over that many characters: the
   content is never searched, so any
   character, even '#' or a digit, may
   appear inside a string. */

static int digits(int v)
{
    int d = 1;
    while (v >= 10) {
        v /= 10;
        d++;
    }
    return d;
}

/* one text for the n strings (malloc'd) */
char *pack_encode(char *const strs[], int n)
{
    int i, len, total = 1;
    char *text, *p;
    for (i = 0; i < n; i++) {
        len = (int)strlen(strs[i]);
        total += digits(len) + 1 + len;
    }
    text = (char *)malloc((size_t)total);
    if (text == NULL)
        exit(1);
    p = text;
    for (i = 0; i < n; i++) {
        len = (int)strlen(strs[i]);
        p += sprintf(p, "%d#", len);
        memcpy(p, strs[i], (size_t)len);
        p += len;
    }
    *p = '\0';
    return text;
}

/* the strings back; returns how many and
   fills *out with a malloc'd array */
int pack_decode(const char *text, char ***out)
{
    const char *p = text;
    char **strs = NULL;
    int n = 0, cap = 0, len;
    while (*p != '\0') {
        len = 0;
        while (*p != '#') {
            len = len * 10 + (*p - '0');
            p++;
        }
        p++;                 /* skip the # */
        if (n == cap) {
            cap = cap ? 2 * cap : 4;
            strs = (char **)realloc(strs,
                (size_t)cap * sizeof(char *));
            if (strs == NULL)
                exit(1);
        }
        strs[n] = (char *)malloc((size_t)len + 1);
        if (strs[n] == NULL)
            exit(1);
        memcpy(strs[n], p, (size_t)len);
        strs[n][len] = '\0';
        n++;
        p += len;            /* the jump */
    }
    *out = strs;
    return n;
}

void pack_free(char **strs, int n)
{
    int i;
    for (i = 0; i < n; i++)
        free(strs[i]);
    free(strs);
}

int main(void)
{
    char *in[] = { "dsa", "", "in#c", "42", "hindi" };
    char *text, **back;
    int n, i;
    text = pack_encode(in, 5);
    printf("encode -> \"%s\" (%lu chars)\n", text,
           (unsigned long)strlen(text));
    n = pack_decode(text, &back);
    printf("decode -> %d strings:", n);
    for (i = 0; i < n; i++)
        printf(" \"%s\"", back[i]);
    printf("\n");
    pack_free(back, n);
    free(text);
    return 0;
}
```

</details>

```text id="lc271-out" output-of="pack.c"
encode -> "3#dsa0#4#in#c2#425#hindi" (24 chars)
decode -> 5 strings: "dsa" "" "in#c" "42" "hindi"
```

<SeeLink src="verify/see/pack.c" output="lc271-out" label="Step through this in See" />

### Trace on our example {#lc271-trace}

Encoding goes through the five strings in order and appends a piece for each. The string `dsa` has length 3, so `3#dsa` is written and the text has 5 characters. The empty string has length 0 and writes `0#`, which brings the text to 7 characters. The string `in#c` has length 4 and writes `4#in#c`, giving 13 characters. The string `42` writes `2#42`, giving 17, and the five-letter word writes the digit 5, the marker and its letters, giving the final 24.

Decoding walks the same text with the position `p`. At `p = 0` the digit 3 is read, the `#` is skipped, three characters `dsa` are copied and `p` jumps to 5. At 5 the length is 0, nothing is copied and `p` moves to 7. At 7 the length is 4, the four characters `in#c` are copied, and `p` jumps over them to 13. At 13 the string `42` has length 2 and `p` becomes 17. At 17 the length is 5, the last word is copied and `p` reaches 24, the end of the text. The loop stops with 5 strings. The two characters `42` inside the text sit right after a `2#`, which is why the decoder never mistakes them for a length.

<details><summary>Trace of the run</summary>

```text id="lc271-trace" output-of="pack_trace.c"
encode 5 strings: "dsa" "" "in#c" "42" "hindi"
  string 1 "dsa": length 3 -> write "3#" then 3 chars; text so far: "3#dsa"
  string 2 "": length 0 -> write "0#" then 0 chars; text so far: "3#dsa0#"
  string 3 "in#c": length 4 -> write "4#" then 4 chars; text so far: "3#dsa0#4#in#c"
  string 4 "42": length 2 -> write "2#" then 2 chars; text so far: "3#dsa0#4#in#c2#42"
  string 5 "hindi": length 5 -> write "5#" then 5 chars; text so far: "3#dsa0#4#in#c2#425#hindi"
  encoded text: "3#dsa0#4#in#c2#425#hindi" (24 chars)
decode "3#dsa0#4#in#c2#425#hindi":
  at p=0: digits "3" -> len 3, skip '#', take 3 chars "dsa", jump to p=5
  at p=5: digits "0" -> len 0, skip '#', take 0 chars "", jump to p=7
  at p=7: digits "4" -> len 4, skip '#', take 4 chars "in#c", jump to p=13
  at p=13: digits "2" -> len 2, skip '#', take 2 chars "42", jump to p=17
  at p=17: digits "5" -> len 5, skip '#', take 5 chars "hindi", jump to p=24
  p at the end of the text: 5 strings
  decode -> "dsa" "" "in#c" "42" "hindi"
```

</details>

### Cost and edge cases {#lc271-cost}

Let $L$ be the total number of characters in all the strings and $n$ the number of strings. The text has $L$ characters of content plus, for each string, the digits of its length and one `#`. A string of fewer than 1000 characters adds at most 3 digits and the `#`, and a string of 1200 characters adds 4 digits and the `#`.

Encoding reads each string once with `strlen` to size the output and once more to copy it, so it takes $O(L + n)$ time. Decoding is one pass: for each piece it reads the digits and the `#`, and then copies the content in one block. It never moves backwards and never inspects a content character, so it also takes $O(L + n)$ time. The memory is the text plus the copies of the strings that decoding returns, and no scratch buffer is needed. The escaping scheme has the same big-O time but must test every character and may double the text.

The edge cases show why each part of the format is there.

- An empty list encodes to the empty text, and the empty text decodes to 0 strings.
- A list holding one empty string encodes to `0#`, which has 2 characters. It differs from the empty text, and this is why an empty string must still write its length.
- A string that starts with digits, such as `42`, becomes `2#42`. Without the `#` the text `242` could mean a length of 242 or a length of 2 followed by `42`.
- A string made only of `#` characters, such as `##`, becomes `2###`. The decoder reads the 2, steps over the first `#` and copies the other two as content.
- A C string cannot hold a zero byte. A protocol for arbitrary bytes passes the length separately and copies with `memcpy`, which the same format allows.

> [!NOTE] Interview corner
> **Say aloud.** "A separator can appear inside the data, so I write the length first. Each string is its length, a marker and then its characters. The decoder parses the number and jumps over that many characters, so the content is opaque and any character is allowed. Encode and decode are each one pass, $O(L + n)$ in time."
>
> **Usual follow-ups.** Why a plain delimiter fails and what escaping costs. A fixed-width binary length header, as network protocols use, compared with decimal digits and a marker. How a decoder detects truncated input: fewer than $len$ characters remain after a length. Counting bytes rather than characters for Unicode text. Packing nested lists with the same idea applied twice, a count and then each element with its length.
>
> **Classic mistakes.** Joining with a character that can occur in the data. Decoding with `strlen` or `strstr` on the content, which searches and stops at a zero byte. Skipping the `#` wrongly or jumping `len - 1` instead of `len`. Writing no length for an empty string, so that an empty list and a list of one empty string look the same. Omitting the marker after the length, which makes `242` ambiguous.

<Quiz id="q2" />

## An iterator over a nested list {#lc341}

Practise it on LeetCode: 341. Flatten Nested List Iterator.

A nested list is a list whose elements are integers or further nested lists, to any depth. The task is an iterator with two operations. `hasNext` tells whether another integer remains, and `next` returns it. The integers come out in the order in which they appear when the brackets are ignored, and an empty list at any depth contributes nothing. Our example is `[1,[4,[6]],[],[[]],2]`. Its integers, in order, are 1, 4, 6 and 2, and after that `hasNext` answers no. The caller may call `hasNext` any number of times between calls to `next`, and may call `next` only after `hasNext` has said yes. In the C programs a list is a node with its items, and an integer is a node that holds a value.

### Brute force {#lc341-brute}

The direct solution flattens the whole structure into an array when the iterator is created. A recursive walk visits every element and copies each integer into the array; afterwards `hasNext` asks whether the position has reached the end and `next` returns the value at the position and moves on. For our example the array is 1, 4, 6, 2.

This takes time and memory proportional to $N$, the number of integers, before the first value is handed out. For small inputs that is fine. If the list holds a million integers and the caller reads only the first two, the iterator has still done all the work and holds all the memory. It also cannot work on a list that is produced lazily. It is worth saying this first in an interview and then moving to the version that does the work on demand.

<details><summary>Brute force program</summary>

```c title="nested_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: flatten the whole nested
   list into an array up front (a recursive
   walk), then hand out the array one value
   at a time. All the work, and all the
   memory, is spent before the first next. */
typedef struct NLB {
    int is_int, val;
    struct NLB **item;
    int n;
} NLB;

typedef struct {
    int *flat;
    int n, pos, cap;
} IterB;

static void flatten(IterB *it, const NLB *x)
{
    int i;
    if (x->is_int) {
        if (it->n == it->cap) {
            it->cap = it->cap ? 2 * it->cap : 8;
            it->flat = (int *)realloc(it->flat,
                (size_t)it->cap * sizeof(int));
            if (it->flat == NULL)
                exit(1);
        }
        it->flat[it->n++] = x->val;
        return;
    }
    for (i = 0; i < x->n; i++)
        flatten(it, x->item[i]);
}

void itb_init(IterB *it, const NLB *root)
{
    it->flat = NULL;
    it->n = 0;
    it->pos = 0;
    it->cap = 0;
    flatten(it, root);
}

int itb_has_next(const IterB *it)
{
    return it->pos < it->n;
}

int itb_next(IterB *it)
{
    return it->flat[it->pos++];
}

void itb_free(IterB *it)
{
    free(it->flat);
}

/* ---- the same text parser, for the brute force's own node type ---- */

static NLB *nlb_new(void)
{
    NLB *x = (NLB *)calloc(1, sizeof(NLB));
    if (x == NULL)
        exit(1);
    return x;
}

static void nlb_add(NLB *list, NLB *x)
{
    list->item = (NLB **)realloc(list->item,
        (size_t)(list->n + 1) * sizeof(NLB *));
    if (list->item == NULL)
        exit(1);
    list->item[list->n++] = x;
}

NLB *nlb_parse(const char **s)
{
    NLB *x = nlb_new();
    int neg = 0;
    if (**s == '[') {
        (*s)++;
        while (**s != ']') {
            if (**s == ',')
                (*s)++;
            nlb_add(x, nlb_parse(s));
        }
        (*s)++;
        return x;
    }
    x->is_int = 1;
    if (**s == '-') {
        neg = 1;
        (*s)++;
    }
    while (**s >= '0' && **s <= '9')
        x->val = x->val * 10 + (*(*s)++ - '0');
    if (neg)
        x->val = -x->val;
    return x;
}

void nlb_free(NLB *x)
{
    int i;
    for (i = 0; i < x->n; i++)
        nlb_free(x->item[i]);
    free(x->item);
    free(x);
}

int main(void)
{
    const char *text = "[1,[4,[6]],[],[[]],2]";
    NLB *root = nlb_parse(&text);
    IterB it;
    itb_init(&it, root);
    printf("%s ->", "[1,[4,[6]],[],[[]],2]");
    while (itb_has_next(&it))
        printf(" %d", itb_next(&it));
    printf("\n");
    itb_free(&it);
    nlb_free(root);
    return 0;
}
```

```text output-of="nested_brute.c"
[1,[4,[6]],[],[[]],2] -> 1 4 6 2
```

</details>

### The key observation {#lc341-idea}

A recursive flattening keeps, on the call stack, one frame for each list that is currently open, and each frame remembers its list and how far it has got. The iterator can keep exactly those frames in a stack of its own. This is the same replacement of recursion by an explicit stack as in the [iterative traversal of a tree](/binary-tree-traversals#iterative-inorder).

`hasNext` looks at the top frame and repeats until it can answer.

- If the list of the top frame is finished, pop the frame.
- If the next item of that list is itself a list, advance the index of the frame and push the new list with its index at 0.
- If the next item is an integer, stop: the answer is yes, and the integer is waiting.

`next` returns the integer that `hasNext` left waiting and advances the index of the top frame. Empty lists are skipped inside `hasNext`, because only there can the iterator know that a list has nothing in it. Calling `hasNext` twice in a row is harmless: the second call finds the integer already on top and changes nothing.

<Quiz id="q3" />

### The solution in C {#lc341-code}


A frame holds a pointer to a list and an index into it. The iterator holds an array of frames used as a stack, with its top and capacity. `push` grows the array when it is full and writes a new frame with the index at 0. `it_init` pushes the whole list, so the root is handled like every other list and needs no special case. The code that builds a nested list from text sits in the Full program box, since it only prepares the input.

```c id="lc341-frames"
typedef struct {
    const NL *list;
    int i;
} Frame;

typedef struct {
    Frame *st;
    int top, cap;
} Iter;

static void push(Iter *it, const NL *list)
{
    if (it->top == it->cap) {
        it->cap = it->cap ? 2 * it->cap : 8;
        it->st = (Frame *)realloc(it->st,
            (size_t)it->cap * sizeof(Frame));
        if (it->st == NULL)
            exit(1);
    }
    it->st[it->top].list = list;
    it->st[it->top].i = 0;
    it->top++;
}
```

The two operations follow. `it_has_next` is the loop described above, and `it_next` is two lines.

```c id="lc341-core"
/* 1 when an integer is waiting on top */
int it_has_next(Iter *it)
{
    Frame *f;
    const NL *x;
    while (it->top > 0) {
        f = &it->st[it->top - 1];
        if (f->i == f->list->n) {
            it->top--;       /* list is done */
            continue;
        }
        x = f->list->item[f->i];
        if (x->is_int)
            return 1;
        f->i++;              /* enter the list */
        push(it, x);
    }
    return 0;
}

/* call only after it_has_next said 1 */
int it_next(Iter *it)
{
    Frame *f = &it->st[it->top - 1];
    return f->list->item[f->i++]->val;
}
```

In `it_has_next` the test `f->i == f->list->n` finds a finished list, and `it->top--` pops it. When the item at the index is an integer the function returns 1 and leaves the frame untouched. Otherwise the item is a list: `f->i++` moves the parent past it first, and then `push` enters it. Advancing the parent before the push matters, because otherwise the list would be entered again after it is popped, and the loop would never end. `it_next` takes the top frame, returns the value at its index and advances the index in the same expression. The output of the program is shown below the Full program box.

<details><summary>Full program</summary>

```c title="nested.c"
#include <stdio.h>
#include <stdlib.h>

/* A nested list: an element is either an
   integer or a list of elements. */
typedef struct NL {
    int is_int, val;
    struct NL **item;    /* when a list */
    int n;
} NL;

/* The iterator keeps a stack of frames:
   (which list, how far into it). hasNext
   digs down to the next integer, popping
   finished lists and pushing lists it
   enters; next just returns it. */
typedef struct {
    const NL *list;
    int i;
} Frame;

typedef struct {
    Frame *st;
    int top, cap;
} Iter;

static void push(Iter *it, const NL *list)
{
    if (it->top == it->cap) {
        it->cap = it->cap ? 2 * it->cap : 8;
        it->st = (Frame *)realloc(it->st,
            (size_t)it->cap * sizeof(Frame));
        if (it->st == NULL)
            exit(1);
    }
    it->st[it->top].list = list;
    it->st[it->top].i = 0;
    it->top++;
}

void it_init(Iter *it, const NL *root)
{
    it->st = NULL;
    it->top = 0;
    it->cap = 0;
    push(it, root);
}

/* 1 when an integer is waiting on top */
int it_has_next(Iter *it)
{
    Frame *f;
    const NL *x;
    while (it->top > 0) {
        f = &it->st[it->top - 1];
        if (f->i == f->list->n) {
            it->top--;       /* list is done */
            continue;
        }
        x = f->list->item[f->i];
        if (x->is_int)
            return 1;
        f->i++;              /* enter the list */
        push(it, x);
    }
    return 0;
}

/* call only after it_has_next said 1 */
int it_next(Iter *it)
{
    Frame *f = &it->st[it->top - 1];
    return f->list->item[f->i++]->val;
}

void it_free(Iter *it)
{
    free(it->st);
}

/* ---- a nested list from text ---- */

static NL *nl_new(void)
{
    NL *x = (NL *)calloc(1, sizeof(NL));
    if (x == NULL)
        exit(1);
    return x;
}

static void nl_add(NL *list, NL *x)
{
    list->item = (NL **)realloc(list->item,
        (size_t)(list->n + 1) * sizeof(NL *));
    if (list->item == NULL)
        exit(1);
    list->item[list->n++] = x;
}

/* one element at *s; *s moves past it */
NL *nl_parse(const char **s)
{
    NL *x = nl_new();
    int neg = 0;
    if (**s == '[') {
        (*s)++;
        while (**s != ']') {
            if (**s == ',')
                (*s)++;
            nl_add(x, nl_parse(s));
        }
        (*s)++;
        return x;
    }
    x->is_int = 1;
    if (**s == '-') {
        neg = 1;
        (*s)++;
    }
    while (**s >= '0' && **s <= '9')
        x->val = x->val * 10 + (*(*s)++ - '0');
    if (neg)
        x->val = -x->val;
    return x;
}

void nl_free(NL *x)
{
    int i;
    for (i = 0; i < x->n; i++)
        nl_free(x->item[i]);
    free(x->item);
    free(x);
}

int main(void)
{
    const char *text = "[1,[4,[6]],[],[[]],2]";
    NL *root = nl_parse(&text);
    Iter it;
    it_init(&it, root);
    printf("%s ->", "[1,[4,[6]],[],[[]],2]");
    while (it_has_next(&it))
        printf(" %d", it_next(&it));
    printf("\n");
    it_free(&it);
    nl_free(root);
    return 0;
}
```

</details>

```text id="lc341-out" output-of="nested.c"
[1,[4,[6]],[],[[]],2] -> 1 4 6 2
```

<SeeLink src="verify/see/nested.c" output="lc341-out" label="Step through this in See" />

### Trace on our example {#lc341-trace}

Initially the stack holds only the root, with index 0. The first `hasNext` finds that item 0 of the root is the integer 1 and answers yes. `next` returns 1 and moves the index to 1.

The second `hasNext` sees that item 1 of the root is the list `[4,[6]]`. It moves the root's index to 2 and pushes the list, so the stack has 2 frames. Item 0 of the new top is the integer 4, so the answer is yes, and `next` returns 4. The third `hasNext` finds the list `[6]` at item 1, pushes it (3 frames, the deepest the stack gets) and finds the integer 6, which `next` returns.

The fourth `hasNext` has the longest job, because 2 is the only integer left. It pops `[6]`, which is finished, and pops `[4,[6]]`, which is also finished. Item 2 of the root is the empty list `[]`: it is pushed and popped at once. Item 3 is `[[]]`, which is pushed, and its only item is another `[]`, which is pushed and popped, after which `[[]]` is finished and popped too. Item 4 of the root is the integer 2, so the answer is yes after 8 frame changes without a single value. `next` returns 2. The fifth `hasNext` finds the root finished, pops it, sees the empty stack and answers no.

<Quiz id="q4" />

<details><summary>Trace of the run</summary>

```text id="lc341-trace" output-of="nested_trace.c"
it_init: push the whole list with i = 0
  hasNext:
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=0)
    item 0 of the top list is the integer 1: return 1
  next -> 1 (i of the top frame moves to 1)
  hasNext:
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=1)
    item 1 of the top list is a list [4,[6]]: i -> 2, push it
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=2) ([4,[6]] i=0)
    item 0 of the top list is the integer 4: return 1
  next -> 4 (i of the top frame moves to 1)
  hasNext:
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=2) ([4,[6]] i=1)
    item 1 of the top list is a list [6]: i -> 2, push it
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=2) ([4,[6]] i=2) ([6] i=0)
    item 0 of the top list is the integer 6: return 1
  next -> 6 (i of the top frame moves to 1)
  hasNext:
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=2) ([4,[6]] i=2) ([6] i=1)
    top list finished (i = n = 1): pop
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=2) ([4,[6]] i=2)
    top list finished (i = n = 2): pop
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=2)
    item 2 of the top list is a list []: i -> 3, push it
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=3) ([] i=0)
    top list finished (i = n = 0): pop
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=3)
    item 3 of the top list is a list [[]]: i -> 4, push it
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=4) ([[]] i=0)
    item 0 of the top list is a list []: i -> 1, push it
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=4) ([[]] i=1) ([] i=0)
    top list finished (i = n = 0): pop
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=4) ([[]] i=1)
    top list finished (i = n = 1): pop
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=4)
    item 4 of the top list is the integer 2: return 1
  next -> 2 (i of the top frame moves to 5)
  hasNext:
    stack bottom->top: ([1,[4,[6]],[],[[]],2] i=5)
    top list finished (i = n = 5): pop
    stack bottom->top: (empty)
    stack empty: return 0
done: the values were 1 4 6 2
```

</details>

### Cost and edge cases {#lc341-cost}

Count the work over the whole traversal. Every list is pushed once and popped once. Every integer is looked at once by `hasNext` and returned once by `next`. If the structure has $L$ lists and $N$ integers, all calls together cost $O(L + N)$. Our example has 6 lists, counting the root and the three empty ones, and 4 integers, so 12 frame changes and 4 integers in all. That averages to constant work per element, although a single `hasNext` can take many steps when it has to cross many empty lists, as the fourth call above did.

The memory is the stack, which has one frame for each open list. Its size is $O(d)$ for nesting depth $d$, where the brute force needs $O(N)$. In our example the stack never holds more than 3 frames, and no work happens before the first call beyond one push.

The edge cases follow from the same loop.

- The empty list `[]` and `[[]]` produce no values: `hasNext` empties the stack and answers no at the first call.
- A single value inside four levels, `[[[[5]]]]`, is found with a stack of 4 frames.
- A flat list such as `[1,2,3]` never needs more than 1 frame.
- Negative values and 0 cause no trouble, because the iterator tests whether a node is an integer and never uses a value as a signal. The list `[-3,[0],[[-7]]]` gives -3, 0 and -7.
- Very deep nesting cannot overflow the call stack, since the frames live on the heap. The recursive code that builds the example list from text is the only recursion in the program.

> [!NOTE] Interview corner
> **Say aloud.** "A recursive walk would keep one frame per open list. I keep those frames myself, as a stack of a list and an index. `hasNext` pops finished lists and pushes the lists it enters until an integer is on top, and `next` returns it. Each list is pushed and popped once and each integer is read once, so the work is $O(L + N)$ in total, memory is $O(d)$, and nothing is computed before it is asked for."
>
> **Usual follow-ups.** Flatten first, with $O(N)$ time and memory up front, and say so before the lazy version. Why `hasNext` does the work and `next` does not: the answer depends on skipping empty lists, and `hasNext` may be called repeatedly. A version that pushes the items of a list in reverse onto a stack of elements: simpler code, but each push costs the size of the list. The same stack drives an in-order iterator over a tree. A `peek` operation is `hasNext` followed by a read without advancing. Changing the list while iterating raises the question of invalidation.
>
> **Classic mistakes.** Pushing a list without advancing the parent's index, which loops forever. Calling `next` when the top item is a finished list or a sublist, which reads outside the list. A `hasNext` that moves past the integer it found, which skips values. Treating `[]` as a value. Special-casing the root instead of pushing it like any other list.

<Quiz id="q5" />

## Two designs and one exercise {#shared}

The two designs solve different problems with one habit: record the structure where the reader will need it. The length prefix records, in the text itself, where each string ends. The stack of frames records, outside the call stack, which lists are open and how far each has been read. In both cases a worst-case scan or a precomputation is replaced by a little bookkeeping at the point where the information is cheapest to write down.

As an exercise, extend the format of the first problem to a nested list of strings, where an element is a string or a list of elements. Write a list as a count of its elements, a `#`, and then the encodings of the elements, and a string as before, with a letter in front to tell the two kinds apart. Check on `["ab",["c"],[]]` that decoding returns the same structure, and decide how the decoder knows where the list ends.
