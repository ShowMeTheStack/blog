---
title: "Design, Round 2, 17: Text Editor with a Cursor"
slug: "design-problems-17"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to build a text editor whose typing, deleting and cursor moves cost only the characters they touch, using two stacks that meet at the cursor."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 256
teaches: [lc2296-design-a-text-editor]
mentions: [deletion-with-tombstones]
prerequisites: [open-addressing, design-problems-16]
merged_from: []
---

A design problem hands you a list of operations and asks for a structure in which each one is cheap. The recipe from [Round 1](/design-problems-1) and from the problems before this one has four steps. Write down the operations and what each returns. Ask which operation is called most and where in the data it works. Pick the structure whose cheap operations match that place, such as an array by index, a [stack](/introduction-to-stacks#stack-adt), a queue, a linked list, a hash map or a binary search. Finally state the cost of every operation and the memory. The previous chapter, [a stack that can remove its largest value](/design-problems-16), applied the recipe to a stack with an extra operation.

This chapter has one problem, a text editor. Every edit happens at the cursor, and the cursor is a boundary between the text before it and the text after it. When all the action sits at the boundary between two piles, two stacks with their tops facing each other are the natural structure.

## A text editor with a moving cursor {#lc2296}

Practise it on LeetCode: 2296. Design a Text Editor.

Design an editor that holds a line of text and a cursor. The text starts empty and the cursor starts at its end. There are four operations.

- `addText(s)` types the string `s` at the cursor. The cursor ends up just after the new letters.
- `deleteText(k)` erases up to `k` letters to the left of the cursor and returns how many were really erased.
- `cursorLeft(k)` moves the cursor up to `k` letters to the left, never past the start of the text.
- `cursorRight(k)` moves the cursor up to `k` letters to the right, never past the end of the text.

Both cursor operations return the last 10 letters to the left of the cursor after the move, or all of them when fewer than 10 exist. There can be up to 200000 calls, each typed string has at most 40 lowercase letters, and `k` is at most 40.

Here is our example, with a bar marking the cursor. Typing `hello` gives `hello|`. Moving left 2 gives `hel|lo` and returns `hel`. Typing `p` gives `help|lo`. Moving right 1 gives `helpl|o` and returns `helpl`. Deleting 3 gives `he|o` and returns 3. Moving right 5 can only move 1 place, so the text is `heo|` and the call returns `heo`. Typing `worldwide` gives `heoworldwide|`. Moving left 1 gives `heoworldwid|e`, and the call returns `eoworldwid`, because the text before the cursor has 11 letters and only the last 10 are reported. Deleting 20 can only erase 11 letters, leaves `|e` and returns 11. Moving left 4 changes nothing and returns the empty string. Moving right 1 gives `e|` and returns `e`.

Pause on the second step. After `hello` and a move left by 2, the cursor sits between the two letters `l`. If we now type `p`, which letters of the text have to move? The answer is none, provided the letters after the cursor are kept apart from the letters before it.

### Brute force {#lc2296-brute}

The direct way keeps the whole text in one array together with the cursor position `cur`. Typing `n` letters at `cur` has to open a gap, so every letter from `cur` to the end of the text moves `n` places to the right. Deleting `k` letters closes the gap by moving the same right-hand part `k` places to the left. Moving the cursor only changes the integer `cur`, and the reported 10 letters are read from just before it.

The cost of typing and deleting is the length of the text to the right of the cursor. The text can grow to 200000 calls times 40 letters, which is 8000000 letters. If the cursor is near the front of such a text, one call moves millions of letters, and a thousand such calls move about 8 billion. The program is correct and prints the same 8 lines as the fast version below, but it is far too slow for the largest inputs.

<details><summary>Brute force program</summary>

```c title="text_editor_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Brute force: the whole text in ONE array,
   cur = the cursor position. Typing or
   erasing at the cursor shifts every char
   to its right, so one operation can move
   the whole rest of the text. */
typedef struct {
    char *t;
    int len, cur, cap;
    char show[11];
} Flat;

void flat_init(Flat *f)
{
    f->t = NULL;
    f->len = f->cur = f->cap = 0;
    f->show[0] = '\0';
}

static const char *flat_view(Flat *f)
{
    int n = f->cur < 10 ? f->cur : 10;
    if (n > 0)
        memcpy(f->show, f->t + f->cur - n,
               (size_t)n);
    f->show[n] = '\0';
    return f->show;
}

void flat_add(Flat *f, const char *text)
{
    int n = (int)strlen(text);
    if (f->len + n > f->cap) {
        size_t c;
        while (f->cap < f->len + n)
            f->cap = f->cap * 2 + 16;
        c = (size_t)f->cap;
        f->t = (char *)realloc(f->t, c);
        if (f->t == NULL) exit(1);
    }
    /* shift the right part by n */
    if (f->len > f->cur)
        memmove(f->t + f->cur + n,
                f->t + f->cur,
                (size_t)(f->len - f->cur));
    memcpy(f->t + f->cur, text, (size_t)n);
    f->len += n;
    f->cur += n;
}

int flat_delete(Flat *f, int k)
{
    if (k > f->cur)
        k = f->cur;
    /* close the gap: shift the rest left */
    if (f->len > f->cur)
        memmove(f->t + f->cur - k,
                f->t + f->cur,
                (size_t)(f->len - f->cur));
    f->cur -= k;
    f->len -= k;
    return k;
}

const char *flat_left(Flat *f, int k)
{
    f->cur = k > f->cur ? 0 : f->cur - k;
    return flat_view(f);
}

const char *flat_right(Flat *f, int k)
{
    f->cur = f->cur + k > f->len
             ? f->len : f->cur + k;
    return flat_view(f);
}

void flat_free(Flat *f)
{
    free(f->t);
}

int main(void)
{
    Flat f;
    flat_init(&f);
    flat_add(&f, "hello");
    printf("left 2 -> \"%s\"\n", flat_left(&f, 2));
    flat_add(&f, "p");
    printf("right 1 -> \"%s\"\n", flat_right(&f, 1));
    printf("delete 3 -> %d\n", flat_delete(&f, 3));
    printf("right 5 -> \"%s\"\n", flat_right(&f, 5));
    flat_add(&f, "worldwide");
    printf("left 1 -> \"%s\"\n", flat_left(&f, 1));
    printf("delete 20 -> %d\n", flat_delete(&f, 20));
    printf("left 4 -> \"%s\"\n", flat_left(&f, 4));
    printf("right 1 -> \"%s\"\n", flat_right(&f, 1));
    flat_free(&f);
    return 0;
}
```

```text output-of="text_editor_brute.c"
left 2 -> "hel"
right 1 -> "helpl"
delete 3 -> 3
right 5 -> "heo"
left 1 -> "eoworldwid"
delete 20 -> 11
left 4 -> ""
right 1 -> "e"
```

</details>

### The key observation {#lc2296-idea}

Everything happens at the cursor, so keep two piles. The letters left of the cursor form a stack whose top is the letter just before the cursor. The letters right of the cursor form a second stack whose top is the letter just after the cursor. Written in reading order, the left stack reads from bottom to top and the right stack reads from top to bottom, so the text is the left stack followed by the right stack upside down.

With this picture each operation becomes a stack operation at the cursor.

- Typing a string pushes its letters onto the left stack, one by one.
- Deleting `k` letters pops `k` letters off the left stack. Nobody needs the popped letters again, so it is enough to lower the count of the stack.
- Moving the cursor one place left pops a letter from the left stack and pushes it onto the right stack. Moving right does the reverse.
- The 10 letters to report are the top 10 of the left stack.

Each call touches only the letters its name mentions, and the rest of the text never moves. Real editors use this idea under the name gap buffer. The classic version keeps both piles in one array with an empty gap between them, and the two-array version here is the same thing with the gap made explicit.

> [!NOTE] What to say aloud
> "Two stacks meet at the cursor. Left holds the text before it and right holds the text after it, both with their tops at the cursor. Typing and deleting work on the left stack, and a cursor move pops one stack and pushes the other. Each call costs the letters it touches."

<Quiz id="q1" />

### The solution in C {#lc2296-code}

The editor is a struct with two character arrays, `left` and `right`, and two counts, `nl` and `nr`, that say how many letters each array holds. The arrays share one capacity `cap`. Because `nl + nr` is the length of the whole text, an array of `cap` letters can hold any split of the text, so a cursor move never needs more room. A helper `grow` doubles the capacity when typing needs it, the same doubling that [dynamic arrays](/dynamic-arrays-and-amortized-analysis#aggregate) use, so growing costs a small constant per typed letter on average. A helper `view` copies the top 10 letters of the left stack into a small buffer. These and `ed_init` and `ed_free` are in the Full program box. Here are the four operations.

```c id="lc2296-core"
/* type text at the cursor */
void ed_add(Editor *e, const char *text)
{
    int i, n = (int)strlen(text);
    if (e->nl + e->nr + n > e->cap)
        grow(e, e->nl + e->nr + n);
    for (i = 0; i < n; i++)
        e->left[e->nl++] = text[i];
}

/* erase up to k chars left of the cursor;
   returns how many went */
int ed_delete(Editor *e, int k)
{
    if (k > e->nl)
        k = e->nl;
    e->nl -= k;
    return k;
}
```

Typing is a loop of pushes onto `left`. Deleting is one comparison and one subtraction: the clamp `k > e->nl` keeps `nl` from going negative, and the clamped `k` is the answer, which is how the call reports that fewer letters than asked were erased. The two cursor moves follow.

```c id="lc2296-core-moves"
/* move the cursor up to k chars left */
const char *ed_left(Editor *e, int k)
{
    while (k > 0 && e->nl > 0) {
        e->right[e->nr++] =
            e->left[--e->nl];
        k--;
    }
    return view(e);
}

/* move the cursor up to k chars right */
const char *ed_right(Editor *e, int k)
{
    while (k > 0 && e->nr > 0) {
        e->left[e->nl++] =
            e->right[--e->nr];
        k--;
    }
    return view(e);
}
```



In `ed_left` the loop runs while there are letters left to move and `k` has not been used up. Each pass pops one letter from `left` with `--e->nl` and pushes it onto `right` with `e->nr++`, so the cursor moves one place. The loop stops early when `left` is empty, which is the clamp at the start of the text, and the call then returns whatever `view` shows. `ed_right` is the mirror image. Both run in time proportional to the number of places the cursor really moves.

The program below is complete. It runs the example and prints one line per call that returns something.

<details><summary>Full program</summary>

```c title="text_editor.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The text left of the cursor is one stack
   (its top is the char just before the
   cursor); the text right of the cursor is
   a second stack (its top is the char just
   after the cursor). Every operation works
   at the two tops only, so no char in the
   rest of the text ever moves. */
typedef struct {
    char *left, *right;
    int nl, nr;        /* chars in each */
    int cap;           /* nl + nr <= cap */
    char show[11];     /* up to 10 chars */
} Editor;

void ed_init(Editor *e)
{
    e->left = e->right = NULL;
    e->nl = e->nr = e->cap = 0;
    e->show[0] = '\0';
}

/* make room for need chars in all */
static void grow(Editor *e, int need)
{
    size_t c;
    while (e->cap < need)
        e->cap = e->cap * 2 + 16;
    c = (size_t)e->cap;
    e->left = (char *)realloc(e->left, c);
    e->right = (char *)realloc(e->right, c);
    if (e->left == NULL || e->right == NULL)
        exit(1);
}

/* the up to 10 chars left of the cursor */
static const char *view(Editor *e)
{
    int n = e->nl < 10 ? e->nl : 10;
    if (n > 0)
        memcpy(e->show, e->left + e->nl - n,
               (size_t)n);
    e->show[n] = '\0';
    return e->show;
}

/* type text at the cursor */
void ed_add(Editor *e, const char *text)
{
    int i, n = (int)strlen(text);
    if (e->nl + e->nr + n > e->cap)
        grow(e, e->nl + e->nr + n);
    for (i = 0; i < n; i++)
        e->left[e->nl++] = text[i];
}

/* erase up to k chars left of the cursor;
   returns how many went */
int ed_delete(Editor *e, int k)
{
    if (k > e->nl)
        k = e->nl;
    e->nl -= k;
    return k;
}

/* move the cursor up to k chars left */
const char *ed_left(Editor *e, int k)
{
    while (k > 0 && e->nl > 0) {
        e->right[e->nr++] =
            e->left[--e->nl];
        k--;
    }
    return view(e);
}

/* move the cursor up to k chars right */
const char *ed_right(Editor *e, int k)
{
    while (k > 0 && e->nr > 0) {
        e->left[e->nl++] =
            e->right[--e->nr];
        k--;
    }
    return view(e);
}

void ed_free(Editor *e)
{
    free(e->left);
    free(e->right);
}

int main(void)
{
    Editor e;
    ed_init(&e);
    ed_add(&e, "hello");
    printf("left 2 -> \"%s\"\n", ed_left(&e, 2));
    ed_add(&e, "p");
    printf("right 1 -> \"%s\"\n", ed_right(&e, 1));
    printf("delete 3 -> %d\n", ed_delete(&e, 3));
    printf("right 5 -> \"%s\"\n", ed_right(&e, 5));
    ed_add(&e, "worldwide");
    printf("left 1 -> \"%s\"\n", ed_left(&e, 1));
    printf("delete 20 -> %d\n", ed_delete(&e, 20));
    printf("left 4 -> \"%s\"\n", ed_left(&e, 4));
    printf("right 1 -> \"%s\"\n", ed_right(&e, 1));
    ed_free(&e);
    return 0;
}
```

</details>

```text id="lc2296-out" output-of="text_editor.c"
left 2 -> "hel"
right 1 -> "helpl"
delete 3 -> 3
right 5 -> "heo"
left 1 -> "eoworldwid"
delete 20 -> 11
left 4 -> ""
right 1 -> "e"
```

<SeeLink src="verify/see/text_editor.c" output="lc2296-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc2296-trace}

The trace prints the two stacks and the text with the cursor after every call. A left stack is written from bottom to top and a right stack from top to bottom, so both read like the text. We follow the numbers `nl` and `nr`, the sizes of the two stacks.

1. Typing `hello` pushes 5 letters onto the left stack, so `nl` is 5 and `nr` is 0.
2. Moving left 2 pops `o` and then `l` from the left stack and pushes them onto the right stack. Now `nl` is 3, `nr` is 2, the text is `hel|lo` and the call returns `hel`.
3. Typing `p` is 1 push, giving `help|lo` with `nl` equal to 4. The letters `lo` were not touched.
4. Moving right 1 pops `l` from the right stack and pushes it onto the left, so `nl` is 5, `nr` is 1 and the call returns `helpl`.
5. Deleting 3 sets `nl` to 5 - 3 = 2. The stack now holds `he` and the call returns 3. The three erased letters are still in the array above position `nl`, but nothing reads them again and the next push overwrites them.
6. Moving right 5 asks for 5 moves but only `o` is on the right stack. One move happens, `nr` becomes 0, and the call returns `heo`.
7. Typing `worldwide` is 9 pushes, so `nl` is 12 and the text is `heoworldwide|`.
8. Moving left 1 moves `e` across. Now `nl` is 11 and `nr` is 1. The left stack holds 11 letters but only the top 10 are copied out, so the call returns `eoworldwid`. The first letter, `h`, is the one that is left out.
9. Deleting 20 is clamped to the 11 letters that exist. `nl` becomes 0 and the call returns 11.
10. Moving left 4 finds the left stack empty and moves nothing. The result is the empty string.
11. Moving right 1 moves `e` onto the left stack, so `nl` is 1 and the call returns `e`.

The three clamped calls, steps 6, 9 and 10, show that the cursor and delete operations may be asked for more than the text can give. The code handles them with the same conditions that stop the loops, so no special case is needed.

<details><summary>Trace of the run</summary>

```text id="lc2296-trace" output-of="text_editor_trace.c"
init: both stacks empty
  left [] right [] text | nl=0 nr=0
add "hello": push 5 chars onto left (5 pushes)
  left [hello] right [] text hello| nl=5 nr=0
left 2: pop ol from left, push onto right (2 moves), result "hel"
  left [hel] right [lo] text hel|lo nl=3 nr=2
add "p": push 1 char onto left (1 push)
  left [help] right [lo] text help|lo nl=4 nr=2
right 1: pop l from right, push onto left (1 move), result "helpl"
  left [helpl] right [o] text helpl|o nl=5 nr=1
delete 3: nl = 5 - 3 = 2, result 3
  left [he] right [o] text he|o nl=2 nr=1
right 5: only 1 char right of the cursor, pop o from right, push onto left (1 move), result "heo"
  left [heo] right [] text heo| nl=3 nr=0
add "worldwide": push 9 chars onto left (9 pushes)
  left [heoworldwide] right [] text heoworldwide| nl=12 nr=0
left 1: pop e from left, push onto right (1 move), result "eoworldwid"
  left [heoworldwid] right [e] text heoworldwid|e nl=11 nr=1
delete 20: only 11 chars left of the cursor, nl = 0, result 11
  left [] right [e] text |e nl=0 nr=1
left 4: nothing left of the cursor, 0 moves, result ""
  left [] right [e] text |e nl=0 nr=1
right 1: pop e from right, push onto left (1 move), result "e"
  left [e] right [] text e| nl=1 nr=0
```

</details>

### Cost and edge cases {#lc2296-cost}

Count what each call does. Typing `n` letters is `n` pushes, plus a possible `grow`. Deleting is one comparison and one subtraction, so it costs the same for `k` equal to 3 or 3000. A cursor move of `k` places is at most `k` pops and pushes. The report copies at most 10 letters. So every call costs about the number of letters it names, which is at most 40 here, and never the length of the text. Over 200000 calls the total work is at most 200000 times 40, which is 8000000 letter moves, against up to 8000000 letter moves for a single call of the brute force.

The `grow` step doubles the capacity each time it is needed, so the copying it does adds up to a constant number of copies per typed letter. The memory is two arrays of `cap` letters each, where `cap` stays below twice the text length plus 16, so it is proportional to the length of the text.

Edge cases that the example already covers are a move or delete when one side is empty, a request larger than the available letters, and exactly 11 letters on the left, where the report has to cut off the oldest letter. Others to try by hand are an empty editor, where every call returns 0 or the empty string, and a text of equal letters such as `aaa`, where an off-by-one in the cursor shows up only in the count of moves. After emptying the whole text and typing again, both stacks must still behave, because the arrays are reused from position 0.

> [!NOTE] Interview corner
> **Say aloud.** "I keep the text before the cursor on one stack and the text after the cursor on another, with both tops at the cursor. Typing and deleting work on the left stack, and a cursor move pops one stack and pushes onto the other. Each call costs the letters it names and the rest of the text never moves. This is a gap buffer, which real editors use."
>
> **Follow-ups.** Do it in one array: keep the left part at the front and the right part at the back with the gap between them, so a cursor move copies one letter across the gap and growing the array moves only the right part. What if the file is huge and the cursor jumps far? A rope or a piece table, which are trees of chunks, gives about logarithmic cost per jump. Add undo: record each edit on a third stack and replay it backwards. Go to position `p`: that is `|p - cursor|` single moves, which is fine for short jumps.
>
> **Classic mistakes.** Returning more than 10 letters, or the 10 letters to the right of the cursor. Printing the right stack from bottom to top, which reverses the text. Forgetting to clamp `k` in `deleteText`, which makes the stack size negative. A cursor move that pops without pushing, so letters vanish. Calling realloc on only one of the two arrays. Claiming the one-array version with `memmove` is O(1).

<Quiz id="q3" />

## Where the work happens {#where}

The text editor shows the question to ask first in a design problem: where in the data does each operation work? Here every operation works at one point, the cursor, so the data is split at that point into two stacks and each call touches only its own letters. The brute force keeps the text in one piece and pays for the distance between the cursor and the end. The program above handles the example in 8 calls with one move or push per letter named.

As a last exercise, rewrite the editor with one array and a gap between the two parts, and count the letters moved on our example against the two-stack version. The next chapter builds a skip list, a sorted linked list with express lanes.

<Quiz id="q4" />
