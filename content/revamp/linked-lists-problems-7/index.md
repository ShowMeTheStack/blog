---
title: "Linked Lists, Round 2, 7: Adding Numbers Stored as Digit Lists and Adding Numbers with Most Significant Digit First"
slug: "linked-lists-problems-7"
date: "2026-12-24"
updated: "2026-12-24"
description: "Adding two numbers stored as chains of digits, first with the ones digit at the head and then with the biggest digit at the head, using a carry, a dummy node and two stacks."
tags: [data-structures, algorithms, interview-problems, linked-lists, c]
series: "Data Structures and Algorithms"
series_order: 221
teaches: [lc2-add-two-numbers, lc445-add-two-numbers-ii]
mentions: [polynomial-as-array, polynomial-add-multiply-divide]
prerequisites: [sparse-matrices-and-polynomials, linked-lists-problems-6]
merged_from: []
---

A number can be kept in a linked list with one digit per node, which lets it grow as long as memory allows. Adding two such numbers is the school method of adding column by column from the right and carrying. The earlier chapters on [reversing, merging and fast and slow pointers](/dsa-linked-lists) and the [first round of list problems](/linked-lists-problems-1) read a binary number stored in a list and rebuilt lists with a dummy node. This chapter uses the dummy node again, together with a carry, and it uses a [stack](/introduction-to-stacks#reverse-with-stack) to reverse the order of digits without changing the input.

The two problems differ only in where the ones digit sits. In the first it is at the head of each chain and the chains can be added directly. In the second it is at the far end, and the stack brings it forward.

## Add two digit chains {#lc2}

Practise it on LeetCode: 2. Add Two Numbers.

Two non-negative numbers are stored in two chains, one digit from 0 to 9 in each node, with the ones digit first. The chain 9 9 1 stands for 199 and the chain 5 9 stands for 95. Build and return a new chain in the same form that holds their sum, and leave both inputs unchanged. Our example is 199 + 95 = 294, so the answer is the chain 4 9 2.

Before reading on, think about how you add by hand. Which end of the numbers do you start from, and what do you carry?

### Brute force {#lc2-brute}

The direct approach turns each chain into an integer by walking along it and multiplying each digit by its place value 1, 10, 100 and so on, adds the two integers, and cuts the total into digits with `% 10` and `/ 10` to build the answer chain. Each chain is walked once, so the time is proportional to the number of digits. The weakness is the integer type. An `unsigned long` on a 32-bit machine can hold about 9 digits safely, and a chain may hold 100 digits or more, so the program below is correct only for short chains. The brute force is useful as a reference for testing the real solution on short inputs.

<details><summary>Brute force program</summary>

```c title="add_digits_brute.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

static unsigned long value(const struct node *p)
{
    unsigned long v = 0, place = 1;

    for (; p != NULL; p = p->next) {
        v += (unsigned long)p->val * place;
        place *= 10;
    }
    return v;
}

/* Turns both lists into numbers, adds them,
   builds the digit list of the sum (least
   significant first). Only for 9 digits or less. */
struct node *add_digits_brute(const struct node *a,
                              const struct node *b)
{
    unsigned long total = value(a) + value(b);
    struct node *head = NULL, *tail = NULL, *n;

    do {
        n = malloc(sizeof *n);
        if (n == NULL)
            return NULL;
        n->val = (int)(total % 10);
        n->next = NULL;
        if (tail == NULL)
            head = n;
        else
            tail->next = n;
        tail = n;
        total /= 10;
    } while (total != 0);
    return head;
}

static struct node a[3] = {{9, &a[1]}, {9, &a[2]}, {1, NULL}};
static struct node b[2] = {{5, &b[1]}, {9, NULL}};

int main(void)
{
    struct node *sum = add_digits_brute(a, b), *p;

    for (p = sum; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("is %lu\n", value(sum));
    return 0;
}
```

```text output-of="add_digits_brute.c"
4 9 2 is 294
```

</details>

### The key observation {#lc2-idea}

Addition by hand starts at the ones column, and the ones digit of each number is the head of its chain. So both chains can be walked from the head at the same time, one column per step. A column has at most three inputs: the carry from the previous column, a digit of the first number and a digit of the second. The largest possible sum is 9 + 9 + 1 = 19, so the digit to write is `sum % 10` and the carry to the next column is `sum / 10`, which is 0 or 1.

A chain that has run out of digits contributes 0. The loop therefore continues while the first chain has a digit, or the second has a digit, or a carry is left. The third condition matters for 5 + 5: both chains finish after one column, but the carry of 1 still has to become a node, giving the chain 0 1 for the number 10.

The answer is built front to back. A dummy node placed in the function's own frame and a pointer `tail` to the last node of the answer let the first real node be appended in the same way as every other node, so there is no special case for an empty answer.

<Quiz id="q1" />

### The solution in C {#lc2-code}

The function `add_digits` follows the observation closely. The loop condition has the three parts described above. Inside the loop `sum` starts as the carry. If `a` is not null its digit is added and `a` moves to the next node, and the same is done for `b`. Then `new_node(sum % 10)` creates the digit node, and if `malloc` failed the function frees the part of the answer built so far and returns null. Otherwise the node is linked after `tail`, `tail` moves to it, and `carry` becomes `sum / 10`. When the loop ends, `dummy.next` is the head of the answer. The chains are only read through `const` pointers, so the inputs stay unchanged.

The first block below sets up the dummy node and the loop that adds one column per step.

```c id="lc2-core"
struct node *add_digits(const struct node *a,
                        const struct node *b)
{
    struct node dummy, *tail = &dummy, *n;
    int carry = 0, sum;

    dummy.next = NULL;
    while (a != NULL || b != NULL || carry != 0) {
        sum = carry;
        if (a != NULL) {
            sum += a->val;
            a = a->next;
        }
        if (b != NULL) {
            sum += b->val;
            b = b->next;
        }
```

The rest of the loop writes the digit and passes the carry on.

```c id="lc2-core-2"
        n = new_node(sum % 10);
        if (n == NULL) {
            free_list(dummy.next);
            return NULL;
        }
        tail->next = n;
        tail = n;
        carry = sum / 10;
    }
    return dummy.next;
}
```

<details><summary>Full program</summary>

```c title="add_digits.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

static struct node *new_node(int val)
{
    struct node *n = malloc(sizeof *n);

    if (n != NULL) {
        n->val = val;
        n->next = NULL;
    }
    return n;
}

void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

/* a and b hold the digits of two numbers, least
   significant digit first. Returns a new list
   with the digits of the sum, or NULL if memory
   runs out. */
struct node *add_digits(const struct node *a,
                        const struct node *b)
{
    struct node dummy, *tail = &dummy, *n;
    int carry = 0, sum;

    dummy.next = NULL;
    while (a != NULL || b != NULL || carry != 0) {
        sum = carry;
        if (a != NULL) {
            sum += a->val;
            a = a->next;
        }
        if (b != NULL) {
            sum += b->val;
            b = b->next;
        }
        n = new_node(sum % 10);
        if (n == NULL) {
            free_list(dummy.next);
            return NULL;
        }
        tail->next = n;
        tail = n;
        carry = sum / 10;
    }
    return dummy.next;
}

static unsigned long value(const struct node *p)
{
    unsigned long v = 0, place = 1;

    for (; p != NULL; p = p->next) {
        v += (unsigned long)p->val * place;
        place *= 10;
    }
    return v;
}

static void show(const struct node *p)
{
    unsigned long v = value(p);

    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("is %lu\n", v);
}

static struct node a[3] = {{9, &a[1]}, {9, &a[2]}, {1, NULL}};
static struct node b[2] = {{5, &b[1]}, {9, NULL}};

int main(void)
{
    struct node *sum = add_digits(a, b);

    show(a);
    show(b);
    show(sum);
    free_list(sum);
    return 0;
}
```

</details>

```text id="lc2-out" output-of="add_digits.c"
9 9 1 is 199
5 9 is 95
4 9 2 is 294
```

<SeeLink src="verify/see/add_digits.c" output="lc2-out" label="Step through this in See" />

### Trace on our example {#lc2-trace}

The program prints both inputs and the sum with their values: the chain 9 9 1 is 199, the chain 5 9 is 95, and the answer 4 9 2 is 294. This matches 199 + 95 = 294.

The trace below follows the loop column by column. In step 1 the carry is 0 and the digits are 9 and 5, so the sum is 14. The digit 4 is written and the carry out is 1. In step 2 the carry in is 1 and the digits are 9 and 9, so the sum is 19, the digit 9 is written and the carry out is 1 again. In step 3 the carry in is 1, the first chain supplies the digit 1 and the second chain is finished and supplies nothing, so the sum is 2. The digit 2 is written and the carry out is 0. Both chains are finished and the carry is 0, so the loop stops with the answer 4 9 2.

The second run in the trace is 5 + 5. Step 1 gives the sum 10, so the digit 0 is written with carry out 1. Both chains are finished, but the carry keeps the loop going. Step 2 has the sum 1, and the digit 1 becomes a second node. The answer is the chain 0 1, which is the number 10.

<details><summary>Trace of the run</summary>

```text id="lc2-trace" output-of="trace_add_digits.c"
== 9 9 1 (199) + 5 9 (95)
step 1: carry in 0, a digit 9, b digit 5, sum 14, write digit 4, carry out 1, result so far: 4
step 2: carry in 1, a digit 9, b digit 9, sum 19, write digit 9, carry out 1, result so far: 4 9
step 3: carry in 1, a digit 1, b is finished, sum 2, write digit 2, carry out 0, result so far: 4 9 2
4 9 2 
== 5 (5) + 5 (5), a last carry makes a new node
step 1: carry in 0, a digit 5, b digit 5, sum 10, write digit 0, carry out 1, result so far: 0
step 2: carry in 1, a is finished, b is finished, sum 1, write digit 1, carry out 0, result so far: 0 1
0 1 
```

</details>

### Cost and edge cases {#lc2-cost}

Let m and n be the lengths of the two chains. The loop runs once for every digit of the longer chain, and once more if a carry is left at the end, so it runs at most max(m, n) + 1 times. Each run does a constant amount of work, so the time is O(max(m, n)). The only memory besides the input is the answer, which has at most max(m, n) + 1 nodes, because the sum of two numbers of at most L digits is below 2 times 10 to the power L and so has at most L + 1 digits. Apart from the answer, the function uses a fixed number of variables, so the extra space is O(1).

Edge cases that the tests cover:

- 5 + 5 gives 0 1. The final carry must create a new node.
- 99 + 1 gives 0 0 1. The carry travels through every column and the answer is one node longer than the longer input.
- The chains have different lengths, in either order. A chain that is finished contributes 0, and the null check protects against reading a digit from it.
- 0 + 0 gives the single digit 0, and a chain such as 0 0 9, which has zeros in the high places, is added correctly. The answer 0 0 8 1 for 900 + 900 shows this.
- Chains of 60 digits are added correctly, which the brute force could not do.

> [!NOTE] Interview corner
> **What to say aloud.** "The ones digits are at the heads, so I walk both chains together like school addition. I loop while either chain has a digit or a carry is left, add them up, write sum modulo 10 and carry sum divided by 10. A dummy node and a tail pointer build the new chain. It takes O(max(m, n)) time and O(1) extra space, and the inputs are not changed."
>
> **Usual follow-ups.** What if the biggest digit comes first (the next problem). Can the sum be written into the longer chain to save memory (yes, but the last carry still needs one new node). How would you add k chains, or multiply two chains. Why not convert to integers (overflow for long chains).
>
> **Classic mistakes.** Stopping when the shorter chain ends. Forgetting the last carry node. Writing the carry as `sum > 10`, which loses the carry when the sum is exactly 10. Reading `a->val` when `a` is null. Not checking `malloc`.

<Quiz id="q2" />

<Quiz id="q3" />

The first problem was easy because the ones digit was at the head. Next, the ones digit is at the far end of each chain.

## Add chains, biggest digit first {#lc445} {#lc445}

Practise it on LeetCode: 445. Add Two Numbers II.

Two non-negative numbers are stored in two chains, one digit per node, with the biggest digit first, the way we write numbers. The chain 6 9 4 7 stands for 6947 and the chain 3 5 8 stands for 358. Build and return a new chain in the same form that holds their sum. Both inputs must stay unchanged, so reversing them, even temporarily, is not allowed. Each chain has at least one digit, and a number has no leading zeros except the single digit 0. Our example is 6947 + 358 = 7305, so the answer is the chain 7 3 0 5.

The ones digits are now at the far ends of the chains, and the chains have different lengths. Walking from the heads would pair the 6 of 6947 with the 3 of 358, which are in different columns.

### Brute force {#lc445-brute}

The brute force is the same as before with the digits in the other order. Walk each chain computing `v = v * 10 + digit`, add the two numbers, and cut the total into digits with `% 10` and `/ 10`. The digits come out ones digit first, so each new digit is put in front of the chain built so far, and the finished chain reads biggest digit first. The time is proportional to the number of digits. The limit is again the integer type: a chain of 100 digits does not fit in any built-in integer, so this version works only for about 9 digits or fewer.

<details><summary>Brute force program</summary>

```c title="add_msd_brute.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

static unsigned long value(const struct node *p)
{
    unsigned long v = 0;

    for (; p != NULL; p = p->next)
        v = v * 10 + (unsigned long)p->val;
    return v;
}

/* Turns both chains into numbers, adds them, and
   builds the digit chain of the sum, most
   significant digit first, by putting each new
   digit in front. Only for 9 digits or less. */
struct node *add_msd_brute(const struct node *a,
                           const struct node *b)
{
    unsigned long total = value(a) + value(b);
    struct node *head = NULL, *n;

    do {
        n = malloc(sizeof *n);
        if (n == NULL)
            return NULL;
        n->val = (int)(total % 10);
        n->next = head;
        head = n;
        total /= 10;
    } while (total != 0);
    return head;
}

static struct node a[4] = {{6, &a[1]}, {9, &a[2]}, {4, &a[3]}, {7, NULL}};
static struct node b[3] = {{3, &b[1]}, {5, &b[2]}, {8, NULL}};

int main(void)
{
    struct node *sum = add_msd_brute(a, b), *p;

    for (p = sum; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("is %lu\n", value(sum));
    return 0;
}
```

```text output-of="add_msd_brute.c"
7 3 0 5 is 7305
```

</details>

### The key observation {#lc445-idea}

Addition has to start from the ones digits, and a singly linked chain can only be walked from the head. A stack reverses order: when the digits are pushed while walking from the head, the top of the stack is the last digit of the chain, which is the ones digit. Popping then gives the digits in the order ones, tens, hundreds. With one stack per chain, the two tops are always in the same column, even when the numbers have different lengths, and a stack that is empty contributes 0.

The loop is the school addition of the first problem: the sum is the carry plus the popped digits, the digit written is `sum % 10` and the new carry is `sum / 10`, and the loop continues while a stack has digits or a carry is left. The digits are now produced ones first, so each new digit goes in front of the answer built so far. After the last column the front node is the biggest digit, and the answer reads in the right order.

Other solutions exist. One can reverse both chains, add as in the first problem and reverse the answer, but that either changes the inputs or needs them to be restored. Recursion with padding can also work. The stack version leaves the inputs untouched and is easy to explain.

<Quiz id="q4" />

### The solution in C {#lc445-code}

The solution has three small helpers and one main function. `push_front` makes a node and links it before a given node, which is how the answer grows towards the front. `to_stack` counts the nodes of a chain, allocates an array of that size and copies the digits into it from the head, so the first digit is at the bottom and the last digit is on top. It returns the count, and a null array means that `malloc` failed.

In `add_msd`, `na` and `nb` are the numbers of digits left on the two stacks. The expression `sa[--na]` lowers the count and reads that element, which is a pop. The loop is the one described above. If `push_front` fails, the chain built so far is freed and the function returns null. Both arrays are freed before the function returns, and the inputs are never modified.

The first block below fills the two stacks and starts the loop that pops one column per round.

```c id="lc445-core"
struct node *add_msd(const struct node *a,
                     const struct node *b)
{
    struct node *head = NULL, *n;
    int *sa, *sb, na, nb, carry = 0, sum;

    na = to_stack(a, &sa);
    nb = to_stack(b, &sb);
    if (sa == NULL || sb == NULL) {
        free(sa);
        free(sb);
        return NULL;
    }
    while (na > 0 || nb > 0 || carry != 0) {
        sum = carry;
        if (na > 0)
            sum += sa[--na];
        if (nb > 0)
            sum += sb[--nb];
```

Then the new digit goes in front of the answer, and the arrays are freed at the end.

```c id="lc445-core-2"
        n = push_front(sum % 10, head);
        if (n == NULL) {
            free_list(head);
            head = NULL;
            break;
        }
        head = n;
        carry = sum / 10;
    }
    free(sa);
    free(sb);
    return head;
}
```

<details><summary>Full program</summary>

```c title="add_msd.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int val;
    struct node *next;
};

/* A new node holding val, put in front of next. */
static struct node *push_front(int val,
                               struct node *next)
{
    struct node *n = malloc(sizeof *n);

    if (n != NULL) {
        n->val = val;
        n->next = next;
    }
    return n;
}

static void free_list(struct node *p)
{
    while (p != NULL) {
        struct node *next = p->next;
        free(p);
        p = next;
    }
}

/* Pushes the digits of the chain onto a fresh
   stack (an array, first digit at the bottom).
   Returns the count; *st is NULL if memory runs
   out. */
static int to_stack(const struct node *p, int **st)
{
    const struct node *q;
    int n = 0, i;

    for (q = p; q != NULL; q = q->next)
        n++;
    *st = malloc((n > 0 ? n : 1) * sizeof **st);
    if (*st == NULL)
        return 0;
    for (i = 0; i < n; i++, p = p->next)
        (*st)[i] = p->val;
    return n;
}

/* a and b hold the digits of two numbers, most
   significant digit first. Returns a new chain
   with the digits of the sum in the same form,
   or NULL if memory runs out. The inputs stay
   unchanged. */
struct node *add_msd(const struct node *a,
                     const struct node *b)
{
    struct node *head = NULL, *n;
    int *sa, *sb, na, nb, carry = 0, sum;

    na = to_stack(a, &sa);
    nb = to_stack(b, &sb);
    if (sa == NULL || sb == NULL) {
        free(sa);
        free(sb);
        return NULL;
    }
    while (na > 0 || nb > 0 || carry != 0) {
        sum = carry;
        if (na > 0)
            sum += sa[--na];
        if (nb > 0)
            sum += sb[--nb];
        n = push_front(sum % 10, head);
        if (n == NULL) {
            free_list(head);
            head = NULL;
            break;
        }
        head = n;
        carry = sum / 10;
    }
    free(sa);
    free(sb);
    return head;
}

static unsigned long value(const struct node *p)
{
    unsigned long v = 0;

    for (; p != NULL; p = p->next)
        v = v * 10 + (unsigned long)p->val;
    return v;
}

static void show(const struct node *p)
{
    unsigned long v = value(p);

    for (; p != NULL; p = p->next)
        printf("%d ", p->val);
    printf("is %lu\n", v);
}

static struct node a[4] = {{6, &a[1]}, {9, &a[2]}, {4, &a[3]}, {7, NULL}};
static struct node b[3] = {{3, &b[1]}, {5, &b[2]}, {8, NULL}};

int main(void)
{
    struct node *sum = add_msd(a, b);

    show(a);
    show(b);
    show(sum);
    free_list(sum);
    return 0;
}
```

</details>

```text id="lc445-out" output-of="add_msd.c"
6 9 4 7 is 6947
3 5 8 is 358
7 3 0 5 is 7305
```

<SeeLink src="verify/see/add_msd.c" output="lc445-out" label="Step through this in See" />

### Trace on our example {#lc445-trace}

The program prints the chain 6 9 4 7 as 6947, the chain 3 5 8 as 358, and the answer 7 3 0 5 as 7305, which is the correct sum.

In the trace, the first lines show the two stacks after the pushes. The stack for the first number holds 6 9 4 7 from bottom to top, so 7 is on top, and the stack for the second holds 3 5 8 with 8 on top. Then the rounds:

1. The carry in is 0. The pops give 7 and 8, so the sum is 15. The digit 5 is put in front, and the carry out is 1.
2. The carry in is 1. The pops give 4 and 5, so the sum is 10. The digit 0 is put in front, giving 0 5, and the carry out is 1.
3. The carry in is 1. The pops give 9 and 3, so the sum is 13. The digit 3 is put in front, giving 3 0 5, and the carry out is 1.
4. The carry in is 1. The first stack gives 6 and the second is empty, so the sum is 7. The digit 7 is put in front, giving 7 3 0 5, and the carry out is 0.

Both stacks are empty and the carry is 0, so the loop stops. The second run adds 99 and 1. Step 1 has the sum 10, step 2 again has the sum 10 because the carry meets the second 9, and step 3 has both stacks empty with a carry of 1, so the sum is 1. The answer is 1 0 0, which has one more node than the first number, because the last carry creates a new first node.

<details><summary>Trace of the run</summary>

```text id="lc445-trace" output-of="trace_add_msd.c"
== 6 9 4 7 (6947) + 3 5 8 (358)
push every digit of a and b, walking from the head:
  stack a (bottom to top): 6 9 4 7   (4 digits, top is the ones digit)
  stack b (bottom to top): 3 5 8   (3 digits, top is the ones digit)
step 1: carry in 0, pop a 7, pop b 8, sum 15, put 5 in front, carry out 1, result so far: 5
step 2: carry in 1, pop a 4, pop b 5, sum 10, put 0 in front, carry out 1, result so far: 0 5
step 3: carry in 1, pop a 9, pop b 3, sum 13, put 3 in front, carry out 1, result so far: 3 0 5
step 4: carry in 1, pop a 6, b is empty, sum 7, put 7 in front, carry out 0, result so far: 7 3 0 5
both stacks empty and carry 0: done
7 3 0 5 
== 9 9 (99) + 1 (1), a last carry makes a new first node
push every digit of a and b, walking from the head:
  stack a (bottom to top): 9 9   (2 digits, top is the ones digit)
  stack b (bottom to top): 1   (1 digit, top is the ones digit)
step 1: carry in 0, pop a 9, pop b 1, sum 10, put 0 in front, carry out 1, result so far: 0
step 2: carry in 1, pop a 9, b is empty, sum 10, put 0 in front, carry out 1, result so far: 0 0
step 3: carry in 1, a is empty, b is empty, sum 1, put 1 in front, carry out 0, result so far: 1 0 0
both stacks empty and carry 0: done
1 0 0 
```

</details>

### Cost and edge cases {#lc445-cost}

Let m and n be the lengths of the chains. Counting the nodes takes m + n steps and filling the two arrays takes another m + n. The loop runs at most max(m, n) + 1 times with constant work and one new node per run. The total time is O(m + n). Space is different from the first problem. The two arrays hold m + n integers, and the answer has at most max(m, n) + 1 nodes, so the extra space besides the answer is O(m + n). The digits are visited backwards, which is the reason for the stacks. On our example there are 7 pushes (4 digits and 3 digits) and 4 rounds.

Edge cases that the tests cover:

- 5 + 5 gives 1 0. The last carry creates a new first node.
- 99 + 1 and 1 + 99 both give 1 0 0, so the order of the arguments does not matter.
- 999 + 1 gives 1 0 0 0. Every column carries and the answer has one more digit than the longer input.
- 900 + 900 gives 1 8 0 0, and 100 + 0 gives 1 0 0. Zeros inside a number are ordinary digits.
- 0 + 0 gives the single digit 0.
- Chains of 60 digits work, since only the digits are stored. The brute force breaks far earlier.

> [!NOTE] Interview corner
> **What to say aloud.** "The ones digits are at the ends, and a singly linked chain can only be walked forward. So I push the digits of each chain on a stack, and the tops are the ones digits. Then I pop with a carry like school addition and put each new digit in front of the answer. It takes O(m + n) time and O(m + n) extra space for the stacks, and the inputs are untouched."
>
> **Usual follow-ups.** Can it be done without stacks (reverse both chains, add, reverse the answer, restoring the inputs afterwards, or recursion). Can the extra space be reduced to O(1) (reversing in place does it, at the cost of changing the inputs for a while). What if the numbers can be negative. What if the chains are very long (the stacks are arrays of digits, so there is no overflow).
>
> **Classic mistakes.** Appending the new digit at the tail, which gives the answer in reverse order. Forgetting the last carry node. Popping from an empty stack when the lengths differ. Reading the digits into an integer, which overflows. Not freeing the arrays on every path.

<Quiz id="q5" />

## Choosing the layout of the digits {#layout}

Both problems are school addition with a carry. The only difference is the direction in which the chains can be walked. When the ones digit is at the head, the chains are added in place of reading, and no extra memory is needed. When the ones digit is at the end, a stack (or a reversal) is needed to reach it, and that costs O(m + n) extra space.

As an exercise, try adding three chains in the first layout. Keep the loop and add a third `if` for the third chain. The carry can then be as large as 2, since 9 + 9 + 9 + 2 = 29, and the formulas `sum % 10` and `sum / 10` still work unchanged.
