---
title: "Memory Bugs: Leaks, Dangling Pointers, Double Free, and the Tools That Catch Them"
slug: "memory-leaks-can-leave-you-broke"
date: "2023-12-27T20:21:09.275Z"
updated: "2026-12-13"
description: "Heap memory comes with rules that the compiler does not check: free every block, free it once, and stop using it afterwards. This chapter shows how programs break those rules, how to structure code so they do not, and what Valgrind and the sanitizers report when they do."
tags: [c-programming, memory-leak, use-after-free, double-free, valgrind, addresssanitizer, leaksanitizer, ownership]
series: "c-programming"
series_order: 30
teaches: [memory-leak, lost-pointer, leak-on-error-path, use-after-free, double-free, invalid-free, uninitialized-heap-read, nested-allocation-cleanup, ownership-conventions, valgrind-memcheck, leak-sanitizer]
mentions: [malloc, calloc, realloc, free, free-null, strdup, dangling-pointer, linked-list, address-sanitizer, memory-sanitizer, allocator-block-header, fault-injection, goto-for-cleanup, use-after-free-warning, stdio-buffering, twos-complement]
prerequisites: [dynamic-memory-in-c, const-void-and-invalid-pointers, you-need-structures, simple-debugging-with-gdb]
merged_from: [memory-leaks-can-leave-you-broke]
---

[Dynamic Memory](/dynamic-memory-in-c) showed how to obtain blocks with `malloc`, `calloc` and `realloc` and return them with `free`. Every block must be freed exactly once and left alone afterwards, and the compiler checks none of this. A program that forgets a block, uses it after freeing it, frees it twice or reads it before writing it still compiles, and a small test often shows no symptom.

This chapter takes these mistakes one family at a time: how each arises, how to avoid it, and what Valgrind's Memcheck and the compiler sanitizers report.

