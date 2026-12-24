---
title: "Linked Lists, Round 2, 8: Copying a List with Random Links and Sorting a List by Merging"
slug: "linked-lists-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two medium list problems: copying a list whose cells carry an extra link in constant extra space, and sorting a linked list with merge sort by cutting at the middle and merging with relinks only."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 222
teaches: [lc138-copy-list-with-random-pointer, lc148-sort-list]
mentions: [sparse-matrix, triplet-representation, simple-vs-fast-transpose, sparse-matrix-addition]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-7]
merged_from: []
---

Two tools from [linked lists](/dsa-linked-lists) carry most list problems. The [merge of two sorted lists](/dsa-linked-lists#merge) uses a dummy head and a tail pointer and changes only `next` links. The [slow and fast pointers](/dsa-linked-lists#middle) find the middle of a list in one pass. Earlier problems used them one at a time. The second problem of this chapter needs both together, and [merge sort](/merge-sort) supplies the plan for combining them.

The first problem is about copying. A list whose cells carry a second link cannot be copied by walking it once, because the second link needs to know which new cell stands for which old cell. The solution lets the list itself answer that question.

The chapter solves two medium problems: copy a list with extra links, and sort a list by merging.

## Copy a list with extra links {#lc138}

Practise it on LeetCode: 138. Copy List with Random Pointer.

Every cell has a value, a `next` link and an `extra` link. The `extra` link points to any cell of the same list, possibly the cell itself, or it is NULL. The task is to build a new list with the same values and the same shape: the `next` and `extra` links of the new cells must point to new cells, and no cell may be shared with the old list. The old list must be left exactly as it was.

Our example has five cells with the values 3, 8, 5, 1 and 9, in this order. The `extra` links are: cell 3 points to cell 5, cell 8 points to cell 3, cell 5 has none, cell 1 points to itself, and cell 9 points to cell 8. The answer is five new cells holding the same values, with the same pattern of links among themselves.

Copying the `next` links is easy, since a loop can make the cells one after another. The `extra` links are the difficulty: when the loop meets cell 3, the new copy of cell 5 does not exist yet, and even later there is no quick way to find it.

### Brute force {#lc138-brute}

The direct idea is to make one new cell per old cell, store them in an array, and link them with `next`. To set an `extra` link, find the position of its target by walking from the head until the target cell is met, say after $j$ steps, and point the new cell to the copy at position $j$ in the array.

The cost is in the walks. Each of the $n$ cells may need a walk of up to $n - 1$ steps, so the worst case is about $n^2$ steps: for 1000 cells, 999,000 steps. The array adds $n$ pointers of extra space. A table from old cell to new cell would remove the walks, but it still needs space proportional to $n$. The program below makes the walks explicit, and its output on our example is the reference the main solution must match.

<details><summary>Brute force program</summary>

```c title="copy_extra_brute.c"
#include <stdio.h>
#include <stdlib.h>

struct cell {
    int val;
    struct cell *next;
    struct cell *extra;    /* any cell, or NULL */
};

#define MAXN 1000    /* at most 1000 cells */

/* Makes one new cell per old cell and links them.
   Finds the position j of each extra target by
   walking from the head; the new extra is copy j. */
struct cell *copy_extra_brute(
    const struct cell *head)
{
    struct cell *copy[MAXN];
    const struct cell *p, *q;
    int n = 0, i, j;

    for (p = head; p != NULL; p = p->next) {
        copy[n] = malloc(sizeof *copy[n]);
        if (copy[n] == NULL)
            return NULL;
        copy[n]->val = p->val;
        copy[n]->extra = NULL;
        n++;
    }
    i = 0;
    for (p = head; p != NULL; p = p->next, i++) {
        copy[i]->next = (i + 1 < n) ? copy[i + 1]
                                    : NULL;
        if (p->extra != NULL) {
            j = 0;
            for (q = head; q != p->extra;
                 q = q->next)
                j++;
            copy[i]->extra = copy[j];
        }
    }
    return (n > 0) ? copy[0] : NULL;
}

static struct cell orig[5] = {
    {3, &orig[1], &orig[2]}, {8, &orig[2], &orig[0]},
    {5, &orig[3], NULL}, {1, &orig[4], &orig[3]},
    {9, NULL, &orig[1]}
};

int main(void)
{
    struct cell *copy = copy_extra_brute(orig), *p;

    for (p = copy; p != NULL; p = p->next) {
        printf("value %d, extra ", p->val);
        if (p->extra != NULL)
            printf("%d\n", p->extra->val);
        else
            printf("none\n");
    }
    return 0;
}
```

```text output-of="copy_extra_brute.c"
value 3, extra 5
value 8, extra 3
value 5, extra none
value 1, extra 1
value 9, extra 8
```

</details>

### The key observation {#lc138-idea}

The walks are needed only because an old cell and its copy are far apart in memory and in the list. If every copy sat directly behind its original, so that the new list is woven into the old one as 3, new 3, 8, new 8, 5, new 5 and so on, the copy of any cell $x$ would simply be `x->next`. No search and no table would be needed.

That also answers the question about `extra` links. The old cell $x$ points to the old cell `x->extra`, so the copy of $x$ must point to the copy of that target, and the copy of the target is `x->extra->next`. For cell 3, whose `extra` is cell 5, the new 3 gets the new 5, which is the cell right after the old 5.

This gives three passes, each a simple loop over the old cells. The first pass weaves a copy behind every cell. The second sets the `extra` link of every copy. The third pulls the two lists apart again, which also restores the old list. The order matters: the second pass needs the woven list, and the third pass has to come last.

<Quiz id="q1" />

### The solution in C {#lc138-code}

The code below is the whole function `copy_extra`. The helper `new_cell` allocates a cell and fills in the value, and `undo` removes copies again if an allocation fails halfway; both are in the Full program box, together with the `main` that prints the result.

In the first loop, `p` visits the old cells. The new cell `c` takes over the old `next` of `p`, and then `p->next` is set to `c`, which puts the copy directly behind its original. After this, `p->next->next` is the next old cell, so the loop step `p = p->next->next` jumps over the copy that was just inserted. If `new_cell` returns NULL, `undo` takes out the copies already inserted before `p` and the function returns NULL, leaving the old list as it was.

The second loop sets `p->next->extra`, the `extra` link of the copy. When `p->extra` is NULL the copy gets NULL as well. The test is needed, because `p->extra->next` would read through a null pointer. Before the third loop, `first` remembers the head of the new list, which is the cell after the head.

The third loop separates the lists. For each old cell `p`, `c` is its copy. The assignment `p->next = c->next` links the old cell to the next old cell. Then `c->next` is moved two links ahead, to the next copy, or set to NULL for the last copy. The order of these two assignments matters, because the second one still reads `c->next` to find the next old cell.

```c id="lc138-core"
struct cell *copy_extra(struct cell *head)
{
    struct cell *p, *c, *first;

    for (p = head; p != NULL; p = p->next->next) {
        c = new_cell(p->val);
        if (c == NULL) {
            undo(head, p);
            return NULL;
        }
        c->next = p->next;
        p->next = c;
    }
    for (p = head; p != NULL; p = p->next->next)
        p->next->extra = (p->extra != NULL)
                       ? p->extra->next : NULL;
    first = (head != NULL) ? head->next : NULL;
    for (p = head; p != NULL; p = p->next) {
        c = p->next;
        p->next = c->next;
        c->next = (c->next != NULL)
                ? c->next->next : NULL;
    }
    return first;
}
```

<details><summary>Full program</summary>

```c title="copy_extra.c"
#include <stdio.h>
#include <stdlib.h>

struct cell {
    int val;
    struct cell *next;
    struct cell *extra;    /* any cell, or NULL */
};

static struct cell *new_cell(int val)
{
    struct cell *c = malloc(sizeof *c);

    if (c != NULL) {
        c->val = val;
        c->next = NULL;
        c->extra = NULL;
    }
    return c;
}

/* Takes out the copies that were put after the
   cells from head up to (not including) stop. */
static void undo(struct cell *head,
                 struct cell *stop)
{
    struct cell *q = head, *copy;

    while (q != stop) {
        copy = q->next;
        q->next = copy->next;
        free(copy);
        q = q->next;
    }
}

/* A new list with the same values, next and
   extra links, sharing no cell with the old
   one. The old list is unchanged. NULL if
   memory runs out. */
struct cell *copy_extra(struct cell *head)
{
    struct cell *p, *c, *first;

    for (p = head; p != NULL; p = p->next->next) {
        c = new_cell(p->val);
        if (c == NULL) {
            undo(head, p);
            return NULL;
        }
        c->next = p->next;
        p->next = c;
    }
    for (p = head; p != NULL; p = p->next->next)
        p->next->extra = (p->extra != NULL)
                       ? p->extra->next : NULL;
    first = (head != NULL) ? head->next : NULL;
    for (p = head; p != NULL; p = p->next) {
        c = p->next;
        p->next = c->next;
        c->next = (c->next != NULL)
                ? c->next->next : NULL;
    }
    return first;
}

static struct cell orig[5] = {
    {3, &orig[1], &orig[2]}, {8, &orig[2], &orig[0]},
    {5, &orig[3], NULL}, {1, &orig[4], &orig[3]},
    {9, NULL, &orig[1]}
};

static int shared(const struct cell *c)
{
    int i;

    for (i = 0; i < 5; i++)
        if (c == &orig[i])
            return 1;
    return 0;
}

int main(void)
{
    struct cell *copy = copy_extra(orig), *p;
    int any = 0;

    for (p = copy; p != NULL; p = p->next) {
        printf("value %d, extra ", p->val);
        if (p->extra != NULL)
            printf("%d\n", p->extra->val);
        else
            printf("none\n");
        any += shared(p) || shared(p->extra);
    }
    printf("cells shared with the original: %d\n", any);
    for (p = orig; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("(original still intact)\n");
    while (copy != NULL) {
        p = copy->next;
        free(copy);
        copy = p;
    }
    return 0;
}
```

</details>

```text id="lc138-out" output-of="copy_extra.c"
value 3, extra 5
value 8, extra 3
value 5, extra none
value 1, extra 1
value 9, extra 8
cells shared with the original: 0
3 8 5 1 9 (original still intact)
```

<SeeLink src="verify/see/copy_extra.c" output="lc138-out" label="Step through this in See" />

### Trace on our example {#lc138-trace}

The trace below shows the run on our example. Each old cell is written O and each new cell N, with the value after the letter. In the first pass the list grows from O3 O8 O5 O1 O9 by one cell at every step: first O3 N3 O8 O5 O1 O9, then O3 N3 O8 N8 O5 O1 O9, and so on until each old cell is followed by its copy. After five steps the list has ten cells.

The second pass reads the old links. Cell O3 points to O5, so N3 gets the cell after O5, which is N5. Cell O8 points to O3, so N8 gets N3. Cell O5 has no `extra`, so N5 gets NULL. Cell O1 points to itself, so N1 gets the cell after O1, which is N1: the copy points to itself, as it should. Cell O9 points to O8, so N9 gets N8.

The third pass unlinks the copies. At O3 the old list continues to O8 and the new list continues from N3 to N8. The same happens at O8, O5 and O1. At O9 both lists end in NULL. The result is the old list O3 O8 O5 O1 O9, unchanged, and the new list N3 N8 N5 N1 N9 with the `extra` links N3 to N5, N8 to N3, N5 to none, N1 to N1 and N9 to N8.

<details><summary>Trace of the run</summary>

```text id="lc138-trace" output-of="trace_copy_extra.c"
pass 1: a copy after every old cell
  p = O3, new cell N3 put after it
    list: O3 N3 O8 O5 O1 O9
  p = O8, new cell N8 put after it
    list: O3 N3 O8 N8 O5 O1 O9
  p = O5, new cell N5 put after it
    list: O3 N3 O8 N8 O5 N5 O1 O9
  p = O1, new cell N1 put after it
    list: O3 N3 O8 N8 O5 N5 O1 N1 O9
  p = O9, new cell N9 put after it
    list: O3 N3 O8 N8 O5 N5 O1 N1 O9 N9
pass 2: copy's extra = old extra's next (the old extra's own copy)
  p = O3: old extra = O5, so N3 gets extra = N5
  p = O8: old extra = O3, so N8 gets extra = N3
  p = O5: old extra = NULL, so N5 gets extra = NULL
  p = O1: old extra = O1, so N1 gets extra = N1
  p = O9: old extra = O8, so N9 gets extra = N8
pass 3: pull the two lists apart
  p = O3, copy = N3: p->next = O8, copy->next = N8
  p = O8, copy = N8: p->next = O5, copy->next = N5
  p = O5, copy = N5: p->next = O1, copy->next = N1
  p = O1, copy = N1: p->next = O9, copy->next = N9
  p = O9, copy = N9: p->next = NULL, copy->next = NULL
old list: O3 O8 O5 O1 O9
new list: N3 N8 N5 N1 N9
result, value and extra of every new cell:
  N3 extra N5
  N8 extra N3
  N5 extra NULL
  N1 extra N1
  N9 extra N8
```

</details>

### Cost and edge cases {#lc138-cost}

Each of the three loops makes one round per old cell, so the function makes $3n$ rounds, and every round does a constant amount of work. For our five cells that is 15 rounds. The time is $\Theta(n)$. Apart from the $n$ new cells that any copy needs, the function uses only three pointers, so the extra space is $\Theta(1)$. The brute force walks up to $n^2$ steps and also keeps an array of $n$ pointers.

Edge cases:

- An empty list: no loop runs, `first` is NULL and the function returns NULL.
- A single cell that points to itself: its copy points to itself, because the copy of the target is the copy itself.
- All `extra` links NULL, or all pointing at one cell: both work, since each cell is handled on its own.
- Repeated values: cells must be matched by position and never by value, which is why the weaving trick is safe and a search by value is not.
- Failed allocation: `undo` removes the copies already made, so the caller gets NULL and an intact list.

> [!NOTE] Interview corner
> **What to say aloud.** "Finding the copy of each `extra` target by walking the list costs $O(n^2)$, and a table from old cells to new cells costs $O(n)$ space. To use $O(1)$ extra space I weave each copy right behind its original, so the copy of any cell is its `next`. Then three passes: insert the copies, set `copy->extra = old->extra->next`, and separate the lists."
>
> **Follow-ups.** Write the table version: store every old cell with its new cell, then set the links in a second pass. What if `malloc` fails in the middle: remove the copies already inserted, as `undo` does. Explain the difference between a deep copy, which shares no cell, and a shallow copy, which copies only the pointers and shares the cells.
>
> **Classic mistakes.** Setting `extra` links before all copies exist. Reading `p->extra->next` when `p->extra` is NULL. Forgetting the third pass, which leaves the old list damaged. Leaving the `next` of the last copy pointing into the old list.

<Quiz id="q2" />

<Quiz id="q3" />

## Sort a list with merge sort {#lc148}

Practise it on LeetCode: 148. Sort List.

This problem sorts a chain of values in increasing order by relinking its nodes. No new node may be created and no value may be moved from one node to another. Nodes with equal values must keep their original order, which is called a stable sort. The time must be $O(n \log n)$.

Our example has six nodes with the values 29, 7, 41, 3, 18 and 12. The answer is the same six nodes in the order 3, 7, 12, 18, 29, 41.

An array sort needs indexing and swaps, and a list offers neither. The only cheap operations on a list are cutting it after a node and relinking nodes, so the question is which sort needs nothing else.

### Brute force {#lc148-brute}

A direct method copies the node addresses into an array, sorts the array with insertion sort, and links the nodes again in the new order. Insertion sort moves a larger element to the right only when it is strictly larger, so equal values keep their order.

Insertion sort on random data makes about $n^2/4$ moves: for 1000 nodes, about 250,000. The array of $n$ pointers is extra space. Quicksort and heap sort would be faster on the array, but they need random access, which a list does not give.

<details><summary>Brute force program</summary>

```c title="sort_list_brute.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

#define MAXN 1000    /* at most 1000 nodes */

/* Puts the node addresses in an array, insertion
   sorts the array (equal values keep their order)
   and links the array again. */
struct node *sort_list_brute(struct node *head)
{
    struct node *slot[MAXN];
    struct node *t;
    int n = 0, i, j;

    for (t = head; t != NULL; t = t->next)
        slot[n++] = t;
    for (i = 1; i < n; i++) {
        t = slot[i];
        for (j = i - 1;
             j >= 0 && slot[j]->val > t->val; j--)
            slot[j + 1] = slot[j];
        slot[j + 1] = t;
    }
    for (i = 0; i + 1 < n; i++)
        slot[i]->next = slot[i + 1];
    if (n == 0)
        return NULL;
    slot[n - 1]->next = NULL;
    return slot[0];
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {29, &pool[1]}, {7, &pool[2]}, {41, &pool[3]},
    {3, &pool[4]}, {18, &pool[5]}, {12, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = sort_list_brute(head);
    show(head);
    return 0;
}
```

```text output-of="sort_list_brute.c"
29 7 41 3 18 12 
3 7 12 18 29 41 
```

</details>

### The key observation {#lc148-idea}

Merge sort suits lists. Cut the list in the middle, sort both halves, and merge the two sorted halves. Cutting needs only a walk to the middle, and merging needs only relinking. The merge of arrays needs a temporary array to hold the result, but the merge of lists, as in the [merge of two sorted lists](/dsa-linked-lists#merge), threads the existing nodes into one chain and needs no buffer.

To find the middle, a slow pointer moves one node and a fast pointer moves two nodes per round. We start `fast` at the second node, one step ahead of `slow`. Then `slow` stops at the last node of the first half, and the node after it begins the second half. For our six nodes, `slow` stops at 41, so the halves are 29, 7, 41 and 3, 18, 12. The same rule splits a list of two nodes into one and one, which matters for termination.

Each half is cut again, until every list has zero or one node. Such a list is already sorted, and the recursion stops there. On the way back, the merges build longer sorted lists. The merge takes the smaller front value each time and, for equal values, the node of the first list, so the sort is stable.

The [merge sort chapter](/merge-sort#linked-lists) gives a longer account of the same idea.

### The solution in C {#lc148-code}

The code has two functions. The first block is `merge`, which joins two sorted lists with a dummy head and a tail pointer. The test `b->val < a->val` takes from `b` only when its value is strictly smaller, so on equal values the node of `a` goes first and the sort stays stable. When one list is used up, the rest of the other list is attached with a single link.

```c id="lc148-core"
static struct node *merge(struct node *a,
                          struct node *b)
{
    struct node dummy, *tail = &dummy;

    while (a != NULL && b != NULL) {
        if (b->val < a->val) {
            tail->next = b;
            b = b->next;
        } else {
            tail->next = a;
            a = a->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}
```

The second function is `sort_list`. A list with no node or one node is returned as it is. Otherwise the loop moves `slow` and `fast` until `fast` cannot move two more nodes. Then `second` is the node after `slow`, and setting `slow->next = NULL` cuts the first half off. Both halves are sorted by recursive calls, and `merge` joins them.

```c id="lc148-core-b"
/* Merge sort on a list: cut in the middle, sort
   both halves, merge. Only links change, no node
   is copied. */
struct node *sort_list(struct node *head)
{
    struct node *slow = head, *fast, *second;

    if (head == NULL || head->next == NULL)
        return head;
    fast = head->next;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    second = slow->next;
    slow->next = NULL;
    head = sort_list(head);
    second = sort_list(second);
    return merge(head, second);
}
```

<details><summary>Full program</summary>

```c title="sort_list.c"
#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Joins two sorted lists into one sorted list.
   On equal values the node of a goes first, so
   the sort stays stable. */
static struct node *merge(struct node *a,
                          struct node *b)
{
    struct node dummy, *tail = &dummy;

    while (a != NULL && b != NULL) {
        if (b->val < a->val) {
            tail->next = b;
            b = b->next;
        } else {
            tail->next = a;
            a = a->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}

/* Merge sort on a list: cut in the middle, sort
   both halves, merge. Only links change, no node
   is copied. */
struct node *sort_list(struct node *head)
{
    struct node *slow = head, *fast, *second;

    if (head == NULL || head->next == NULL)
        return head;
    fast = head->next;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    second = slow->next;
    slow->next = NULL;
    head = sort_list(head);
    second = sort_list(second);
    return merge(head, second);
}

static void show(const struct node *p)
{
    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("\n");
}

static struct node pool[6] = {
    {29, &pool[1]}, {7, &pool[2]}, {41, &pool[3]},
    {3, &pool[4]}, {18, &pool[5]}, {12, NULL}
};

int main(void)
{
    struct node *head = &pool[0];

    show(head);
    head = sort_list(head);
    show(head);
    return 0;
}
```

</details>

```text id="lc148-out" output-of="sort_list.c"
29 7 41 3 18 12 
3 7 12 18 29 41 
```

<SeeLink src="verify/see/sort_list.c" output="lc148-out" label="Step through this in See" />

### Trace on our example {#lc148-trace}

The trace shows the whole recursion, with deeper calls indented. The list 29 7 41 3 18 12 is cut after 41. The left half 29 7 41 is cut after 7, and the part 29 7 is cut after 29, giving the one-node lists 29 and 7. Their merge compares 29 with 7, takes 7, and attaches the rest, 29. The result is 7 29. Next, 7 29 is merged with 41: 7 and 29 are both smaller than 41 and are taken one after the other, and then 41 is attached. The left half is now 7 29 41.

The right half 3 18 12 goes the same way. It is cut after 18, the part 3 18 is cut after 3, and merging 3 with 18 gives 3 18. Merging 3 18 with 12 takes 3, then 12 because 12 is smaller than 18, and attaches 18. The right half is 3 12 18.

The last merge has a = 7 29 41 and b = 3 12 18. It compares 7 with 3 and takes 3. It compares 7 with 12 and takes 7. It compares 29 with 12 and takes 12, then 29 with 18 and takes 18. Now b is used up, so the rest of a, which is 29 and 41, is attached. This merge made 4 comparisons, and the four merges before it made 1, 2, 1 and 2 comparisons, so the whole sort made 10.

<details><summary>Trace of the run</summary>

```text id="lc148-trace" output-of="trace_sort_list.c"
sort_list [29 7 41 3 18 12]
  cut after 41 (slow)
  sort_list [29 7 41]
    cut after 7 (slow)
    sort_list [29 7]
      cut after 29 (slow)
      sort_list [29]
        0 or 1 node: already sorted
      sort_list [7]
        0 or 1 node: already sorted
    merge a = [29]
    merge b = [7]
      a = 29, b = 7: take 7 from b
      one list is finished, hook the rest: rest of a
    merged = [7 29]
    sort_list [41]
      0 or 1 node: already sorted
  merge a = [7 29]
  merge b = [41]
    a = 7, b = 41: take 7 from a
    a = 29, b = 41: take 29 from a
    one list is finished, hook the rest: rest of b
  merged = [7 29 41]
  sort_list [3 18 12]
    cut after 18 (slow)
    sort_list [3 18]
      cut after 3 (slow)
      sort_list [3]
        0 or 1 node: already sorted
      sort_list [18]
        0 or 1 node: already sorted
    merge a = [3]
    merge b = [18]
      a = 3, b = 18: take 3 from a
      one list is finished, hook the rest: rest of b
    merged = [3 18]
    sort_list [12]
      0 or 1 node: already sorted
  merge a = [3 18]
  merge b = [12]
    a = 3, b = 12: take 3 from a
    a = 18, b = 12: take 12 from b
    one list is finished, hook the rest: rest of a
  merged = [3 12 18]
merge a = [7 29 41]
merge b = [3 12 18]
  a = 7, b = 3: take 3 from b
  a = 7, b = 12: take 7 from a
  a = 29, b = 12: take 12 from b
  a = 29, b = 18: take 18 from b
  one list is finished, hook the rest: rest of a
merged = [3 7 12 18 29 41]
result [3 7 12 18 29 41]
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc148-cost}

Every level of the recursion handles all $n$ nodes in total: walking to the middle takes about $n/2$ steps over the whole level and the merges take at most $n$ comparisons. Each level halves the lists, so after about $\log_2 n$ levels every list has one node. The work is $n$ per level over $\log_2 n$ levels, which is $\Theta(n \log n)$, the same recurrence as in [merge sort on arrays](/merge-sort#running-time). For 1000 nodes there are about 10 levels, so the sort takes in the order of 10,000 steps, against about 250,000 moves for insertion sort.

No node is created. The only extra memory is the recursion stack, which is about $\log_2 n$ frames deep, so the space is $\Theta(\log n)$.

Edge cases:

- An empty list and a one-node list are returned at once.
- A two-node list is cut into one and one. If `fast` started at `head` instead, the cut would leave the first half equal to the whole list, and the recursion would never end.
- A list in reverse order, and a list with all values equal, sort correctly. With equal values the nodes keep their order.
- Repeated values such as 2, 1, 2, 1, 2 show stability: the three nodes with value 2 come out in their original order.

> [!NOTE] Interview corner
> **What to say aloud.** "Quicksort and heap sort need random access, which a list does not have. Merge sort needs only the middle and a merge, and merging lists relinks nodes without a buffer. Time is $O(n \log n)$, stack space is $O(\log n)$, no nodes are created, and the sort is stable."
>
> **Follow-ups.** Sort without recursion: merge runs of length 1, 2, 4 and so on from the front, as in [bottom-up merge sort](/merge-sort#bottom-up), which needs only $O(1)$ extra space. Why does `fast` start at `head->next`? So that a two-node list is split into one and one. When is insertion sort acceptable? For very short lists, where $n^2$ is small.
>
> **Classic mistakes.** Forgetting `slow->next = NULL`, so the first half still runs into the second. Starting `fast` at `head`. Taking from `b` when the values are equal, which breaks stability.

<Quiz id="q5" />

## What to remember {#summary}

Both problems rely on the fact that a list is rearranged by changing links. The copy problem uses the list as its own lookup table: a copy placed behind each original makes `x->next` the copy of `x`, and three loops finish the job in $\Theta(n)$ time and $\Theta(1)$ extra space. The sorting problem combines the slow and fast pointers with the merge of two sorted lists. It cuts, sorts the halves recursively and merges, in $\Theta(n \log n)$ time with a stack of about $\log_2 n$ frames.

When a list problem asks for a lookup that seems to need a table, ask whether a temporary change to the links can make the answer a single `next` away.
