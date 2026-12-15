---
title: "Singly Linked Lists, One Step at a Time"
slug: "introduction-to-linked-lists"
date: "2024-08-04T11:54:50.284Z"
updated: "2026-12-14"
description: "A singly linked list built in C one step at a time: the self-referential node, traversal, insertion and deletion at the front, the end and in the middle, updating head from inside a function, freeing the list, a dummy head node, and how lists compare with arrays."
tags: [data-structures, algorithms, linked-list, singly-linked-list, pointers, c]
series: "Data Structures and Algorithms"
series_order: 14
teaches: [self-referential-struct, node-and-head, building-a-list-step-by-step, traversal, insert-at-head, insert-at-tail, insert-after-position, delete-head, delete-by-key, delete-tail, pointer-to-pointer-head-update, search-and-length, freeing-a-list, linked-list-vs-array, header-sentinel-node, list-types-overview]
mentions: [struct-definition, struct-padding-alignment, arrow-operator, malloc, pointer-to-pointer, use-after-free, memory-leak, random-access-cost, insert-delete-shifting, dynamic-array, spatial-locality, big-theta, binary-search, doubly-linked-node, circular-singly-list, linked-stack, separate-chaining, adjacency-list, free-list, strux-workbench]
prerequisites: [you-need-structures, dynamic-memory-in-c, an-introduction-to-pointers, performance-of-algorithms, dsa-arrays]
merged_from: [introduction-to-linked-lists, linked-lists-one-step-at-a-time]
---