**Prerequisites:** [Dynamic Memory](/dynamic-memory-in-c) for `malloc`, `free` and the safe `realloc` pattern; [Structures](/you-need-structures) for `struct` and `->`; [Dangling pointers](/const-void-and-invalid-pointers#dangling-pointers) for pointers that outlive their object; [Debugging with gdb](/simple-debugging-with-gdb#sanitizers), where the sanitizers are introduced.

## Memory leaks and lost pointers {#memory-leaks}

A **memory leak** is a block that a program no longer needs but never freed. The most common form is a block the program can no longer reach: once the last pointer holding its address is overwritten or goes out of scope, nothing can ever free it. Such a block is **lost**, and it stays allocated until the process ends.

When a process exits, the operating system takes back all of its memory, leaked blocks included, so a leak in a short program that runs once costs little. The damage comes from repeated leaks: a leak in a loop, or in a function a long-running server calls for every request, makes memory use grow for as long as the program runs.

**Question.** A server leaks one 40-byte block for every request and handles 1000 requests per second. How much memory has it lost after one hour, and after one day?

> [!SOLUTION] Show solution
> 1. Each second loses $40 \times 1000 = 40\,000$ bytes.
> 2. One hour has 3600 seconds:
>
>    $$
>    \begin{aligned}
>    40\,000 \times 3600 &= 144\,000\,000 \text{ B}\\
>    &= 144 \text{ MB}
>    \end{aligned}
>    $$
>
> 3. One day has 24 hours:
>
>    $$
>    144 \text{ MB} \times 24 = 3456 \text{ MB}
>    $$
>
>    which is about 3.5 GB.
> 4. The real growth is somewhat larger, because the allocator also keeps a little bookkeeping for every block.

### Three ways to lose a block {#losing-blocks}

The program below loses blocks in three typical ways. Figure 1 shows the first one with friendly addresses.

![p first points to block A at 1000; after the second malloc it points to block B at 1100, and no pointer leads to block A](figures/lost-pointer.svg)

*Figure 1. Overwriting the only pointer to block A leaves A allocated with no way to free it.*

```c title="leaks.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *p = malloc(10 * sizeof *p);        /* block A: 40 bytes */
    if (p == NULL) return 1;
    p = malloc(20 * sizeof *p);             /* A is now unreachable */
    if (p == NULL) return 1;

    for (int i = 1; i <= 3; i++) {
        char *msg = malloc(16);             /* a new block every pass */
        if (msg == NULL) return 1;
        snprintf(msg, 16, "pass %d", i);
        puts(msg);
    }                                       /* msg ends, its block stays */

    int **rows = malloc(2 * sizeof *rows);  /* 16 bytes of pointers */
    if (rows == NULL) return 1;
    rows[0] = malloc(4 * sizeof **rows);    /* 16 bytes */
    rows[1] = malloc(4 * sizeof **rows);    /* 16 bytes */
    rows = NULL;                            /* loses all three blocks */

    free(p);
    return 0;
}
```

<SeeLink src="verify/see/leaks.c" label="Step through this in See" />

The program prints `pass 1`, `pass 2` and `pass 3`, exits normally, and leaks seven blocks.

1. **Overwriting a pointer.** With a 4-byte `int`, block A has 40 bytes, say at 1000. The second `malloc` stores the address of a new 80-byte block, say 1100, in `p`, and nothing holds 1000 any more. The `free(p)` at the end releases only the second block. The fix is to call `free(p)` before reusing `p`, or to keep the new block in a second variable.
2. **Allocating in a loop.** The variable `msg` ends at the closing brace of each pass, while its block stays allocated. Three passes lose three 16-byte blocks. The fix is `free(msg);` as the last statement of the loop body.
3. **Losing the top of a structure.** `rows` holds the only pointer to an array of two 8-byte pointers, and that array holds the only pointers to two 16-byte rows. Setting `rows` to `NULL` loses the array and with it the rows. The correct order is both rows first and the array last, as the [next section](#error-paths) shows.

The same happens when a caller ignores a new block that a function returns, or when the only pointer is a local variable of a function that returns without freeing.

At exit, tools check every block still allocated for a remaining pointer to it. **Valgrind** runs an unchanged program on a simulated processor, and its default tool, **Memcheck**, watches every allocation and memory access. **LeakSanitizer** is compiled into the program; on Linux, `-fsanitize=address` enables it along with AddressSanitizer. Memcheck classifies leaked blocks as follows, and LeakSanitizer calls the same two cases direct and indirect leaks:

- **definitely lost**: no pointer to the block exists anywhere;
- **indirectly lost**: the only pointers to the block are stored inside other lost blocks, as with the two rows.

**Question.** Predict Memcheck's summary for `leaks.c`: how many bytes in how many blocks are definitely lost, and how many indirectly lost?

> [!SOLUTION] Show solution
> 1. Block A (40 bytes), the three `msg` blocks (16 bytes each) and the array of row pointers (16 bytes) have no pointer left anywhere, so they are definitely lost:
>
>    $$
>    \begin{aligned}
>    40 + 3 \times 16 + 16 &= 104 \text{ bytes}\\
>    1 + 3 + 1 &= 5 \text{ blocks}
>    \end{aligned}
>    $$
>
> 2. The two rows are still pointed to, but only from inside the lost array, so they are indirectly lost: $2 \times 16 = 32$ bytes in 2 blocks.
> 3. The 80-byte block that `p` points to at the end was freed, so it does not appear.

> [!REALRUN] On a real machine
> `leaks.c` built with gcc and `-g` on an x86-64 Linux machine and run under Memcheck. The report is shortened to its key lines; `...` marks what is left out.
>
> ```text
> $ valgrind --leak-check=full ./leaks
> ...
> ==2==     in use at exit: 136 bytes in 7 blocks
> ==2==   total heap usage: 9 allocs, 2 frees, 4,312 bytes allocated
> ==2==
> ==2== 40 bytes in 1 blocks are definitely lost in loss record 3 of 5
> ==2==    at 0x4850858: malloc (vg_replace_malloc.c:447)
> ==2==    by 0x40011BF: main (leaks.c:5)
> ==2==
> ==2== 48 (16 direct, 32 indirect) bytes in 1 blocks are definitely lost in loss record 4 of 5
> ==2==    at 0x4850858: malloc (vg_replace_malloc.c:447)
> ==2==    by 0x4001260: main (leaks.c:17)
> ==2==
> ==2== 48 bytes in 3 blocks are definitely lost in loss record 5 of 5
> ==2==    at 0x4850858: malloc (vg_replace_malloc.c:447)
> ==2==    by 0x4001206: main (leaks.c:11)
> ...
> ==2==    definitely lost: 104 bytes in 5 blocks
> ==2==    indirectly lost: 32 bytes in 2 blocks
> ```
>
> Each record names the `malloc` line of the lost block: line 5 for block A, line 17 for the row array with its 32 indirect bytes, and line 11 for the `msg` blocks. The ninth allocation is the C library's 4096-byte buffer for `stdout`, so the program itself requested $4312 - 4096 = 216$ bytes.
>
> Built with `-fsanitize=address`, the program printed this at exit (stack frames shortened, paths cut to file names):
>
> ```text
> ==2==ERROR: LeakSanitizer: detected memory leaks
> Direct leak of 48 byte(s) in 3 object(s) allocated from:
>     #1 0x64c7280432a6 in main leaks.c:11
> Direct leak of 40 byte(s) in 1 object(s) allocated from:
>     #1 0x64c72804325f in main leaks.c:5
> SUMMARY: AddressSanitizer: 88 byte(s) leaked in 4 allocation(s).
> ```
>
> LeakSanitizer missed the row array and its rows: both tools count any value that looks like a block's address as a pointer to it, and they scan slightly different memory, so a leftover copy of an address probably hid these blocks. The run exited with status 1, so a leak makes an automated test fail.

Fix the definitely lost blocks first; freeing a lost parent usually fixes its indirectly lost children too.

> [!DEEPER] Going deeper: the other two leak categories, and what free gives back
> - Memcheck also reports **still reachable** blocks, which a global or static pointer still points to at exit, and **possibly lost** blocks, which only a pointer into their middle reaches; `--show-leak-kinds=all` lists them. A possibly lost block usually means the program kept `p + k` and lost `p`.
> - LeakSanitizer reports neither kind. For a program with one block held by a global and one reached only through a pointer to its sixth byte, Memcheck listed both and LeakSanitizer stayed silent.
> - `free` returns a block to the allocator, which keeps small blocks inside the process for reuse. The memory use that the system reports for a program therefore need not shrink after a `free`.

> [!SEE] Practice in See
> - [A memory leak](see:lesson/heap-leak) walks through losing the only pointer to a block and shows the block staying allocated.
> - [A leak in every pass of the loop](see:example/bugs/leak-in-loop) has the loop bug from this section; watch what each pass leaves behind.
> - [A leak finder built from malloc and free macros](see:example/preproc/leak-finder-macros) counts allocations against frees, which is how a tool decides what leaked.

<Quiz id="q1" />

## Leaks on error paths {#error-paths}

Most leaks in real code hide on rarely run paths, typically when an allocation fails halfway through building something: a function that has allocated two blocks and fails on the third must free both before reporting failure.

The simplest case is a block allocated on one branch of an `if`. In `if (size > 0) { arr = malloc(...); ... }` the branch that allocates is the one that must call `free(arr)`, and when `size <= 0` there is nothing to free. Another classic is `p = realloc(p, n);`: on failure `realloc` returns `NULL` and leaves the old block alone, and the assignment overwrites the only pointer to it. [realloc: growing and shrinking a block](/dynamic-memory-in-c#realloc) shows the fix with a temporary pointer.

A dynamically allocated matrix shows the general problem; `jagged.c` in [An array of row pointers](/dynamic-memory-in-c#row-pointers) used the same cleanup loop without a test that reaches it. `matrix_new` allocates a row-pointer array and then one block per row, as in Figure 2. If the allocation for row 2 fails, rows 0 and 1 and the array already exist, and they must be freed before the function returns `NULL`.

![m holds 1000, an array of three row pointers 2000, 2100 and 2200; rows are freed first as steps 1 to 3 and the array last as step 4](figures/nested-free.svg)

*Figure 2. A 3 by 4 matrix is four blocks. The rows must be freed before the array that points to them.*

```c title="matrix.c" id="matrix-core"
int **matrix_new(size_t rows, size_t cols) {
    int **m = try_malloc(rows * sizeof *m);
    if (m == NULL) return NULL;
    for (size_t i = 0; i < rows; i++) {
        m[i] = try_malloc(cols * sizeof **m);
        if (m[i] == NULL) {            /* undo rows i-1 .. 0, then m */
            while (i > 0) free(m[--i]);
            free(m);
            return NULL;
        }
    }
    return m;
}

void matrix_free(int **m, size_t rows) {
    if (m == NULL) return;
    for (size_t i = 0; i < rows; i++) free(m[i]);
    free(m);
}
```

<details><summary>Full program</summary>

```c title="matrix.c" id="matrix-full"
#include <stdio.h>
#include <stdlib.h>

/* Test hook: how many allocations may still succeed; -1 means no limit. */
static int budget = -1;

static void *try_malloc(size_t size) {
    if (budget == 0) return NULL;
    if (budget > 0) budget--;
    return malloc(size);
}

int **matrix_new(size_t rows, size_t cols) {
    int **m = try_malloc(rows * sizeof *m);
    if (m == NULL) return NULL;
    for (size_t i = 0; i < rows; i++) {
        m[i] = try_malloc(cols * sizeof **m);
        if (m[i] == NULL) {            /* undo rows i-1 .. 0, then m */
            while (i > 0) free(m[--i]);
            free(m);
            return NULL;
        }
    }
    return m;
}

void matrix_free(int **m, size_t rows) {
    if (m == NULL) return;
    for (size_t i = 0; i < rows; i++) free(m[i]);
    free(m);
}

int main(void) {
    for (int b = 0; b <= 4; b++) {
        budget = b;
        int **m = matrix_new(3, 4);
        printf("budget %d: %s\n", b, m != NULL ? "built" : "failed");
        matrix_free(m, 3);
    }
    return 0;
}
```

</details>

<SeeLink src="verify/see/matrix.c" label="Step through this in See" />

When row `i` fails, rows `0` to `i - 1` exist. The loop `while (i > 0) free(m[--i]);` decrements `i` before each use, so it frees rows `i - 1` down to 0 and stops after row 0. The more obvious `for (size_t j = i - 1; j >= 0; j--)` never stops: `j` is unsigned, so `j >= 0` is always true, and decrementing 0 wraps around to the largest `size_t`. The order matters too: once `free(m)` has run, reading `m[0]` to find a row is a use after free.

Error paths rarely run during ordinary tests, so a test has to force them. The full program routes every allocation through `try_malloc`, which fails once a counter called `budget` reaches 0. This technique is called **fault injection**. With a budget of 0, 1, 2 or 3 allocations, `matrix_new(3, 4)` fails at the array, at row 0, at row 1 or at row 2, and the program prints `budget 0: failed` up to `budget 3: failed`. With a budget of 4 it prints `budget 4: built`. Run under Memcheck, the test shows that none of the five attempts leaks.

**Question.** Suppose the line `while (i > 0) free(m[--i]);` is deleted, so a failure frees only the array. How many bytes in how many blocks does the test above leak, with 4-byte `int`s?

> [!SOLUTION] Show solution
> 1. Each row holds 4 ints, so it takes $4 \times 4 = 16$ bytes.
> 2. Budgets 0 and 1 fail before any row exists, so they leak nothing. Budget 4 succeeds and `matrix_free` frees everything.
> 3. Budget 2 fails at row 1 and leaks row 0. Budget 3 fails at row 2 and leaks rows 0 and 1:
>
>    $$
>    \begin{aligned}
>    1 + 2 &= 3 \text{ blocks}\\
>    3 \times 16 &= 48 \text{ bytes}
>    \end{aligned}
>    $$
>
> 4. Memcheck reports exactly 48 bytes in 3 blocks as definitely lost, all allocated in `matrix_new`.

Functions that acquire several different resources often use a single cleanup block at the end, reached with `goto` from every failure point, as [goto for cleanup](/loops-in-c#goto-cleanup) shows. If every pointer starts as `NULL`, the cleanup block can call `free` on all of them without checking which allocations succeeded, because `free(NULL)` does nothing.

<Quiz id="q2" />

## Ownership: deciding who frees a block {#ownership}

[Who frees it](/dynamic-memory-in-c#ownership) introduced the owner of a block and its first conventions; this section states them in full. C does not record who is responsible for a block. A function that receives a pointer cannot tell whether it may free it, or even whether the block is on the heap. Programs settle the question by convention: each block has one **owner** at a time, a function or data structure responsible for freeing it, and all other code that uses the block only borrows it.

These conventions cover almost every case:

1. **A function that returns a new block gives ownership to its caller.** The function `strdup(s)` returns a new copy of the string `s` in memory from `malloc`, and the caller must free it. A function like `int *create_array(int n)` works the same way, and its documentation must say so.
2. **An out-parameter works like a return value.** A function `int make_array(int **out, int n)` that stores a new block in `*out` hands it to the caller, and it must not free the block before returning.
3. **A function that only uses a block borrows it.** A function that receives a pointer in order to read or change the block must neither free it nor keep the pointer after it returns. A parameter of type `const T *` documents read-only borrowing.
4. **A structure owns the blocks its members point to.** Pair each constructor with a destructor that frees the members first and the structure last.
5. **Ownership can move.** After a call such as `list_push(&list, node)`, the list may own `node`, and the caller must no longer free it. Every such transfer belongs in the documentation.

The pair below follows rules 1 and 4. `person_new` builds a structure that owns two strings, and `person_free` releases all three blocks.

```c title="person.c" id="person-core"
/* Returns a new Person owned by the caller; release it with person_free. */
Person *person_new(const char *name, const char *email) {
    Person *p = malloc(sizeof *p);
    if (p == NULL) return NULL;
    p->name = strdup(name);
    p->email = strdup(email);
    if (p->name == NULL || p->email == NULL) {
        free(p->name);                 /* free(NULL) does nothing */
        free(p->email);
        free(p);
        return NULL;
    }
    return p;
}

void person_free(Person *p) {
    if (p == NULL) return;
    free(p->name);                     /* the members first, */
    free(p->email);
    free(p);                           /* then the struct */
}
```

<details><summary>Full program</summary>

```c title="person.c" id="person-full"
#define _POSIX_C_SOURCE 200809L    /* makes <string.h> declare strdup */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *name; char *email; } Person;

/* Returns a new Person owned by the caller; release it with person_free. */
Person *person_new(const char *name, const char *email) {
    Person *p = malloc(sizeof *p);
    if (p == NULL) return NULL;
    p->name = strdup(name);
    p->email = strdup(email);
    if (p->name == NULL || p->email == NULL) {
        free(p->name);                 /* free(NULL) does nothing */
        free(p->email);
        free(p);
        return NULL;
    }
    return p;
}

void person_free(Person *p) {
    if (p == NULL) return;
    free(p->name);                     /* the members first, */
    free(p->email);
    free(p);                           /* then the struct */
}

int main(void) {
    Person *ada = person_new("Ada", "ada@example.org");
    if (ada == NULL) return 1;
    printf("%s <%s>\n", ada->name, ada->email);
    person_free(ada);
    return 0;
}
```

</details>

The program prints `Ada <ada@example.org>` and frees all three blocks. If either `strdup` fails, the error path frees whatever exists without knowing which call failed, because the failed member is `NULL`.

Before C23, `strdup` was a POSIX function rather than standard C; the `_POSIX_C_SOURCE` line at the top of the full program makes `<string.h>` declare it.

> [!DEEPER] Going deeper: strdup in strict C17 mode
> In strict C17 mode (`-std=c17`) the GNU C library declares `strdup` only when the program asks for POSIX features with `#define _POSIX_C_SOURCE 200809L` before the first `#include`. Without that line, current gcc and clang reject the call to an undeclared function. Older gcc only warns, and then assumes `strdup` returns an `int`, which cuts the returned 64-bit address short and usually crashes the program at run time.

**Question.** A function `void allocate(int **arr, int n)` stores a new block of `n` ints in `*arr` and fills it. To avoid a leak, it ends with `free(*arr);`. The caller declares `int *arr;`, calls `allocate(&arr, 5)` and then reads `arr[2]`. What goes wrong, and where should the `free` go?

> [!SOLUTION] Show solution
> 1. `allocate` hands a new block to the caller through an out-parameter, so by rule 2 the caller owns it.
> 2. The `free(*arr)` ends the block's lifetime while the caller's `arr` still holds its address. The caller's pointer dangles, and reading `arr[2]` is a use after free: a plain build prints some unrelated number, and AddressSanitizer reports a heap-use-after-free.
> 3. The fix is to delete the `free` from `allocate`, check for `NULL` there, and call `free(arr)` in the caller after its last use of the array.

> [!SEE] Practice in See
> - [Ownership: who frees what?](see:example/dynamic/who-frees) applies the borrowing and ownership rules above to a small program.
> - [Freeing a nest of blocks in the right order](see:example/dynamic/free-in-order) shows the inner blocks going before the block that points to them.
> - [Shallow copy versus deep copy](see:example/dynamic/deep-copy) shows how two owners of one block lead to a double free.

<Quiz id="q3" />

## Dangling pointers and use after free {#use-after-free}

Freeing too early is the opposite mistake. After `free(p)` the block no longer exists for the program, but `p` still holds the old address, because `free` received only a copy of it and cannot change the caller's variable. `p` is now [dangling](/const-void-and-invalid-pointers#dangling-pointers). Reading or writing through a dangling pointer is a **use after free**.

A use after free often seems to work, which makes it dangerous: `free` does not erase the block, and the allocator commonly hands the most recently freed block to the next request of the same size. In Figure 3, `q` was copied from `p` before the `free`, and the next `malloc(16)` gives the same block at 1000 to `r`. A store through `q` now changes `r`'s data.

![After free(p), both p and q still hold 1000; after r = malloc(16), r also holds 1000, so q and r reach the same block](figures/dangling-reuse.svg)

*Figure 3. The allocator reuses the freed block at 1000 for r, and the dangling pointer q now reaches r's data.*

Setting the pointer to `NULL` right after `free(p)`, the habit from [malloc and free](/dynamic-memory-in-c#malloc-free), protects that one variable. A helper that frees and resets in one call must take the variable's address: `void free_and_null(int **pp)` runs `free(*pp);` and then `*pp = NULL;`, so `free_and_null(&p)` sets `p` itself to `NULL`. Neither protects other copies of the address, such as `q` in Figure 3. The ownership rules handle those: if only the owner frees and no borrower keeps the pointer, no stale copies remain.

> [!DEEPER] Going deeper: what a dangling pointer still holds
> - The C standard says that once a block has been freed, the value of every pointer into it is indeterminate, so strictly even comparing or printing such a pointer is undefined behaviour. In practice the damage happens when the program follows it.
> - The allocator keeps bookkeeping inside freed blocks. The GNU C library, used by most Linux distributions, stores links to other free blocks in the first bytes of a freed block, so a read through a dangling pointer can return one of those values instead of the old data.

<Quiz id="q4" />

### Freeing a linked list {#freeing-a-list}

A singly linked list is a chain of `malloc`ed nodes in which each node holds the address of the next, through a self-referential structure as in [Declaring a structure type](/you-need-structures#struct-definition). Freeing it is a classic interview question, because the obvious loop is a use after free:

```c id="list-free-bad"
void list_free_bad(Node *head) {
    for (Node *p = head; p != NULL; p = p->next)   /* p->next after free(p) */
        free(p);
}
```

After the body frees `p`, the loop's third expression reads `p->next` from the freed node. The correct loop saves the link first:

```c title="list_free.c"
#include <stdio.h>
#include <stdlib.h>

typedef struct Node { int value; struct Node *next; } Node;

void list_free(Node *head) {
    while (head != NULL) {
        Node *next = head->next;       /* read the link first */
        free(head);
        head = next;                   /* the freed node is not touched */
    }
}

int main(void) {
    Node *head = NULL;
    for (int i = 1; i <= 3; i++) {
        Node *n = malloc(sizeof *n);
        if (n == NULL) { list_free(head); return 1; }
        n->value = i;
        n->next = head;
        head = n;
    }
    for (Node *p = head; p != NULL; p = p->next) printf("%d ", p->value);
    putchar('\n');
    list_free(head);
    return 0;
}
```

<SeeLink src="verify/see/list_free.c" label="Step through this in See" />

The program prints `3 2 1`, because each new node goes in front, and Memcheck confirms that all three nodes are freed. If a `malloc` fails while building the list, the program frees the nodes made so far.

The broken loop shows that a use after free need not be quiet. On a 64-bit machine a `Node` has 16 bytes, with `next` at offset 8. The GNU C library writes its bookkeeping into those bytes when the node is freed, so the broken loop passes `free` a value that is not the next node's address, and `free` aborts the program. With `-Wall`, recent versions of gcc warn about this loop with "pointer 'p' used after 'free'"; clang gives no warning.

<Quiz id="q5" />

## Double free and invalid free {#double-free}

Every block that `malloc`, `calloc`, `realloc` or `strdup` returns must be passed to `free` exactly once. Passing it a second time is a **double free**, and passing `free` any other address is an **invalid free**. Both are undefined behaviour.

A double free rarely looks like `free(p); free(p);`. It usually involves two pointers to one block, each of which some part of the program believes it owns. In the program below, `b` is a second pointer to `a`'s block, and both are passed to `free`.

```c title="double_free.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *a = malloc(4 * sizeof *a);
    if (a == NULL) return 1;
    int *b = a;               /* a second pointer to the same block */
    a[0] = 7;
    printf("b[0] = %d\n", b[0]);
    free(a);
    a = NULL;                 /* resets a; b still holds the old address */
    free(b);                  /* the same block again: double free */
    puts("after the second free");
    return 0;
}
```

<SeeLink src="verify/see/double_free.c" label="Step through this in See" fault="double free" />

In See, the second `free` stops the run with a double-free fault that names the first `free`. Setting `a` to `NULL` does not help, because `b` still holds the address. Here gcc's `-Wall` warns only because both calls sit in one function.

A double free corrupts the allocator's records: a second `free` can put the same block on the allocator's list of free blocks twice, so two later `malloc` calls return it to two owners who overwrite each other's data. Attackers use such corruption to take control of programs, as [Defensive C](/secure-coding-in-c) discusses.

The same mistake hides behind `realloc`: when `q = realloc(p, n)` succeeds, the old block counts as freed even if `q` equals `p` ([realloc](/dynamic-memory-in-c#realloc)), so a later `free(p)` is a double free and only `q` may be used.

`free` must also be given exactly the address that the allocator returned, and never a pointer to a variable, a string literal or the middle of a block. The reason is that a typical allocator, including the GNU C library's, stores a block's size in a small header just before the address it returns. Figure 4 shows `malloc(40)` returning 1000 with the header at 992 to 999. `free(p)` reads the size from those 8 bytes. `free(p + 1)` is given 1004 and takes the 8 bytes before it, 996 to 1003, as the header, which is half of the real size field and the first 4 bytes of the data.

![A header at 992 to 999 holds the size; the data occupies 1000 to 1039; free(p + 1) reads 996 to 1003 instead](figures/block-header.svg)

*Figure 4. The allocator finds a block's size just before the address it returned, so free must receive exactly that address.*

At run time the GNU C library checks the header, and when the check fails it prints `free(): invalid pointer` and aborts the program. [Project: Writing Your Own malloc and free](/bigger-example-1-custom-memory-allocator#pool-and-header) builds such headers from scratch.

`free(NULL)` is always valid and does nothing, the single exception to the rule that `free` needs an address from the allocator.

> [!REALRUN] On a real machine
> Four programs built with gcc on an x86-64 Linux machine. `reuse` frees a 16-byte block, allocates 16 bytes again, compares the addresses (the old one saved as an integer before the `free`) and stores 99 through the old address into the new block's `b[0]`. `list_uaf` uses the broken list loop, and `realloc_old` frees the old pointer after a `realloc` that moved the block.
>
> ```text
> $ ./reuse
> same address reused: 1
> b[0] = 99
> $ ./list_uaf
> free(): invalid pointer
> $ ./double_free
> free(): double free detected in tcache 2
> $ ./realloc_old
> moved: 1
> ```
>
> The stale store overwrote the new owner's data. The list loop and the double free ended in an abort, exit status 134. The line `b[0] = 7` is missing because output went to a pipe, where `stdout` is [fully buffered](/inputouput-in-c#line-vs-full), and the abort came before the buffer was flushed. The double free in `realloc_old` passed silently: the C library caught one double free and missed the other.
>
> `double_free.c` built with `-fsanitize=address`, shortened to its key lines, with file paths cut to the file name:
>
> ```text
> ==2==ERROR: AddressSanitizer: attempting double-free on 0x7a9c793e0010 in thread T0:
>     #1 0x5557fc36634f in main double_free.c:12
> ...
> freed by thread T0 here:
>     #1 0x5557fc36633b in main double_free.c:10
> previously allocated by thread T0 here:
>     #1 0x5557fc36627e in main double_free.c:5
> SUMMARY: AddressSanitizer: double-free double_free.c:12 in main
> ```
>
> AddressSanitizer names the second `free`, the first one and the `malloc`. It also caught the `realloc_old` double free, and reported the list loop as a heap-use-after-free read of 8 bytes in `p = p->next`.

> [!DEEPER] Going deeper: realloc with size 0
> [realloc](/dynamic-memory-in-c#realloc) explained why `realloc(p, 0)` is a trap. It also leads to a double free: the GNU C library frees the block and returns `NULL`, so a caller that treats that `NULL` as a failed `realloc` and then frees `p` itself frees the block twice. To release a block, call `free`.

> [!SEE] Practice in See
> - [Use after free](see:lesson/heap-use-after-free) follows a pointer that still holds the address of a freed block.
> - [Double free](see:lesson/heap-double-free) steps through the second `free` of one block.
> - [Two owners, two frees](see:example/bugs/double-free-owners) has the mistake for See to catch; find which pointer should not free.
> - [Freeing a list and then following it](see:example/bugs/use-after-free-list) is the broken list loop from the previous section.

<Quiz id="q6" />

## Reading uninitialised heap memory {#uninitialized}

`malloc` and `realloc` do not clear memory. The bytes of a new block, and the new part of a block that `realloc` has grown, are whatever the memory held before. The C standard calls such contents indeterminate. Depending on the type, reading them is undefined behaviour or yields an unspecified value; either way the program cannot rely on the result. `calloc` sets every byte to zero.

```c title="uninit.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int n = 4;
    int *score = malloc(n * sizeof *score);
    if (score == NULL) return 1;
    for (int i = 0; i < n - 1; i++)    /* bug: score[3] is never set */
        score[i] = 10 * (i + 1);

    int total = 0;
    for (int i = 0; i < n; i++)
        total += score[i];
    if (total > 100)
        puts("above 100");
    printf("total = %d\n", total);
    free(score);
    return 0;
}
```

The first loop sets `score[0]` to `score[2]` to 10, 20 and 30, so the total is $60 + \texttt{score[3]}$, whatever `score[3]` happens to hold. Memory fresh from the operating system is zero-filled, so in a small test the missing element is often 0, the program prints `total = 60`, and the bug stays hidden. In a larger program the block may be reused and still hold old data.

Memcheck tracks, for every bit of memory, whether it has been given a value. It stays quiet while an undefined value is only copied or added, since programs legitimately copy uninitialised padding, and complains when the value decides a branch or forms an address; printing a number does both. For `uninit.c` its first report is "Conditional jump or move depends on uninitialised value(s)" at line 14, the `if (total > 100)`. With the option `--track-origins=yes` it adds that the value came from the `malloc` at line 6.

AddressSanitizer does not check for uninitialised reads, though it fills the first 4096 bytes of each new block with the byte `0xbe`, which makes such values easier to notice. MemorySanitizer, available in clang with `-fsanitize=memory`, does detect them and reports "use-of-uninitialized-value" at line 14. Its catch is that every part of the program, libraries included, must be built with it, or it reports false alarms.

**Question.** In an AddressSanitizer build, `score[3]` holds the four bytes `be be be be`. With a 32-bit two's complement `int`, what total does the program print?

> [!SOLUTION] Show solution
> 1. As an unsigned number, the bytes are $\texttt{0xbebebebe} = 3\,200\,171\,710$. That is at least $2^{31}$, so the top bit is set and the `int` is negative.
> 2. A negative 32-bit two's complement value is the unsigned value minus $2^{32}$, as [Conversions](/type-promotion-in-c#twos-complement) explains:
>
>    $$
>    \begin{aligned}
>    v &= 3\,200\,171\,710 - 2^{32}\\
>      &= -1\,094\,795\,586
>    \end{aligned}
>    $$
>
> 3. Adding the three initialised scores:
>
>    $$
>    \begin{aligned}
>    \text{total} &= 60 + v\\
>      &= -1\,094\,795\,526
>    \end{aligned}
>    $$
>
> 4. The program prints this number without any sanitizer report. A strange value like this one is a hint to look for an uninitialised read and to rerun the program under Memcheck or MemorySanitizer.

The fix is to give every element a value before it is read, or to allocate with `calloc(n, sizeof *score)` when zero is the right starting value.

> [!DEEPER] Going deeper: what calloc's zero means
> `calloc` sets all bits to zero. That is the integer 0 and, on common platforms though without a promise from the C standard, also the `double` 0.0 and the null pointer, as [calloc](/dynamic-memory-in-c#calloc) explained. A zeroed block also hides the bug in `uninit.c` instead of fixing it: if `score[3]` should have been 40, the total of 60 is still wrong.

<Quiz id="q7" />

## Memcheck and the sanitizers side by side {#tools}

This section compares the sanitizers from [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) with Memcheck for heap bugs. Memcheck needs no rebuild, only `-g` for line numbers, but the Valgrind manual warns that programs run roughly 20 to 30 times slower under it. AddressSanitizer must be compiled in, and the clang documentation gives its typical slowdown as about 2 times, which suits large test suites.

| Bug | Memcheck | AddressSanitizer with LeakSanitizer | gcc `-Wall` |
|---|---|---|---|
| leak | at exit, in four categories | at exit, direct and indirect leaks only | no |
| use after free | yes | yes | simple cases in one function |
| double free | yes | yes | simple cases in one function |
| invalid free | yes | yes | variables, literals, offsets |
| uninitialised read | when it decides a branch or is printed | no; MemorySanitizer does | rarely for heap memory |

The commands are short:

- **Memcheck:** build with `gcc -g prog.c -o prog`, then run `valgrind --leak-check=full ./prog`, adding `--error-exitcode=1` so that any error makes the run fail. The options for [uninitialised values](#uninitialized) and [all leak categories](#losing-blocks) appear in their sections.
- **AddressSanitizer:** build with `gcc -g -fsanitize=address prog.c -o prog` and run `./prog`. On Linux the leak check runs at exit; `ASAN_OPTIONS=detect_leaks=0 ./prog` turns it off. The run exits with status 1 when it finds a problem.
- **LeakSanitizer alone:** `-fsanitize=leak` builds in the leak check without the cost of the other AddressSanitizer checks.

The two cannot be combined: an AddressSanitizer build refuses to start under Valgrind. Both see only the paths that actually run, so a clean report covers this run with this input and says nothing about an error path the test never took. That is why the fault injection from [Leaks on error paths](#error-paths) belongs in the test.

> [!DEEPER] Going deeper: why a freed block is not reused at once under the tools
> Both tools delay reuse on purpose. AddressSanitizer keeps freed blocks in a **quarantine** for a while, and Memcheck keeps a queue of freed blocks, so that a stale pointer still points at memory marked as freed and the access can be reported. Under Memcheck the `reuse` program from the previous section got a different address from its second `malloc`. Once the quarantine is full, the oldest blocks are reused, so a use after free long after the `free` can escape detection.

<Quiz id="q8" />

## Exercise: a destructor in the wrong order {#exercise}

A colleague writes the cleanup for `Person` from [the ownership section](#ownership) in a different order. Explain what goes wrong, what the tools report, and how to fix it.

```c
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <string.h>

typedef struct { char *name; char *email; } Person;

int main(void) {
    Person *p = malloc(sizeof *p);
    if (p == NULL) return 1;
    p->name = strdup("Ada");
    p->email = strdup("ada@example.org");
    free(p);              /* struct first: wrong order */
    free(p->name);        /* reads a member of a freed struct */
    free(p->email);
    return 0;
}
```

> [!SOLUTION] Show solution
> 1. `free(p)` ends the lifetime of the 16-byte structure. The next line reads `p->name`, 8 bytes at offset 0 of the freed block, and the line after it reads `p->email` at offset 8. Both are uses after free.
> 2. During `free(p)` the GNU C library writes its own bookkeeping into those bytes, so `p->name` no longer holds the address that `strdup` returned. `free` then receives an address that no allocation returned. When it tries to read the block header just before that address, the program crashes; a plain build was killed by a segmentation fault.
> 3. gcc with `-Wall` warns "pointer 'p' used after 'free'" at lines 13 and 14. AddressSanitizer stops at line 13 with a heap-use-after-free read of size 8 and names line 12 as the place where the block was freed.
> 4. If the program survived, the two strings would also leak: the only pointers to them were inside the freed structure.
> 5. The fix is the order of `person_free`: free the members, which the structure owns, then the structure. If the structure must go first for some reason, copy the member pointers into local variables before freeing it.

The next chapter, [Project: Writing Your Own malloc and free](/bigger-example-1-custom-memory-allocator), builds block headers and a free list from a plain array of bytes, and each bug in this chapter corresponds to a way of corrupting them.