An array keeps its elements side by side in one block of memory. That is what makes `a[i]` fast, and it is also what makes inserting at the front slow: every element has to move one place to the right to make room, as [Arrays as a data structure](/dsa-arrays#insert-delete) showed. A linked list gives up the single block. Each element lives in its own small block on the heap, called a node, and each node stores the address of the next one. To insert an element, a program allocates one node and changes one or two addresses, and no other element moves.

This chapter builds a singly linked list in C one step at a time: the node, a list of four nodes, walking it, inserting and deleting at the front, at the end and in the middle, and freeing it. It then shows how a dummy head node removes most special cases, compares lists with arrays operation by operation, and ends with the interview questions that come up most often about basic lists.

**Prerequisites:** [structures](/you-need-structures) and the arrow operator, [`malloc` and `free`](/dynamic-memory-in-c), [pointers to pointers](/an-introduction-to-pointers#pointer-to-pointer), and $\Theta$ notation from [Measuring algorithms](/performance-of-algorithms). The animations come from [Strux](/strux-the-dsa-workbench), which runs C versions of the same operations step by step.

## A node that points to the next node {#node}

A node holds two things: a value, and the address of the next node. In C it is a structure with a member that points to the same structure type. The function below it makes one node on the heap.

```c id="node"
struct node {
    int data;                  // the value this node holds
    struct node *next;         // the next node, or NULL after the last one
};

// a new node on the heap, holding value and pointing nowhere yet
struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {           // out of memory: give up
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->data = value;
    n->next = NULL;
    return n;
}
```

A structure that contains a pointer to its own type is called **self-referential**. The member `next` is allowed because every pointer to `struct node` has the same fixed size, whatever a `struct node` contains, so the compiler can lay out the structure while it is still being declared. A member `struct node next;` without the star is an error: a node would have to contain a whole node, which would contain another, and its size would be infinite.

`new_node` asks `malloc` for one node, using `sizeof *n` so that the size always matches the type `n` points to, and sets `next` to `NULL` so that a fresh node never points at garbage. Every allocation must be checked. Here a failure prints a message and ends the program, which is enough for small programs; a library would return `NULL` to its caller instead.

Two more words complete the vocabulary. The **head** is a pointer variable that holds the address of the first node; it is not itself a node, and an empty list is simply a head equal to `NULL`. The last node is the one whose `next` is `NULL`. Some programs also keep a **tail** pointer that holds the address of the last node.

Figure 1 shows a list holding 10, 20 and 30 with friendly addresses. The nodes sit wherever `malloc` found room, here at 1000, 1320 and 1080, and the order of the list comes only from the `next` fields: the node at 1000 says the second node is at 1320, and the node at 1320 says the third is at 1080.

![Top: the variable head holds 1000. The heap holds three nodes in address order: at 1000 data 10 and next 1320, marked first; at 1080 data 30 and next NULL, marked third; at 1320 data 20 and next 1080, marked second. Bottom: the same list as boxes and arrows, head to 10 to 20 to 30 to NULL, with the addresses 1000, 1320 and 1080 under the nodes.](figures/node-memory.svg)

*Figure 1. The list 10, 20, 30 in memory and as boxes and arrows. The addresses need not increase along the list.*

On a typical 64-bit machine an `int` takes 4 bytes and a pointer 8, and the compiler places `next` at a multiple of 8. A node at address 1000 therefore has `data` in bytes 1000 to 1003, then 4 bytes of [padding](/you-need-structures#padding-alignment), then `next` in bytes 1008 to 1015, which makes 16 bytes in all. Strux and See simulate a 32-bit machine, where a pointer takes 4 bytes and the same node takes 8.

> [!REALRUN] On a real machine
> This program links three nodes by hand and prints where each one is and what its `next` field holds. It ran on x86-64 Linux, compiled with gcc.
>
> ```c title="addresses.c"
> #include <stddef.h>
> #include <stdint.h>
> #include <stdio.h>
> #include <stdlib.h>
>
> struct node {
>     int data;
>     struct node *next;
> };
>
> int main(void) {
>     struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b), *c = malloc(sizeof *c);
>     if (a == NULL || b == NULL || c == NULL) return EXIT_FAILURE;
>     a->data = 10; a->next = b;
>     b->data = 20; b->next = c;
>     c->data = 30; c->next = NULL;
>     printf("int %zu bytes, pointer %zu bytes, node %zu bytes, next at offset %zu\n",
>            sizeof(int), sizeof(struct node *), sizeof(struct node), offsetof(struct node, next));
>     for (struct node *p = a; p != NULL; p = p->next)
>         printf("node at %p: data %d, next %p\n", (void *)p, p->data, (void *)p->next);
>     printf("b - a = %ld bytes\n", (long)((intptr_t)b - (intptr_t)a));
>     free(a); free(b); free(c);
>     return 0;
> }
> ```
>
> ```text output-of="addresses.c"
> int 4 bytes, pointer 8 bytes, node 16 bytes, next at offset 8
> node at 0x5dbb97004010: data 10, next 0x5dbb97004030
> node at 0x5dbb97004030: data 20, next 0x5dbb97004050
> node at 0x5dbb97004050: data 30, next (nil)
> b - a = 32 bytes
> ```
>
> Each `next` field holds exactly the address printed for the following node, and the last one is the null pointer, which glibc prints as `(nil)`. The node takes 16 bytes, yet consecutive nodes here are 32 bytes apart, because the allocator keeps a small header in front of every block and rounds blocks up. Nothing in the list depends on the nodes being close together or in order; another run, or a program that had freed memory before, could place them anywhere.

<Quiz id="q1" />

## Building a list one step at a time {#building}

The smallest list is built by hand. Two calls, `first = new_node(10)` and `second = new_node(20)`, make two separate nodes, and one assignment, `first->next = second;`, links them. The second node's `next` is already `NULL`, so `first` now heads the list 10 → 20 → NULL. A third node takes one more call and one more link, `second->next = third;`.

A variable per node stops working after three or four nodes. A loop builds a list of any length, front to back, with two pointers: `head`, which never changes after the first node, and `tail`, which always holds the node added last. Each new node hangs off the current tail and then becomes the tail.

```c id="build"
int main(void) {
    struct node *head = NULL, *tail = NULL;
    for (int v = 10; v <= 40; v += 10) {   // build 10 20 30 40, front to back
        struct node *n = new_node(v);
        if (head == NULL)
            head = n;                      // the first node is the head
        else
            tail->next = n;                // later nodes hang off the tail
        tail = n;
    }
    print_list("built:", head);
```

On the first pass the list is empty, so the new node becomes the head. On every later pass `tail->next = n` links the new node after the last one and `tail = n` moves the tail forward. Each pass does the same constant amount of work, so building $n$ nodes takes $\Theta(n)$ time. Without `tail`, the loop would have to walk from the head to the end before every insertion, and building the list would take $\Theta(n^2)$ time, as the section on [inserting at the end](#insert-end) shows. Building by inserting at the front is also $\Theta(n)$, but it reverses the order: inserting 10, 20, 30 and 40 at the front one after another gives 40 → 30 → 20 → 10.

## Walking the list: traversal, length and search {#traversal}

Almost every list operation starts with the same loop. A pointer `p` starts at the head, and `p = p->next` moves it one node along, a step called a **hop**. When `p` becomes `NULL`, it has walked off the end.

```c id="traverse"
void print_list(const char *label, const struct node *head) {
    printf("%-14s", label);
    for (const struct node *p = head; p != NULL; p = p->next)
        printf("%d -> ", p->data);
    printf("NULL\n");
}

int length(const struct node *head) {
    int count = 0;
    for (const struct node *p = head; p != NULL; p = p->next)
        count++;
    return count;
}

// the first node holding key, or NULL if there is none
struct node *search(struct node *head, int key) {
    for (struct node *p = head; p != NULL; p = p->next)
        if (p->data == key)
            return p;
    return NULL;
}
```

A list does not store its own size, so `length` has to count, which takes $\Theta(n)$ time for $n$ nodes. Code that needs the length often keeps a counter next to the head and updates it on every insertion and deletion. `search` returns a pointer to the first node holding the key, or `NULL` when no node does, so the caller can tell "found" from "not there" without a special value that might also be real data. In the worst case, a key that is missing, it compares all $n$ nodes. `print_list` and `length` take `const struct node *`, which lets the compiler reject an accidental write. `search` takes a plain pointer because it returns a node the caller may want to change.

Reaching the node at position $k$ takes exactly $k$ hops from the head, because each hop advances one position. Positions are 0-based in this series, so the head is position 0 and needs no hop, and the last of $n$ nodes needs $n - 1$. This is the price of a list: an array computes the address of element $k$ in one step, while a list has to follow $k$ links one after another.

Inside these functions it would even be safe to advance `head` itself, because `head` is a parameter, a copy of the caller's pointer. In `main` it is different. A loop written as `while (head != NULL) head = head->next;` in `main` overwrites the only pointer to the first node and loses the whole list.

<Quiz id="q2" />

## Inserting at the front, and changing head inside a function {#insert-front}

To insert a value at the front, allocate a node, make it point at the current first node, and make head point at it. These are two pointer writes, and the order matters: `n->next = head` must come first, because it needs the old value of head. Neither write depends on the length of the list, so inserting at the front takes $\Theta(1)$ time. It works for an empty list too, where head is `NULL` and the new node's `next` simply becomes `NULL`.

The subtle part is the second write, which changes head, and head belongs to the caller. C passes arguments by value, so a function that receives head receives a copy of an address, and assigning to that copy does nothing to the caller's variable. The three functions below all try to insert at the front; the first one is wrong.

```c id="head-variants"
// wrong: head is a copy of the caller's pointer
void push_copy(struct node *head, int value) {
    struct node *n = new_node(value);
    n->next = head;
    head = n;                  // changes the copy; the caller never sees n
}

// way 1: return the new head and let the caller store it
struct node *insert_front(struct node *head, int value) {
    struct node *n = new_node(value);
    n->next = head;            // 1: the new node points at the old first node
    return n;                  // 2: head = insert_front(head, value);
}

// way 2: receive the address of the caller's head
void push(struct node **headp, int value) {
    struct node *n = new_node(value);
    n->next = *headp;          // 1: *headp is the caller's head
    *headp = n;                // 2: so this writes the caller's head
}
```

<SeeLink src="verify/see/head.c" label="Step through the three versions in See" />

`push_copy` builds the node correctly and then stores its address in its own copy of head, which disappears when the function returns. The caller's head still holds `NULL`, and the new node can no longer be reached, so its memory leaks. The other two functions are the two standard fixes.

- **Return the new head.** `insert_front` returns the address of the new first node, and the caller writes `head = insert_front(head, 20);`. Forgetting the assignment has the same effect as calling `push_copy`.
- **Pass a pointer to head.** `push` receives `&head`, the address of the caller's variable. Then `*headp` is that variable itself, and `*headp = n` changes it. The call is `push(&head, 30);`.

The complete program calls all three on an empty list. It prints `after push_copy(head, 10): head is NULL`, and then `30 -> 20 -> NULL`, because 20 went in first and 30 went in front of it. Strux writes its list functions in the first style, and so does this chapter wherever a function has nothing else to return. When a function must change head and also report whether it succeeded, the second style fits better, because the return value is then free for the status. The function `insert_at` below works that way.

<details><summary>Full program</summary>

```c title="head.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->data = value;
    n->next = NULL;
    return n;
}

// wrong: head is a copy of the caller's pointer
void push_copy(struct node *head, int value) {
    struct node *n = new_node(value);
    n->next = head;
    head = n;                  // changes the copy; the caller never sees n
}

// way 1: return the new head and let the caller store it
struct node *insert_front(struct node *head, int value) {
    struct node *n = new_node(value);
    n->next = head;            // 1: the new node points at the old first node
    return n;                  // 2: head = insert_front(head, value);
}

// way 2: receive the address of the caller's head
void push(struct node **headp, int value) {
    struct node *n = new_node(value);
    n->next = *headp;          // 1: *headp is the caller's head
    *headp = n;                // 2: so this writes the caller's head
}

int main(void) {
    struct node *head = NULL;
    push_copy(head, 10);
    printf("after push_copy(head, 10): head is %s\n", head == NULL ? "NULL" : "not NULL");
    head = insert_front(head, 20);
    push(&head, 30);
    for (struct node *p = head; p != NULL; p = p->next)
        printf("%d -> ", p->data);
    printf("NULL\n");
    while (head != NULL) {
        struct node *next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
```

```text output-of="head.c"
after push_copy(head, 10): head is NULL
30 -> 20 -> NULL
```

</details>

<Quiz id="q3" />

## Inserting at the end {#insert-end}

To insert at the end, the new node must hang off the last node, and a list that keeps only a head has to find that node by walking. From the head it takes $n - 1$ hops to reach the last of $n$ nodes, so inserting at the end takes $\Theta(n)$ time, plus a special case for the empty list, where the new node becomes the head. The function `insert_end` in the next section does exactly this. Building a list of $n$ nodes with it is slow: the second node needs 0 hops, the third 1, and the last $n - 2$, so the walks make $(n - 1)(n - 2)/2$ hops in all, which is $\Theta(n^2)$.

A tail pointer removes the walk. If the program keeps `tail` pointing at the last node, as the building loop did, inserting at the end takes two writes, `tail->next = n` and then `tail = n`, in $\Theta(1)$ time (Figure 2, top). The cost moves elsewhere: every operation that can change the last node must keep `tail` correct, including inserting into an empty list, where head and tail both become the new node, and deleting the last node. A common arrangement is a small `struct list` that holds both pointers, `head` and `tail`, with functions that take a pointer to it.

![Top: the list 10, 20, 30, 40 with head on 10 and the old tail on 40; a new node holding 50 is linked after 40, and tail now points at it; the two writes are 1: tail->next = n and 2: tail = n. Bottom: the list 10, 20, 30, 40 with tail on 40; a pointer p makes hop 1 from 10 to 20 and hop 2 from 20 to 30 and stops on 30, because no arrow leads from 40 back to 30.](figures/tail-pointer.svg)

*Figure 2. Top: with a tail pointer, inserting at the end takes two writes. Bottom: deleting the last node still needs the second-last node, and only a walk from the head finds it.*

The tail pointer helps only with insertion at the end. Deleting the last node, the bottom half of the figure, still takes $\Theta(n)$ time, for a reason the section on [deletion](#delete) explains.

## Inserting at a position or after a key {#insert-position}

Inserting 25 at position 2 of 10 → 20 → 30 → 40 means that 25 becomes the node at position 2, the third node, giving 10 → 20 → 25 → 30 → 40. The node whose `next` must change is the one just before the gap, at position 1. In general, to insert at a position $pos \ge 1$, a pointer `p` starts on the head and makes $pos - 1$ hops; here that is 1 hop, from 10 to 20. Position 0 is the front, handled as before, and a position equal to the length is the end.

Then come two writes, shown in Figure 3:

1. `n->next = p->next;` makes the new node point at the successor of `p`, here 30. For a moment two arrows lead to 30, which does no harm.
2. `p->next = n;` makes `p` point at the new node, and the list reads 10 → 20 → 25 → 30 → 40.

The order of the two writes matters. If `p->next = n;` runs first, it overwrites the only pointer to 30. The other assignment, `n->next = p->next;`, then reads the new value of `p->next`, which is `n` itself, so the new node points at itself, and 30 and 40 can no longer be reached.

![Three rows inserting 25 between 20 and 30 in the list 10, 20, 30, 40, with p on 20 and n the new node. Row 1, write 1: n->next = p->next, so 25 points at 30 while 20 still points at 30. Row 2, write 2: p->next = n, so 20 points at 25 and 25 at 30. Row 3, the wrong order: 20 points at 25, 25 points at itself, and the nodes 30 and 40, drawn grey, are lost.](figures/insert-two-writes.svg)

*Figure 3. The two writes that insert 25 after 20, and what the wrong order does.*

<StruxReplay input="verify/strux/sll-insert-pos-2.json" label="Watch this insertion in Strux" />

Here are `insert_end` and `insert_at`. The second one takes `struct node **` because it may have to change head and also returns whether it succeeded.

```c id="insert"
struct node *insert_end(struct node *head, int value) {
    struct node *n = new_node(value);
    if (head == NULL) return n;        // the new node is the whole list
    struct node *p = head;
    while (p->next != NULL)            // walk to the last node
        p = p->next;
    p->next = n;
    return head;
}

// make value node number pos (0 is the front); false if pos is not in 0..length
bool insert_at(struct node **headp, int pos, int value) {
    if (pos < 0) return false;         // no negative positions
    if (pos == 0) {                    // the new node becomes the head
        *headp = insert_front(*headp, value);
        return true;
    }
    struct node *p = *headp;
    for (int i = 0; i < pos - 1 && p != NULL; i++)   // pos - 1 hops
        p = p->next;
    if (p == NULL) return false;       // no node number pos - 1
    struct node *n = new_node(value);
    n->next = p->next;                 // 1: n points at p's successor
    p->next = n;                       // 2: p points at n
    return true;
}
```

`insert_at` returns `false` for a negative position, which it rejects before the walk, and when there is no node at position $pos - 1$, which happens for any position greater than the length. The loop tests `p != NULL` before every hop, so a position far past the end stops the walk instead of following a null pointer. In the complete program below, inserting 25 at position 2 succeeds, and inserting 99 at position 9 into the list of 5 nodes is refused. Strux's `insert_at` makes the same walk and the same two writes; it returns the new head instead of a status and assumes that the position is valid.

The walk takes $pos - 1$ hops and the rest is constant work, so inserting at position $k$ takes $\Theta(k)$ time: cheap near the front and $\Theta(n)$ at the end. An array behaves the other way round, since inserting at index $k$ shifts the $n - k$ elements after it.

**Inserting after a key** works the same way. Search for the first node holding the key, and if there is one, make the same two writes with `p` on that node. Once the node is found, inserting after it takes $\Theta(1)$ time; the search before it is what costs $\Theta(n)$. **Inserting before a key** is harder in a singly linked list, because the arrow that must change belongs to the node before the key, and arrows only go forward. The search therefore carries a second pointer, `prev`, one node behind, the same technique that deletion uses.

> [!STRUX] Practice in Strux
> - [Insert after a key](strux:topic/sll-insert-after) has presets for the middle, after the last node and a missing key; predict which arrow changes before playing.
> - [Insert before a key](strux:topic/sll-insert-before) shows `prev` trailing one step behind `curr`; try the preset that inserts before the first node.
> - [Insert at the end](strux:topic/sll-insert-end) counts every hop of the walk; compare the empty list with the seven-node preset.

<Quiz id="q4" />

## Deleting the first node, a key, or the last node {#delete}

Deleting a node means making the arrow that leads to it lead past it, and then freeing it. As with insertion, the real work is finding the node whose arrow changes.

**The first node.** The arrow to the first node is head itself. Save the first node in a pointer `victim`, move head to `head->next`, and only then call `free(victim)`. Freeing first and reading `head->next` afterwards would read memory that no longer belongs to the program, a [use after free](/memory-leaks-can-leave-you-broke#use-after-free). On an empty list there is nothing to delete. This takes $\Theta(1)$ time, and the complete program's `delete_front` does exactly these steps.

**The first node holding a key.** Two pointers walk together: `curr` looks at each node in turn, and `prev` trails one node behind it. When `curr` finds the key, `prev->next = curr->next` makes the arrow jump over `curr`, and `curr` is freed. If the key is in the first node, `prev` is still `NULL`, and the arrow to change is head. If `curr` reaches `NULL`, the key is not in the list and nothing changes.

**The last node.** After the deletion the second-last node is the last one, so its `next` must become `NULL`. A pointer `p` therefore walks until `p->next->next` is `NULL`, which means `p` is on the second-last node. Lists with zero or one node are handled first, because for them that expression would follow a null pointer.

```c id="delete"
struct node *delete_key(struct node *head, int key) {
    struct node *prev = NULL, *curr = head;
    while (curr != NULL && curr->data != key) {
        prev = curr;                   // prev trails one node behind curr
        curr = curr->next;
    }
    if (curr == NULL) return head;     // key is not in the list
    if (prev == NULL) head = curr->next;   // curr is the first node
    else prev->next = curr->next;          // prev's arrow jumps over curr
    free(curr);
    return head;
}

struct node *delete_end(struct node *head) {
    if (head == NULL || head->next == NULL) {   // zero or one node
        free(head);                             // free(NULL) does nothing
        return NULL;
    }
    struct node *p = head;
    while (p->next->next != NULL)      // stop on the second-last node
        p = p->next;
    struct node *last = p->next;
    p->next = NULL;                    // p becomes the last node
    free(last);
    return head;
}
```

Deleting 10 from 10 → 20 → 30 → 40 → 50 is the head case. One comparison finds the key in the first node, `prev` is still `NULL`, head moves to 20, and the old first node is freed.

<StruxReplay input="verify/strux/sll-delete-head-key.json" label="Watch the head case in Strux" />

Deleting the last node of 10 → 20 → 30 → 40 walks `p` from 10 to 30, the second-last node, in 2 hops, sets the `next` of 30 to `NULL`, and frees 40, as the bottom of Figure 2 shows. Strux's `delete_end` tests the empty list and the one-node list separately, but its walk is the same.

<StruxReplay input="verify/strux/sll-delete-last.json" label="Watch the walk to the second-last node in Strux" />

For a list of $n \ge 2$ nodes the walk takes $n - 2$ hops, so deleting the last node takes $\Theta(n)$ time. A tail pointer does not change this, which makes it a favourite interview question. The tail gives the last node at once, but deleting it means writing `NULL` into the second-last node and then moving `tail` to that node, and the last node holds no arrow back to it. Only a walk from the head finds it. A [doubly linked list](/doubly-linked-lists-one-step-at-a-time#tail), whose nodes also point backwards, deletes its last node in $\Theta(1)$ time, which is one reason to pay for the extra pointer.

In summary, deleting the first node takes $\Theta(1)$ time, deleting a key takes $\Theta(n)$ in the worst case (the key is last or missing) and $\Theta(1)$ in the best case (the key is first), and deleting the last node takes $\Theta(n)$ time.

<Quiz id="q5" />

## Freeing the whole list {#freeing}

Every node came from `malloc`, so every node must go back with `free`. A program that drops its head pointer without freeing the nodes leaks the whole list. Freeing is a walk with one rule: read `next` before freeing the node, because once a node is freed its memory may already hold something else. The function `free_list` in the complete program saves `head->next` in a variable `next`, frees `head`, moves `head` to `next`, and repeats until `head` is `NULL`. The tempting `for` loop that frees `p` and then steps with `p = p->next` reads the freed node in its step expression, and [Freeing a linked list](/memory-leaks-can-leave-you-broke#freeing-a-list) shows how that crashes on a real machine. A shorter correct version reuses `delete_front`: `while (head) head = delete_front(head);`.

After `free_list(head)` the caller's head still holds the old address, which now points at freed memory, so the program sets `head = NULL` straight away. A version of `free_list` that takes `struct node **` could do that itself.

Freeing takes $\Theta(n)$ time, one `free` per node. The complete program gathers every function of the chapter so far and runs them in turn on one list.

<details><summary>Full program</summary>

```c title="list.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;                  // the value this node holds
    struct node *next;         // the next node, or NULL after the last one
};

// a new node on the heap, holding value and pointing nowhere yet
struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {           // out of memory: give up
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->data = value;
    n->next = NULL;
    return n;
}

void print_list(const char *label, const struct node *head) {
    printf("%-14s", label);
    for (const struct node *p = head; p != NULL; p = p->next)
        printf("%d -> ", p->data);
    printf("NULL\n");
}

int length(const struct node *head) {
    int count = 0;
    for (const struct node *p = head; p != NULL; p = p->next)
        count++;
    return count;
}

// the first node holding key, or NULL if there is none
struct node *search(struct node *head, int key) {
    for (struct node *p = head; p != NULL; p = p->next)
        if (p->data == key)
            return p;
    return NULL;
}

// put a new node before the first one; returns the new head
struct node *insert_front(struct node *head, int value) {
    struct node *n = new_node(value);
    n->next = head;            // 1: the new node points at the old first node
    return n;                  // 2: the caller stores it as the new head
}

struct node *insert_end(struct node *head, int value) {
    struct node *n = new_node(value);
    if (head == NULL) return n;        // the new node is the whole list
    struct node *p = head;
    while (p->next != NULL)            // walk to the last node
        p = p->next;
    p->next = n;
    return head;
}

// make value node number pos (0 is the front); false if pos is not in 0..length
bool insert_at(struct node **headp, int pos, int value) {
    if (pos < 0) return false;         // no negative positions
    if (pos == 0) {                    // the new node becomes the head
        *headp = insert_front(*headp, value);
        return true;
    }
    struct node *p = *headp;
    for (int i = 0; i < pos - 1 && p != NULL; i++)   // pos - 1 hops
        p = p->next;
    if (p == NULL) return false;       // no node number pos - 1
    struct node *n = new_node(value);
    n->next = p->next;                 // 1: n points at p's successor
    p->next = n;                       // 2: p points at n
    return true;
}

// remove the first node; returns the new head
struct node *delete_front(struct node *head) {
    if (head == NULL) return NULL;
    struct node *victim = head;
    head = head->next;                 // move head past the first node,
    free(victim);                      // and only then free it
    return head;
}

// remove the first node holding key; returns the head
struct node *delete_key(struct node *head, int key) {
    struct node *prev = NULL, *curr = head;
    while (curr != NULL && curr->data != key) {
        prev = curr;                   // prev trails one node behind curr
        curr = curr->next;
    }
    if (curr == NULL) return head;     // key is not in the list
    if (prev == NULL) head = curr->next;   // curr is the first node
    else prev->next = curr->next;          // prev's arrow jumps over curr
    free(curr);
    return head;
}

// remove the last node; returns the head (NULL if the list becomes empty)
struct node *delete_end(struct node *head) {
    if (head == NULL || head->next == NULL) {   // zero or one node
        free(head);                             // free(NULL) does nothing
        return NULL;
    }
    struct node *p = head;
    while (p->next->next != NULL)      // stop on the second-last node
        p = p->next;
    struct node *last = p->next;
    p->next = NULL;                    // p becomes the last node
    free(last);
    return head;
}

void free_list(struct node *head) {
    while (head != NULL) {
        struct node *next = head->next;    // read the link before free
        free(head);
        head = next;
    }
}

int main(void) {
    struct node *head = NULL, *tail = NULL;
    for (int v = 10; v <= 40; v += 10) {   // build 10 20 30 40, front to back
        struct node *n = new_node(v);
        if (head == NULL)
            head = n;                      // the first node is the head
        else
            tail->next = n;                // later nodes hang off the tail
        tail = n;
    }
    print_list("built:", head);
    printf("length %d, 30 %s, 99 %s\n", length(head),
           search(head, 30) ? "found" : "missing", search(head, 99) ? "found" : "missing");

    insert_at(&head, 2, 25);
    print_list("insert_at 2:", head);
    if (!insert_at(&head, 9, 99))
        printf("insert_at 9:  refused, the list has %d nodes\n", length(head));
    head = insert_front(head, 5);
    head = insert_end(head, 50);
    print_list("front, end:", head);

    head = delete_front(head);
    head = delete_key(head, 25);
    print_list("delete 5, 25:", head);
    head = delete_key(head, 10);
    print_list("delete 10:", head);
    head = delete_end(head);
    print_list("delete_end:", head);

    free_list(head);
    head = NULL;                           // the nodes are gone; so is the list
    return 0;
}
```

</details>

```text output-of="list.c"
built:        10 -> 20 -> 30 -> 40 -> NULL
length 4, 30 found, 99 missing
insert_at 2:  10 -> 20 -> 25 -> 30 -> 40 -> NULL
insert_at 9:  refused, the list has 5 nodes
front, end:   5 -> 10 -> 20 -> 25 -> 30 -> 40 -> 50 -> NULL
delete 5, 25: 10 -> 20 -> 30 -> 40 -> 50 -> NULL
delete 10:    20 -> 30 -> 40 -> 50 -> NULL
delete_end:   20 -> 30 -> 40 -> NULL
```

Each line shows the list after one step. The refused insertion leaves the list unchanged, `delete_front` removes the 5 that `insert_front` added, deleting 10 takes the head case of `delete_key`, and `delete_end` walks to 40, the second-last node, before freeing 50.

## A dummy head node {#sentinel}

Several functions above contain an `if` for the empty list or for the first node: `insert_end`, `insert_at` at position 0, and `delete_key` when the key is in the first node. The cause is always the same. Every node except the first is reached through the `next` field of the node before it, but the first node is reached through head, which is a different kind of variable.

A **dummy head node**, also called a header node or a sentinel, removes the difference. The list always begins with one extra node whose `data` is never used, and head points at that node for the whole life of the list. The real nodes start at `head->next`, an empty list is a dummy whose `next` is `NULL`, and every real node, the first one included, now has a node before it (Figure 4).

![Four rows. A plain empty list is head holding NULL. An empty list with a dummy is head pointing at a grey dummy node whose next is NULL. A plain list holding 10 and 20 is head to 10 to 20 to NULL. With a dummy it is head to the dummy to 10 to 20 to NULL.](figures/sentinel.svg)

*Figure 4. Without a dummy, head changes when the first node changes. With a dummy, head always points at the dummy.*

With the dummy in place, inserting into a sorted list and deleting a key need no special case, and neither function ever changes head, so both take head by value and return nothing.

```c id="sentinel"
// insert value so the list stays in increasing order
void insert_sorted(struct node *head, int value) {
    struct node *prev = head;                  // start on the dummy
    while (prev->next != NULL && prev->next->data < value)
        prev = prev->next;
    struct node *n = new_node(value);
    n->next = prev->next;
    prev->next = n;
}

// remove the first node holding key, if there is one
void delete_key(struct node *head, int key) {
    struct node *prev = head;                  // start on the dummy
    while (prev->next != NULL && prev->next->data != key)
        prev = prev->next;
    if (prev->next == NULL) return;            // key is not there
    struct node *victim = prev->next;
    prev->next = victim->next;
    free(victim);
}
```

Both functions keep `prev` on the node before the one being examined, starting on the dummy. In `insert_sorted`, an empty list, a new smallest value and a value larger than all the others go through the same lines. Inserting 25 into 10 → 20 → 30 → 40 compares 25 with 10, 20 and 30, which makes 3 comparisons and 2 hops, and links 25 after 20.

<StruxReplay input="verify/strux/sentinel-insert-25.json" label="Watch the insertion with a dummy in Strux" />

The complete program starts with an empty list and inserts 30, 10, 40, 20 and 25 in that order, which covers the empty list, a new smallest value and a new largest value. It prints `10 -> 20 -> 25 -> 30 -> 40 -> NULL`, and deleting 10, the first real node, then goes through the same lines as deleting any other key.

<details><summary>Full program</summary>

```c title="sentinel.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

struct node *new_node(int value) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    n->data = value;
    n->next = NULL;
    return n;
}

// insert value so the list stays in increasing order
void insert_sorted(struct node *head, int value) {
    struct node *prev = head;                  // start on the dummy
    while (prev->next != NULL && prev->next->data < value)
        prev = prev->next;
    struct node *n = new_node(value);
    n->next = prev->next;
    prev->next = n;
}

// remove the first node holding key, if there is one
void delete_key(struct node *head, int key) {
    struct node *prev = head;                  // start on the dummy
    while (prev->next != NULL && prev->next->data != key)
        prev = prev->next;
    if (prev->next == NULL) return;            // key is not there
    struct node *victim = prev->next;
    prev->next = victim->next;
    free(victim);
}

// print the real nodes, the ones after the dummy
void print_real(const char *label, const struct node *head) {
    printf("%-10s", label);
    for (const struct node *p = head->next; p != NULL; p = p->next)
        printf("%d -> ", p->data);
    printf("NULL\n");
}

int main(void) {
    struct node *head = new_node(0);           // the dummy; its data is never read
    print_real("empty:", head);
    int values[] = {30, 10, 40, 20, 25};       // into an empty list, then smallest, ...
    for (int i = 0; i < 5; i++)
        insert_sorted(head, values[i]);
    print_real("sorted:", head);
    delete_key(head, 10);                      // the first real node: no special case
    delete_key(head, 99);                      // not there: nothing happens
    print_real("deleted:", head);
    while (head != NULL) {                     // free the real nodes and the dummy
        struct node *next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
```

```text output-of="sentinel.c"
empty:    NULL
sorted:   10 -> 20 -> 25 -> 30 -> 40 -> NULL
deleted:  20 -> 25 -> 30 -> 40 -> NULL
```

</details>

The price is one node of memory per list and some discipline: printing, counting and searching start at `head->next`, and freeing the list frees the dummy as well. Two related techniques remove the special first-node case without a permanent dummy. A function can put a temporary dummy node on its own stack, `struct node dummy = {0, head};`, work with it, and return `dummy.next` as the new head; [merging two sorted lists](/dsa-linked-lists#merge) uses this trick, and so does the list merge of [merge sort](/merge-sort#linked-lists). Or a function can walk a pointer to the arrow itself, of type `struct node **`, which points first at head and then at one `next` field after another; the first problem in the [interview section](#interview) is solved that way.

> [!STRUX] Practice in Strux
> - [Delete with a dummy against delete without one](strux:compare/sentinel-delete,sll-delete-key) runs both versions side by side; type the list 10 20 30 40 and the key 10 into both and count the special cases.
> - [Linked lists from scratch](strux:course/lists) is a guided sequence through traversal, search, insertion at the front, the end and a position, deletion at the front and by key, reversal, a first look at doubly and circular lists, and the dummy node, with a note on what to watch at each step.

<Quiz id="q6" />

## Linked list or array? {#list-vs-array}

The table compares a [dynamic array](/dynamic-arrays-and-amortized-analysis) of $n$ elements with a singly linked list that keeps both a head and a tail pointer.

| Operation | Dynamic array | Singly linked list |
|---|---|---|
| Read or write the element at position $k$ | $\Theta(1)$ | $\Theta(k)$ |
| Insert or delete at the front | $\Theta(n)$ | $\Theta(1)$ |
| Insert at the end | $\Theta(1)$ amortized | $\Theta(1)$ |
| Delete at the end | $\Theta(1)$ | $\Theta(n)$ |
| Insert or delete at position $k$ | $\Theta(n - k)$ | $\Theta(k)$ |
| Insert after a node already in hand | $\Theta(n)$ in the worst case | $\Theta(1)$ |
| Search unsorted data | $\Theta(n)$ | $\Theta(n)$ |
| Search sorted data | $\Theta(\log n)$ | $\Theta(n)$ |

Three entries deserve a comment. First, "linked lists insert and delete in constant time" is true only once the program holds a pointer to the node before the change. Finding that node by position or by key costs $\Theta(k)$ or $\Theta(n)$, so inserting at a random position is linear for both structures. Second, [binary search](/binary-search) needs to reach the middle element in one step. On a list each probe is a walk, so even a sorted list is searched in $\Theta(n)$ time. Third, the array's $\Theta(1)$ for inserting at the end is amortized: one insertion that grows the array copies every element.

Memory use is often listed as an advantage of lists, but the numbers point the other way. Each node carries a pointer as well as its value, and with the 16-byte node above, a list of 1000 ints needs 16000 bytes, four times the 4000 bytes of an array, before the allocator adds its own bookkeeping to every block. A dynamic array that grows by doubling has fewer unused slots than used ones once it has grown at least once, as long as nothing is removed, because each growth leaves it just over half full.

Speed in practice also favours arrays. An array's elements are adjacent, so each [cache](/memory-systems-and-cache-basics#cache-idea) line that the processor loads brings several of them, and the hardware can predict the next address. A list's nodes can be anywhere, and the processor cannot start loading a node until it has read its address from the node before. Walking a list is therefore usually several times slower than scanning an array of the same length, although both take $\Theta(n)$ time.

Lists win when a program inserts and deletes at nodes it already holds pointers to, as an LRU cache does with a hash table pointing into a doubly linked list (see [hashing](/hashing#lru-cache)), when whole lists are spliced together by changing a few pointers, and when elements must not move: a node keeps its address for its whole life, while a dynamic array may move every element when it grows, so a program must treat every pointer into it as invalid afterwards.

<Quiz id="q7" />

## The kinds of linked lists {#kinds}

Everything so far has been a **singly linked list**: one link per node, a `NULL` at the end, and traversal in one direction only. Three variations change the links, and a dummy node can be added to any of them, as Figure 5 shows.

![Four lists holding 10, 20, 30, where a slash marks a NULL link. Singly linked: each node points at the next and the last link is NULL. Doubly linked: each node has prev and next fields; the first prev and the last next are NULL. Circular: the last node points back at the first. Circular doubly linked: next of the last node points at the first and prev of the first points at the last.](figures/list-kinds.svg)

*Figure 5. Singly, doubly, circular and circular doubly linked lists. A slash marks a NULL link.*

- A **doubly linked list** gives every node a `prev` pointer as well. It can walk backwards, delete a node it holds a pointer to in $\Theta(1)$ time, and delete its last node in $\Theta(1)$ time with a tail pointer. Each node pays for one more pointer, and each insertion writes four links instead of two. [Doubly linked lists](/doubly-linked-lists-one-step-at-a-time) builds one.
- A **circular linked list** makes the last node point back at the first, so no link is `NULL`. It is usually [kept through a pointer to its last node](/circular-linked-lists-one-step-at-a-time#tail-pointer), because the first node is then just one hop away, which gives both ends in $\Theta(1)$ time. Traversal has to stop when it returns to its starting node, which is why it is written as a `do`-`while` loop. [Circular linked lists](/circular-linked-lists-one-step-at-a-time) covers it, together with the circular doubly linked list.
- A **header list** is any of these with a dummy node in front, as in the previous section.

Lists are also the building blocks of other structures: [stacks](/introduction-to-stacks#linked-stack) and [queues](/introduction-to-queues#linked-queue) without a capacity limit, the chains of a [hash table](/hashing#chaining), the adjacency lists of a [graph](/introduction-to-graphs), sparse [polynomials](/sparse-matrices-and-polynomials), and the free list inside a [memory allocator](/bigger-example-1-custom-memory-allocator#pool-and-header), which threads its links through the free blocks themselves. The C standard library has no list type, but libraries such as [GLib](/what-is-the-c-library#glib) provide singly and doubly linked lists ready-made. The classic pointer techniques on lists, reversal, fast and slow pointers, and merging, are the subject of [Linked list techniques](/dsa-linked-lists).

## Interview questions {#interview}

The basic operations come back in interviews in a few standard forms. Three of them follow as short problems with solutions, and the quiz question after them returns to the second.

**Problem 1.** A singly linked list holds 1, 2, 3, ..., 10 in this order. Write a C function that deletes every node holding an odd value. This is LeetCode 203, "Remove Linked List Elements", with the test "equal to a given value" replaced by "odd".

> [!SOLUTION] Show solution
>
> 1. Walk a pointer `link` of type `struct node **` that always holds the address of the arrow leading to the current node: first `&head`, later `&p->next` for some node `p`. The node under examination is `*link`.
> 2. If `(*link)->data` is odd, save the node in `curr`, set `*link = curr->next` so that the arrow jumps over it, and free `curr`. Leave `link` where it is, because the same arrow now leads to the next node, which also has to be examined.
> 3. Otherwise move on with `link = &curr->next`.
> 4. When the first node is odd, the arrow being changed is head itself, so no special case is needed. The test `data % 2 != 0` is also correct for negative odd values, whose remainder in C is -1.
> 5. Each node is examined once, so the function takes $\Theta(n)$ time and $\Theta(1)$ extra space. For the list 1 to 10 it leaves 2 → 4 → 6 → 8 → 10.
>
> <details><summary>Full program</summary>
>
> ```c title="odd.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> struct node {
>     int data;
>     struct node *next;
> };
>
> // remove every node holding an odd value
> void delete_odd(struct node **headp) {
>     struct node **link = headp;            // the arrow that may have to change
>     while (*link != NULL) {
>         struct node *curr = *link;
>         if (curr->data % 2 != 0) {         // odd, negative odd numbers included
>             *link = curr->next;            // the arrow jumps over curr
>             free(curr);                    // link stays: it now points at the next node
>         } else {
>             link = &curr->next;            // keep curr; move to its arrow
>         }
>     }
> }
>
> void print_list(const char *label, const struct node *head) {
>     printf("%-8s", label);
>     for (const struct node *p = head; p != NULL; p = p->next)
>         printf("%d -> ", p->data);
>     printf("NULL\n");
> }
>
> int main(void) {
>     struct node *head = NULL, **end = &head;   // end: the arrow to fill next
>     for (int v = 1; v <= 10; v++) {
>         struct node *n = malloc(sizeof *n);
>         if (n == NULL) return EXIT_FAILURE;
>         n->data = v;
>         n->next = NULL;
>         *end = n;
>         end = &n->next;
>     }
>     print_list("before:", head);
>     delete_odd(&head);
>     print_list("after:", head);
>     while (head != NULL) {
>         struct node *next = head->next;
>         free(head);
>         head = next;
>     }
>     return 0;
> }
> ```
>
> ```text output-of="odd.c"
> before: 1 -> 2 -> 3 -> 4 -> 5 -> 6 -> 7 -> 8 -> 9 -> 10 -> NULL
> after:  2 -> 4 -> 6 -> 8 -> 10 -> NULL
> ```
>
> </details>

**Problem 2.** A function receives a pointer to one node of a singly linked list, guaranteed not to be the last node, and nothing else: no head. Delete that node's value from the list. This is LeetCode 237, "Delete Node in a Linked List".

> [!SOLUTION] Show solution
>
> 1. Without head there is no way to reach the node before, so its arrow cannot be changed. The trick is to delete the next node instead, after copying its value.
> 2. Let `node` be the given node and `nxt = node->next`. Copy `node->data = nxt->data`, then unlink the successor with `node->next = nxt->next`, and `free(nxt)`.
> 3. The list now reads as if the given node had been removed, in $\Theta(1)$ time. For 10 → 20 → 30 → 40 and the node holding 20, the node keeps its place but takes the value 30, the old node holding 30 is freed, and the list reads 10 → 30 → 40.
> 4. The trick fails for the last node, which has no successor to copy from, and that is why the problem rules it out. It also changes which node object holds which value, so any other pointer to the freed successor now dangles. Say both limits in an interview.

**Problem 3.** Design a singly linked list with the operations `get(index)`, `addAtHead(val)`, `addAtTail(val)`, `addAtIndex(index, val)` and `deleteAtIndex(index)`, where indices are 0-based, an invalid index makes `get` return -1 and the other operations do nothing, and `addAtIndex` with an index equal to the length appends. This is LeetCode 707, "Design Linked List".

> [!SOLUTION] Show solution
>
> 1. Keep a dummy head node and a size counter. With the dummy, `addAtIndex(i, val)` and `deleteAtIndex(i)` both walk a pointer from the dummy $i$ hops to the node before position $i$, so the front needs no special case.
> 2. Use the size to check indices before walking: `get` and `deleteAtIndex` need $0 \le i < \text{size}$, and `addAtIndex` needs $0 \le i \le \text{size}$. Then the walk can never fall off the end.
> 3. `addAtHead` is `addAtIndex(0, val)` and `addAtTail` is `addAtIndex(size, val)`. With a tail pointer `addAtTail` takes $\Theta(1)$ time, but then `deleteAtIndex` must move the tail back when it removes the last node, and `addAtIndex` must move it forward when it inserts at the end; forgetting either update is the usual bug.
> 4. The return value -1 for an invalid `get` is the problem's convention. In C code of your own, return a status and pass the value through a pointer, since -1 could be a real element.

<Quiz id="q8" />

The [next chapter](/doubly-linked-lists-one-step-at-a-time) adds the backward pointer. Most of the special cases of this chapter come back, now with four links to keep consistent instead of two, and in exchange deleting a node that the program already holds no longer needs a walk from the head.
